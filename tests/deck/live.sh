#!/bin/bash
# On the Deck: the live loop, as played. bash live.sh NAME CFG [glthread] [MISSION] [SECONDS]
# Vertical sync off; prints the mean frame, the clock and the power of the last windows.
N=$1; C=$2; T=${3:-true}; S=${4:-SCG10EA}; R=${5:-24}
G=$(dirname "$(grep -l amdgpu /sys/class/hwmon/hwmon*/name | head -1)")
OPENCNC3D_AS_PLAYED=1 mesa_glthread=$T OPENCNC3D_FRAMEPROF=1 OPENCNC3D_GPUPROF=${GPUPROF:-0} timeout $((R+40)) ./cnc_eyes --scen "$S" --pack "$S.pack" --dylib ./TiberianDawn.so \
  --dir missions/ --content content/ --nosound --w 1280 --h 800 --enhanced --texset 3 --gfx "$C" --vsync 0 $PLAY --run "$R" > "live-$N.log" 2>&1 &
P=$!; sleep $((R-6)); c=0; w=0; for i in 1 2 3 4 5 6 7 8; do c=$((c+$(cat $G/freq1_input)/1000000)); w=$((w+$(cat $G/power1_average)/1000)); sleep .4; done; wait $P
printf "%-22s %s | %d MHz %d mW\n" "$N" "$(grep '^FRAMEPROF|frames' live-$N.log | tail -2 | head -1 | cut -d'|' -f2-4)" $((c/8)) $((w/8))
