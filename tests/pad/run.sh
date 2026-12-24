#!/bin/sh
# The controller's tests. No window, controller or game data needed:  sh tests/pad/run.sh
set -e
cd "$(dirname "$0")/../.."
[ "$(uname)" = Darwin ] && . tools/mac/deployment-target.sh
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' 0
W="-std=gnu89 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -Igame"
cc $W tests/pad/test_pad_core.c -lm -o "$OUT/core"
"$OUT/core"
cc $W $(sdl2-config --cflags) tests/pad/test_pad_sdl.c game/pad_input.c $(sdl2-config --libs) -lm -Wl,-rpath,"$(sdl2-config --prefix)/lib" -o "$OUT/sdl"
SDL_VIDEODRIVER="${PAD_TEST_DRIVER:-dummy}" "$OUT/sdl"
