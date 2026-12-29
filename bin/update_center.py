"""Short-lived update worker. Network requests are anonymous. No profile or key access.

Only the named launcher files and the isolated core overlay participate in a
transaction. The original app checkout, venv, settings and client registrations
are outside both the installation and rollback write sets.
"""
from __future__ import annotations

import argparse
import contextlib
import ctypes
import datetime as dt
import hashlib
import io
import json
import os
import re
import secrets
import stat
import subprocess
import sys
import urllib.error
import urllib.parse
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPO = "angery1/miniskydive-launcher"
UPSTREAM = "MiG-NJU/MiniSkydive"
API = "https://api.github.com/repos/"
HOSTS = frozenset(("api.github.com", "github.com", "codeload.github.com",
                   "release-assets.githubusercontent.com", "objects.githubusercontent.com"))
VERSION = r"(?:0|[1-9][0-9]{0,3})(?:\.(?:0|[1-9][0-9]{0,3})){2}"
SHA = r"[0-9a-f]{40}"
DIGEST = r"[0-9a-f]{64}"
MAX_FILE = 8 * 1024 * 1024
MAX_PACKAGE = 32 * 1024 * 1024
MAX_ARCHIVE = 96 * 1024 * 1024
# Update packages have a fixed scope. Adding new executables requires a reviewed installer.
PROGRAM = frozenset((
    "MiniSkydive.exe", "bin/MiniBridge.exe", "bin/check.py", "bin/tool.json",
    "bin/mini_core.py", "bin/mini_desktop.py", "bin/mini_keys.py", "bin/mini_mcp.py",
    "bin/mini_test_window.py", "bin/update_center.py", "version.txt", "upstream.lock.json",
    "setup_launcher.py", "requirements.txt", "defaults/voice.sha256", "InstallVoice.cmd",
    "THIRD_PARTY_NOTICES.md", "licenses/MiniSkydive-Apache-2.0.txt", "vendor/LICENSE", "LICENSE",
))
# An updater cannot install a script supplied under a config path, even via a manifest.
CORE_PATH = re.compile(r"(?:LICENSE|assets/logo\.png|windows/[a-zA-Z0-9_]+\.py|"
                       r"src/skydive_agent/(?:[a-zA-Z0-9_]+/)*[a-zA-Z0-9_]+\.py)")
CACHE = "state/update-check.json"
JOURNAL = "backups/updates/interrupted.zip"
PREVIOUS = "backups/updates/previous.zip"
# Exit codes are the entire UI protocol. Never echo responses, secrets or exceptions.
OK, OFFLINE, UNTRUSTED, BUSY, FAILED, REVERTED, RECOVERY, NO_CHANGE, CANCELLED, INCOMPATIBLE = range(10)


class UpdateError(Exception):
    def __init__(self, code=UNTRUSTED):
        self.code = code
        super().__init__("Update rejected (%d)" % code)


def require(condition, code=UNTRUSTED):
    if not condition:
        raise UpdateError(code)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def version(value):
    require(isinstance(value, str) and re.fullmatch(VERSION, value))
    return tuple(int(n) for n in value.split("."))


def revision(value):
    require(isinstance(value, str) and re.fullmatch(SHA, value))
    return value


def plain(path):
    # is_symlink alone does not catch Windows junctions on Python 3.11.
    try:
        st = path.lstat()
    except FileNotFoundError:
        return True
    return not (stat.S_ISLNK(st.st_mode) or getattr(st, "st_file_attributes", 0) & 0x400)


def target(root, name):
    require(isinstance(name, str) and re.fullmatch(r"[A-Za-z0-9_./-]+", name))
    parts = name.split("/")
    require(all(p not in ("", ".", "..") and not p.endswith(".") and
                not re.fullmatch(r"(?:con|prn|aux|nul|com[1-9]|lpt[1-9])(?:\..*)?", p, re.I)
                for p in parts))
    path = root
    require(plain(root))
    for part in parts:
        path = path / part
        require(plain(path))
    require(path.resolve().is_relative_to(root.resolve()))
    return path


def read(path, limit=MAX_FILE):
    require(path.is_file() and path.stat().st_size <= limit and plain(path))
    return path.read_bytes()


def atomic(path, data, *, executable=False):
    path.parent.mkdir(exist_ok=True, parents=True)
    tmp = path.with_name(path.name + ".pending." + secrets.token_hex(6))
    try:
        with tmp.open("xb") as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        try:
            tmp.replace(path)
        except PermissionError:
            if not executable or not path.exists():
                raise
            # Windows permits a mapped EXE to be renamed. Never terminate connected
            # MCP clients. Only the old mapped image is kept until it is unlocked.
            old = path.with_name(path.name + ".retired." + secrets.token_hex(8))
            path.rename(old)
            try:
                tmp.replace(path)
            except BaseException:
                old.rename(path)
                raise
            with contextlib.suppress(OSError):
                old.unlink()
    finally:
        tmp.unlink(missing_ok=True)


def cleanup_images(root):
    for name in ("MiniSkydive.exe", "bin/MiniBridge.exe"):
        exe = target(root, name)
        for file in exe.parent.glob(exe.name + ".retired.*"):
            if re.fullmatch(re.escape(exe.name) + r"\.retired\.[a-f0-9]{16}", file.name) and plain(file):
                with contextlib.suppress(OSError):
                    file.unlink()


def checked_url(url):
    u = urllib.parse.urlsplit(url)
    require(u.scheme == "https" and u.netloc in HOSTS and not u.username and not u.password)
    return url


class Redirects(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return super().redirect_request(req, fp, code, msg, headers, checked_url(newurl))


def download(url, limit, timeout=12, accept="application/vnd.github+json"):
    # No browser session, credential store, git config, auth header or API client.
    request = urllib.request.Request(checked_url(url), headers={
        "User-Agent": "MiniSkydive-Launcher-Updates", "Accept": accept,
        "Accept-Encoding": "identity", "Cache-Control": "no-cache",
    })
    try:
        with urllib.request.build_opener(Redirects).open(request, timeout=timeout) as response:
            checked_url(response.geturl())
            require(response.status == 200, OFFLINE)
            require(int(response.headers.get("Content-Length", "0")) <= limit)
            data = response.read(limit + 1)
            require(0 < len(data) <= limit)
            return data
    except (OSError, urllib.error.URLError) as exc:
        raise UpdateError(OFFLINE) from exc


def get_release(tag=None):
    if tag is not None:
        version(tag)
    path = "latest" if tag is None else "tags/v" + tag
    obj = json.loads(download(API + REPO + "/releases/" + path, 1024 * 1024))
    require(obj.get("draft") is False and obj.get("prerelease") is False)
    name = obj.get("tag_name", "")
    require(name.startswith("v"))
    version(name[1:])
    require(tag is None or name == "v" + tag)
    return name[1:], obj


def upstream_head():
    value = download(API + UPSTREAM + "/commits/main", 2 * 1024 * 1024,
                     accept="application/vnd.github.sha").decode("utf-8").strip()
    if value.startswith("{"):
        value = json.loads(value)["sha"]
    return revision(value)


def check(root):
    from concurrent.futures import ThreadPoolExecutor

    def attempt(fn):
        try:
            return fn()
        except Exception:
            return ""

    with ThreadPoolExecutor(max_workers=2) as pool:
        app = pool.submit(attempt, lambda: get_release()[0])
        main = pool.submit(attempt, upstream_head)
        result = {"date": dt.date.today().isoformat(), "release": app.result(), "main": main.result()}
    # A failed request never becomes "up to date". Manual retries are always available.
    atomic(target(root, CACHE), json.dumps(result, sort_keys=True).encode("ascii"))
    cleanup_images(root)
    return OK if result["release"] and result["main"] else OFFLINE


def check_lock(raw):
    lock = json.loads(raw)
    require(lock.get("project") == UPSTREAM)
    revision(lock["commit"])
    files = lock["sha256"]
    require(isinstance(files, dict) and 4 <= len(files) <= 256)
    require({"LICENSE", "windows/miniskydive_win.py", "src/skydive_agent/mcp_server.py",
             "src/skydive_agent/agent/runtime.py"}.issubset(files))
    require(len({s.casefold() for s in files}) == len(files))
    for name, digest in files.items():
        require(CORE_PATH.fullmatch(name) and re.fullmatch(DIGEST, digest))
    return lock


def safe_archive(z, cap=MAX_PACKAGE):
    entries = z.infolist()
    require(0 < len(entries) <= 5000)
    lower = set()
    total = 0
    for entry in entries:
        name = entry.filename.removesuffix("/")
        require(name and "\\" not in entry.orig_filename and ":" not in name and "\x00" not in entry.orig_filename)
        require(all(p not in ("", ".", "..") and not p.endswith((" ", ".")) for p in name.split("/")))
        require(not stat.S_ISLNK(entry.external_attr >> 16) and not entry.flag_bits & 1)
        require(name.casefold() not in lower)
        lower.add(name.casefold())
        total += entry.file_size
        require(total <= cap)


def unpack_release(z, ver):
    version(ver)
    safe_archive(z)
    prefix = "MiniSkydive-Launcher-v" + ver + "-windows-x64/"
    require(all(n.startswith(prefix) for n in z.namelist()))

    def get(name):
        entry = z.getinfo(prefix + name)
        require(entry.file_size <= MAX_FILE)
        return z.read(entry)
    return load_bundle(get, ver)


def core_files(get, lock, commit, stable):
    result = {}
    for name, digest in lock["sha256"].items():
        data = get(name)
        require(len(data) <= MAX_FILE)
        if stable:
            require(sha(data) == digest)
        if name.endswith(".py"):
            compile(data, name, "exec", dont_inherit=True)
        result["core/" + name] = data
    result["core/revision.txt"] = (revision(commit) + "\n").encode("ascii")
    return result


def load_bundle(get, ver):
    version(ver)
    files = {name: get(name) for name in PROGRAM}
    require(files["version.txt"].decode("ascii").strip() == ver)
    checks = {}
    for row in get("release-files.sha256").decode("ascii").splitlines():
        digest, sep, path = row.partition("  ")
        require(sep and re.fullmatch(DIGEST, digest) and path not in checks)
        checks[path] = digest
    require(set(checks) == PROGRAM)
    for name, data in files.items():
        require(sha(data) == checks[name])
        if name.endswith(".py"):
            compile(data, name, "exec", dont_inherit=True)
        if name.endswith(".exe"):
            require(data.startswith(b"MZ"))
    lock = check_lock(files["upstream.lock.json"])
    # Keep the working tree and installed virtual environment intact.
    files.update(core_files(lambda name: get("app/" + name), lock, lock["commit"], True))
    return files


def stable_package(root, new):
    require(version(new) > version(local_version(root)), NO_CHANGE)
    ver, info = get_release(new)
    filename = "MiniSkydive-Launcher-v" + ver + "-windows-x64.zip"
    base = "https://github.com/" + REPO + "/releases/download/v" + ver + "/"

    def fetch_asset(name, limit):
        items = [a for a in info["assets"] if a["name"] == name]
        require(len(items) == 1)
        asset = items[0]
        require(asset["state"] == "uploaded" and 0 < asset["size"] <= limit)
        require(asset["browser_download_url"] == base + name)
        data = download(base + name, limit, timeout=45, accept="application/octet-stream")
        require(len(data) == asset["size"] and asset["digest"] == "sha256:" + sha(data))
        return data

    expected = fetch_asset("SHA256SUMS.txt", 4096).decode("ascii").strip().split()
    require(len(expected) == 2 and expected[1] == filename and re.fullmatch(DIGEST, expected[0]))
    data = fetch_asset(filename, MAX_PACKAGE)
    require(sha(data) == expected[0])
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        return unpack_release(z, ver)


def core_package(root, commit, preview):
    lock = check_lock(read(target(root, "upstream.lock.json")))
    revision(commit)
    if preview:
        require(commit == upstream_head(), NO_CHANGE)
    else:
        require(commit == lock["commit"])
        try:
            return core_files(lambda n: read(target(root, "app/" + n)), lock, commit, True)
        except (OSError, UpdateError):
            pass
    url = "https://codeload.github.com/" + UPSTREAM + "/zip/" + commit
    data = download(url, MAX_ARCHIVE, timeout=55, accept="application/zip")
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        safe_archive(z, 512 * 1024 * 1024)
        require(z.comment == commit.encode("ascii"))
        prefix = "MiniSkydive-" + commit + "/"

        def get(name):
            entry = z.getinfo(prefix + name)
            require(entry.file_size <= MAX_FILE)
            return z.read(entry)

        return core_files(get, lock, commit, not preview)


def local_version(root):
    f = target(root, "version.txt")
    value = read(f, 40).decode("ascii").strip() if f.exists() else "1.0.0"
    version(value)
    return value


def managed(name):
    return name in PROGRAM or name == "core/revision.txt" or (
        name.startswith("core/") and CORE_PATH.fullmatch(name[5:])
    )


def snapshot(root, changes):
    require(changes and len(changes) <= 300)
    require(len({name.casefold() for name in changes}) == len(changes))
    result = {}
    for name, buf in changes.items():
        require(managed(name))
        require(buf is None or isinstance(buf, bytes) and len(buf) <= MAX_FILE)
        file = target(root, name)
        before = read(file) if file.exists() else None
        if before != buf:
            result[name] = before
    return result


def pack(old, ver):
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w", zipfile.ZIP_DEFLATED) as z:
        hashes = {}
        for name, content in old.items():
            require(managed(name))
            hashes[name] = None if content is None else sha(content)
            if content is not None:
                z.writestr("data/" + name, content)
        z.writestr("index.json", json.dumps({"version": ver, "files": hashes}, sort_keys=True))
    require(len(buffer.getbuffer()) <= MAX_PACKAGE)
    return buffer.getvalue()


def unpack_backup(data):
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        safe_archive(z)
        index = json.loads(z.read("index.json"))
        version(index["version"])
        require(0 < len(index["files"]) <= 300)
        result = {}
        for key, digest in index["files"].items():
            require(managed(key))
            buf = None if digest is None else z.read("data/" + key)
            if buf is not None:
                require(sha(buf) == digest and len(buf) <= MAX_FILE)
            result[key] = buf
        return result


def write_changes(root, values):
    # Install the executable last. Avoid rewriting untouched files, including live bridges.
    for name in sorted(values, key=lambda key: (key == "MiniSkydive.exe", key == "core/revision.txt", key)):
        require(managed(name))
        path = target(root, name)
        data = values[name]
        if data is None:
            path.unlink(missing_ok=True)
        elif not path.exists() or read(path) != data:
            atomic(path, data, executable=name in ("MiniSkydive.exe", "bin/MiniBridge.exe"))
    require(not snapshot(root, values), FAILED)


@contextlib.contextmanager
def exclusive(root):
    import msvcrt
    lock = target(root, "runtime/desktop.lock")
    lock.parent.mkdir(parents=True, exist_ok=True)
    with lock.open("a+b") as stream:
        if stream.tell() == 0:
            stream.write(b"0")
            stream.flush()
        stream.seek(0)
        try:
            msvcrt.locking(stream.fileno(), msvcrt.LK_NBLCK, 1)
        except OSError as exc:
            raise UpdateError(BUSY) from exc
        try:
            yield
        finally:
            stream.seek(0)
            msvcrt.locking(stream.fileno(), msvcrt.LK_UNLCK, 1)


def probe(root):
    # Test imports and the stdio protocol only. Do not instantiate the desktop agent
    # or issue tools/call: no screenshots, model requests or key reads.
    code = """
import sys, json, subprocess
from pathlib import Path
root=Path.cwd()
core=root/('core' if (root/'core/revision.txt').is_file() else 'app')
sys.path[:0]=[str(core/'src'),str(core/'windows')]
import skydive_agent.mcp_server as mcp
from skydive_agent.agent.runtime import SkyDiveRuntime
from skydive_agent.api.server import create_app
from skydive_agent.audio.asr import LocalSenseVoiceASR
from miniskydive_win import MiniSkydiveWindowsClient
assert Path(mcp.__file__).resolve().is_relative_to(core.resolve())
assert mcp.SkydiveMCPServer and mcp._read_stdio_lines_windows
requests=[dict(jsonrpc='2.0',id=1,method='initialize',params={'protocolVersion':'2025-06-18'}),
          dict(jsonrpc='2.0',id=2,method='tools/list',params={})]
raw=''.join(json.dumps(row)+chr(10) for row in requests).encode()
p=subprocess.run([root/'bin/MiniBridge.exe','check'],input=raw,capture_output=True,
                 timeout=5,creationflags=subprocess.CREATE_NO_WINDOW,check=True)
messages=[json.loads(line) for line in p.stdout.splitlines()]
assert messages[1]['result']['tools'][0]['name']=='computer_delegate'
"""
    env = {k: v for k, v in os.environ.items() if k.upper() in {
        "SYSTEMROOT", "WINDIR", "SYSTEMDRIVE", "PATH", "USERPROFILE", "APPDATA",
        "LOCALAPPDATA", "TEMP", "TMP", "PROGRAMDATA", "PROGRAMFILES", "PROCESSOR_ARCHITECTURE"
    }}
    proc = subprocess.run([root / "app/.venv/Scripts/python.exe", "-I", "-B", "-c", code],
                          cwd=root, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                          stderr=subprocess.DEVNULL, timeout=35, creationflags=subprocess.CREATE_NO_WINDOW)
    require(proc.returncode == 0, INCOMPATIBLE)


def transaction(root, changes, *, confirm=lambda: True, verify=probe):
    journal = target(root, JOURNAL)
    previous = target(root, PREVIOUS)
    with exclusive(root):
        require(not journal.exists(), RECOVERY)
        old = snapshot(root, changes)
        require(old, NO_CHANGE)
        # After the handshake a normal close is deferred through the short commit.
        # Until then cancelling a network transfer cannot modify an installation.
        require(confirm(), CANCELLED)
        data = pack(old, local_version(root))
        require(unpack_backup(data) == old)
        atomic(journal, data)
        try:
            write_changes(root, {name: changes[name] for name in old})
            verify(root)
            journal.replace(previous)
        except BaseException as error:
            try:
                write_changes(root, old)
                journal.unlink()
            except BaseException as undo:
                raise UpdateError(RECOVERY) from undo
            raise UpdateError(REVERTED) from error
    with contextlib.suppress(OSError, UpdateError):
        cleanup_images(root)


def restore(root, confirm=lambda: True, verify=probe):
    journal = target(root, JOURNAL)
    if not journal.exists():
        backup = target(root, PREVIOUS)
        require(backup.is_file(), NO_CHANGE)
        changes = unpack_backup(read(backup, MAX_PACKAGE))
        transaction(root, changes, confirm=confirm, verify=verify)
        return
    with exclusive(root):
        changes = unpack_backup(read(journal, MAX_PACKAGE))
        require(confirm(), CANCELLED)
        try:
            write_changes(root, changes)
            verify(root)
            journal.unlink()
        except Exception as error:
            raise UpdateError(RECOVERY) from error


def confirm_window(hwnd):
    if not hwnd:
        return True
    # The user already confirmed the exact tag or commit in the native UI.
    # Never enter the write phase if the initiating window was closed.
    result = ctypes.c_size_t()
    send = ctypes.windll.user32.SendMessageTimeoutW
    send.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_size_t, ctypes.c_ssize_t,
                     ctypes.c_uint, ctypes.c_uint, ctypes.POINTER(ctypes.c_size_t)]
    return bool(send(hwnd, 0x8000 + 61, 0, 0, 2, 5000, ctypes.byref(result)) and result.value == 1)


def local_install(root, source):
    require((root / "MiniSkydive.exe").is_file() and (root / "bin/MiniBridge.exe").is_file())
    require((root / "app/.venv/Scripts/python.exe").is_file() and root != source)
    ver = local_version(source)
    require(version(ver) > version(local_version(root)), NO_CHANGE)
    values = load_bundle(lambda name: read(target(source, name)), ver)
    # An unmodified 1.0 checkout can be upgraded without touching its Git metadata.
    transaction(root, values)


def main():
    parser = argparse.ArgumentParser(description="MiniSkydive Launcher update utility")
    parser.add_argument("action", choices=["check", "install", "preview", "pinned", "rollback",
                                           "upgrade-folder", "recover-folder"])
    parser.add_argument("--value", default="")
    parser.add_argument("--window", type=int, default=0)
    args = parser.parse_args()
    root = ROOT
    if args.action in ("upgrade-folder", "recover-folder"):
        folder = input("Existing MiniSkydive installation folder: ").strip().strip('"')
        require(folder and Path(folder).is_absolute())
        root = Path(folder).resolve(strict=True)
        require((root / "app/.venv/Scripts/python.exe").is_file())
        require(input("Close the launcher and floating bar. Update program files only? [y/N] ").lower() == "y",
                CANCELLED)

    def confirm():
        return confirm_window(args.window)

    if args.action == "check":
        return check(root)
    if args.action == "upgrade-folder":
        local_install(root, ROOT)
    elif args.action in ("rollback", "recover-folder"):
        restore(root, confirm)
    elif args.action == "install":
        transaction(root, stable_package(root, args.value), confirm=confirm)
    else:
        values = core_package(root, args.value, args.action == "preview")
        transaction(root, values, confirm=confirm)
    return OK


if __name__ == "__main__":
    try:
        exit_code = main()
    except UpdateError as e:
        exit_code = e.code
    except (KeyError, ValueError, SyntaxError, zipfile.BadZipFile, TypeError):
        exit_code = UNTRUSTED
    except Exception:
        exit_code = FAILED
    if any(cmd in sys.argv for cmd in ("upgrade-folder", "recover-folder")):
        print(("Complete. Open MiniSkydive.exe.", "GitHub unavailable.", "Invalid package or target.",
               "Close active desktop tasks and try again.", "Check permissions and try again.",
               "Validation failed. Previous files restored.", "Run Restore.cmd from a fresh ZIP.",
               "Nothing to change.", "Cancelled.", "Incompatible runtime.")[exit_code])
    raise SystemExit(exit_code)
