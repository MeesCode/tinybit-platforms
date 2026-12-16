#!/bin/sh
# Onion App entry: starts the TinyBit game selector.
# Cartridges (*.tb.png) are read from Roms/TINYBIT, shared with the Emu entry.
cd "$(dirname "$0")"
export TINYBIT_GAMES_DIR=/mnt/SDCARD/Roms/TINYBIT
# Optional: TINYBIT_SCALE=fit (fill the screen height), TINYBIT_ROTATE180=1,
#           TINYBIT_AUDIO_RATE=48000
./tinybit > ./tinybit.log 2>&1
