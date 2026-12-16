#ifdef TINYBIT_TEST

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tinybit/tinybit.h"
#include "test_hooks.h"

#define MAX_STEPS 64
#define HOLD_FRAMES 3

enum StepKind { STEP_BUTTON, STEP_MENU, STEP_START, STEP_R1, STEP_QUIT, STEP_SNAP };

struct Step {
    unsigned long frame;
    enum StepKind kind;
    int button;
    char path[256];
};

static struct Step steps[MAX_STEPS];
static int step_count;
static FILE* engine_audio_dump;

static const struct { const char* name; int button; } button_names[] = {
    {"A", TB_BUTTON_A}, {"B", TB_BUTTON_B}, {"UP", TB_BUTTON_UP}, {"DOWN", TB_BUTTON_DOWN},
    {"LEFT", TB_BUTTON_LEFT}, {"RIGHT", TB_BUTTON_RIGHT}, {"SELECT", TB_BUTTON_SELECT},
};

void test_hooks_init(void) {
    const char* dump = getenv("TINYBIT_DUMP_ENGINE_AUDIO");
    if (dump && *dump) {
        engine_audio_dump = fopen(dump, "wb");
    }

    const char* env = getenv("TINYBIT_TEST_SCRIPT");
    if (!env) {
        return;
    }

    char* script = strdup(env);
    for (char* tok = strtok(script, ";"); tok && step_count < MAX_STEPS; tok = strtok(NULL, ";")) {
        char* colon = strchr(tok, ':');
        if (!colon) {
            continue;
        }
        *colon = '\0';
        struct Step* s = &steps[step_count];
        memset(s, 0, sizeof(*s));
        s->frame = strtoul(tok, NULL, 10);
        const char* action = colon + 1;

        if (strcmp(action, "MENU") == 0) {
            s->kind = STEP_MENU;
        } else if (strcmp(action, "START") == 0) {
            s->kind = STEP_START;
        } else if (strcmp(action, "R1") == 0) {
            s->kind = STEP_R1;
        } else if (strcmp(action, "QUIT") == 0) {
            s->kind = STEP_QUIT;
        } else if (strncmp(action, "SNAP=", 5) == 0) {
            s->kind = STEP_SNAP;
            snprintf(s->path, sizeof(s->path), "%s", action + 5);
        } else {
            s->kind = STEP_BUTTON;
            s->button = -1;
            for (size_t i = 0; i < sizeof(button_names) / sizeof(button_names[0]); i++) {
                if (strcmp(action, button_names[i].name) == 0) {
                    s->button = button_names[i].button;
                }
            }
            if (s->button < 0) {
                fprintf(stderr, "[test] unknown action '%s'\n", action);
                continue;
            }
        }
        step_count++;
    }
    free(script);
    printf("[test] %d scripted step(s)\n", step_count);
}

void test_hooks_input(unsigned long frame, uint8_t* buttons, bool* menu, bool* restart,
                      bool* filter_toggle, bool* quit) {
    for (int i = 0; i < step_count; i++) {
        const struct Step* s = &steps[i];
        if (s->kind == STEP_BUTTON && frame >= s->frame && frame < s->frame + HOLD_FRAMES) {
            buttons[s->button] = 1;
        } else if (s->kind == STEP_MENU && frame == s->frame) {
            printf("[test] frame %lu: MENU\n", frame);
            *menu = true;
        } else if (s->kind == STEP_START && frame == s->frame) {
            printf("[test] frame %lu: START\n", frame);
            *restart = true;
        } else if (s->kind == STEP_R1 && frame == s->frame) {
            printf("[test] frame %lu: R1\n", frame);
            *filter_toggle = true;
        } else if (s->kind == STEP_QUIT && frame == s->frame) {
            printf("[test] frame %lu: QUIT\n", frame);
            *quit = true;
        }
    }
}

void test_hooks_engine_audio(const int16_t* samples, int count) {
    if (engine_audio_dump) {
        fwrite(samples, sizeof(int16_t), (size_t)count, engine_audio_dump);
        fflush(engine_audio_dump);
    }
}

void test_hooks_after_frame(unsigned long frame, SDL_Surface* screen) {
    for (int i = 0; i < step_count; i++) {
        const struct Step* s = &steps[i];
        if (s->kind == STEP_SNAP && frame == s->frame) {
            if (SDL_SaveBMP(screen, s->path) == 0) {
                printf("[test] frame %lu: saved %s\n", frame, s->path);
            } else {
                fprintf(stderr, "[test] SDL_SaveBMP failed: %s\n", SDL_GetError());
            }
        }
    }
}

#endif
