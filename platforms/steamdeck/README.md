# Playing with a controller

Any controller SDL knows works, on every platform. Buttons are named as on an Xbox pad and
the Steam Deck. `OPENCNC3D_NO_PAD=1` turns the support off.

| Control | In a mission | In a menu |
|---|---|---|
| Left stick | Pointer; at the screen edge it scrolls | Pointer |
| Right stick | Move the camera | Scroll a list |
| A or R2 | Tap: select or order. Double tap: all of that type on screen. Hold: growing selection box | Click |
| B | Cancel a mode, then deselect | Back |
| X | Attack-move to the pointer; over the sidebar or radar it arms the order instead | |
| Y | Select everything on screen | |
| L1 (hold) | Add to the selection; with units selected, queue the order (Enhanced) | |
| D-pad | Groups 1 to 4. Tap: recall. Double tap: recall and go there. Hold: save | Arrow keys |
| L3 / R3 | Centre on the selection / near or far zoom | |
| Menu | Game menu | Enter |

L2, R1 and View do nothing yet: they are reserved for the order wheel, the build wheel and
pause-and-order. In the editor, a rally or a Gun Game mini-game the controller works as it
does in a menu.

A press beside a unit counts as a press on it: your own units while nothing is selected or
L1 is held, enemies while something is selected. Mouse and controller can be mixed freely.
Controller clicks always follow the Classic mouse scheme, whatever the setting.

## Steam Deck layout

`controller_neptune_opencnc3d.vdf` is a Steam Input template. It adds what the game cannot
see for itself: the right trackpad as a mouse, R4 cancel, R5 attack-move, L4 select all on
screen, L5 go to base (the H key). Copy it to
`~/.local/share/Steam/controller_base/templates/`, restart Steam, and choose it under the
game's controller settings, Templates. A Steam update may remove it; copy it again.

The layout has not been tried on a Deck yet.

## The native Deck build

SteamOS is Linux, so the game runs there without Proton. On a Mac or a Linux machine:

```
brew install zig cmake ninja          # on a Mac
tools/linux/build-deck.sh             # -> build/deck/
```

Copy `opencnc3d`, `opencnc3d-launcher`, `TiberianDawn.so` and `RedAlert.so` to one folder on
the Deck. The launcher installs the game data.

On a Deck the game does these things by itself (`game/deck_mod.h`; `OPENCNC3D_DECK=0` turns
them off):

- asks the driver for a thread of its own (`mesa_glthread`), because this renderer waits
  mostly on the processor. What it gains in a mission has not been measured yet;
- on the first run: full screen at 1280x800, vertical sync on, a 2048 shadow map and two
  occlusion slices. A settings file replaces all of that;
- dithers the finished picture, so dark gradients show no steps on the OLED panel, and
  leaves black pixels off.

## HDR

With HDR switched on in the Deck's display settings the game shows HDR10 in Gaming Mode.
The interface stays at ordinary white (203 nits); fire, muzzle flashes, headlights and glints
may reach 1000. `game/hdr_present.h` says how it works.

| Launch option | |
|---|---|
| `OPENCNC3D_HDR=0 %command%` | off |
| `OPENCNC3D_HDR_WHITE=203` | ordinary white, in nits |
| `OPENCNC3D_HDR_PEAK=1000` | the brightest highlight, in nits |

The CRT filter turns the highlights off. Checked on a Deck OLED with a test picture
(`tests/deck/test_hdr.c`); how a battle looks has not been judged yet.

## Code

`game/pad_core.h` holds the rules, `game/pad_input.c` the SDL side, `game/pad_mod.h` the
mission side. Tests: `sh tests/pad/run.sh`. The Deck: `sh tests/deck/run.sh`.
