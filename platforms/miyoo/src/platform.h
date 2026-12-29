#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdbool.h>
#include "tinybit/tinybit.h"

extern struct TinyBitMemory tb_mem;

bool platform_init(void);
void platform_shutdown(void);

// Runs frames until the user quits. START always restarts the engine into
// the TinyBit game selector. MENU in a game started from the selector returns
// to the selector, otherwise it quits (on Onion, MENU usually closes the app
// before it reaches us). started_with_game: a cartridge was passed on the
// command line, e.g. from Onion's game list.
void platform_run(bool started_with_game);

// Called by the games module whenever the engine asks for a cartridge.
void platform_note_gameload(void);

// Engine callbacks
void platform_poll_input(void);
void platform_render(void);
void platform_queue_audio(void);
int  platform_ticks_ms(void);

#endif
