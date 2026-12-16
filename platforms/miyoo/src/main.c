// TinyBit front end for the Miyoo Mini+ (Onion OS).
//
//   tinybit                 game selector over the games directory
//   tinybit <game.tb.png>   run one cartridge (used by Onion's game list)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tinybit/tinybit.h"
#include "platform.h"
#include "games.h"

struct TinyBitMemory tb_mem;

static void log_message(const char* message) {
    fputs(message, stdout);
    fflush(stdout);
}

static void log_lua_error(const char* message, const char* traceback) {
    fprintf(stderr, "[TinyBit] Lua error: %s\n", message);
    if (traceback) {
        fprintf(stderr, "%s\n", traceback);
    }
}

int main(int argc, char* argv[]) {
    // Onion collects stdout/stderr into a log file; keep them unbuffered enough
    // that a crash still leaves useful output behind.
    setvbuf(stdout, NULL, _IOLBF, 0);

    if (argc > 2 || (argc == 2 && argv[1][0] == '-')) {
        fprintf(stderr, "usage: %s [game.tb.png]\n", argv[0]);
        return 1;
    }

    games_set_dir(getenv("TINYBIT_GAMES_DIR"));

    tinybit_log_cb(log_message);
    tinybit_error_cb(log_lua_error);
    tinybit_gamecount_cb(count_games);
    tinybit_gameload_cb(load_game_by_index);
    tinybit_render_cb(platform_render);
    tinybit_poll_input_cb(platform_poll_input);
    tinybit_get_ticks_ms_cb(platform_ticks_ms);
    tinybit_audio_queue_cb(platform_queue_audio);

    if (!platform_init()) {
        return 1;
    }

    tinybit_init(&tb_mem);

    bool launched_with_game = (argc == 2);
    if (launched_with_game) {
        printf("[tinybit-miyoo] loading %s\n", argv[1]);
        if (!load_game(argv[1]) || !games_verify_loaded()) {
            platform_shutdown();
            return 1;
        }
    }

    tinybit_start();
    platform_run(launched_with_game);

    tinybit_stop();
    platform_shutdown();
    return 0;
}
