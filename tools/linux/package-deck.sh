#!/bin/sh
# Make the Steam Deck download: the programs, an installer and the licences, no game data.
#
#   tools/linux/package-deck.sh N [--no-build]
#       -> build/release/OpenCNC3D-SteamDeck-v<VERSION>-deck.N.tar.gz and its .sha256
#
# N counts this fork's releases on one version of OpenCNC3D. The programs call themselves
# v<VERSION>+deck.N: the launcher ignores what follows the plus sign when it looks for the
# game data that belongs to them (lmod_base in launcher/lmodule_remote.h).
set -e
cd "$(dirname "$0")/../.."
N="$1"
case "$N" in ''|*[!0-9]*) echo "usage: tools/linux/package-deck.sh N [--no-build]" >&2; exit 1 ;; esac
V="v$(tr -d '[:space:]' < VERSION)"
ID="$V+deck.$N"
NAME="OpenCNC3D-SteamDeck-$V-deck.$N"
export OPENCNC3D_LINUX_OUT="$PWD/build/deck-release"
REL="$PWD/build/release"

if [ "$2" != "--no-build" ]; then
    git diff --quiet HEAD || echo "warning: the working tree has changes that are not committed" >&2
    H=game/opencnc3d_build.h
    sh tools/version.sh --release-header "$H"
    sed "s/^#define OPENCNC3D_BUILD \".*\"/#define OPENCNC3D_BUILD \"$ID\"/" "$H" > "$H.tmp" && mv "$H.tmp" "$H"
    OPENCNC3D_SKIP_VERSION_HEADER=1 OPENCNC3D_BUILD_ID="$ID" sh tools/linux/build-deck.sh
    rm -f "$H" launcher/lcfg.h
fi

STRIP="${OPENCNC3D_STRIP:-}"
for s in llvm-strip /opt/homebrew/opt/llvm*/bin/llvm-strip /usr/local/opt/llvm*/bin/llvm-strip; do
    [ -n "$STRIP" ] || ! command -v "$s" >/dev/null 2>&1 || STRIP="$s"
done
[ -n "$STRIP" ] || [ "$(uname)" != Linux ] || STRIP=strip
[ -n "$STRIP" ] || { echo "no llvm-strip (brew install llvm)" >&2; exit 1; }

P="$REL/$NAME"
rm -rf "$P"
mkdir -p "$P/programs" "$P/licences"
for f in opencnc3d opencnc3d-launcher cnc_eyes TiberianDawn.so RedAlert.so; do
    "$STRIP" --strip-all -o "$P/programs/$f" "$OPENCNC3D_LINUX_OUT/$f"
    chmod 755 "$P/programs/$f"
done
# The programs that carry the header say which build they are; a stale one must not ship.
for f in opencnc3d cnc_eyes; do
    LC_ALL=C grep -aqF "OPENCNC3D|build|$ID" "$P/programs/$f" || { echo "$f is not $ID" >&2; exit 1; }
done
# Nothing of the machine that built it.
if LC_ALL=C grep -alF "$HOME" "$P"/programs/*; then
    echo "these programs name a folder of this machine" >&2; exit 1
fi
cp platforms/steamdeck/install.sh platforms/steamdeck/Install.desktop "$P/"
chmod 755 "$P/install.sh" "$P/Install.desktop"
cp platforms/steamdeck/controller_neptune_opencnc3d.vdf "$P/programs/"
cp brain/vanilla/resources/vanillatd_icon.svg "$P/programs/opencnc3d.svg"
echo "${V#v}" > "$P/programs/data-version"
cp platforms/steamdeck/README.md "$P/GUIDE.md"
cp LICENSE NOTICE.md "$P/licences/"
cp brain/vanilla/License.txt "$P/licences/EA-License.txt"
{
    echo "OpenCNC3D for the Steam Deck, $ID"
    echo
    echo "The source of these programs, under the GPL version 3:"
    echo "https://github.com/hendriknaether/OpenCNC3D-steam-deck/tree/$V-deck.$N"
    echo "Build them with tools/linux/package-deck.sh $N"
} > "$P/SOURCE.txt"
cd "$REL"
COPYFILE_DISABLE=1 tar --no-xattrs --uid 0 --gid 0 -czf "$NAME.tar.gz" "$NAME" 2>/dev/null \
    || tar --owner=0 --group=0 -czf "$NAME.tar.gz" "$NAME"
{ shasum -a 256 "$NAME.tar.gz" 2>/dev/null || sha256sum "$NAME.tar.gz"; } > "$NAME.tar.gz.sha256"
rm -rf "$P"
ls -l "$NAME.tar.gz"
cat "$NAME.tar.gz.sha256"
