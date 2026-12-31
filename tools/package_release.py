"""Build a redistributable Windows ZIP from a reviewed Git tree and pinned runtime files.

Run build.py first. This script never archives an installation or a whole working
directory. It does not publish, authenticate or require API credentials.
"""
from __future__ import annotations

import argparse
import hashlib
import io
from pathlib import Path
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "bin"))
import update_center as update

ALLOW = set("""
.gitattributes .gitignore Install.cmd InstallVoice.cmd Upgrade.cmd Restore.cmd
LICENSE README.md README.en.md THIRD_PARTY_NOTICES.md assets/logo.png
bin/check.py bin/mini_core.py bin/mini_desktop.py bin/mini_keys.py bin/mini_mcp.py
bin/mini_test_window.py bin/tool.json bin/update_center.py
build.py defaults/profiles.example.toml defaults/voice.sha256 docs/build.md docs/guide.md
docs/updates.md docs/images/antigravity.png docs/images/api-settings.png docs/images/cli.png
docs/images/cover.svg docs/images/floating-mode.png docs/images/launcher.png
docs/images/api-models.png docs/images/deepseek-models.png
docs/images/routing.svg docs/images/success.png docs/images/verify.png docs/images/updates.png
licenses/MiniSkydive-Apache-2.0.txt native/bridge.cpp native/clients.hpp native/config.hpp
native/launcher.cpp native/launcher.manifest native/launcher.rc native/view.hpp
native/update_state.hpp native/update_view.hpp native/updates.hpp
native/model_view.hpp native/models.hpp tests/test_models.py
requirements.txt setup_launcher.py tests/test_bridge.py tests/test_setup.py tests/test_updates.py
tools/package_release.py upstream.lock.json vendor/LICENSE vendor/cJSON.c vendor/cJSON.h version.txt
""".split())


def run(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def package(folder, staged=False):
    if run("diff", "--name-only") or (not staged and run("diff", "--cached", "--name-only")):
        raise SystemExit("Build from a reviewed tree. Check git status first.")
    names = set(run("ls-files").decode().splitlines())
    if names != ALLOW:
        raise SystemExit("Review the release allowlist for these paths: " + repr(sorted(names ^ ALLOW)))
    files = {p: run("show", (":" if staged else "HEAD:") + p) for p in sorted(ALLOW)}
    for path in files:
        if path.endswith(".cmd"):
            files[path] = files[path].replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
    ver = files["version.txt"].decode("ascii").strip()
    update.version(ver)
    lock = update.check_lock(files["upstream.lock.json"])
    for name in ("MiniSkydive.exe", "bin/MiniBridge.exe"):
        files[name] = update.read(ROOT / "build" / Path(name).name)
    for name, digest in lock["sha256"].items():
        buf = update.read(update.target(folder.resolve(), name))
        if hashlib.sha256(buf).hexdigest() != digest:
            raise SystemExit("Pinned file changed: " + name)
        files["app/" + name] = buf
    manifest = {name: update.sha(files[name]) for name in sorted(update.PROGRAM)}
    files["release-files.sha256"] = "".join(
        f"{digest}  {name}\n" for name, digest in manifest.items()
    ).encode("ascii")
    label = f"MiniSkydive-Launcher-v{ver}-windows-x64"
    raw = io.BytesIO()
    with zipfile.ZipFile(raw, "w", zipfile.ZIP_DEFLATED) as z:
        for path in sorted(files):
            entry = zipfile.ZipInfo(label + "/" + path, (2026, 1, 1, 0, 0, 0))
            entry.create_system = 0
            entry.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(entry, files[path])
    with zipfile.ZipFile(raw) as z:
        if z.testzip():
            raise SystemExit("Failed ZIP integrity check.")
        update.unpack_release(z, ver)
    target = ROOT / "dist"
    target.mkdir(exist_ok=True)
    output = target / (label + ".zip")
    output.write_bytes(raw.getvalue())
    checksum = update.sha(output.read_bytes()) + "  " + output.name
    (target / "SHA256SUMS.txt").write_bytes((checksum + "\n").encode("ascii"))
    print(checksum)
    print("Release files:", len(files), "ZIP bytes:", output.stat().st_size)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runtime", type=Path, default=ROOT / "app", help="Pinned MiniSkydive runtime folder")
    parser.add_argument("--staged", action="store_true", help="Build a test archive from the staged index")
    options = parser.parse_args()
    package(options.runtime, options.staged)
