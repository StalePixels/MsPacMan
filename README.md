# Ms. Pac-Man

An enhancer for the ZX Spectrum Next, made with [SPO/OGE](https://github.com/StalePixels/SPOOGE). It plays your own copy of Atarisoft's Ms. Pac-Man for the 48K Spectrum, from 1983, with new pictures on the whole screen of the Next.

Your copy gives the mazes, the texts, the tunes and the numbers behind the ghosts. Nothing of it is in this program, and without it the program stops at its start-up screen.

<img src="docs/screenshots/title.png" width="320" height="256" alt="The title, in a frame of light bulbs"> <img src="docs/screenshots/blue-ghosts.png" width="320" height="256" alt="The first maze, of red tubes, with blue ghosts"> <img src="docs/screenshots/gold-maze.png" width="320" height="256" alt="The third maze, of gold bricks, with four ghosts">

## Get the game

The game is on SPUN, the Next's package manager: [Ms. Pac-Man Enhancer](https://spun.nextbestnetwork.com/catalogue/i9tl8n). On a Next with SPUN:

```
.spun get i9tl8n
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/i9tl8n/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/ms_pac_man](https://www.stalepixels.com/dev/spooge/ms_pac_man/).

## What you need

- A ZX Spectrum Next with NextZXOS.
- `MSPACMAN.TAP`, 47418 bytes. When it is not on the card, the program downloads it, for which the Next must be on WiFi.

Put `MsPacMan.nex` in a folder on the SD card, with `MSPACMAN.TAP` beside it if you have it. Open the NEX in the Browser, or type `.nexload MsPacMan.nex` in its folder.

## Play

Choose with the keys on the title:

| Key | |
|---|---|
| K | keyboard: O left, P right, Q up, A down |
| C | cursor keys: 5 left, 6 down, 7 up, 8 right |
| X | Kempston joystick |
| Z | ZX Interface 2 joystick, or 6 left, 7 right, 8 down, 9 up |
| O, T | one player, or two who take turns |
| S | start |

In the game, H holds it and H goes on. CAPS SHIFT and SPACE together end it. Wait at the title for a demo.

Hold the key of the next turn before you get there: she takes it as soon as she can.

## What is new

- Four mazes of tubes, ice, gold bricks and light, on 320 x 256 pixels in 256 colours.
- Characters of 16 x 16 pixels in many colours, a new picture on every frame, and nobody flickers.
- A title with running lights, and a theatre for the three intermissions.
- The loading screen in colour.

How everyone moves, thinks and scores is as on the Spectrum, with its faults. At 60 Hz the game has the same speed as at 50 Hz.

## Build

You need git, GNU make, Python 3.9 or later, and Docker.

```
git submodule update --init
make release
```

This makes `build/release/MsPacMan.nex`. The build does not need the original. `AGENTS.md` has more about the program, and `docs/map.md` describes the original's file.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
