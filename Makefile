# Build any TinyBit platform from the repo root.
#
#   make sdl      native SDL2 build (needs SDL2 + SDL2_image)  -> platforms/sdl/build/tinybit
#   make run      build and start the SDL game selector
#   make wasm     wasm engine, in Docker                       -> platforms/wasm/editor/public/tinybit_wasm.wasm
#   make editor   wasm engine + browser editor dev server      -> http://localhost:5173
#   make pico     RP2350 (pico2) firmware, in Docker           -> platforms/pico/build-docker/tinybit.uf2
#   make miyoo    Miyoo Mini+ binary + SD card layout, Docker  -> platforms/miyoo/dist/
#   make all      sdl, wasm, pico and miyoo
#   make test     editor unit tests + Miyoo end-to-end suite
#
# Every platform compiles the engine in lib/ and uses the cartridges in games/.

.PHONY: all submodules sdl run wasm editor pico miyoo test clean

all: sdl wasm pico miyoo

# Only when not checked out yet: a plain `git submodule update` would move lib/
# and games/ off their branch back to the recorded commit, hiding newer commits.
submodules:
	@[ -f lib/ABC-parser/abc_parser.c ] && [ -f games/README.md ] || git submodule update --init --recursive

sdl: submodules
	cmake -S platforms/sdl -B platforms/sdl/build -DCMAKE_BUILD_TYPE=Release
	cmake --build platforms/sdl/build -j

run: sdl
	cd platforms/sdl/build && ./tinybit

# --platform: build.rs downloads the x86_64 Linux wasi-sdk
wasm: submodules
	docker build --platform linux/amd64 --target wasm-builder -f platforms/wasm/Dockerfile -t tinybit-wasm-builder .
	id=$$(docker create --platform linux/amd64 tinybit-wasm-builder) && \
		docker cp $$id:/build/platforms/wasm/target/wasm32-wasip1/release/tinybit_wasm.wasm platforms/wasm/editor/public/tinybit_wasm.wasm; \
		status=$$?; docker rm -f $$id >/dev/null; exit $$status

editor: wasm
	cd platforms/wasm/editor && { [ -d node_modules ] || npm ci; } && npm run dev

pico: submodules
	platforms/pico/scripts/build.sh

miyoo: submodules
	platforms/miyoo/scripts/build.sh

test: submodules
	cd platforms/wasm/editor && { [ -d node_modules ] || npm ci; } && npx vitest run
	platforms/miyoo/scripts/test.sh

clean:
	rm -rf platforms/sdl/build platforms/pico/build-docker platforms/miyoo/build platforms/miyoo/dist
