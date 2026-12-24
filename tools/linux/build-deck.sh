#!/bin/sh
# Build the native Steam Deck version, on a Mac or on Linux, with zig as the compiler.
#
#   tools/linux/build-deck.sh [--no-brain]     -> build/deck/
#
# It is tools/linux/build-linux.sh with three things decided: the C library of SteamOS, the
# Deck's own processor (Zen 2) for the game and the renderer, and an ordinary x86-64 for
# the brains. The brains are the simulation, and a network match needs every machine to
# round the same way, so nothing about their arithmetic is changed.
set -e
cd "$(dirname "$0")/../.."
SDK="${OPENCNC3D_LINUXSDK:-$HOME/.opencnc3d-linuxsdk}"
command -v zig >/dev/null 2>&1 || { echo "no zig on PATH (brew install zig)" >&2; exit 1; }
sh tools/linux/setup-deck-sdk.sh
R="$SDK/root/usr"
B="$SDK/bin"
mkdir -p "$B"
# -fno-sanitize: zig checks for undefined behaviour unless told not to, and the 1995 engine
# has plenty that every other build lets pass.
for t in cc c++; do
    printf '#!/bin/sh\nexec zig %s -target x86_64-linux-gnu.2.36 -fno-sanitize=undefined "$@"\n' $t > "$B/deck-$t"
done
printf '#!/bin/sh\nexec zig ar "$@"\n' > "$B/deck-ar"
printf '#!/bin/sh\nexec zig ranlib "$@"\n' > "$B/deck-ranlib"
cat > "$B/sdl2-config" <<END
#!/bin/sh
for a in "\$@"; do case \$a in
--cflags) printf '%s ' "-I$R/include/SDL2 -D_REENTRANT" ;;
--libs) printf '%s ' "-L$R/lib -Wl,--allow-shlib-undefined -lSDL2" ;;
esac; done
END
chmod +x "$B"/*
PATH="$B:$PATH"
export PATH
export CC=deck-cc CXX=deck-c++
# The 1995 lists ask "this == NULL" and clang drops that question as pointless unless told
# to keep it; the other two pin down overflow and aliasing, which the engine also leans on.
export BRAIN_CXXFLAGS="-fdeclspec -fno-delete-null-pointer-checks -fwrapv -fno-strict-aliasing"
export OPENCNC3D_LINUX_OUT="${OPENCNC3D_LINUX_OUT:-$PWD/build/deck}"
export OPENCNC3D_LINUX_INC="-idirafter $R/include"
export OPENCNC3D_LINUX_CPU="-march=znver2 -ffp-contract=off"
export OPENCNC3D_LINUX_CMAKE="-DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=x86_64 -DCMAKE_AR=$B/deck-ar -DCMAKE_RANLIB=$B/deck-ranlib"
export OPENCNC3D_BRAIN_BUILD="$OPENCNC3D_LINUX_OUT/brain-build"
exec sh tools/linux/build-linux.sh "$@"
