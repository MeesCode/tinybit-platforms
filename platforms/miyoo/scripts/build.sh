#!/bin/sh
# Cross-compiles TinyBit for the Miyoo Mini+ and assembles the SD card layout
# in dist/, using Onion's toolchain image.
#
#   scripts/build.sh                      binary + dist/ with the games from games/
#   GAMES=<dir> scripts/build.sh          copy the *.tb.png from <dir> instead
#   GAMES= scripts/build.sh               no games (empty Roms/TINYBIT)
set -e
cd "$(dirname "$0")/.."

IMAGE=aemiii91/miyoomini-toolchain:latest
git submodule update --init --recursive
GAMES=${GAMES-games}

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
