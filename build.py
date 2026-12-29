"""Build the Win32 launcher and stdio bridge with MinGW-w64. Run on Windows x64."""
import json
import os
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / "build"


def run(*args):
    subprocess.run([str(arg) for arg in args], cwd=ROOT, check=True)


def build():
    if os.name != "nt":
        raise SystemExit("Native builds require Windows and a MinGW-w64 x64 toolchain.")
    for tool in ("gcc", "g++", "windres"):
        if not shutil.which(tool):
            raise SystemExit(f"Missing {tool}. Put the MinGW-w64 bin directory on PATH.")
    BUILD.mkdir(exist_ok=True)
    version = (ROOT / "version.txt").read_text(encoding="ascii").strip()
    if not re.fullmatch(r"\d{1,4}\.\d{1,4}\.\d{1,4}", version):
        raise ValueError("Invalid version.txt")
    (BUILD / "version.h").write_text(
        f'#define MS_VERSION "{version}"\n#define MS_FILEVERSION {version.replace(".", ",")},0\n',
        encoding="ascii",
    )
    schema = json.loads((ROOT / "bin/tool.json").read_text(encoding="utf-8"))
    text = json.dumps({"tools": [schema]}, ensure_ascii=True, separators=(",", ":"))
    if ')MS_JSON"' in text:
        raise ValueError("Invalid tool schema")
    (BUILD / "tool.h").write_text(
        'static const char MS_SCHEMA[]=R"MS_JSON(' + text + ')MS_JSON";\n',
        encoding="ascii",
    )
    flags = [
        "-Os", "-ffunction-sections", "-fdata-sections", "-D_FORTIFY_SOURCE=2",
        "-Wall", "-Wextra", "-Wno-unknown-pragmas", "-finput-charset=UTF-8",
        "-fexec-charset=UTF-8", "-DCJSON_NESTING_LIMIT=48", "-Ivendor", "-Ibuild",
    ]
    cc = [
        "g++", "-std=c++17", "-fno-exceptions", "-fno-rtti", "-static", "-municode",
        "-mwindows", *flags, "-Wl,--gc-sections,--nxcompat,--dynamicbase,--high-entropy-va",
        "-Wl,--no-insert-timestamp", "-s",
    ]
    run("gcc", *flags, "-std=c11", "-c", "vendor/cJSON.c", "-o", "build/json.o")
    run(*cc, "native/bridge.cpp", "build/json.o", "-o", "build/MiniBridge.exe")
    image = (ROOT / "assets/logo.png").read_bytes()
    if not image.startswith(b"\x89PNG") or struct.unpack(">II", image[16:24]) != (256, 256):
        raise ValueError("Unexpected format for the upstream icon")
    ico = struct.pack("<HHHBBBBHHII", 0, 1, 1, 0, 0, 0, 0, 1, 32, len(image), 22)
    (BUILD / "MiniSkydive.ico").write_bytes(ico + image)
    gcc = Path(shutil.which("gcc")).as_posix()
    # windres launches its preprocessor via a shell on older MinGW toolchains.
    if " " in gcc:
        gcc = '"' + gcc + '"'
    run("windres", "--preprocessor=" + gcc + " -E -xc -DRC_INVOKED", "--codepage=65001",
        "-Ibuild", "-Inative", "native/launcher.rc", "-O", "coff", "-o", "build/res.o")
    run(*cc, "native/launcher.cpp", "build/res.o", "build/json.o", "-lversion", "-lcomctl32", "-lgdi32", "-lgdiplus",
        "-lcrypt32", "-lshell32", "-lole32", "-luuid", "-ldwmapi", "-o", "build/MiniSkydive.exe")
    for name in ("MiniSkydive.exe", "MiniBridge.exe"):
        print(f"Built {name} ({(BUILD / name).stat().st_size:,} bytes)")


if __name__ == "__main__":
    build()
