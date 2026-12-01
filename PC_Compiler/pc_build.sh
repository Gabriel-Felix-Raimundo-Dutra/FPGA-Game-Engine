#!/bin/sh
# build.sh - build the PC version of a game or test program.
#   ./build.sh path/to/source.c
#
# The source is not edited. Copies of the source and of every .h in its folder
# are generated with board accesses replaced by pc_* calls, then compiled with
# pc_platform.c and pc_ps2_sim.c.
#
#   GFX_CMD = w      ->  pc_gfx_write(w)
#   IO_OUT  = v      ->  pc_io_out(v)
#   IO_IN            ->  pc_io_in()
#   PS2_DATA         ->  pc_ps2_data()      (simulated keyboard FIFO)
#   PS2_STATUS       ->  pc_ps2_status()
#   int main(void)   ->  int game_main(void)
set -e

GAME_SRC="${1:-fpga_selftest.c}"
SRC_DIR="$(cd "$(dirname "$GAME_SRC")" && pwd)"
HERE="$(cd "$(dirname "$0")" && pwd)"
BUILD="$HERE/build"
OUT="${OUT:-test_exec}"

if [ ! -f "$GAME_SRC" ]; then
    echo "usage: $0 path/to/source.c" >&2
    exit 1
fi

# Replace board accesses with pc_* calls.
rewrite() {
    sed \
        -e 's/^#define IO_IN[[:space:]].*/#define IO_IN pc_io_in()/' \
        -e 's/^#define PS2_DATA[[:space:]].*/#define PS2_DATA pc_ps2_data()/' \
        -e 's/^#define PS2_STATUS[[:space:]].*/#define PS2_STATUS pc_ps2_status()/' \
        -e 's/^\([[:space:]]*\)GFX_CMD = \(.*\);\(.*\)$/\1pc_gfx_write(\2);\3/' \
        -e 's/^\([[:space:]]*\)IO_OUT = \(.*\);\(.*\)$/\1pc_io_out(\2);\3/' \
        -e 's/^int main(void)/int game_main(void)/' \
        "$1"
}

# Rewrite one file into the build folder. pc_hooks.h is added first so every
# copy can call the pc_* functions.
rewrite_to() {
    { echo '#include "../pc_hooks.h"'; rewrite "$1"; } > "$2"
}

rm -rf "$BUILD" && mkdir -p "$BUILD"

# 1. Rewrite the source and every header in its folder.
rewrite_to "$GAME_SRC" "$BUILD/game_pc.c"
for h in "$SRC_DIR"/*.h; do
    [ -f "$h" ] || continue
    name="$(basename "$h")"
    [ "$name" = pc_hooks.h ] && continue
    rewrite_to "$h" "$BUILD/$name"
done

# 2. Catch board accesses the rewrite missed. A leftover one would compile
#    but touch a non-existent address on the PC.
if grep -nE '(^|[^A-Za-z_])(GFX_CMD|IO_OUT)[[:space:]]*=' "$BUILD"/*.c "$BUILD"/*.h; then
    echo "error: unconverted board write (see above)" >&2
    exit 1
fi
bad="$(grep -nE '0x[12]000000[0-9A-Fa-f]' "$BUILD"/*.c "$BUILD"/*.h 2>/dev/null | grep -v '#define' || true)"
if [ -n "$bad" ]; then
    echo "$bad" >&2
    echo "error: raw board address in code (see above)" >&2
    exit 1
fi

# 3. Compile for the current OS.
case "$(uname -s)" in
    Darwin)
        LIBS="$(pkg-config --libs glfw3) -framework OpenGL" ;;
    MINGW*|MSYS*|CYGWIN*)
        LIBS="-lglfw3 -lopengl32 -lgdi32" ;;
    *)
        LIBS="$(pkg-config --libs glfw3) -lGL" ;;
esac
CFLAGS="-O2 -Wall -DFPGA_PC $(pkg-config --cflags glfw3 2>/dev/null || true)"

cc $CFLAGS -I"$BUILD" -I"$HERE" \
    "$BUILD/game_pc.c" "$HERE/pc_platform.c" "$HERE/pc_ps2_sim.c" \
    -o "$OUT" $LIBS
echo "built $OUT"