# CLAUDE.md

tinybit-platforms: the TinyBit engine (as a submodule), the games and every
platform. See README.md for
the layout and build commands; each `platforms/*/` folder has its own
CLAUDE.md or README with platform details.

- `lib/` (engine) and `games/` (cartridges) are shared: every platform compiles
  `lib/` directly and reads `games/`. Never copy them into a platform folder.
  After an engine change, build all platforms (`make all`).
- `lib/` (MeesCode/tinybit-lib, with its own submodule `lib/ABC-parser`) and
  `games/` (MeesCode/tinybit-games) are submodules on branch `main`. Changes
  are committed inside them and then get a pointer-bump commit here. Before
  committing in a submodule, make sure it is on `main`, not a detached HEAD.
  Don't run a plain `git submodule update` while one has newer commits: it
  detaches it back to the recorded commit.
- Many files in `lib/` use CRLF line endings; keep each file's style.
- Builds: `make sdl` (native CMake), `make wasm` / `make pico` / `make miyoo`
  (Docker), `make editor` (wasm + Vite dev server), `make test`.
- Commit or push only when asked. Branch: `main`.
