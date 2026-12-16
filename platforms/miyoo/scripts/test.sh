#!/bin/sh
# End-to-end tests, everything inside Docker:
#
#   1. resampler unit tests
#   2. builds: device binary, ARM test build, x86 test build, dist/ layout
#   3. device binary checks: ARM hard-float, needs only SDL 1.2 + libc, glibc <= 2.28
#   4. scripted session (selector -> next cover -> start game -> MENU -> selector
#      -> MENU quits) on x86, and on ARM in an emulated armv7 glibc 2.28 userland;
#      screenshots and audio output are checked
#   5. Onion layout: dist/ mounted at /mnt/SDCARD, Onion's App and Emu launch.sh
#      run the release binary, which shuts down cleanly on SIGTERM
#   6. bad input: corrupt / truncated / missing cartridge, empty games folder
#
# Screenshots end up in build/test-output/*.png.
set -u
cd "$(dirname "$0")/.."

TOOLCHAIN=aemiii91/miyoomini-toolchain:latest
ARM_IMAGE=tinybit-miyoo-arm-runner
OUT=build/test-output
USER_ARGS="--user $(id -u):$(id -g)"
FAILED=0
GAME_AREA="128 48 384"   # x y size of the 3x scaled game area on 640x480

pass() { echo "  PASS  $1"; }
fail() { echo "  FAIL  $1"; FAILED=$((FAILED + 1)); }
check() { desc=$1; shift; if "$@" >/dev/null 2>&1; then pass "$desc"; else fail "$desc"; fi; }

# shellcheck disable=SC2086
in_toolchain() { docker run --rm $USER_ARGS -v "$PWD":/work -w /work "$TOOLCHAIN" sh -c "$1"; }
# shellcheck disable=SC2086
in_arm() { docker run --rm --platform linux/arm/v7 $USER_ARGS -v "$PWD":/work -w /work ${2:-} "$ARM_IMAGE" sh -c "$1"; }

# in_order <file> <pattern>...: every pattern occurs, each after the previous one
in_order() {
    file=$1; shift; line=0
    for pat in "$@"; do
        next=$(tail -n +"$((line + 1))" "$file" | grep -n -m1 -F "$pat" | cut -d: -f1)
        [ -n "$next" ] || return 1
        line=$((line + next))
    done
}

echo "== setup"
git submodule update --init --recursive
rm -rf "$OUT" build/miyoo build/miyoo-test build/host-test build/tests && mkdir -p "$OUT"
docker build -q --platform linux/arm/v7 -t "$ARM_IMAGE" -f tests/arm-runner.Dockerfile tests >/dev/null \
    || { echo "could not build $ARM_IMAGE"; exit 1; }

echo "== unit tests"
check "resampler" in_toolchain "make -s test"

echo "== builds"
check "device binary (build/miyoo/tinybit)" in_toolchain "make -s -j8"
check "ARM test build" in_toolchain "make -s -j8 TEST=1"
check "x86 test build" in_toolchain "make -s -j8 host TEST=1"
check "dist/ layout" in_toolchain "make -s dist GAMES=tests/fixtures"

echo "== device binary"
in_toolchain "file build/miyoo/tinybit; readelf -hd build/miyoo/tinybit; readelf -V build/miyoo/tinybit" > "$OUT/elf.txt" 2>&1
check "32-bit ARM, hard-float" grep -q "ARM, EABI5.*armhf\|ld-linux-armhf.so.3" "$OUT/elf.txt"
needed=$(grep NEEDED "$OUT/elf.txt" | sed 's/.*\[\(.*\)\]/\1/' | sort | tr '\n' ' ')
check "links only SDL 1.2 + libc ($needed)" \
    test "$needed" = "libSDL-1.2.so.0 libc.so.6 libm.so.6 libpthread.so.0 "
glibc=$(grep -oE "GLIBC_[0-9.]+" "$OUT/elf.txt" | sort -uV | tail -1)
check "needs at most glibc 2.28 ($glibc)" \
    test "$(printf '%s\n%s\n' "$glibc" GLIBC_2.28 | sort -V | tail -1)" = GLIBC_2.28

# run_session <label> <binary> <runner>
run_session() {
    label=$1; bin=$2; runner=$3; dir=$OUT/$label
    mkdir -p "$dir"
    script="200:SNAP=$dir/1-selector.bmp;220:RIGHT;260:SNAP=$dir/2-next-cover.bmp;280:A"
    script="$script;400:SNAP=$dir/3-game.bmp;420:MENU;600:SNAP=$dir/4-selector-again.bmp;620:MENU"
    cmd="SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=$dir/audio.raw SDL_DISKAUDIODELAY=11"
    cmd="$cmd TINYBIT_GAMES_DIR=tests/fixtures TINYBIT_TEST_SCRIPT='$script'"
    cmd="start=\$(date +%s); $cmd timeout 600 $bin; code=\$?; echo \"elapsed=\$((\$(date +%s)-start))\"; exit \$code"

    $runner "$cmd" > "$dir/log.txt" 2>&1
    code=$?
    check "$label: exits with 0" test "$code" -eq 0
    check "$label: selector -> game -> MENU -> selector" in_order "$dir/log.txt" \
        "2 game(s) in tests/fixtures" "game started" "frame 420: MENU" "back to game selector" "frame 620: MENU"
    check "$label: loaded the selected game (rocket)" grep -q "testing rocket game" "$dir/log.txt"
    for snap in 1-selector 2-next-cover 3-game 4-selector-again; do
        check "$label: screenshot $snap (black border, drawn game area)" \
            in_toolchain "python3 tests/tools.py screen $dir/$snap.bmp $GAME_AREA"
        in_toolchain "python3 tests/tools.py png $dir/$snap.bmp $dir/$snap.png && rm $dir/$snap.bmp" >/dev/null 2>&1
    done
    check "$label: audio output has signal, L/R identical" \
        in_toolchain "python3 tests/tools.py audio $dir/audio.raw 44100 2"
    rm -f "$dir/audio.raw"
}

echo "== session on x86"
run_session x86 build/host-test/tinybit in_toolchain
elapsed=$(sed -n 's/^elapsed=//p' "$OUT/x86/log.txt")
# 620 frames at ~60 fps, paced by the audio device (disk driver runs ~5% fast)
check "x86: audio-clocked pacing (620 frames in ${elapsed:-?} s)" test "${elapsed:-0}" -ge 8 -a "${elapsed:-0}" -le 13

echo "== session on ARM (emulated armv7, glibc 2.28)"
run_session arm build/miyoo-test/tinybit in_arm

echo "== Onion layout (release binary, dist/ at /mnt/SDCARD)"
rm -rf build/test-sd && cp -r dist build/test-sd
sd="-v $PWD/build/test-sd:/mnt/SDCARD"
drivers="SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy"

in_arm "$drivers /mnt/SDCARD/App/TinyBit/launch.sh & sleep 10; pkill -TERM -x tinybit; wait \$!; echo exit=\$?" "$sd" \
    > "$OUT/onion-app.txt" 2>&1
cp build/test-sd/App/TinyBit/tinybit.log "$OUT/onion-app.log" 2>/dev/null
check "App: launch.sh exits cleanly on SIGTERM" grep -q "exit=0" "$OUT/onion-app.txt"
check "App: selector reads /mnt/SDCARD/Roms/TINYBIT" grep -q "2 game(s) in /mnt/SDCARD/Roms/TINYBIT" "$OUT/onion-app.log"
check "App: shutdown ran" grep -q "audio underruns" "$OUT/onion-app.log"

in_arm "$drivers /mnt/SDCARD/Emu/TINYBIT/launch.sh /mnt/SDCARD/Roms/TINYBIT/flappy.tb.png & sleep 10; pkill -TERM -x tinybit; wait \$!; echo exit=\$?" "$sd" \
    > "$OUT/onion-emu.txt" 2>&1
cp build/test-sd/App/TinyBit/tinybit.log "$OUT/onion-emu.log" 2>/dev/null
check "Emu: launch.sh exits cleanly on SIGTERM" grep -q "exit=0" "$OUT/onion-emu.txt"
check "Emu: loads the cartridge passed by Onion" in_order "$OUT/onion-emu.log" \
    "loading /mnt/SDCARD/Roms/TINYBIT/flappy.tb.png" "Cartridge header" "audio underruns"
check "Emu: no Lua errors" sh -c "! grep -q 'Lua error' $OUT/onion-emu.log"

echo "== bad input (release binary on ARM)"
mkdir -p "$OUT/bad/empty"
head -c 5000 /dev/urandom > "$OUT/bad/corrupt.tb.png"
head -c 3000 tests/fixtures/flappy.tb.png > "$OUT/bad/truncated.tb.png"
bad_case() {
    in_arm "$drivers build/miyoo/tinybit $OUT/bad/$1.tb.png; echo exit=\$?" > "$OUT/bad/$1.txt" 2>&1
    check "$1 cartridge: exit 1 with '$2'" in_order "$OUT/bad/$1.txt" "$2" "exit=1"
}
bad_case corrupt "not a TinyBit cartridge"
bad_case truncated "checksum mismatch"
bad_case missing "cannot open cartridge"
in_arm "$drivers TINYBIT_GAMES_DIR=$OUT/bad/empty build/miyoo/tinybit & sleep 8; pkill -TERM -x tinybit; wait \$!; echo exit=\$?" \
    > "$OUT/bad/empty.txt" 2>&1
check "empty games folder: runs and exits cleanly" in_order "$OUT/bad/empty.txt" "0 game(s)" "exit=0"

echo
if [ "$FAILED" -eq 0 ]; then
    echo "all tests passed (screenshots: $OUT/x86, $OUT/arm)"
else
    echo "$FAILED test(s) failed, see $OUT"
    exit 1
fi
