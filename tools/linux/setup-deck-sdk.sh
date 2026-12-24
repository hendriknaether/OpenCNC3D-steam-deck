#!/bin/sh
# One-time setup for building the Steam Deck version on a Mac (or any machine with zig):
# the Linux headers and the libraries to link against, taken from Arch Linux packages,
# which is what SteamOS is made of. Nothing from them is run here and nothing is shipped;
# the Deck has its own copies.
#
#   brew install zig cmake ninja
#   tools/linux/setup-deck-sdk.sh       -> ~/.opencnc3d-linuxsdk
#
# Every package is checked against the SHA-256 in the repository's own index.
set -e
SDK="${OPENCNC3D_LINUXSDK:-$HOME/.opencnc3d-linuxsdk}"
MIRROR="${ARCH_MIRROR:-https://geo.mirror.pkgbuild.com}"
if [ -f "$SDK/ready" ] && [ -f "$SDK/root/usr/include/vulkan/vulkan.h" ]; then echo "setup-deck-sdk: $SDK is ready"; exit 0; fi
mkdir -p "$SDK/dl" "$SDK/root"
cd "$SDK/dl"
for r in core extra; do
    mkdir -p "db-$r"
    curl -sfL --retry 3 -o "$r.db" "$MIRROR/$r/os/x86_64/$r.db"
    tar xf "$r.db" -C "db-$r"
done
for p in extra:libglvnd core:zlib core:curl extra:sdl2-compat extra:libx11 extra:xorgproto extra:vulkan-headers; do
    r=${p%%:*}; n=${p#*:}; file=""
    for d in "db-$r/$n"-[0-9]*/desc; do
        [ "$(sed -n '/^%NAME%$/{n;p;}' "$d")" = "$n" ] || continue
        file=$(sed -n '/^%FILENAME%$/{n;p;}' "$d"); sha=$(sed -n '/^%SHA256SUM%$/{n;p;}' "$d")
    done
    [ -n "$file" ] || { echo "setup-deck-sdk: no package $n" >&2; exit 1; }
    [ -f "$file" ] || curl -sfL --retry 3 -o "$file" "$MIRROR/$r/os/x86_64/$file"
    got=$(shasum -a 256 "$file" | cut -d' ' -f1)
    [ "$got" = "$sha" ] || { echo "setup-deck-sdk: $file is not what the index says" >&2; rm -f "$file"; exit 1; }
    tar xf "$file" -C "$SDK/root" usr
    echo "   $file"
done
touch "$SDK/ready"
echo "setup-deck-sdk: done, $SDK"
