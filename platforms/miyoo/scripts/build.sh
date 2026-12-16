#!/bin/sh
# Cross-compiles TinyBit for the Miyoo Mini+ and assembles the SD card layout
# in dist/, using Onion's toolchain image.
#
#   scripts/build.sh                      binary + dist/ (empty Roms/TINYBIT)
#   GAMES=../TinyBit/games scripts/build.sh   also copy *.tb.png into dist/
set -e
cd "$(dirname "$0")/.."

IMAGE=aemiii91/miyoomini-toolchain:latest
git submodule update --init --recursive

GAMES_MOUNT=""
GAMES_ARG=""
if [ -n "$GAMES" ]; then
    GAMES_MOUNT="-v $(cd "$GAMES" && pwd):/games:ro"
    GAMES_ARG="GAMES=/games"
fi

# shellcheck disable=SC2086
docker run --rm --user "$(id -u):$(id -g)" -v "$PWD":/work -w /work $GAMES_MOUNT "$IMAGE" \
    make -j"$(nproc)" dist $GAMES_ARG

echo
echo "Copy the contents of dist/ to the root of the SD card."
