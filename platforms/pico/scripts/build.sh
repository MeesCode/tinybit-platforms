#!/bin/sh
# Builds the RP2350 firmware inside Docker (no local Pico SDK needed).
# Output: platforms/pico/build-docker/tinybit.uf2
#
# With the Pico SDK installed locally (e.g. the Raspberry Pi Pico VS Code
# extension), build natively instead:
#   cmake -S platforms/pico -B platforms/pico/build && cmake --build platforms/pico/build
set -e
cd "$(dirname "$0")/.."
ROOT=$(cd ../.. && pwd)
IMAGE=tinybit-pico-builder

# init lib/ and games/ only if missing; never move an existing checkout
[ -f "$ROOT/lib/ABC-parser/abc_parser.c" ] && [ -f "$ROOT/games/README.md" ] || git -C "$ROOT" submodule update --init --recursive
docker build -q -t "$IMAGE" . >/dev/null
docker run --rm --user "$(id -u):$(id -g)" -v "$ROOT":/work -w /work/platforms/pico "$IMAGE" sh -c \
    'cmake -S . -B build-docker -DCMAKE_BUILD_TYPE=Release >/dev/null && cmake --build build-docker -j"$(nproc)"'

echo
echo "Built platforms/pico/build-docker/tinybit.uf2"
