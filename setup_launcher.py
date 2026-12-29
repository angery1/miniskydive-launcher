"""First-run setup for MiniSkydive Launcher. No API keys or screen access required."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import secrets
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import venv
import zipfile
from datetime import datetime, timezone
from pathlib import Path

if sys.version_info < (3, 11):
    raise SystemExit("Python 3.11 or newer is required. Python 3.12 x64 is recommended.")
import tomllib

ROOT = Path(__file__).resolve().parent
APP = ROOT / "app"
PY = APP / ".venv/Scripts/python.exe"
BRIDGE = ROOT / "bin/MiniBridge.exe"
LOCK = json.loads((ROOT / "upstream.lock.json").read_text(encoding="utf-8"))
COMMIT = LOCK["commit"]
UPSTREAM = "https://codeload.github.com/MiG-NJU/MiniSkydive/zip/" + COMMIT
DEPS = ROOT / "requirements.txt"
VOICE = "https://huggingface.co/csukuangfj/sherpa-onnx-sense-voice-zh-en-ja-ko-yue-2024-07-17/resolve/main/"
VOICE_FILES = {}
for row in (ROOT / "defaults/voice.sha256").read_text(encoding="ascii").splitlines():
    checksum, name = row.split()
    if name not in {"model.int8.onnx", "tokens.txt"}:
        raise ValueError("Unexpected voice asset")
    VOICE_FILES[name] = checksum


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def write_atomic(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + ".pending." + secrets.token_hex(6))
    try:
        with tmp.open("xb") as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        tmp.replace(path)
    finally:
        tmp.unlink(missing_ok=True)


def download(url, path):
    with urllib.request.urlopen(url, timeout=120) as src, path.open("xb") as dest:
        if not src.geturl().startswith("https://"):
            raise ValueError("An HTTPS download is required.")
        shutil.copyfileobj(src, dest)


def runtime(source_zip=None):
    """Only extract allowlisted, digest-checked files from the pinned archive."""
    missing = []
    for name, expected in LOCK["sha256"].items():
        target = APP / name
        if not target.resolve().is_relative_to(APP.resolve()) or "\\" in name or ".." in name.split("/"):
            raise ValueError("Invalid path in upstream manifest.")
        if target.exists():
            if digest(target) != expected:
                raise ValueError("Upstream file changed. Extract to a fresh directory: " + name)
        else:
            missing.append(name)
    if not missing:
        return
    with tempfile.TemporaryDirectory(dir=ROOT / "runtime") as directory:
        archive = source_zip or (Path(directory) / "source.zip")
        if source_zip is None:
            print("Fetching the pinned MiniSkydive source from GitHub...")
            download(UPSTREAM, archive)
        verified = {}
        with zipfile.ZipFile(archive) as zf:
            for name in missing:
                entry = zf.getinfo("MiniSkydive-" + COMMIT + "/" + name)
                if entry.file_size > 8 * 1024 * 1024:
                    raise ValueError("Unexpected upstream file size.")
                body = zf.read(entry)
                if hashlib.sha256(body).hexdigest() != LOCK["sha256"][name]:
                    raise ValueError("Checksum mismatch: " + name)
                verified[name] = body
        for name, data in verified.items():
            write_atomic(APP / name, data)


def voice_files():
    dest = ROOT / "models/sensevoice"
    for name, sha in VOICE_FILES.items():
        path = dest / name
        if path.exists() and digest(path) == sha:
            continue
        with tempfile.TemporaryDirectory(dir=ROOT / "runtime") as d:
            staged = Path(d) / name
            download(VOICE + name, staged)
            if digest(staged) != sha:
                raise ValueError("Voice model checksum mismatch: " + name)
            staged.replace(path)


def binaries():
    selected = [ROOT / "MiniSkydive.exe", BRIDGE]
    if all(f.is_file() for f in selected):
        return
    if not (ROOT / "build.py").exists():
        raise ValueError("Missing executable. Extract the full release ZIP into a fresh folder.")
    subprocess.run([sys.executable, "-I", "-B", ROOT / "build.py"], check=True)
    for dest in selected:
        write_atomic(dest, (ROOT / "build" / dest.name).read_bytes())


def engine(skip_pip=False):
    if not PY.exists():
        if skip_pip:
            raise ValueError("A prepared app/.venv is required for --skip-pip.")
        print("Creating an isolated Python environment...")
        venv.EnvBuilder(with_pip=True).create(APP / ".venv")
    if not skip_pip:
        pip = [PY, "-I", "-B", "-m", "pip", "--disable-pip-version-check", "install", "--only-binary=:all:"]
        subprocess.run([*pip, "-r", DEPS], check=True)
        subprocess.run([*pip, "--no-deps", "silero-vad>=5,<7"], check=True)
    subprocess.run([PY, "-I", "-B", "-c",
                    "import tkinter, mss, numpy, sounddevice, httpx, pydantic, uvicorn, websockets, PIL, onnxruntime, sherpa_onnx"], check=True)
    subprocess.run([PY, "-I", "-B", ROOT / "bin/check.py", "health"], timeout=45, check=True)


def merge_client(client, data, bridge):
    """Add exactly one server. Reject conflicts without replacing any other server."""
    text = data.decode("utf-8-sig")
    command = str(bridge.resolve())
    tag = "codex" if client == "codex" else "antigravity"
    if client == "codex":
        current = tomllib.loads(text)
        entry = current.get("mcp_servers", {}).get("miniskydive")
        if entry is None:
            block = (
                '\n[mcp_servers.miniskydive]\n'
                f'command = {json.dumps(command, ensure_ascii=False)}\n'
                'args = ["codex"]\n'
                'enabled_tools = ["computer_delegate"]\n'
                'startup_timeout_sec = 30\ntool_timeout_sec = 285\n'
            )
            result = data + block.encode("utf-8")
            parsed = tomllib.loads(result.decode("utf-8-sig"))
            if parsed["mcp_servers"]["miniskydive"]["command"] != command:
                raise ValueError("Codex configuration validation failed.")
            return result
    else:
        current = json.loads(text) if text.strip() else {}
        servers = current.setdefault("mcpServers", {})
        entry = servers.get("miniskydive")
        if entry is None:
            servers["miniskydive"] = {
                "command": command, "args": [tag], "disabled": False,
                "timeoutSeconds": 285, "enabledTools": ["computer_delegate"],
                "tools": {"computer_delegate": {"eager": True}},
            }
            return (json.dumps(current, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    if (isinstance(entry, dict) and entry.get("command") == command and entry.get("args") == [tag]
            and not entry.get("disabled") and entry.get("enabled", True)):
        return data
    raise ValueError(f"A different or disabled miniskydive entry already exists in {client}. Review it before installing.")


def register(clients, home=None):
    if not clients:
        return
    home = Path.home() if home is None else home
    targets = {"codex": home / ".codex/config.toml", "antigravity": home / ".gemini/config/mcp_config.json"}
    changes = []
    for client in dict.fromkeys(clients):
        path = targets[client]
        if path.is_symlink():
            raise ValueError("The client uses a linked config. Register manually: " + client)
        before = path.read_bytes() if path.is_file() else None
        after = merge_client(client, before or b"", BRIDGE)
        if before != after:
            changes.append((client, path, before, after))
    if not changes:
        print("Selected clients already registered.")
        return
    sys.path.insert(0, str(ROOT / "bin"))
    from mini_keys import protect
    stamp = datetime.now(timezone.utc).strftime("%Y%m%d-%H%M%S") + "-" + secrets.token_hex(3)
    for client, path, old, _ in changes:
        if old:
            data = protect(old)
            if protect(data, True) != old:
                raise RuntimeError("Could not verify encrypted config backup.")
            write_atomic(ROOT / "backups" / stamp / (client + ".dpapi"), data)
    done = []
    try:
        for client, path, old, new in changes:
            if (path.read_bytes() if path.exists() else None) != old:
                raise RuntimeError("A client config changed during setup. Try again.")
            write_atomic(path, new)
            done.append((path, old, new))
            print("Registered miniskydive in", client)
    except BaseException:
        for path, old, new in reversed(done):
            if path.read_bytes() == new:
                if old is None:
                    path.unlink()
                else:
                    write_atomic(path, old)
        raise


def main():
    if os.name != "nt" or sys.maxsize <= 2**32:
        raise SystemExit("Use 64-bit Python 3.11+ on Windows.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--clients", nargs="+", choices=["codex", "antigravity"], default=[])
    parser.add_argument("--interactive", action="store_true")
    parser.add_argument("--source-zip", type=Path, help="Local ZIP for the pinned upstream commit")
    parser.add_argument("--voice", action="store_true", help="Pre-download the optional SenseVoice model")
    parser.add_argument("--skip-pip", action="store_true", help="Use an already populated app/.venv")
    args = parser.parse_args()
    if args.interactive:
        print("MiniSkydive Launcher  /  Windows x64")
        print("The installer sets up Python packages in app/.venv. No API key is requested.")
        print("Select user-level MCP registration. Existing client configs get an encrypted backup.")
        print("1  Codex + Antigravity Desktop and CLI")
        print("2  Codex only\n3  Antigravity Desktop and CLI only\n0  Floating bar only")
        choices = {"1": ["codex", "antigravity"], "2": ["codex"], "3": ["antigravity"], "0": []}
        choice = input("Choice [0]: ").strip() or "0"
        if choice not in choices:
            raise ValueError("Enter one of the listed choices.")
        args.clients = choices[choice]
    for folder in ("config", "private", "workspace", "logs", "state", "runtime", "models/sensevoice", "backups"):
        (ROOT / folder).mkdir(parents=True, exist_ok=True)
    config = ROOT / "config/profiles.toml"
    if not config.exists():
        write_atomic(config, (ROOT / "defaults/profiles.example.toml").read_bytes())
    binaries()
    # After a managed update app/ remains the original checkout. Do not attempt
    # to rewrite that tree when adding voice files or registering another client.
    if not (ROOT / "core/revision.txt").is_file():
        runtime(args.source_zip)
    engine(args.skip_pip)
    if args.voice:
        voice_files()
    register(args.clients)
    print("Setup complete. Open MiniSkydive.exe and enter your own key in API settings.")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, RuntimeError, OSError, subprocess.SubprocessError, zipfile.BadZipFile, KeyError) as error:
        raise SystemExit(f"Setup stopped ({type(error).__name__}): {error}") from None
