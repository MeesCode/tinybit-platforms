#!/bin/sh
# End-to-end tests, everything inside Docker:
#
#   1. resampler unit tests
#   2. builds: device binary, ARM test build, x86 test build, dist/ layout
#   3. device binary checks: ARM hard-float, needs only SDL 1.2 + libc, glibc <= 2.28
#   4. scripted session (selector -> next cover -> start game -> START restarts to
#      the launcher -> start another game -> MENU -> selector -> MENU quits) on
#      x86, and on ARM in an emulated armv7 glibc 2.28 userland with the device
#      defaults (180 degree rotation, 48 kHz); screenshots and audio are checked,
#      including that the resampler leaves no mirror images above 11 kHz
#   5. resampler quality: 10 s of game audio has no mirror images (>= 70 dB down)
#   6. a game launched from Onion's list: START -> launcher -> game -> MENU -> launcher
#   7. every cartridge in tests/fixtures runs on ARM without Lua errors
#   8. Onion layout: dist/ mounted at /mnt/SDCARD, Onion's App and Emu launch.sh
#      run the release binary, which shuts down cleanly on SIGTERM
#   9. bad input: corrupt / truncated / missing cartridge, empty games folder
#
# Screenshots end up in build/test-output/*/*.png.
set -u
cd "$(dirname "$0")/.."

TOOLCHAIN=aemiii91/miyoomini-toolchain:latest
ARM_IMAGE=tinybit-miyoo-arm-runner
ANALYSIS_IMAGE=tinybit-miyoo-analysis
OUT=build/test-output
FIXTURES=tests/fixtures
GAME_COUNT=$(ls $FIXTURES/*.tb.png | wc -l)
USER_ARGS="--user $(id -u):$(id -g)"
FAILED=0
GAME_AREA="128 48 384"   # x y size of the 3x scaled game area on 640x480
BORDER=282828            # dark gray border around it

pass() { echo "  PASS  $1"; }
fail() { echo "  FAIL  $1"; FAILED=$((FAILED + 1)); }
check() { desc=$1; shift; if "$@" >/dev/null 2>&1; then pass "$desc"; else fail "$desc"; fi; }

# shellcheck disable=SC2086
in_toolchain() { docker run --rm $USER_ARGS -v "$PWD":/work -w /work "$TOOLCHAIN" sh -c "$1"; }
# shellcheck disable=SC2086
in_arm() { docker run --rm --platform linux/arm/v7 $USER_ARGS -v "$PWD":/work -w /work ${2:-} "$ARM_IMAGE" sh -c "$1"; }

# shellcheck disable=SC2086
in_analysis() { docker run --rm $USER_ARGS -v "$PWD":/work -w /work "$ANALYSIS_IMAGE" sh -c "$1"; }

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
docker build -q -t "$ANALYSIS_IMAGE" -f tests/analysis.Dockerfile tests >/dev/null \
    || { echo "could not build $ANALYSIS_IMAGE"; exit 1; }

echo "== unit tests"
check "resampler" in_toolchain "make -s test"

echo "== builds"
check "device binary (build/miyoo/tinybit)" in_toolchain "make -s -j8"
check "ARM test build" in_toolchain "make -s -j8 TEST=1"
check "x86 test build" in_toolchain "make -s -j8 host TEST=1"
check "dist/ layout" in_toolchain "make -s dist GAMES=$FIXTURES"

echo "== device binary"
in_toolchain "file build/miyoo/tinybit; readelf -hd build/miyoo/tinybit; readelf -V build/miyoo/tinybit" > "$OUT/elf.txt" 2>&1
check "32-bit ARM, hard-float" grep -q "ld-linux-armhf.so.3" "$OUT/elf.txt"
needed=$(grep NEEDED "$OUT/elf.txt" | sed 's/.*\[\(.*\)\]/\1/' | sort | tr '\n' ' ')
check "links only SDL 1.2 + libc ($needed)" \
    test "$needed" = "libSDL-1.2.so.0 libc.so.6 libm.so.6 libpthread.so.0 "
glibc=$(grep -oE "GLIBC_[0-9.]+" "$OUT/elf.txt" | sort -uV | tail -1)
check "needs at most glibc 2.28 ($glibc)" \
    test "$(printf '%s\n%s\n' "$glibc" GLIBC_2.28 | sort -V | tail -1)" = GLIBC_2.28

# run_session <label> <binary> <runner> <expected audio rate>
run_session() {
    label=$1; bin=$2; runner=$3; rate=$4; dir=$OUT/$label
    mkdir -p "$dir"
    s="200:SNAP=$dir/1-selector.bmp;220:RIGHT;260:SNAP=$dir/2-next-cover.bmp;280:A"
    s="$s;400:SNAP=$dir/3-game.bmp;420:START;640:SNAP=$dir/4-selector-after-start.bmp;660:A"
    s="$s;700:R1;760:SNAP=$dir/5-second-game.bmp;780:MENU;820:MENU"
    # the disk driver "plays" one 1024-sample buffer per SDL_DISKAUDIODELAY ms: match real time
    cmd="SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=$dir/audio.raw"
    cmd="$cmd SDL_DISKAUDIODELAY=$((1024 * 1000 / rate))"
    cmd="$cmd TINYBIT_GAMES_DIR=$FIXTURES TINYBIT_TEST_SCRIPT='$s'"
    cmd="start=\$(date +%s); $cmd timeout 600 $bin; code=\$?; echo \"elapsed=\$((\$(date +%s)-start))\"; exit \$code"

    $runner "$cmd" > "$dir/log.txt" 2>&1
    code=$?
    check "$label: exits with 0" test "$code" -eq 0
    check "$label: audio opened at $rate Hz" grep -q "audio $rate Hz" "$dir/log.txt"
    check "$label: selector -> game -> START -> selector -> game -> MENU -> selector -> MENU quits" \
        in_order "$dir/log.txt" "$GAME_COUNT game(s) in $FIXTURES" \
        "Cartridge header" "game started" "frame 420: START" "back to game selector" \
        "Cartridge header" "game started" "frame 780: MENU" "back to game selector" "frame 820: MENU"
    check "$label: R1 toggles the speaker filter" in_order "$dir/log.txt" "frame 700: R1" "speaker filter"
    check "$label: logs periodic stats" grep -q "stats: .* fps, frame work avg" "$dir/log.txt"
    check "$label: RIGHT changed the selected game" \
        sh -c "! grep -A1 'Cartridge header' $dir/log.txt | head -2 | grep -q 'Asteroids'"
    check "$label: no Lua errors" sh -c "! grep -q 'Lua error' $dir/log.txt"
    for snap in 1-selector 2-next-cover 3-game 4-selector-after-start 5-second-game; do
        check "$label: screenshot $snap (dark gray border, drawn game area)" \
            in_toolchain "python3 tests/tools.py screen $dir/$snap.bmp $GAME_AREA $BORDER"
        in_toolchain "python3 tests/tools.py png $dir/$snap.bmp $dir/$snap.png" >/dev/null 2>&1
    done
    check "$label: audio output has signal, L/R identical" \
        in_toolchain "python3 tests/tools.py audio $dir/audio.raw $rate 2"
    # loose: the session includes game switches (and, emulated, underruns) whose clicks are broadband
    in_analysis "python tests/audio_images.py $dir/audio.raw $rate 2 55" > "$dir/images.txt" 2>&1
    images_ok=$?
    check "$label: little energy above 11 kHz ($(grep -o '[0-9.]* dB below' "$dir/images.txt"), need 55)" \
        test "$images_ok" -eq 0
    rm -f "$dir/audio.raw"
}

echo "== session on x86 (desktop defaults)"
run_session x86 build/host-test/tinybit in_toolchain 44100
elapsed=$(sed -n 's/^elapsed=//p' "$OUT/x86/log.txt")
# 820 frames at ~60 fps (13.7 s), paced by the audio device
check "x86: audio-clocked pacing (820 frames in ${elapsed:-?} s)" test "${elapsed:-0}" -ge 12 -a "${elapsed:-0}" -le 16

echo "== session on ARM (emulated armv7, glibc 2.28, device defaults)"
run_session arm build/miyoo-test/tinybit in_arm 48000
check "arm: speaker filter on by default, R1 turns it off" in_order "$OUT/arm/log.txt" \
    "speaker filter on)" "frame 700: R1" "speaker filter off"
# x86 has no speaker filter by default, so its indicator corner stays dark;
# compare the frames before R1 (the ARM one has the indicator lit, top-left)
check "arm: picture is turned 180 degrees" \
    in_toolchain "python3 tests/tools.py rot180 $OUT/arm/2-next-cover.bmp $OUT/x86/2-next-cover.bmp 24"
rm -f "$OUT"/x86/*.bmp "$OUT"/arm/*.bmp

# image_capture <label> <binary> <runner> <rate> <slowdown>: 10 s of Flappy Bird
# (strong high harmonics, worst case for resampler images) without state
# changes; <slowdown> makes the fake device play slower so emulation can keep up.
image_capture() {
    label=$1; bin=$2; runner=$3; rate=$4; slow=$5; file=$OUT/$label-flappy.raw
    presses=$(seq 30 40 570 | sed 's/$/:A/' | tr '\n' ';')
    $runner "SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=$file \
        SDL_DISKAUDIODELAY=$((1024 * 1000 * slow / rate)) TINYBIT_TEST_SCRIPT='${presses}600:QUIT' \
        timeout 600 $bin $FIXTURES/Flappy_Bird.tb.png" > "$OUT/$label-flappy.txt" 2>&1
    in_analysis "python tests/audio_images.py $file $rate 2 70" > "$OUT/$label-flappy-images.txt" 2>&1
    images_ok=$?
    check "$label: resampler images in game audio ($(grep -o '[0-9.]* dB below' "$OUT/$label-flappy-images.txt"), need 70)" \
        test "$images_ok" -eq 0
    check "$label: no underruns during the capture" grep -q "audio underruns: 0" "$OUT/$label-flappy.txt"
    rm -f "$file"
}

echo "== resampler quality on game audio"
image_capture x86 build/host-test/tinybit in_toolchain 44100 1
image_capture arm build/miyoo-test/tinybit in_arm 48000 2

echo "== game launched from Onion's list (x86)"
dir=$OUT/from-list && mkdir -p "$dir"
in_toolchain "SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy TINYBIT_GAMES_DIR=$FIXTURES \
    TINYBIT_TEST_SCRIPT='60:START;300:A;400:MENU;440:MENU' \
    timeout 120 build/host-test/tinybit $FIXTURES/Flappy_Bird.tb.png" > "$dir/log.txt" 2>&1
check "START -> launcher, then MENU in a game returns to the launcher" in_order "$dir/log.txt" \
    "loading $FIXTURES/Flappy_Bird.tb.png" "frame 60: START" "back to game selector" \
    "game started" "frame 400: MENU" "back to game selector" "frame 440: MENU"

echo "== every cartridge on ARM"
for cart in "$FIXTURES"/*.tb.png; do
    name=$(basename "$cart")
    in_arm "SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy TINYBIT_TEST_SCRIPT='300:QUIT' \
        build/miyoo-test/tinybit $cart; echo exit=\$?" > "$OUT/cart-$name.txt" 2>&1
    check "$name: loads, runs 300 frames, no Lua errors" sh -c \
        "grep -q 'Cartridge header' '$OUT/cart-$name.txt' && grep -q 'exit=0' '$OUT/cart-$name.txt' \
         && ! grep -q 'Lua error' '$OUT/cart-$name.txt'"
done

echo "== Onion layout (release binary, dist/ at /mnt/SDCARD)"
rm -rf build/test-sd && cp -r dist build/test-sd
sd="-v $PWD/build/test-sd:/mnt/SDCARD"
drivers="SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy"

in_arm "$drivers /mnt/SDCARD/App/TinyBit/launch.sh & sleep 10; pkill -TERM -x tinybit; wait \$!; echo exit=\$?" "$sd" \
    > "$OUT/onion-app.txt" 2>&1
cp build/test-sd/App/TinyBit/tinybit.log "$OUT/onion-app.log" 2>/dev/null
check "App: launch.sh exits cleanly on SIGTERM" grep -q "exit=0" "$OUT/onion-app.txt"
check "App: selector reads /mnt/SDCARD/Roms/TINYBIT" \
    grep -q "$GAME_COUNT game(s) in /mnt/SDCARD/Roms/TINYBIT" "$OUT/onion-app.log"
check "App: shutdown ran" grep -q "audio underruns" "$OUT/onion-app.log"

in_arm "$drivers /mnt/SDCARD/Emu/TINYBIT/launch.sh /mnt/SDCARD/Roms/TINYBIT/Flappy_Bird.tb.png & sleep 10; pkill -TERM -x tinybit; wait \$!; echo exit=\$?" "$sd" \
    > "$OUT/onion-emu.txt" 2>&1
cp build/test-sd/App/TinyBit/tinybit.log "$OUT/onion-emu.log" 2>/dev/null
check "Emu: launch.sh exits cleanly on SIGTERM" grep -q "exit=0" "$OUT/onion-emu.txt"
check "Emu: loads the cartridge passed by Onion" in_order "$OUT/onion-emu.log" \
    "loading /mnt/SDCARD/Roms/TINYBIT/Flappy_Bird.tb.png" "Cartridge header" "audio underruns"
check "Emu: no Lua errors" sh -c "! grep -q 'Lua error' $OUT/onion-emu.log"

echo "== bad input (release binary on ARM)"
mkdir -p "$OUT/bad/empty"
head -c 5000 /dev/urandom > "$OUT/bad/corrupt.tb.png"
# cut halfway: past the header (so the CRC check is what catches it), short of the script
size=$(wc -c < "$FIXTURES/Flappy_Bird.tb.png")
head -c $((size / 2)) "$FIXTURES/Flappy_Bird.tb.png" > "$OUT/bad/truncated.tb.png"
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
