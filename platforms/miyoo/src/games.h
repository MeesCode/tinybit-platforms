#ifndef GAMES_H
#define GAMES_H

#include <stdbool.h>

// Directory scanned for *.tb.png cartridges. Taken from TINYBIT_GAMES_DIR,
// falling back to ./games.
void games_set_dir(const char* dir);

// Engine callbacks (tinybit_gamecount_cb / tinybit_gameload_cb).
int count_games(void);
void load_game_by_index(int index);

// Streams a cartridge file into the engine. Returns false on any error.
bool load_game(const char* path);

// After a game load: checks the script in memory against the cartridge
// header's size and CRC-32. Logs the reason and returns false if it fails.
bool games_verify_loaded(void);

// True if `name` ends in .tb.png and is not a hidden/AppleDouble file.
bool games_is_cartridge(const char* name);

#endif
