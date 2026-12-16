#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "tinybit/tinybit.h"
#include "games.h"
#include "platform.h"

#define MAX_GAMES 512

static char games_dir[512] = "./games";
static char* game_names[MAX_GAMES];
static int game_count = 0;

void games_set_dir(const char* dir) {
    if (dir && *dir) {
        snprintf(games_dir, sizeof(games_dir), "%s", dir);
    }
}

bool games_is_cartridge(const char* name) {
    size_t len = strlen(name);
    // Skip dotfiles, which includes macOS "._foo.tb.png" metadata on FAT cards.
    return name[0] != '.' && len > 7 && strcasecmp(name + len - 7, ".tb.png") == 0;
}

static int compare_names(const void* a, const void* b) {
    return strcasecmp(*(char* const*)a, *(char* const*)b);
}

// readdir order on FAT is arbitrary, so the list is sorted to keep indexes
// stable between gamecount() and gameload(index).
static void scan_games(void) {
    for (int i = 0; i < game_count; i++) {
        free(game_names[i]);
    }
    game_count = 0;

    DIR* dir = opendir(games_dir);
    if (!dir) {
        fprintf(stderr, "[tinybit-miyoo] cannot open games dir '%s'\n", games_dir);
        return;
    }

    struct dirent* entry;
    errno = 0;
    while ((entry = readdir(dir)) != NULL && game_count < MAX_GAMES) {
        if (games_is_cartridge(entry->d_name)) {
            game_names[game_count++] = strdup(entry->d_name);
        }
        errno = 0;
    }
    if (errno != 0) {
        fprintf(stderr, "[tinybit-miyoo] reading '%s' failed: %s\n", games_dir, strerror(errno));
    }
    closedir(dir);

    qsort(game_names, game_count, sizeof(char*), compare_names);
    printf("[tinybit-miyoo] %d game(s) in %s\n", game_count, games_dir);
}

int count_games(void) {
    scan_games();
    return game_count;
}

void load_game_by_index(int index) {
    if (game_count == 0) {
        scan_games();
    }
    if (index < 0 || index >= game_count) {
        fprintf(stderr, "[tinybit-miyoo] game index %d out of range (%d games)\n", index, game_count);
        return;
    }

    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", games_dir, game_names[index]);
    platform_note_gameload();
    load_game(path);
}

static uint32_t crc32_ieee(const uint8_t* data, size_t len) {
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int k = 0; k < 8; k++) {
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

static uint32_t read_u32_le(const uint8_t* p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

// The engine accepts any bytes it is fed; a file that isn't a cartridge (or is
// cut short) just leaves the previous script in memory. The header written to
// tb_mem.header carries the script size and CRC-32, so check those here.
bool games_verify_loaded(void) {
    uint32_t size = read_u32_le(&tb_mem.header[4]);
    uint32_t expected = read_u32_le(&tb_mem.header[8]);

    if (size == 0 || size > TB_MEM_SCRIPT_SIZE) {
        fprintf(stderr, "[tinybit-miyoo] not a TinyBit cartridge (script size %u)\n", size);
        return false;
    }
    uint32_t actual = crc32_ieee(tb_mem.script, size);
    if (actual != expected) {
        fprintf(stderr, "[tinybit-miyoo] cartridge checksum mismatch (0x%08x, expected 0x%08x)\n",
                actual, expected);
        return false;
    }
    return true;
}

bool load_game(const char* path) {
    // Stale header bytes from an earlier cartridge must not validate this one.
    memset(tb_mem.header, 0, sizeof(tb_mem.header));

    FILE* fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "[tinybit-miyoo] cannot open cartridge '%s'\n", path);
        return false;
    }

    uint8_t buffer[256]; // same chunk size as the desktop and wasm front ends
    size_t n;
    bool ok = true;
    while ((n = fread(buffer, 1, sizeof(buffer), fp)) > 0) {
        if (!tinybit_feed_cartridge(buffer, n)) {
            fprintf(stderr, "[tinybit-miyoo] invalid cartridge '%s'\n", path);
            ok = false;
            break;
        }
    }
    fclose(fp);
    return ok;
}
