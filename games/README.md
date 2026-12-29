# TinyBit games

Just the games: TinyBit cartridges (`.tb.png`) shared by the TinyBit front ends
on multiple platforms. There is no code in this repository.

Each cartridge is a PNG that contains the game's script, spritesheet and cover.
Open one in the [TinyBit editor](https://github.com/MeesCode/tinybit-wasm) to
see or change it. The engine is [tinybit-lib](https://github.com/MeesCode/tinybit-lib).

| Cartridge | |
| --- | --- |
| `Asteroids.tb.png` | Asteroids |
| `Dino_Game.tb.png` | Dino Game |
| `Flappy_Bird.tb.png` | Flappy Bird |
| `Minesweeper.tb.png` | Minesweeper |
| `Qix.tb.png` | Qix |
| `Rocket_Ship.tb.png` | Rocket Ship |
| `Snake.tb.png` | Snake |
| `Tetris.tb.png` | Tetris |

Every platform in this repo uses this folder: the SDL build copies it next to
its binary, the browser editor's gallery and the Miyoo SD card layout bundle
it, and the Pico reads games from its SD card. To add a game, drop the
`.tb.png` here and add a row to the table above.
