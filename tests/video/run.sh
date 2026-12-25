#!/bin/sh
# The movie player's clock, over a film that is made up as it goes. No game data needed.
set -e
cd "$(dirname "$0")/../.."
OUT=${TMPDIR:-/tmp}/opencnc3d-movie-clock; mkdir -p "$OUT"
case "$(uname -s)" in Darwin) GL="-framework OpenGL" ;; *) GL="-lGL" ;; esac
${CC:-cc} -O1 -w -DGL_SILENCE_DEPRECATION -Ivideo -Igame -Iplatforms -Iapp $(sdl2-config --cflags) \
    -o "$OUT/t" tests/video/movie_clock_test.c "${MOVIEPLAY:-video/movieplay.c}" video/pngwrite.c $(sdl2-config --libs) -Wl,-rpath,"$(sdl2-config --prefix)/lib" $GL
"$OUT/t"
