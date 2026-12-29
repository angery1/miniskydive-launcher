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

if __name__ == "__main__":
    # Older installations may still have a shortcut targeting this script.
    import subprocess
    subprocess.Popen([ROOT / "MiniSkydive.exe", "--settings"], cwd=ROOT)
