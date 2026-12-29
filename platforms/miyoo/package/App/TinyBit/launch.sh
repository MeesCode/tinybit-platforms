#!/bin/sh
# Onion App entry: starts the TinyBit game selector.
# Cartridges (*.tb.png) are read from Roms/TINYBIT, shared with the Emu entry.
cd "$(dirname "$0")"
export TINYBIT_GAMES_DIR=/mnt/SDCARD/Roms/TINYBIT
# Optional: TINYBIT_SCALE=fit (fill the screen height), TINYBIT_ROTATE180=0
#           (the device build turns the picture 180 degrees by default)
./tinybit > ./tinybit.log 2>&1
