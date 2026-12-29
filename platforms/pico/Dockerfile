# Toolchain image for building the RP2350 (pico2) firmware without installing
# the Pico SDK locally. Used by scripts/build.sh.
FROM debian:bookworm-slim

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        cmake make gcc g++ python3 git ca-certificates \
        gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib \
    && rm -rf /var/lib/apt/lists/*

# Same SDK version as CMakeLists.txt (sdkVersion). Only tinyusb is needed
# (USB stdio), so skip the other large SDK submodules.
RUN git clone --depth 1 --branch 2.2.0 https://github.com/raspberrypi/pico-sdk.git /opt/pico-sdk \
    && git -C /opt/pico-sdk submodule update --init --depth 1 lib/tinyusb
ENV PICO_SDK_PATH=/opt/pico-sdk

# picotool (needed for the .uf2) is fetched and built by the SDK on first
# configure; build it once here so later builds don't need the network.
RUN git clone --depth 1 --branch 2.2.0-a4 https://github.com/raspberrypi/picotool.git /tmp/picotool \
    && cmake -S /tmp/picotool -B /tmp/picotool/build -DPICOTOOL_NO_LIBUSB=1 -DPICOTOOL_FLAT_INSTALL=1 \
        -DCMAKE_INSTALL_PREFIX=/opt/picotool >/dev/null \
    && cmake --build /tmp/picotool/build -j"$(nproc)" --target install >/dev/null \
    && rm -rf /tmp/picotool
ENV picotool_DIR=/opt/picotool/picotool
