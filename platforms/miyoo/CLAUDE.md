# CLAUDE.md

TinyBit front end for the Miyoo Mini+ on Onion OS (SDL 1.2). See README.md for
the user-facing docs; this file is the working notes.

## Rules

- **Never modify the engine** (`lib/` at the repo root, shared by every
  platform, with the ABC-parser submodule). All device code lives in `src/`.
  If a lib change ever seems necessary, don't make it: report what and why to
  the user.
- Only the launcher + games; no cartridge packaging tools.
- Start restarts the engine into the selector. That is intentional, including
  the Lua error when a game launched from Onion's list is restarted (Onion
  passes a single file, the selector then has no games folder). Don't "fix"
  it by creating a folder for the single cartridge.
- Commits: author "Mees Brinkhuis", end with the Co-Authored-By trailer.

## Build and test (everything in Docker)

```sh
git submodule update --init --recursive
scripts/build.sh                    # build/miyoo/tinybit + dist/ with games/
GAMES= scripts/build.sh             # dist/ without games
scripts/test.sh                     # full suite, ~5 min; must end "all tests passed"
```

- Toolchain image `aemiii91/miyoomini-toolchain:latest` (GCC 8.3, glibc 2.28,
  SDL 1.2 for ARM and x86). `make` = device, `make host` = x86, `TEST=1` adds
  `src/test_hooks.c` (scripted input `TINYBIT_TEST_SCRIPT`, screenshots,
  `TINYBIT_DUMP_ENGINE_AUDIO`). Outputs in `build/{miyoo,miyoo-test,host,host-test}`.
- ARM test runs use `tests/arm-runner.Dockerfile` (debian buster armv7,
  emulated); audio analysis uses `tests/analysis.Dockerfile` (numpy).
- Headless runs: `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=disk
  SDL_DISKAUDIOFILE=out.raw SDL_DISKAUDIODELAY=<1024*1000/rate>` (the delay
  makes it real time; 0 runs as fast as possible).
- Device binary must link only libSDL-1.2, libc, libm, libpthread and need
  glibc <= 2.28 (checked by test.sh).
- The cartridges are the shared `games/` at the repo root (also used by the
  SDL, wasm and Pico front ends). Tests run every cartridge in it.
- Docker runs mount the repo root (lib/ and games/ live outside this folder)
  and work in `/work/platforms/miyoo`.

## Device facts (learned the hard way)

- Panel is mounted upside down and Onion's SDL does not rotate: the device
  build rotates 180° itself (`TINYBIT_DEFAULT_ROTATE180`).
- Audio: Onion's SDL `dsp` driver writes to a pipe; the hardware (MI_AO) runs
  at 48000 Hz whatever SDL reports (`MI_AO_SetPubAttr` fails), so the device
  build opens 48000 Hz. It uses 2 fragments of 1024 bytes; a 1024-sample SDL
  buffer is needed (512 underruns).
- Onion intercepts Menu and kills the app; Start is the way back to the selector.
- `-D_FILE_OFFSET_BITS=64` is required: without it readdir fails with
  EOVERFLOW on the SD card.
- The engine accepts any bytes as a cartridge; `games_verify_loaded` checks
  script size + CRC-32 from the header.
- Audio is clean on headphones. The buzz on some games (Qix, Rocket Ship: low
  chords) is the built-in speaker; a 200 Hz high-pass made no audible
  difference and was removed. Don't chase it in the platform code again.

## Copying to the SD card (WSL)

The Miyoo card shows up as `F:` (check `F:\.tmp_update` exists first). Copy
`dist/` contents to the card root with powershell.exe, then eject. The
on-device log is `F:\App\TinyBit\tinybit.log`.
