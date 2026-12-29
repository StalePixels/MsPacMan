# MsPacMan

Ms. Pac-Man on the ZX Spectrum Next, played from the original's tape file. A NEX program, written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/MsPacMan.nex`. `make release` builds `build/release/MsPacMan.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours, and the place of the loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- A `.z80` file is unpacked to RAM at start-up, from its `page` in `game.cfg` on.
  A place in it is a place in the unpacked memory, in every table, tool and call.
  `tools/originals.py` gives the tools those bytes.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h` or `src/disk/regions.h`: `make`
writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `gfx/pictures.json` gives out the pages that
the original's data and pictures use, and `game.cfg` those of a `.z80`.
`src/spooge.h` has the ones below.

## The game

| File | What it does |
|---|---|
| `src/main.c` | the order of the scenes, the pauses, and what happens at each event |
| `src/rules/rules.c` | one pass of the rules, and the original's main loop |
| `src/rules/siren.c` | the tone of each pass |
| `src/rules/act.c` | the actors of the three intermissions |
| `src/rules/state.c` | the state, in main memory |
| `src/view/draw.c` | Layer 2: scenes, mazes, texts, panel |
| `src/view/view.c` | the sprites |
| `src/sys.c` | the interrupt, the time, the pages |
| `src/sound.c`, `src/keys.c` | the sound, the keys |
| `src/pages.h` | the table of all pages above 11 |

`docs/map.md` is the original: its data and its rules. Change it together with the rules.

**Banks.** `rules` is 16K bank 16 and `view` is 17. Both run at 0xC000 and are called from main memory. MMU2 and MMU3 are windows: a function that needs one maps it, and nothing expects to find it as it was. The rules need `PAGE_FIELD` in MMU2, which `ruled`, `one_pass` and `work` in `main.c` do. `ORIG(address)` gives a byte of the original by its address, through MMU3. The pointer is good to the end of its 8K page and until the next call.

**Time.** A pass is 1/50 s. `passes_due` waits for a frame and says how many passes to do: at 60 Hz there are 5 in 6 frames, and `pass_part` says how far the picture is between two. Never tie a rule to a frame.

**Rules and view.** The rules change the state and never the screen. The view reads the state. The rules are portable C: `test/rules` compiles them on the computer and compares them with the original's own code. Keep them so.

**The original's code** has some numbers that no table has: the colours and the count of the dots in each maze (`rules_maze`), the way of the demo (`demo_keys`) and the rows of the chase (`act.c`). The program reads them from the instructions in the player's file. Keep no table of the original's values in the source. The passes where the notes of the acts start are measured times, in `act.c`.

**Picture.** Layer 2 has 320 x 256 pixels. A cell of the original is 10 x 10 here: row r starts at y 10r + 4, column c at x 10c - 5. A character of 16 x 16 pixels at x, y of the original is at x * 5 / 4 - 3, y * 5 / 4 + 1. The walls have 47 pictures for each maze, chosen by the 8 cells around. The energizers are sprites. A dot that goes is painted over with the floor, which has one index.

**Palette of Layer 2.** 0 to 15 are the inks of the texts, the same in all scenes. In a maze 16 is the floor, 17 its shadow, 18 to 31 the walls, 32 to 34 the door, 35 to 37 the dots. To flash, only 18 to 31 change. In the title 240 to 242 are the bulbs. The sprites have groups of 16 colours, in `tools/art/sprites.py`.

**Art.** `tools/art/build.py` paints all of it and writes `data/art.bin` and `src/art.h`. Both are in git. The program reads `data/art.bin` from its own NEX to pages 64 and up at the start. `tools/art/loading.py` colours the loading screen over the original's pixels; then run `tools/masks.py palette loading art/loading/screen.png` and `tools/masks.py make loading`.

**Sound.** Two voices, the siren and one longer sound, are added to one sample for each video line, and the copper writes them to the DAC. So the copper and the DACs are not free. The game waits for a sound with `sound_busy`, and so a pause is as long as in the original.

`test/README.md` has the tests.
