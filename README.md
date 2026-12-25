![OpenCNC3D: Mammoth Tanks and Orcas roll out of a burning desert battlefield](docs/images/banner.jpg)

# OpenCNC3D for the Steam Deck

**Command & Conquer in 3D, rebuilt for two thumbs.** No tiny arrow to chase across a handheld
screen: this fork gives the controller its own way to select units, give orders and build a base,
and runs natively on SteamOS.

**[Download the latest release](https://github.com/hendriknaether/OpenCNC3D-steam-deck/releases/latest)**
· [How to install it](#install-it-on-a-deck)
· [All the buttons](platforms/steamdeck/README.md)

A fork of [OpenCNC3D](https://github.com/freschism3000/OpenCNC3D), based on v0.9.12. This is an
unofficial fan project, not affiliated with or endorsed by Electronic Arts or Nintendo.

## Command an army without a mouse

A mouse pointer's tip is one pixel, and a thumbstick cannot hold it on a rifleman. So on the
battlefield the arrow is gone, and a **selection frame** takes its place.

| Point | Hold A to grow | Attack |
|---|---|---|
| ![A small green frame closed round a tank](docs/images/frame-small.jpg) | ![A large frame with five units lit up inside](docs/images/frame-large.jpg) | ![A red frame closed round an enemy tank](docs/images/frame-attack.jpg) |
| The frame snaps round the unit you mean, even when you only stop beside it. | It grows slowly at first, then faster. Everyone A would select lights up before you let go. | The colour says what A will do: green selects, white moves, red attacks. |

After a selection the frame is small again, so the next press sends the whole group to one exact
spot. Harvesters stay at work: they are left out of a mixed group. Four groups sit on the D-pad,
and Y takes everyone on screen.

## Run your base from the sticks

| Health at a glance | Orders: hold L2 | Building: hold R1 |
|---|---|---|
| ![A construction yard in the frame, its health bar in blocks beside it](docs/images/health.jpg) | ![The order wheel, with attack here chosen](docs/images/wheel-orders.jpg) | ![The build wheel, with the Tiberium Refinery chosen](docs/images/wheel-build.jpg) |
| Point at any building or unit and its health shows, without selecting it. | Attack, guard, scatter, deploy, sell, repair, or back to the base. Point, let go, done. | The whole sidebar on a wheel. Press A three times and three tanks are queued. |

When a building is ready, the build wheel opens on its page and hands it to you to place. For
finer work the Deck's right trackpad is a mouse, and the left one a slower mouse for exact aiming.
The controls work with any controller, on every platform.

## Made for the Deck

- **Native on SteamOS**, without Proton. It starts full screen at 1280x800 with vertical sync.
- **HDR10 in Gaming Mode** on the Deck OLED, with three colour looks: accurate, wide and vivid.
- **Faster**: light, shadow and mist are skipped where the shroud or the sidebar hides them, the
  ground and contact shadows cost less, and building textures load on up to six threads. While
  a mission loads, its name and a bar show how far it is.
- **Three looks to switch between**: Enhanced, as in the pictures here, the Nintendo 64's, and the
  1995 original's.
- **Fixes**: seventeen faults that the original's later changelogs name, found and fixed here,
  among them enemy groups that chased aircraft they cannot hit, and missing health bars.

Measured on a Steam Deck OLED at 1280x800 with every effect on (GDI mission 10):

| | A frame takes | Frames a second |
|---|---|---|
| Start of the mission | about 13 ms | about 76 |
| Full base on screen | about 24 ms | about 41 |

Set the Deck's frame limit to 45, or to 30 for an even pace with a full base.

**Not tested:** Red Alert on the Deck, and the changes in this fork on Windows. Playing with a
controller has had little testing so far.

## Install it on a Deck

1. In Desktop Mode, download the `.tar.gz` from the
   [latest release](https://github.com/hendriknaether/OpenCNC3D-steam-deck/releases/latest).
2. Right-click it and extract it, open the folder and double-click **Install OpenCNC3D**
   (`Install.desktop`). If the Deck asks, choose to run it.
3. Restart Steam, start OpenCNC3D in Gaming Mode, and pick the OpenCNC3D layout under the
   game's controller settings, Templates.

The installer needs no password. It puts the game in `~/Games/OpenCNC3D`, downloads the game
data (2.1 GB, from the original project's site; 7 GB of free space while it installs) and
adds the game to Steam. To update, install a newer release the same way; settings and saves
stay. Music, movies and Red Alert's data come through the OpenCNC3D Launcher in the desktop's
menu.

To build it yourself on a Mac or a Linux machine (on a Mac, first `brew install zig cmake
ninja llvm`): `tools/linux/package-deck.sh 2` makes the same download in `build/release/`.

The **[Steam Deck guide](platforms/steamdeck/README.md)** has every button, the wheels, the
layout, HDR and the settings.

## About OpenCNC3D

A faithful PC recreation of the Nintendo 64 presentation of Command & Conquer:
the GPL Tiberian Dawn game logic (the brain), the N64 cartridge's own 3D assets
(the skin), and a new OpenGL renderer (the eyes).

It runs on **macOS, 64-bit Windows 10/11 and Linux**, and is developed and built on macOS and Windows,
with a native Linux build (see BUILDING.md).
For macOS installation and Apple Silicon startup, see the [Mac launch instructions](tools/launchers/READ-ME.txt).

The renderer uses modern OpenGL (shaders, buffer objects, render targets). An
earlier plan for a native Windows 98 / 3dfx Voodoo 2 build was dropped.

- `game/` the renderer and playable build (see `game/make-build.sh`)
- `brain/` four additive portability patches over Vanilla Conquer, plus the host
- `tools/` ROM extraction: overlay resolver, codecs, scene graphs, textures
- `sidebar/`, `menu/`, `video/` the 1995 MS-DOS UI layers, rebuilt from the original CD
- `platforms/steamdeck/` the Steam Deck guide and controller layout
- `docs/` design charter, RE findings, the recovered N64 camera, changelog

No game data lives in this repository. Baking your own packs needs your N64 cartridge
dump and your 1995 MS-DOS discs. On Windows, macOS and Linux the launcher downloads
the published module packages instead. See **[BUILDING.md](BUILDING.md)**, and the
README in each of `data/rom/`, `data/dosdata/` and `data/assets/`.

## This fork and the original

The original project replaces its whole repository with a single commit at each release. This
fork keeps its own history on top of v0.9.12, and its code sits mostly in separate files with
small hooks, so that a new release can be taken over. The original's site offers newer
programs (v0.9.13 and later), but v0.9.12 is the newest version whose source is public, as of
25 December 2026. The native Linux build it stands on was
written by jagiella, as a pull request to the original project.

## Licence

**GPL version 3** ([LICENSE](LICENSE)), for everything in this repository.

The game logic in `brain/vanilla/` is EA's 2020 GPL release of Tiberian Dawn,
carried with its own licence file and per-file headers intact, and modified in nine
files; the renderer around it is original work. [NOTICE.md](NOTICE.md) sets out which
part is which, what was changed, and what is deliberately not redistributed here.
