"""Windows current-user key store. Does not log or put secrets on a command line."""
import ctypes as ct
from ctypes import wintypes as wt
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PRIVATE = ROOT/'private'
PROVIDERS = {'deepseek':('DeepSeek','api.deepseek.com'),'openai':('OpenAI','api.openai.com')}
OFFICIAL = {'deepseek':'https://api.deepseek.com','openai':'https://api.openai.com/v1'}
def official(provider, base):
    return base==OFFICIAL[provider] or (provider=='deepseek' and base==OFFICIAL[provider]+'/v1')

def valid_base(provider, base):
    if not isinstance(base,str) or len(base)>230 or base.endswith('/') or 'sk-' in base.lower(): return False
    if official(provider,base):return True
    m=re.fullmatch(r'https://([a-z0-9.-]+)(?::([1-9][0-9]{0,4}))?((?:/[a-zA-Z0-9_.~-]+)*)',base)
    if not m or int(m[2] or '443')>65535:return False
    host=m[1]
    if host in {entry[1] for entry in PROVIDERS.values()}:return False
    if any(not part or not part[0].isalnum() or not part[-1].isalnum() or len(part)>63 for part in host.split('.')):return False
    return not any(p in ('.','..') for p in m[3].split('/')) and not base.endswith('/chat/completions')
class Blob(ct.Structure):
    _fields_=[('size',wt.DWORD),('data',ct.POINTER(ct.c_ubyte))]
def protect(data, decrypt=False):
    inbuf = (ct.c_ubyte*len(data)).from_buffer_copy(data)
    source = Blob(len(data),inbuf)
    out = Blob()
    crypt = ct.WinDLL('crypt32',use_last_error=True)
    fn = crypt.CryptUnprotectData if decrypt else crypt.CryptProtectData
    fn.argtypes = (ct.POINTER(Blob),ct.c_void_p,ct.c_void_p,ct.c_void_p,ct.c_void_p,wt.DWORD,ct.POINTER(Blob))
    fn.restype=wt.BOOL
    ok = fn(ct.byref(source),None,None,None,None,1,ct.byref(out))
    ct.memset(inbuf,0,len(data))
    if not ok:
        raise ct.WinError(ct.get_last_error())
    try:
        return ct.string_at(out.data,out.size)
    finally:
        ct.memset(out.data,0,out.size)
        free=ct.WinDLL('kernel32').LocalFree
        free.argtypes=[ct.c_void_p]
        free.restype=ct.c_void_p
        free(out.data)
def keypath(provider):
    if provider not in PROVIDERS:
        raise ValueError('Unknown provider')
    return PRIVATE/(provider+'.dpapi')
def get(provider, base=None):
    # Official credentials can never follow edits to a different destination.
    if base is None:base=OFFICIAL[provider]
    if not valid_base(provider,base):raise ValueError('bad_endpoint')
    custom=not official(provider,base)
    target=PRIVATE/(provider+'.custom.dpapi') if custom else keypath(provider)
    if not target.exists():
        return ''
    value=protect(target.read_bytes(),True).decode('ascii')
    if custom:
        bound,marker,value=value.partition('\n')
        if marker!='\n' or bound!=base:return ''
        if value in (get('deepseek'),get('openai')):return ''
    return value
def ready(provider,base=None):
    try: return bool(get(provider,base))
    except Exception: return False


# Short-lived worker for the native picker. Keep this in the existing key adapter
# so v1.1 installations can upgrade without expanding their trusted file list.
def model_kind(provider, record):
    """Use advertised modalities first. A name match is only a UI suggestion."""
    from datetime import date, datetime, timezone
    shutdown = record.get("shutdown_date")
    if isinstance(shutdown, str):
        try:
            if date.fromisoformat(shutdown[:10]) <= datetime.now(timezone.utc).date():
                return "retired"
        except ValueError:
            pass
    inputs = record.get("input_modalities")
    outputs = record.get("output_modalities")
    if isinstance(inputs, list) and inputs and "image" not in inputs:
        return "no_image"
    if isinstance(outputs, list) and outputs and "text" not in outputs:
        return "no_text"
    if isinstance(inputs, list) and "image" in inputs:
        return "image"
    name = record["id"].lower()
    if provider == "deepseek":
        return "candidate" if name in ("deepseek-flash", "deepseek-v4-flash-vision-exp") else "other"
    if re.search(r"(^|[-.])(audio|codex|pro|computer-use|realtime|search|transcribe|tts|"
                 r"embedding|embeddings|moderation|image|vision-preview|healthcare|"
                 r"deep-research)(?:-|$)", name):
        return "other"
    if re.match(r"^(?:gpt-(?:4o|4\.1|4\.5|4-turbo|[5-9][0-9]*(?:\.[0-9]+)?)|o3|o4-mini)(?:-|$)", name):
        return "candidate"
    return "other"


def catalog(provider, credential):
    """Fetch only the provider's official model list. No redirects or user-chosen URLs."""
    import http.client
    import json
    import urllib.parse

    if provider not in PROVIDERS or not credential:
        return "missing"
    endpoint = "/models" if provider == "deepseek" else "/v1/models"
    cursor = ""
    seen = set()
    rows = {}
    size = 0
    for _ in range(20):
        conn = http.client.HTTPSConnection(PROVIDERS[provider][1], timeout=9)
        try:
            conn.request("GET", endpoint + cursor, headers={
                "Authorization": "Bearer " + credential,
                "Accept": "application/json",
                "User-Agent": "MiniSkydive-Launcher",
            })
            reply = conn.getresponse()
            if reply.status != 200:
                return {401: "auth", 403: "permission", 429: "rate"}.get(reply.status, "network")
            raw = reply.read(2 * 1024 * 1024 + 1)
            size += len(raw)
            if size > 2 * 1024 * 1024:
                return "invalid"
            doc = json.loads(raw)
        finally:
            conn.close()
        if not isinstance(doc, dict) or not isinstance(doc.get("data"), list):
            return "invalid"
        for item in doc["data"]:
            if not isinstance(item, dict):
                continue
            name = item.get("id")
            if not isinstance(name, str) or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._:/+-]{0,119}", name):
                continue
            if "sk-" in name.lower() or credential in name:
                continue
            rows.setdefault(name, model_kind(provider, item))
            if len(rows) > 2048:
                return "invalid"
        if doc.get("has_more") is not True:
            break
        last = doc.get("last_id")
        if not isinstance(last, str) or not last or len(last) > 512 or last in seen or credential in last:
            return "invalid"
        seen.add(last)
        cursor = "?after=" + urllib.parse.quote(last, safe="")
    else:
        return "invalid"
    if not rows:
        return "empty"
    # Preserve the API's order inside each group. Prefer undated aliases over snapshots.
    def rank(pair):
        name, kind = pair
        return (kind not in ("image", "candidate"), bool(re.search(r"-\d{4}-\d\d-\d\d$", name)))
    return sorted(rows.items(), key=rank)


def catalog_worker(provider, incoming):
    """Read the saved official credential or an unsaved, DPAPI-bound value from stdin."""
    if provider not in PROVIDERS or len(incoming) > 4096:
        return "missing"
    if incoming:
        bound, sep, credential = protect(incoming, True).decode("ascii").partition("\n")
        if not sep or bound != provider:
            return "auth"
    else:
        credential = get(provider)
    if not credential or not re.fullmatch(r"sk-[A-Za-z0-9._-]{15,512}", credential):
        return "missing"
    return catalog(provider, credential)


if __name__ == "__main__":
    import sys
    if len(sys.argv) == 3 and sys.argv[1] == "--models":
        import json
        try:
            payload = catalog_worker(sys.argv[2], sys.stdin.buffer.read(4097))
        except (ValueError, TypeError):
            payload = "invalid"
        except Exception:
            # Never pass raw responses, auth headers or exceptions to the UI.
            payload = "network"
        sys.stdout.buffer.write(json.dumps(payload, ensure_ascii=True, separators=(",", ":")).encode("ascii"))
        raise SystemExit(0)
    # Older installations may still have a shortcut targeting this script.
    import subprocess
    subprocess.Popen([ROOT / "MiniSkydive.exe", "--settings"], cwd=ROOT)
