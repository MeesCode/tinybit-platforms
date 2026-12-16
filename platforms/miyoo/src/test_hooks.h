#ifndef TEST_HOOKS_H
#define TEST_HOOKS_H

// Scripted input and screenshots for automated runs. Only compiled into the
// test build (-DTINYBIT_TEST); the device binary contains none of this.
//
// TINYBIT_TEST_SCRIPT is a ';'-separated list of "<frame>:<action>":
//   A B UP DOWN LEFT RIGHT SELECT        hold that button for 3 frames
//   START                                press START once (restart to launcher)
//   R1                                   press R1 once (toggle speaker filter)
//   MENU                                 press the MENU key once
//   QUIT                                 quit
//   SNAP=<path.bmp>                      save the 640x480 screen
//
// TINYBIT_DUMP_ENGINE_AUDIO=<file> writes the engine's raw 22000 Hz mono s16
// output (before resampling) for analysis.

#ifdef TINYBIT_TEST
#include <SDL/SDL.h>
#include <stdbool.h>
#include <stdint.h>

void test_hooks_init(void);
void test_hooks_input(unsigned long frame, uint8_t* buttons, bool* menu, bool* restart,
                      bool* filter_toggle, bool* quit);
void test_hooks_after_frame(unsigned long frame, SDL_Surface* screen);
void test_hooks_engine_audio(const int16_t* samples, int count);
#endif

#endif
