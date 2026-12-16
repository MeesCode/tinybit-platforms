# TinyBit for Miyoo Mini+ (Onion OS)

A Miyoo Mini / Mini+ front end for the [TinyBit](https://github.com/MeesCode/TinyBit-lib)
engine. It runs the TinyBit game selector and `.tb.png` cartridges on Onion OS.
The engine is used unchanged as a git submodule (`src/tinybit`); everything
device-specific lives in `src/`.

| File | What it does |
| --- | --- |
| `src/platform.c` | SDL 1.2 video (128×128 → 640×480), audio, input, frame pacing |
| `src/resampler.c` | 22000 Hz engine audio → device rate (linear, streaming) |
| `src/games.c` | games folder scan, cartridge loading, CRC check |
| `src/main.c` | entry point: selector, or a single cartridge from the command line |
| `src/test_hooks.c` | scripted input and screenshots, only in test builds |

## Build

Needs Docker. The build runs in Onion's toolchain image
(`aemiii91/miyoomini-toolchain`, GCC 8.3, glibc 2.28, SDL 1.2).

```sh
git submodule update --init --recursive
scripts/build.sh                          # build/miyoo/tinybit + dist/
GAMES=../TinyBit/games scripts/build.sh   # also copy cartridges into dist/
```

## Install

Copy the contents of `dist/` to the root of the SD card:

```
App/TinyBit/      tinybit, launch.sh, config.json, icon.png
Emu/TINYBIT/      launch.sh, config.json
Roms/TINYBIT/     your *.tb.png cartridges
```

* **Apps → TinyBit** starts the TinyBit game selector over `Roms/TINYBIT`.
* **Games → TinyBit** lists the cartridges in Onion's own game list. Each
  cartridge is its own box art. After adding games, run Onion's "Refresh roms".

The log of the last run is written to `App/TinyBit/tinybit.log`.

## Controls

| Miyoo | TinyBit |
| --- | --- |
| D-pad | UP / DOWN / LEFT / RIGHT |
| A / B | A / B |
| Start / Select | START / SELECT |
| Menu | in a game: back to the selector. In the selector (or a game started from Onion's list): quit to Onion |

## Options

Set these in `App/TinyBit/launch.sh`:

| Variable | Default | |
| --- | --- | --- |
| `TINYBIT_GAMES_DIR` | `./games` (launch.sh sets `Roms/TINYBIT`) | cartridge folder |
| `TINYBIT_SCALE` | integer 3× (384×384) | `fit` fills the screen height (3.75×, uneven pixels) |
| `TINYBIT_ROTATE180` | off | `1` if the picture is upside down |
| `TINYBIT_AUDIO_RATE` | 44100 | output rate asked from the device; the resampler follows what it gets |

## How it works

* **Video**: each frame is scaled nearest-neighbour into a 640×480 software
  surface through a 64K-entry colour lookup table (RGBA4444 nibbles → device
  pixel, alpha over black). The surface is then blitted and flipped the way
  Onion's own SDL apps do.
* **Audio**: the engine produces 367 mono samples at 22000 Hz per frame.
  `resampler.c` converts them to the opened device rate with linear
  interpolation, carrying state across frames. A ring buffer feeds the SDL
  callback, duplicating to stereo when needed.
* **Pacing**: the main loop is clocked by audio. It waits while the ring buffer
  holds more than one callback buffer plus two frames (about 60 fps, with no
  drift between audio and game speed). Without an audio device it falls back
  to a timer.
* **Cartridge check**: the engine accepts any bytes, so after a game load the
  front end checks the script against the header's size and CRC-32. A bad
  cartridge from Onion's list exits with an error. One picked in the selector
  returns to the selector.

## Tests

```sh
scripts/test.sh
```

Everything runs in Docker:

* resampler unit tests
* device binary checks (ARM hard-float, needs only SDL 1.2 + libc, glibc ≤ 2.28)
* a scripted session (selector → next cover → start game → Menu → selector →
  Menu quits), run on x86 and on ARM in an emulated armv7 Debian buster
  (glibc 2.28) container. Screenshots and the audio output are checked.
* Onion's `launch.sh` scripts, run against `dist/` mounted at `/mnt/SDCARD`
* bad input: corrupt, truncated or missing cartridges, an empty games folder

Screenshots are written to `build/test-output/{x86,arm}/*.png`.

The emulated runs use Debian's SDL 1.2 with dummy and disk drivers, not
Onion's SDL. What still needs a real device: the Miyoo video driver
(orientation, flip timing) and the MI_AO audio rate.
