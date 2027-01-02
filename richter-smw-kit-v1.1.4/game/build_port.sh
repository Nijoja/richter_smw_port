#!/bin/sh
# build_port.sh - port-only native Linux build for this kit (always -DRICHTER_PORT=1).
#
#   ./build_port.sh port     the only supported mode (argument is accepted
#                            for compatibility with the setup pipeline)
#
# There is no vanilla build in this kit. Run this from the game directory
# (setup runs it inside work/run-stage, then promotes the result to run/).
# Uses the system C compiler + system SDL2 development package; see README.md.
set -u

if [ ! -f "src/richter_atlas.c" ]; then
  echo "ERROR: generated file src/richter_atlas.c missing." >&2
  echo "Run ./setup.sh from the kit root first - it generates all 16 files from your own media." >&2
  exit 1
fi
if [ ! -f "src/rich_gc_beam_art.c" ]; then
  echo "ERROR: generated file src/rich_gc_beam_art.c missing." >&2
  echo "Run ./setup.sh from the kit root first - it generates all 16 files from your own media." >&2
  exit 1
fi

if [ -n "${CC:-}" ]; then
  CC_BIN=$CC
elif command -v cc >/dev/null 2>&1; then
  CC_BIN=cc
elif command -v gcc >/dev/null 2>&1; then
  CC_BIN=gcc
elif command -v clang >/dev/null 2>&1; then
  CC_BIN=clang
else
  echo "ERROR: no C compiler found (install gcc or clang; Debian/Ubuntu: sudo apt install build-essential)." >&2
  exit 1
fi

SDL_CFLAGS=""
SDL_LIBS=""
SDL_VERSION=""
if command -v pkg-config >/dev/null 2>&1 && pkg-config --exists sdl2; then
  SDL_CFLAGS=$(pkg-config --cflags sdl2)
  SDL_LIBS=$(pkg-config --libs sdl2)
  SDL_VERSION=$(pkg-config --modversion sdl2)
elif command -v sdl2-config >/dev/null 2>&1; then
  SDL_CFLAGS=$(sdl2-config --cflags)
  SDL_LIBS=$(sdl2-config --libs)
  SDL_VERSION=$(sdl2-config --version)
else
  echo "ERROR: SDL2 development files not found." >&2
  echo "Install libsdl2-dev (Debian/Ubuntu), SDL2-devel (Fedora) or sdl2 (Arch), then re-run setup." >&2
  exit 1
fi

SDL_COMPAT_CFLAGS=""
if [ -n "$SDL_VERSION" ]; then
  if [ "$(printf '%s\n' "$SDL_VERSION" "2.0.14" | sort -V | head -n 1)" != "2.0.14" ]; then
    echo "ERROR: SDL2 $SDL_VERSION is too old; SDL2 >= 2.0.14 is required (2.24+ recommended)." >&2
    exit 1
  fi
  if [ "$(printf '%s\n' "$SDL_VERSION" "2.24.0" | sort -V | head -n 1)" != "2.24.0" ]; then
    # SDL < 2.24 lacks the Switch Joy-Con pair controller type enum; map the
    # comparison to the older Switch Pro type so older SDL2 versions still build.
    SDL_COMPAT_CFLAGS="-DSDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR=SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO"
  fi
fi

# -fno-strict-aliasing / -fno-strict-overflow: the SNES recompiler intentionally
# type-puns loads/stores and some generated constants rely on wrap semantics.
# -include stddef.h: a few port files use NULL/size_t without directly including
# <stddef.h> (TCC pulls it in indirectly; GCC/Clang do not).
CFLAGS=${CFLAGS:-"-O2 -fno-strict-aliasing -fno-strict-overflow"}
echo "Building Richter port with $CC_BIN (-DRICHTER_PORT=1, SDL2 ${SDL_VERSION:-unknown})..."
# Word splitting of CFLAGS/SDL flags/CC is intentional.
# shellcheck disable=SC2086
if ! "$CC_BIN" $CFLAGS -include stddef.h $SDL_COMPAT_CFLAGS -DRICHTER_PORT=1 -DSTBI_NO_SIMD=1 -DHAVE_STDINT_H=1 -D_HAVE_STDINT_H=1 -DSYSTEM_VOLUME_MIXER_AVAILABLE=0 -I. $SDL_CFLAGS \
    src/*.c src/snes/*.c third_party/gl_core/gl_core_3_1.c smb1/*.c smbll/*.c \
    -o smw $SDL_LIBS -lm; then
  echo "BUILD FAILED" >&2
  exit 1
fi
chmod +x smw 2>/dev/null || true
if [ ! -f smw.sfc ]; then
  echo "NOTE: smw.sfc not found - copy your own unheadered ROM here to run."
fi
echo "OK: smw (links against system SDL2)"
