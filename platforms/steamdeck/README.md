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

## Code

`game/pad_core.h` holds the rules, `game/pad_input.c` the SDL side, `game/pad_mod.h` the
mission side. Tests: `sh tests/pad/run.sh`.
