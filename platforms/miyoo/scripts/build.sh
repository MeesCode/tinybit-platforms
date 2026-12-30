#!/bin/sh
# Cross-compiles TinyBit for the Miyoo Mini+ and assembles the SD card layout
# in dist/, using Onion's toolchain image.
#
#   scripts/build.sh                      binary + dist/ with the games from ../../games/
#   GAMES=<dir> scripts/build.sh          copy the *.tb.png from <dir> instead
#   GAMES= scripts/build.sh               no games (empty Roms/TINYBIT)
set -e
cd "$(dirname "$0")/.."
ROOT=$(cd ../.. && pwd)

IMAGE=aemiii91/miyoomini-toolchain:latest
# init lib/ and games/ only if missing; never move an existing checkout
[ -f "$ROOT/lib/ABC-parser/abc_parser.c" ] && [ -f "$ROOT/games/README.md" ] || git -C "$ROOT" submodule update --init --recursive
GAMES=${GAMES-../../games}

GAMES_MOUNT=""
GAMES_ARG=""
if [ -n "$GAMES" ]; then
    GAMES_MOUNT="-v $(cd "$GAMES" && pwd):/games:ro"
    GAMES_ARG="GAMES=/games"
fi

# shellcheck disable=SC2086
docker run --rm --platform linux/amd64 --user "$(id -u):$(id -g)" -v "$ROOT":/work -w /work/platforms/miyoo $GAMES_MOUNT "$IMAGE" \
    make -j"$(getconf _NPROCESSORS_ONLN)" dist $GAMES_ARG

echo
echo "Copy the contents of dist/ to the root of the SD card."
