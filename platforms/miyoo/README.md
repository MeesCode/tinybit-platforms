# TinyBit for Miyoo Mini+ (Onion OS)

> [!WARNING]
> **This platform implementation was vibecoded.** The Miyoo front end in
> `src/` (video, audio, resampler, input, packaging and tests) was written by
> an AI assistant (Claude) and tested in Docker and on one device. It has not
> been reviewed line by line. The TinyBit engine itself (`src/tinybit`) is
> unchanged.

A Miyoo Mini / Mini+ front end for the [TinyBit](https://github.com/MeesCode/tinybit-lib)
engine. It runs the TinyBit game selector and `.tb.png` cartridges on Onion OS.
The engine is used unchanged as a git submodule (`src/tinybit`); everything
device-specific lives in `src/`.

| File | What it does |
| --- | --- |
| `src/platform.c` | SDL 1.2 video (128×128 → 640×480), audio, input, frame pacing |
| `src/resampler.c` | 22000 Hz engine audio → device rate (polyphase windowed-sinc, streaming) |
| `src/games.c` | games folder scan, cartridge loading, CRC check |
| `src/main.c` | entry point: selector, or a single cartridge from the command line |
| `src/test_hooks.c` | scripted input and screenshots, only in test builds |

The games come from [tinybit-games](https://github.com/MeesCode/tinybit-games),
a submodule at `games/` shared with the SDL and wasm front ends. `dist/` and the
tests use them.

## Build

Needs Docker. The build runs in Onion's toolchain image
(`aemiii91/miyoomini-toolchain`, GCC 8.3, glibc 2.28, SDL 1.2).

```sh
git submodule update --init --recursive
scripts/build.sh                          # build/miyoo/tinybit + dist/, games included
GAMES=<dir> scripts/build.sh              # take the cartridges from <dir> instead
GAMES= scripts/build.sh                   # no cartridges in dist/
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
| Select | SELECT |
| Start | restart the engine into the launcher (game selector); not passed to games |
| Menu | handled by Onion, which closes the app |

Onion intercepts Menu itself, so Start is the way back to the launcher.

## Options

Set these in `App/TinyBit/launch.sh`:

| Variable | Default | |
| --- | --- | --- |
| `TINYBIT_GAMES_DIR` | `./games` (launch.sh sets `Roms/TINYBIT`) | cartridge folder |
| `TINYBIT_SCALE` | integer 3× (384×384) | `fit` fills the screen height (3.75×, uneven pixels) |
| `TINYBIT_ROTATE180` | on (device build) | the Mini's panel is mounted upside down and Onion's SDL doesn't rotate; `0` turns it off |
| `TINYBIT_AUDIO_RATE` | 48000 (device build) | MI_AO runs at 48 kHz even when SDL reports the rate it was asked for, so ask for 48000 |
| `TINYBIT_BORDER_COLOR` | `282828` | colour around the game area, hex RRGGBB |
| `TINYBIT_AUDIO_SAMPLES` | 1024 | SDL buffer size; Onion's dsp driver sizes the device buffer from it (512 left ~11 ms) |

## How it works

* **Video**: each frame is scaled nearest-neighbour into a 640×480 software
  surface through a 64K-entry colour lookup table (RGBA4444 nibbles → device
  pixel, alpha over black). The surface is then blitted and flipped the way
  Onion's own SDL apps do.
* **Audio**: the engine produces 367 mono samples at 22000 Hz per frame.
  `resampler.c` converts them to the device rate with a polyphase
  windowed-sinc filter (22000 → 48000 is exactly 11:24; 48 taps, Kaiser
  window): flat to ~9 kHz, mirror images of the music ≥ 70 dB down. Linear
  interpolation, used before, left those images only 30–60 dB down, audible
  as fizz/buzz on the Mini's speaker. Playback starts once a full device
  buffer is queued. A ring buffer feeds the SDL callback, duplicating to
  stereo when needed.
* **Speaker**: the audio is clean on headphones. Music with low chords (Qix,
  Rocket Ship) sounds buzzy on the Mini+'s built-in speaker. That is the
  speaker, not the app; a bass-cut filter made no audible difference.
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
* a scripted session (selector → next cover → start game → Start → launcher →
  another game → Menu → selector → Menu quits), run on x86 and on ARM in an
  emulated armv7 Debian buster (glibc 2.28) container with the device defaults.
  Screenshots (including the 180° turn) and the audio output are checked.
* a game started from Onion's list: Start goes to the launcher, after which it
  behaves like a normal selector session
* resampler quality on real game audio: 10 s of Flappy Bird has no energy
  above 11 kHz (≥ 70 dB down) and no underruns, on x86 and ARM
* every cartridge in `games/` runs 300 frames on ARM without Lua errors
* Onion's `launch.sh` scripts, run against `dist/` mounted at `/mnt/SDCARD`
* bad input: corrupt, truncated or missing cartridges, an empty games folder

Screenshots are written to `build/test-output/{x86,arm}/*.png`.

The emulated runs use Debian's SDL 1.2 with dummy and disk drivers, not
Onion's SDL. The device defaults (rotation, 48 kHz) come from the first run
on a Mini+ with Onion 4.3.1.
