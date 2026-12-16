# TinyBit for Miyoo Mini / Mini+ (Onion OS)
#
#   make                 cross-compile build/miyoo/tinybit (inside the toolchain image)
#   make host TEST=1     x86 build with test hooks, for automated runs in Docker
#   make test            resampler unit tests (host)
#   make dist            SD card layout in dist/ (optionally GAMES=<dir with .tb.png>)
#
# Use scripts/build.sh and scripts/test.sh to run these inside the
# aemiii91/miyoomini-toolchain Docker image.

PLATFORM ?= miyoo
TEST     ?= 0

ENGINE := src/tinybit

ENGINE_SRC := \
	$(ENGINE)/tinybit.c $(ENGINE)/lua_pool.c $(ENGINE)/cartridge.c \
	$(ENGINE)/graphics.c $(ENGINE)/font.c $(ENGINE)/input.c $(ENGINE)/audio.c \
	$(ENGINE)/memory.c $(ENGINE)/lua_functions.c \
	$(ENGINE)/pngle/pngle.c $(ENGINE)/pngle/miniz.c \
	$(ENGINE)/ABC-parser/abc_parser.c \
	$(wildcard $(ENGINE)/lua/*.c)

APP_SRC := src/main.c src/platform.c src/games.c src/resampler.c src/highpass.c src/test_hooks.c

INCLUDES := -Isrc -I$(ENGINE) -I$(ENGINE)/lua -I$(ENGINE)/pngle -I$(ENGINE)/ABC-parser
DEFINES  := -D_FILE_OFFSET_BITS=64 -DPNGLE_STATIC_ALLOC -DPNGLE_NO_GAMMA_CORRECTION -DMINIZ_NO_MALLOC

ifeq ($(PLATFORM),miyoo)
  CROSS_COMPILE ?= /opt/miyoomini-toolchain/bin/arm-linux-gnueabihf-
  CC      := $(CROSS_COMPILE)gcc
  STRIP   := $(CROSS_COMPILE)strip
  ARCH    := -marm -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard
  SDL_LIB := -lSDL
  # panel is mounted upside down; MI_AO always runs at 48 kHz (see platform.c)
  DEFINES += -DTINYBIT_DEFAULT_ROTATE180=1 -DTINYBIT_DEFAULT_AUDIO_RATE=48000
  # small built-in speaker: keep bass it cannot reproduce out of it (R1 toggles)
  DEFINES += -DTINYBIT_DEFAULT_HIGHPASS_HZ=200
else ifeq ($(PLATFORM),host)
  CC      ?= gcc
  STRIP   := strip
  ARCH    :=
  # Debian ships the runtime .so without the -dev symlink in the toolchain image
  SDL_LIB := $(if $(wildcard /usr/lib/x86_64-linux-gnu/libSDL.so),-lSDL,-l:libSDL-1.2.so.0)
else
  $(error PLATFORM must be miyoo or host)
endif

ifeq ($(TEST),1)
  DEFINES += -DTINYBIT_TEST
  VARIANT := $(PLATFORM)-test
else
  VARIANT := $(PLATFORM)
endif

BUILD := build/$(VARIANT)
BIN   := $(BUILD)/tinybit

CFLAGS_COMMON := -std=gnu99 -O2 $(ARCH) $(INCLUDES) $(DEFINES) -MMD -MP
APP_CFLAGS    := $(CFLAGS_COMMON) -Wall -Wextra
ENGINE_CFLAGS := $(CFLAGS_COMMON) -w
LDLIBS        := $(SDL_LIB) -lm -lpthread

APP_OBJ    := $(APP_SRC:%.c=$(BUILD)/%.o)
ENGINE_OBJ := $(ENGINE_SRC:%.c=$(BUILD)/%.o)

.PHONY: all host test dist clean

all: $(BIN)

host:
	$(MAKE) PLATFORM=host TEST=$(TEST)

$(BIN): $(APP_OBJ) $(ENGINE_OBJ)
	$(CC) $(ARCH) $^ -o $@ $(LDLIBS)
ifneq ($(TEST),1)
	$(STRIP) $@
endif

$(BUILD)/src/tinybit/%.o: src/tinybit/%.c
	@mkdir -p $(dir $@)
	$(CC) $(ENGINE_CFLAGS) -c $< -o $@

$(BUILD)/src/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(APP_CFLAGS) -c $< -o $@

# --- unit tests (always host) ---
build/tests/test_resampler: tests/test_resampler.c src/resampler.c src/resampler.h
	@mkdir -p $(dir $@)
	gcc -std=gnu99 -O2 -Wall -Wextra -Isrc tests/test_resampler.c src/resampler.c -o $@ -lm

build/tests/test_highpass: tests/test_highpass.c src/highpass.c src/highpass.h
	@mkdir -p $(dir $@)
	gcc -std=gnu99 -O2 -Wall -Wextra -Isrc tests/test_highpass.c src/highpass.c -o $@ -lm

test: build/tests/test_resampler build/tests/test_highpass
	build/tests/test_resampler
	build/tests/test_highpass

# --- SD card layout ---
dist: $(BIN)
	rm -rf dist
	mkdir -p dist/App/TinyBit dist/Emu/TINYBIT dist/Roms/TINYBIT
	cp $(BIN) dist/App/TinyBit/tinybit
	cp package/App/TinyBit/* dist/App/TinyBit/
	cp package/Emu/TINYBIT/* dist/Emu/TINYBIT/
	chmod +x dist/App/TinyBit/tinybit dist/App/TinyBit/launch.sh dist/Emu/TINYBIT/launch.sh
	$(if $(GAMES),cp $(GAMES)/*.tb.png dist/Roms/TINYBIT/)

clean:
	rm -rf build dist

-include $(APP_OBJ:.o=.d) $(ENGINE_OBJ:.o=.d)
