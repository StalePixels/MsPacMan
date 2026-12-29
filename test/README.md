# Tests

The original must be in `original/`. Python needs Pillow. `MSPACMAN_HARNESS` is the folder of pinesy-harness, which starts NextZXOS from a copy of an SD card image in the emulator. Build the release first; `-d` takes the debug build.

| Test | Needs | What it does |
|---|---|---|
| `test/rules/run.py SEED [PASSES] [two] [level=N] [demo] [hunt] [alone]` | a C compiler | plays the original's own code, in the Z80 of `test/speccy/`, beside `src/rules/`, with the same keys and random numbers. It compares everyone and everything after each run of the main loop, and the tone of each pass |
| `test/rules/acts.py ACT` | a C compiler | the same for an intermission |
| `test/sound/run.py` | a C compiler | the samples of each long sound beside the original's speaker |
| `test/next/lockstep.py [-60] SEED [SECONDS]` | the harness | the rules on the Next beside those on this computer, the speed, and the frames with no new picture |
| `test/next/sound.py` | the harness | records the start of a game to a file, with no sound card, and measures the pitch of the jingle's notes |
| `test/next/scenes.py NAME ...` | the harness | sheets of pictures to look at |
| `tools/map/check.py` | | decodes every item of the map of the original |

Tests can run side by side. After a change of the rules run `run.py` with some seeds and levels, `acts.py`, and `lockstep.py`. After a change of the picture run `scenes.py` with the scenes that show it.
