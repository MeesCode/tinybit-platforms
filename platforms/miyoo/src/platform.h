#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdbool.h>
#include "tinybit/tinybit.h"

extern struct TinyBitMemory tb_mem;

bool platform_init(void);
void platform_shutdown(void);

// Runs frames until the user quits. With launched_with_game (a cartridge
// passed on the command line, e.g. from Onion's game list) MENU exits to
// Onion; otherwise MENU in a game returns to the TinyBit game selector and
// MENU in the selector exits.
void platform_run(bool launched_with_game);

// Called by the games module whenever the engine asks for a cartridge.
void platform_note_gameload(void);

// Engine callbacks
void platform_poll_input(void);
void platform_render(void);
void platform_queue_audio(void);
int  platform_ticks_ms(void);

#endif
