#!/bin/sh
# sh tests/deck/run.sh
set -e
cd "$(dirname "$0")/../.."
OUT=$(mktemp -d); trap 'rm -rf "$OUT"' 0
cc -std=gnu89 -Wall -Wextra -Wno-unused-function -Igame tests/deck/test_deck.c -lm -o "$OUT/t"
env -u SteamDeck -u OPENCNC3D_DECK "$OUT/t"
env -u OPENCNC3D_DECK SteamDeck=1 "$OUT/t" 1
SteamDeck=1 OPENCNC3D_DECK=0 "$OUT/t" 0
env -u SteamDeck OPENCNC3D_DECK=1 "$OUT/t" 1
echo "DECK|PASS|environment"
cc -std=c89 -c game/dosopt.c -Igame -o "$OUT/o.o"
cc -std=c89 -c game/dosbar.c -Igame -o "$OUT/b.o"
c++ -std=c++14 -w -Igame tests/deck/test_hdr_settings.cpp "$OUT/o.o" "$OUT/b.o" -o "$OUT/s"
"$OUT/s" "$OUT/fx.cfg" 2>/dev/null
# The HDR half needs a Deck: build tests/deck/test_hdr.c as its first lines say and run it there.
