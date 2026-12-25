# Playing with a controller

Any controller SDL knows works, on every platform. Buttons are named as on an Xbox pad and
the Steam Deck. `OPENCNC3D_NO_PAD=1` turns the support off.

| Control | In a mission | In a menu |
|---|---|---|
| Left stick | Move the selection frame; at the screen edge it scrolls | Pointer |
| Right stick | Move the camera. With L1 held, up and down: frame larger and smaller | Scroll a list |
| A or R2 | Small frame, tap: select or order. Double tap: all of that type on screen. Large frame, tap: select what is inside. Hold: the frame grows until you let go | Click |
| View | Frame small, or back to its last size | |
| B | Cancel a mode, then a large frame, then deselect | Back |
| X | Attack-move to the frame; over the sidebar or radar it arms the order instead | |
| Y | Select everything on screen | |
| L1 (hold) | Add to the selection; with units selected, queue the order (Enhanced) | |
| D-pad | Groups 1 to 4. Tap: recall. Double tap: recall and go there. Hold: save | Arrow keys |
| L2 (hold) | Order wheel | |
| R1 (hold) | Build wheel | |
| L3 / R3 | Centre on the selection / near or far zoom | |
| Menu | Game menu | Enter |

In the editor, a rally or a Gun Game mini-game the controller works as it does in a menu.

## The selection frame

While the controller is in use a frame takes the arrow's place on the battlefield. A hand on
the mouse or a trackpad brings the arrow back, and the menus and the sidebar keep it.

**Small**, the frame closes round what A would act on, and its colour says what A would do:
green selects, white moves, red attacks, a grey cross means it cannot be done. It also closes
round a unit it only stands beside: your own while nothing is selected or L1 is held, enemies
while something is selected. For an order that needs more than a colour (enter, deploy, sell,
repair, a superweapon) the game's own pointer appears.

**Large**, the units A would take light up before you press. Harvesters and MCVs are left out
of a mixed group, as with the mouse. A large frame never gives an order, and after a selection
it is small again, so the next A sends the group to one exact spot. With L1 held it adds to
the selection and keeps its size. If nothing is inside, the selection stays as it is.

Change the size with L1 and the right stick, with R4 and L4 on a Deck (Page Up and Page Down
on a keyboard, while a controller is connected), or by holding A.

What the frame or the mouse points at shows its health, buildings and enemies too, without
being selected. In the Enhanced look the health bar is made of blocks, wide on buildings and slim on units.

Controller clicks always follow the Classic mouse scheme, whatever the setting.

## The wheels

Hold, point with either stick, let go. The stick back in the middle points at nothing, B
closes. The pointer and the camera stand still while a wheel is open.

**Orders (L2)**, clockwise from the top: attack here (force fire at the pointer), guard, stop,
scatter, deploy (the MCV, or a transport's passengers), sell, repair, go to the base. What
cannot be done now is grey. Sell and repair stay on until B.

**Building (R1)**: pages of eight, in the sidebar's order. A builds and keeps the wheel open,
so three presses queue three tanks; X does what a right click on the picture does (take one
off the queue, hold, cancel). D-pad left and right or L1 turn the page. Letting go builds what
is pointed at unless A or X was used already. When a building is ready the wheel opens on its
page, and choosing it hands the pointer the building to place. Superweapons are the last page.

## Steam Deck layout

`controller_neptune_opencnc3d.vdf` is a Steam Input template. It adds what the game cannot
see for itself: the right trackpad as a mouse, the left one as a slow mouse for exact aiming
(both click when pressed; hold the press and slide for a selection box), R4 and L4 for a larger and a smaller frame,
R5 attack-move, L5 go to base (the H key). The installer copies it to
`~/.local/share/Steam/controller_base/templates/`. Restart Steam and choose it under the
game's controller settings, Templates. A Steam update may remove it; run the installer again.

The layout has not been tried on a Deck yet.

## The native Deck build

SteamOS is Linux, so the game runs there without Proton. The releases of this fork hold the
programs and an installer (`install.sh`). To build them on a Mac or a Linux machine:

```
brew install zig cmake ninja llvm     # on a Mac
tools/linux/build-deck.sh             # -> build/deck/, the programs alone
tools/linux/package-deck.sh 1         # -> build/release/, the download, as release deck.1
```

On a Deck the game does these things by itself (`game/deck_mod.h`; `OPENCNC3D_DECK=0` turns
them off):

- on the first run: full screen at 1280x800 and vertical sync on. A settings file replaces
  that;
- dithers the finished picture, so dark gradients show no steps on the OLED panel, and
  leaves black pixels off;
- gives the buildings' damage textures four times the room to be loaded ahead (up to 1 GB),
  so the first hit on a kind of building does not stop the game. Loading a mission with a
  full base takes about a second and a half longer for it;
- unpacks those textures on up to six threads while a mission loads.

A frame takes about 13 ms with every effect on early in a mission, and about 24 ms (41 a
second) with a full base on screen. Set the frame limit in the Deck's quick access menu to 45:
that is an even pace on the 90 Hz panel, where 50 is not. A full base does not quite reach 45;
30 is the even pace that holds there too, and it spares the battery. The Deck is held back by
its 15 watts, which the processor and the graphics share, so fewer effects gain little.
`bash live.sh NAME CFG` from `tests/deck` measures it.

## HDR

With HDR switched on in the Deck's display settings the game shows HDR10 in Gaming Mode. The
OLED panel can show half as much colour again as sRGB, which the art was made in, and 1000 nits.
What to do with that is a choice: Settings, Display, "HDR", each press the next one. The row is
there only on such a screen, and only in the Enhanced menu.

| HDR | |
|---|---|
| Off | the picture without HDR |
| Accurate colour (default) | bright highlights; every colour exactly as drawn |
| Wide colour | strong colours (teams, tiberium, fire) also use the panel's extra range; ground, skin and greys stay |
| Vivid colour | every colour spread over the panel's whole range |

Two sliders are in the F5 panel under HDR SCREEN: ordinary white (203 nits, the same as games
without HDR; more is brighter overall) and the highlight limit (1000). In `opencnc3d-fx.cfg`
they are `hdr_look`, `hdr_white` and `hdr_peak`. The launch option `OPENCNC3D_HDR=0 %command%`
keeps HDR off whatever the settings say.

The interface never glows. The CRT filter turns the highlights off. `game/hdr_present.h` says
how it works. Checked on a Deck OLED with test pictures (`tests/deck/test_hdr.c`); how a battle
looks has not been judged yet. It costs about 0.5 ms a frame.

## Code

`game/pad_core.h` holds the rules, `game/pad_input.c` the SDL side, `game/pad_mod.h` the
mission side, `game/pad_wheel.h` the wheels. The script verb `padwheel` shows them without a
controller. Tests: `sh tests/pad/run.sh`. The Deck: `sh tests/deck/run.sh`.
