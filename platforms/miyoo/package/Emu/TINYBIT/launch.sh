#!/bin/sh
# Onion Emu entry: runs the cartridge picked in Onion's game list ($1).
# imgpath points at the rom folder, so "game.tb.png" is its own box art.
cd /mnt/SDCARD/App/TinyBit
./tinybit "$1" > ./tinybit.log 2>&1
