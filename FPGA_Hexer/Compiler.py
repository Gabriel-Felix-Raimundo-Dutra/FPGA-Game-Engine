#!/usr/bin/env python3
"""
build_hex.py - compile a board program into a .hex file for the DE0 SoC.

    python build_hex.py path/to/game.c [-I dir ...] [-o name]

Replaces hex_build.sh and bin2hex.py. Works on Linux, macOS and Windows.
Steps:
  1. compile start.S and the game with the RISC-V GCC, using linker.ld
  2. convert the ELF to a raw .bin with objcopy
  3. write the .bin as 4096 lines of 32-bit hex words (16 KB), zero padded

Output goes to build_hex/ next to this script. build.py uses build/, and it
deletes that folder on every run, so the two folders are kept apart.

start.S and linker.ld are searched for in the game's folder, then any -I
folders, then this script's folder.

Toolchain: put the RISC-V GCC bin folder on PATH, or set RISCV_PREFIX to the
tool prefix (for example RISCV_PREFIX=riscv-none-elf-). Common prefixes are
tried automatically.
"""
import argparse
import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT_DIR = HERE / "build_hex"
MEM_WORDS = 4096                  # program memory: 4096 words of 32 bits
MEM_BYTES = MEM_WORDS * 4         # 16 KB
PREFIXES = ["riscv64-elf-", "riscv64-unknown-elf-", "riscv-none-elf-", "riscv32-unknown-elf-"]
CC_FLAGS = ["-march=rv32i", "-mabi=ilp32", "-Os", "-nostdlib", "-ffreestanding", "-fno-builtin"]


def die(msg):
    sys.exit(f"error: {msg}")


def find_toolchain():
    env = os.environ.get("RISCV_PREFIX")
    for prefix in ([env] if env else PREFIXES):
        if shutil.which(prefix + "gcc") and shutil.which(prefix + "objcopy"):
            return prefix
    die("RISC-V toolchain not found (needs <prefix>gcc and <prefix>objcopy).\n"
        "  Install a RISC-V GCC build and put its bin folder on PATH,\n"
        "  or set RISCV_PREFIX, for example RISCV_PREFIX=riscv-none-elf-")

def find_libgcc(prefix):
    """Ask GCC for the libgcc matching our -march/-mabi (provides __modsi3 etc.)."""
    result = subprocess.run([prefix + "gcc", *CC_FLAGS, "-print-libgcc-file-name"],
                            capture_output=True, text=True)
    if result.returncode != 0:
        die("could not ask the compiler for its libgcc location")
    path = Path(result.stdout.strip())
    if not path.is_file():
        die(f"libgcc for {' '.join(CC_FLAGS[:2])} not found at {path}.\n"
            "  Your RISC-V toolchain may not include rv32i support.")
    return path

def find_file(name, folders):
    for folder in folders:
        candidate = folder / name
        if candidate.is_file():
            return candidate.resolve()
    searched = ", ".join(str(f) for f in folders)
    die(f"cannot find {name} (searched: {searched})")


def bin_to_hex(bin_path, hex_path):
    data = bin_path.read_bytes()
    if len(data) > MEM_BYTES:
        die(f"program is {len(data)} bytes, the limit is {MEM_BYTES} bytes (16 KB)")
    size = len(data)
    data += b"\x00" * ((-len(data)) % 4)
    words = struct.unpack(f"<{len(data) // 4}I", data)

    lines = [f"{w:08x}" for w in words]
    lines += ["00000000"] * (MEM_WORDS - len(words))
    with open(hex_path, "w", newline="\n") as f:      # LF endings on every OS
        f.write("\n".join(lines) + "\n")
    return size


def run(cmd):
    result = subprocess.run(cmd)
    if result.returncode != 0:
        sys.exit(result.returncode)


def main():
    ap = argparse.ArgumentParser(description="Compile a board program to a .hex file.")
    ap.add_argument("source", help="the program's main .c file, in any folder")
    ap.add_argument("-I", dest="include_dirs", action="append", default=[], metavar="DIR",
                    help="extra folder to search for includes, start.S and linker.ld (repeatable)")
    ap.add_argument("-o", dest="name",
                    help="output name without extension (default: the source file's name)")
    args = ap.parse_args()

    src = Path(args.source)
    if not src.is_file():
        die(f"no such file: {args.source}")
    src = src.resolve()
    extra = [Path(d).resolve() for d in args.include_dirs]

    folders = [src.parent] + extra + [HERE]
    start = find_file("start.S", folders)
    linker = find_file("linker.ld", folders)
    prefix = find_toolchain()

    name = args.name or src.stem
    OUT_DIR.mkdir(exist_ok=True)
    elf = OUT_DIR / f"{name}.elf"
    binf = OUT_DIR / f"{name}.bin"
    hexf = OUT_DIR / f"{name}.hex"

    include_flags = []
    for d in extra:
        include_flags += ["-I", str(d)]

    # 1. Compile and link (libgcc supplies software divide/modulo for rv32i)
    libgcc = find_libgcc(prefix)
    run([prefix + "gcc", *CC_FLAGS, "-T", str(linker), str(start), str(src),
         *include_flags, "-o", str(elf), str(libgcc)])

    # 2. ELF -> raw binary
    run([prefix + "objcopy", "-O", "binary", str(elf), str(binf)])

    # 3. Binary -> hex words
    size = bin_to_hex(binf, hexf)
    print(f"built {hexf} ({size} of {MEM_BYTES} bytes used)")


if __name__ == "__main__":
    main()