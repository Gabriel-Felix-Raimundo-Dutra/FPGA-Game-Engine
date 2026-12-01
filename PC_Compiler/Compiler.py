#!/usr/bin/env python3
"""
build.py - build a board program for the PC (GLFW + OpenGL).

    python build.py path/to/game.c [-I dir ...] [-o name]

Works on Linux, macOS and Windows, from any folder. The game's source and its
#include "..." files can be anywhere: each project file that is included is
copied into build/src (mirroring its full path), rewritten to use the pc_*
hooks, and its include lines are pointed at those copies. Nothing you wrote
is edited.
"""
import argparse
import os
import platform
import re
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BUILD = HERE / "build"
MIRROR = BUILD / "src"
PC_HOOKS = HERE / "pc_hooks.h"
IS_WIN = platform.system() == "Windows"

# Board accesses -> PC hooks (same rules as the old sed script).
REWRITES = [
    (re.compile(r"^#define IO_IN[ \t].*$", re.M),      "#define IO_IN pc_io_in()"),
    (re.compile(r"^#define PS2_DATA[ \t].*$", re.M),   "#define PS2_DATA pc_ps2_data()"),
    (re.compile(r"^#define PS2_STATUS[ \t].*$", re.M), "#define PS2_STATUS pc_ps2_status()"),
    (re.compile(r"^([ \t]*)GFX_CMD[ \t]*=[ \t]*(.*);(.*)$", re.M), r"\1pc_gfx_write(\2);\3"),
    (re.compile(r"^([ \t]*)IO_OUT[ \t]*=[ \t]*(.*);(.*)$", re.M),  r"\1pc_io_out(\2);\3"),
    (re.compile(r"^int main\(void\)", re.M),            "int game_main(void)"),
]
INCLUDE_RE = re.compile(r'^([ \t]*#[ \t]*include[ \t]*")([^"\n]+)(")', re.M)
LEFTOVER_WRITE = re.compile(r"(?<![A-Za-z_])(GFX_CMD|IO_OUT)[ \t]*=(?!=)")
RAW_ADDR = re.compile(r"0x[12]000000[0-9A-Fa-f]")


def die(msg):
    sys.exit(f"error: {msg}")


def mirror_of(path: Path) -> Path:
    """build/src/<drive>/<full path>, so relative includes still line up."""
    drive = re.sub(r"[^A-Za-z0-9_]", "_", path.drive) or "root"
    return MIRROR / drive / Path(*path.parts[1:])


def find_include(name, folders):
    for folder in folders:
        candidate = folder / name
        if candidate.is_file():
            return candidate.resolve()
    return None


def rewrite_file(orig: Path, folders, queue):
    text = orig.read_text(encoding="utf-8", errors="surrogateescape")
    for pattern, repl in REWRITES:
        text = pattern.sub(repl, text)

    def fix_include(m):
        name = m.group(2)
        target = find_include(name, [orig.parent] + folders)
        if target is None:
            print(f'warning: {orig}: cannot find "{name}", leaving it for the compiler',
                  file=sys.stderr)
            return m.group(0)
        queue.append(target)
        return m.group(1) + mirror_of(target).as_posix() + m.group(3)

    text = INCLUDE_RE.sub(fix_include, text)

    # Catch board accesses the rewrite missed. A leftover one would compile
    # but touch a non-existent address on the PC.
    for n, line in enumerate(text.splitlines(), 1):
        if LEFTOVER_WRITE.search(line):
            die(f"{orig}:{n}: board write not converted: {line.strip()}")
        if RAW_ADDR.search(line) and "#define" not in line:
            die(f"{orig}:{n}: raw board address in code: {line.strip()}")

    dst = mirror_of(orig)
    dst.parent.mkdir(parents=True, exist_ok=True)
    with open(dst, "w", encoding="utf-8", errors="surrogateescape", newline="\n") as f:
        f.write(text)


def build_mirror(main_src: Path, folders) -> Path:
    queue = [main_src]
    seen = set()
    while queue:
        path = queue.pop()
        if path in seen:
            continue
        seen.add(path)
        rewrite_file(path, folders, queue)
    return mirror_of(main_src)


def run_quiet(args):
    try:
        r = subprocess.run(args, capture_output=True, text=True)
    except OSError:
        return None
    return r.stdout.split() if r.returncode == 0 else None


def glfw_flags():
    """Compiler and linker flags for GLFW. Override with GLFW_CFLAGS / GLFW_LIBS."""
    env_cflags = os.environ.get("GLFW_CFLAGS")
    env_libs = os.environ.get("GLFW_LIBS")

    cflags = shlex.split(env_cflags) if env_cflags is not None \
        else (run_quiet(["pkg-config", "--cflags", "glfw3"]) or [])
    if env_libs is not None:
        libs = shlex.split(env_libs)
    else:
        libs = run_quiet(["pkg-config", "--libs", "glfw3"]) \
            or ["-lglfw3" if IS_WIN else "-lglfw"]

    system = platform.system()
    if system == "Darwin":
        libs += ["-framework", "OpenGL"]
    elif system == "Windows":
        libs += ["-lopengl32", "-lgdi32"]
    else:
        libs += ["-lGL"]
    return cflags, libs


def find_cc():
    if os.environ.get("CC"):
        return os.environ["CC"]
    for name in ("gcc", "cc", "clang"):
        if shutil.which(name):
            return name
    die("no C compiler found. Install gcc (Linux), Xcode command line tools (macOS), "
        "or MSYS2 MinGW-w64 (Windows)")


def main():
    ap = argparse.ArgumentParser(description="Build a board program for the PC.")
    ap.add_argument("source", help="the program's main .c file, in any folder")
    ap.add_argument("-I", dest="include_dirs", action="append", default=[], metavar="DIR", help='extra folder to search for #include "..." files (repeatable)')
    ap.add_argument("-o", dest="output", help="output program name (default: test_exec, test_exec.exe on Windows)")
    args = ap.parse_args()

    src = Path(args.source)
    if not src.is_file():
        die(f"no such file: {args.source}")
        
    main_src = src.resolve()
    folders = [main_src.parent] + [Path(d).resolve() for d in args.include_dirs]

    shutil.rmtree(BUILD, ignore_errors=True)
    main_copy = build_mirror(main_src, folders)

    out = args.output or "test_exec"
    if IS_WIN and not out.lower().endswith(".exe"):
        out += ".exe"

    cflags, libs = glfw_flags()
    cmd = [find_cc(), "-O2", "-Wall", "-DFPGA_PC",
           "-include", PC_HOOKS.as_posix(),
           *cflags,
           str(main_copy), str(HERE / "pc_platform.c"), str(HERE / "pc_ps2_sim.c"),
           "-o", out, *libs]

    rc = subprocess.run(cmd).returncode
    if rc != 0:
        sys.exit(rc)
    print(f"built {out}")


if __name__ == "__main__":
    main()