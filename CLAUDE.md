# CLAUDE.md

TinyBit monorepo: the engine, the games and every platform. See README.md for
the layout and build commands; each `platforms/*/` folder has its own
CLAUDE.md or README with platform details.

- `lib/` (engine) and `games/` (cartridges) are shared: every platform compiles
  `lib/` directly and reads `games/`. Never copy them into a platform folder.
  After an engine change, build all platforms (`make all`).
- The only submodule is `lib/ABC-parser`.
- Many files in `lib/` use CRLF line endings; keep each file's style.
- Builds: `make sdl` (native CMake), `make wasm` / `make pico` / `make miyoo`
  (Docker), `make editor` (wasm + Vite dev server), `make test`.
- Commit or push only when asked. Branch: `main`.
