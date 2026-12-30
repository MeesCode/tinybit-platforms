# tinybit-platforms

TinyBit is a small virtual console: 128×128 pixels, Lua scripting, ABC music,
and games stored as `.tb.png` cartridges. This repository holds the engine, the
games and every platform it runs on.

```
lib/              the C engine, a git submodule (tinybit-lib)
  ABC-parser/     ABC music parser, a submodule of the lib
games/            the cartridges, a git submodule (tinybit-games)
platforms/
  sdl/            desktop: Linux, macOS, Windows (SDL2)
  wasm/           browser: wasm engine + Lua/spritesheet editor (React)
  pico/           handheld: RP2350 / Raspberry Pi Pico 2
  miyoo/          Miyoo Mini / Mini+ on Onion OS (SDL 1.2)
```

Every platform compiles `lib/` directly and takes its games from `games/`, so a
change to the engine or a new cartridge reaches all of them at once. Nothing is
copied between platforms.

`lib/` and `games/` are the [tinybit-lib](https://github.com/MeesCode/tinybit-lib)
and [tinybit-games](https://github.com/MeesCode/tinybit-games) repos as
submodules, both tracking `main`. To change either, commit inside the folder
(check `git -C lib status` says `On branch main`), push it, then commit the
new pointer here. `git submodule update --remote lib games` pulls the latest.

## Building

```sh
git submodule update --init --recursive   # lib/ (with ABC-parser) and games/
make sdl        # or: make run, to start the game selector
make editor     # browser editor at http://localhost:5173
make pico       # platforms/pico/build-docker/tinybit.uf2
make miyoo      # platforms/miyoo/dist/, copy to the SD card root
```

| Platform | Needs | Output |
|---|---|---|
| SDL | CMake, SDL2, SDL2_image (`brew install sdl2 sdl2_image` / `apt install libsdl2-dev libsdl2-image-dev`) | `platforms/sdl/build/tinybit` |
| wasm | Docker; Node for the editor | `platforms/wasm/editor/public/tinybit_wasm.wasm` |
| Pico | Docker, or the Pico SDK (e.g. the Pico VS Code extension) for a native build | `platforms/pico/build-docker/tinybit.uf2` |
| Miyoo | Docker | `platforms/miyoo/dist/` |

`make all` builds the four, `make test` runs the editor unit tests and the
Miyoo end-to-end suite. Each platform's README has the details.

## Adding a game

Put the `.tb.png` in `games/`, add a row to `games/README.md`, commit and
push that in `games/`, then commit the new `games` pointer here. The SDL build
copies the folder next to its binary, the editor's gallery and the Miyoo
SD card layout pick it up on the next build, and the Pico reads games from its
SD card.

## History

The repo was assembled from tinybit-lib, tinybit-games, tinybit-sdl,
tinybit-wasm, tinybit-pico and tinybit-miyoo; each one's history is kept under
its new folder (`git log -- platforms/sdl`).
