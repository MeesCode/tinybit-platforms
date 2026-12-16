// SDL 1.2 platform layer for the Miyoo Mini / Mini+ running Onion OS.
//
// Video: the 128x128 display is scaled nearest-neighbour into a 640x480 software
//        surface, which is blitted to the video surface and flipped, the same
//        way Onion's own SDL apps present frames.
// Audio: the engine's 22000 Hz mono frames are resampled to the rate the
//        device opened with and fed to the SDL callback through a ring buffer.
//        A high-pass filter keeps bass the small speaker cannot play out of
//        it (R1 toggles it).
// Pacing: the main loop is clocked by audio (it waits while the ring buffer
//        is full), falling back to a timer when there is no audio device.

#include <SDL/SDL.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "tinybit/tinybit.h"
#include "platform.h"
#include "games.h"
#include "highpass.h"
#include "resampler.h"
#include "test_hooks.h"

#define SCREEN_W 640
#define SCREEN_H 480

// Miyoo Mini buttons as they arrive through SDL 1.2 (same as Onion's keymap.h).
#define KEY_UP     SDLK_UP
#define KEY_DOWN   SDLK_DOWN
#define KEY_LEFT   SDLK_LEFT
#define KEY_RIGHT  SDLK_RIGHT
#define KEY_A      SDLK_SPACE
#define KEY_B      SDLK_LCTRL
#define KEY_START  SDLK_RETURN
#define KEY_SELECT SDLK_RCTRL
#define KEY_MENU   SDLK_ESCAPE
#define KEY_R1     SDLK_t      // not a TinyBit button: toggles the speaker filter

// Device defaults (set by the Makefile for PLATFORM=miyoo):
// - the Mini's panel is mounted upside down and Onion's SDL does not rotate
// - MI_AO runs at 48000 Hz whatever SDL reports, so ask for exactly that
#ifndef TINYBIT_DEFAULT_ROTATE180
#define TINYBIT_DEFAULT_ROTATE180 0
#endif
#ifndef TINYBIT_DEFAULT_AUDIO_RATE
#define TINYBIT_DEFAULT_AUDIO_RATE 44100
#endif
// - high-pass cutoff for the built-in speaker, 0 = off
#ifndef TINYBIT_DEFAULT_HIGHPASS_HZ
#define TINYBIT_DEFAULT_HIGHPASS_HZ 0
#endif

#define DEFAULT_BORDER_COLOR 0x282828  // dark gray around the game area
#define SPEAKER_FILTER_HZ 200          // used when R1 turns the filter on and none is configured
#define STATS_EVERY_FRAMES 600         // ~10 s

// 1024 frames (~21 ms at 48 kHz): the Onion SDL dsp driver sizes the device
// buffer from this; 512 left only 2 x 1024 bytes (~11 ms) of slack.
#define AUDIO_CALLBACK_SAMPLES 1024
#define RING_FRAMES 8192           // per channel; ~185 ms at 44.1 kHz
#define MAX_AUDIO_WAIT_MS 100      // never block a frame longer than this on audio

// ---------------------------------------------------------------------------
// state

static SDL_Surface* video;
static SDL_Surface* screen;

static uint32_t color_lut[65536];
static uint8_t  x_map[SCREEN_W];
static uint8_t  y_map[SCREEN_H];
static int dst_x, dst_y, dst_size;
static uint32_t border_color;
static bool rotate180;

static bool audio_ok;
static int  audio_rate;
static int  audio_channels;
static int  audio_target_frames;    // ring fill level the main loop waits for
static struct Resampler resampler;
static int16_t ring[RING_FRAMES * 2];
static int  ring_read, ring_count;  // in frames
static unsigned long audio_underruns;
static bool audio_started;          // device unpaused once the first buffer is queued
static int  audio_device_samples;
static struct HighPass highpass;
static int  highpass_hz;            // configured cutoff, 0 = off
static bool highpass_on;
static int  ring_min = RING_FRAMES; // lowest fill the callback saw since the last stats line

static bool quit_requested;
static bool menu_requested;
static bool restart_requested;
static bool filter_toggle_requested;
static bool launched_with_game;
static bool gameload_this_frame;
static bool rendered_this_frame;
static bool in_game;
static unsigned long frame_counter;

// ---------------------------------------------------------------------------
// helpers

static bool env_flag(const char* name, bool fallback) {
    const char* v = getenv(name);
    return (v && *v) ? strcmp(v, "0") != 0 : fallback;
}

static int env_int(const char* name, int fallback) {
    const char* v = getenv(name);
    return (v && *v) ? atoi(v) : fallback;
}

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

// ---------------------------------------------------------------------------
// video

// Display pixels are packed as 0xBA_RG nibbles (see cartridge.c). Alpha is
// applied against black, which is what the desktop front end shows.
static void build_color_lut(SDL_PixelFormat* fmt) {
    for (uint32_t p = 0; p < 65536; p++) {
        uint32_t r = (p >> 4) & 0x0f;
        uint32_t g = p & 0x0f;
        uint32_t b = (p >> 12) & 0x0f;
        uint32_t a = (p >> 8) & 0x0f;
        color_lut[p] = SDL_MapRGB(fmt,
            (Uint8)(r * a * 255 / 225),
            (Uint8)(g * a * 255 / 225),
            (Uint8)(b * a * 255 / 225));
    }
}

// TINYBIT_SCALE=fit stretches to the full screen height (3.75x on 640x480,
// uneven pixels); the default keeps every pixel the same size (3x).
static void build_scale_maps(void) {
    int fit = SCREEN_W < SCREEN_H ? SCREEN_W : SCREEN_H;
    const char* mode = getenv("TINYBIT_SCALE");
    if (mode && strcmp(mode, "fit") == 0) {
        dst_size = fit;
    } else {
        dst_size = (fit / TB_SCREEN_WIDTH) * TB_SCREEN_WIDTH;
    }
    dst_x = (SCREEN_W - dst_size) / 2;
    dst_y = (SCREEN_H - dst_size) / 2;

    for (int i = 0; i < dst_size; i++) {
        int s = i * TB_SCREEN_WIDTH / dst_size;
        // The target area is centred, so a 180 degree turn is just both maps reversed.
        x_map[i] = (uint8_t)(rotate180 ? TB_SCREEN_WIDTH - 1 - s : s);
        y_map[i] = (uint8_t)(rotate180 ? TB_SCREEN_HEIGHT - 1 - s : s);
    }
}

static bool video_init(void) {
    video = SDL_SetVideoMode(SCREEN_W, SCREEN_H, 32, SDL_HWSURFACE);
    if (!video) {
        fprintf(stderr, "[tinybit-miyoo] SDL_SetVideoMode failed: %s\n", SDL_GetError());
        return false;
    }

    SDL_PixelFormat* vf = video->format;
    if (vf->BitsPerPixel == 32) {
        screen = SDL_CreateRGBSurface(SDL_SWSURFACE, SCREEN_W, SCREEN_H, 32,
                                      vf->Rmask, vf->Gmask, vf->Bmask, 0);
    } else {
        screen = SDL_CreateRGBSurface(SDL_SWSURFACE, SCREEN_W, SCREEN_H, 32,
                                      0x00ff0000, 0x0000ff00, 0x000000ff, 0);
    }
    if (!screen) {
        fprintf(stderr, "[tinybit-miyoo] SDL_CreateRGBSurface failed: %s\n", SDL_GetError());
        return false;
    }

    // TINYBIT_BORDER_COLOR=RRGGBB (hex) overrides the border around the game
    const char* bc = getenv("TINYBIT_BORDER_COLOR");
    uint32_t rgb = (bc && *bc) ? (uint32_t)strtoul(bc, NULL, 16) : DEFAULT_BORDER_COLOR;
    border_color = SDL_MapRGB(screen->format, (rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff);
    SDL_FillRect(screen, NULL, border_color);

    rotate180 = env_flag("TINYBIT_ROTATE180", TINYBIT_DEFAULT_ROTATE180);
    build_color_lut(screen->format);
    build_scale_maps();

    printf("[tinybit-miyoo] video %dx%d@%d, game area %dx%d at (%d,%d)\n",
           video->w, video->h, vf->BitsPerPixel, dst_size, dst_size, dst_x, dst_y);
    return true;
}

// Small square in the bottom-right corner of the border (as seen on the
// device): light while the speaker filter is on.
static void draw_filter_indicator(void) {
    const int size = 6, margin = 10;
    SDL_Rect r;
    r.w = r.h = size;
    r.x = rotate180 ? margin : SCREEN_W - margin - size;
    r.y = rotate180 ? margin : SCREEN_H - margin - size;
    SDL_FillRect(screen, &r, highpass_on ? SDL_MapRGB(screen->format, 0x90, 0x90, 0x90) : border_color);
}

void platform_render(void) {
    rendered_this_frame = true;

    if (SDL_MUSTLOCK(screen)) {
        SDL_LockSurface(screen);
    }

    uint8_t* base = (uint8_t*)screen->pixels;
    const int pitch = screen->pitch;
    const uint32_t* prev_row = NULL;
    int prev_sy = -1;

    for (int dy = 0; dy < dst_size; dy++) {
        uint32_t* row = (uint32_t*)(base + (dst_y + dy) * pitch) + dst_x;
        int sy = y_map[dy];
        if (sy == prev_sy) {
            memcpy(row, prev_row, dst_size * sizeof(uint32_t));
        } else {
            const uint16_t* src = &tb_mem.display[sy * TB_SCREEN_WIDTH];
            for (int dx = 0; dx < dst_size; dx++) {
                row[dx] = color_lut[src[x_map[dx]]];
            }
        }
        prev_sy = sy;
        prev_row = row;
    }

    if (SDL_MUSTLOCK(screen)) {
        SDL_UnlockSurface(screen);
    }

    SDL_BlitSurface(screen, NULL, video, NULL);
    SDL_Flip(video);
}

// ---------------------------------------------------------------------------
// audio

static void audio_callback(void* userdata, Uint8* stream, int len) {
    (void)userdata;
    int16_t* out = (int16_t*)stream;
    int frames = len / (int)(sizeof(int16_t) * audio_channels);

    if (ring_count < ring_min) {
        ring_min = ring_count;
    }
    int n = frames < ring_count ? frames : ring_count;
    for (int i = 0; i < n; i++) {
        int src = ((ring_read + i) % RING_FRAMES) * audio_channels;
        for (int c = 0; c < audio_channels; c++) {
            *out++ = ring[src + c];
        }
    }
    ring_read = (ring_read + n) % RING_FRAMES;
    ring_count -= n;

    if (n < frames) {
        memset(out, 0, (size_t)(frames - n) * audio_channels * sizeof(int16_t));
        audio_underruns++;
    }
}

static bool audio_init(void) {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "[tinybit-miyoo] no audio: %s\n", SDL_GetError());
        return false;
    }

    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof(want));
    want.freq = env_int("TINYBIT_AUDIO_RATE", TINYBIT_DEFAULT_AUDIO_RATE);
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = (Uint16)env_int("TINYBIT_AUDIO_SAMPLES", AUDIO_CALLBACK_SAMPLES);
    want.callback = audio_callback;

    if (SDL_OpenAudio(&want, &have) != 0) {
        fprintf(stderr, "[tinybit-miyoo] SDL_OpenAudio failed: %s\n", SDL_GetError());
        return false;
    }

    // Take whatever rate and 1/2 channel layout the device offers (the
    // resampler handles the rate); for any other format let SDL convert.
    if (have.format != AUDIO_S16SYS || have.channels < 1 || have.channels > 2) {
        SDL_CloseAudio();
        if (SDL_OpenAudio(&want, NULL) != 0) {
            fprintf(stderr, "[tinybit-miyoo] SDL_OpenAudio failed: %s\n", SDL_GetError());
            return false;
        }
        have = want;
    }

    audio_rate = have.freq;
    audio_channels = have.channels;
    resampler_init(&resampler, TB_AUDIO_SAMPLE_RATE, audio_rate);
    static const char* mode_names[] = {"passthrough", "windowed-sinc", "linear"};

    int frame_out = (int)((long)TB_AUDIO_FRAME_SAMPLES * audio_rate / TB_AUDIO_SAMPLE_RATE);
    audio_target_frames = have.samples + 3 * frame_out;

    highpass_hz = env_int("TINYBIT_HIGHPASS_HZ", TINYBIT_DEFAULT_HIGHPASS_HZ);
    highpass_on = highpass_hz > 0;
    highpass_init(&highpass, highpass_on ? highpass_hz : SPEAKER_FILTER_HZ, audio_rate);

    printf("[tinybit-miyoo] audio %d Hz, %d ch, %d-sample buffer (engine %d Hz, %s resampler, "
           "speaker filter %s)\n", audio_rate, audio_channels, have.samples, TB_AUDIO_SAMPLE_RATE,
           mode_names[resampler.mode], highpass_on ? "on" : "off");

    // Stay paused until a full device buffer is queued (platform_queue_audio),
    // so playback does not start by running dry.
    audio_device_samples = have.samples;
    return true;
}

static void audio_flush(void) {
    if (!audio_ok) {
        return;
    }
    SDL_LockAudio();
    ring_read = 0;
    ring_count = 0;
    SDL_UnlockAudio();
    resampler_reset(&resampler);
    highpass_reset(&highpass);
}

static int audio_buffered_frames(void) {
    SDL_LockAudio();
    int n = ring_count;
    SDL_UnlockAudio();
    return n;
}

void platform_queue_audio(void) {
    if (!audio_ok) {
        return;
    }

#ifdef TINYBIT_TEST
    test_hooks_engine_audio(tb_mem.audio_buffer, TB_AUDIO_FRAME_SAMPLES);
#endif

    int16_t resampled[RING_FRAMES];
    size_t n = resampler_process(&resampler, tb_mem.audio_buffer, TB_AUDIO_FRAME_SAMPLES,
                                 resampled, RING_FRAMES);
    if (highpass_on) {
        highpass_process(&highpass, resampled, n);
    }

    SDL_LockAudio();
    size_t space = (size_t)(RING_FRAMES - ring_count);
    if (n > space) {
        n = space; // overflow: drop the newest samples
    }
    int write = (ring_read + ring_count) % RING_FRAMES;
    for (size_t i = 0; i < n; i++) {
        int dst = ((write + (int)i) % RING_FRAMES) * audio_channels;
        for (int c = 0; c < audio_channels; c++) {
            ring[dst + c] = resampled[i];
        }
    }
    ring_count += (int)n;
    bool start = !audio_started && ring_count >= audio_device_samples;
    SDL_UnlockAudio();

    if (start) {
        audio_started = true;
        SDL_PauseAudio(0);
    }
}

// ---------------------------------------------------------------------------
// input

void platform_poll_input(void) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            quit_requested = true;
        } else if (event.type == SDL_KEYDOWN && event.key.keysym.sym == KEY_MENU) {
            menu_requested = true;
        } else if (event.type == SDL_KEYDOWN && event.key.keysym.sym == KEY_START) {
            restart_requested = true;
        } else if (event.type == SDL_KEYDOWN && event.key.keysym.sym == KEY_R1) {
            filter_toggle_requested = true;
        }
    }

    // START is reserved for "restart to the launcher" and is not passed to games.
    Uint8* keys = SDL_GetKeyState(NULL);
    tb_mem.button_input[TB_BUTTON_A]      = keys[KEY_A];
    tb_mem.button_input[TB_BUTTON_B]      = keys[KEY_B];
    tb_mem.button_input[TB_BUTTON_UP]     = keys[KEY_UP];
    tb_mem.button_input[TB_BUTTON_DOWN]   = keys[KEY_DOWN];
    tb_mem.button_input[TB_BUTTON_LEFT]   = keys[KEY_LEFT];
    tb_mem.button_input[TB_BUTTON_RIGHT]  = keys[KEY_RIGHT];
    tb_mem.button_input[TB_BUTTON_START]  = 0;
    tb_mem.button_input[TB_BUTTON_SELECT] = keys[KEY_SELECT];

#ifdef TINYBIT_TEST
    test_hooks_input(frame_counter, tb_mem.button_input, &menu_requested,
                     &restart_requested, &filter_toggle_requested, &quit_requested);
#endif
}

// ---------------------------------------------------------------------------
// timing

int platform_ticks_ms(void) {
    return (int)SDL_GetTicks();
}

void platform_note_gameload(void) {
    gameload_this_frame = true;
}

// ---------------------------------------------------------------------------
// lifecycle

bool platform_init(void) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "[tinybit-miyoo] SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }
    SDL_ShowCursor(SDL_DISABLE);

    if (!video_init()) {
        SDL_Quit();
        return false;
    }
    audio_ok = audio_init();
    draw_filter_indicator();

#ifdef TINYBIT_TEST
    test_hooks_init();
#endif
    return true;
}

void platform_shutdown(void) {
    if (audio_ok) {
        SDL_CloseAudio();
        resampler_free(&resampler);
        printf("[tinybit-miyoo] audio underruns: %lu\n", audio_underruns);
    }
    if (screen) {
        SDL_FreeSurface(screen);
        screen = NULL;
    }
    SDL_Quit();
}

// Restarts the engine into the launcher (game selector).
static void return_to_selector(void) {
    printf("[tinybit-miyoo] back to game selector\n");
    tinybit_stop();
    tinybit_init(&tb_mem);
    audio_flush();
    in_game = false;
    launched_with_game = false; // from here on we are a normal selector session
    tinybit_start();
}

void platform_run(bool started_with_game) {
    const double frame_ms = 1000.0 * TB_AUDIO_FRAME_SAMPLES / TB_AUDIO_SAMPLE_RATE;
    double next_frame = SDL_GetTicks();

    launched_with_game = started_with_game;
    in_game = started_with_game;

    // per-interval stats, logged every STATS_EVERY_FRAMES frames
    double stats_start = now_ms(), work_total = 0, work_max = 0;
    unsigned long underruns_logged = 0;

    while (!quit_requested) {
        gameload_this_frame = false;
        rendered_this_frame = false;

        double work_start = now_ms();
        tinybit_loop();
        frame_counter++;
        double work = now_ms() - work_start;
        work_total += work;
        if (work > work_max) {
            work_max = work;
        }

        if (frame_counter % STATS_EVERY_FRAMES == 0) {
            double elapsed = now_ms() - stats_start;
            int min_fill;
            unsigned long underruns;
            SDL_LockAudio();
            min_fill = ring_min;
            ring_min = RING_FRAMES;
            underruns = audio_underruns;
            SDL_UnlockAudio();
            printf("[tinybit-miyoo] stats: %.1f fps, frame work avg %.1f ms max %.1f ms, "
                   "audio underruns +%lu, ring low %d frames\n",
                   STATS_EVERY_FRAMES * 1000.0 / elapsed, work_total / STATS_EVERY_FRAMES,
                   work_max, underruns - underruns_logged, audio_ok ? min_fill : 0);
            underruns_logged = underruns;
            stats_start = now_ms();
            work_total = work_max = 0;
        }

        if (filter_toggle_requested) {
            filter_toggle_requested = false;
            if (audio_ok) {
                SDL_LockAudio();
                highpass_on = !highpass_on;
                if (highpass_hz <= 0) {
                    highpass_hz = SPEAKER_FILTER_HZ;
                }
                highpass_init(&highpass, highpass_hz, audio_rate);
                SDL_UnlockAudio();
                draw_filter_indicator();
                printf("[tinybit-miyoo] speaker filter %s (%d Hz high-pass)\n",
                       highpass_on ? "on" : "off", highpass_hz);
            }
        }

        // A game load makes tinybit_loop return before rendering; the selector
        // also calls gameload for cover art, but those frames still render.
        if (gameload_this_frame && !rendered_this_frame) {
            if (games_verify_loaded()) {
                in_game = true;
                audio_flush();
                printf("[tinybit-miyoo] game started\n");
            } else {
                return_to_selector();
                continue;
            }
        }

#ifdef TINYBIT_TEST
        test_hooks_after_frame(frame_counter, screen);
#endif

        if (restart_requested) {
            restart_requested = false;
            menu_requested = false;
            return_to_selector();
            continue;
        }

        if (menu_requested) {
            menu_requested = false;
            if (in_game && !launched_with_game) {
                return_to_selector();
            } else {
                quit_requested = true;
            }
            continue;
        }

        if (audio_ok) {
            Uint32 start = SDL_GetTicks();
            while (audio_buffered_frames() > audio_target_frames &&
                   SDL_GetTicks() - start < MAX_AUDIO_WAIT_MS) {
                SDL_Delay(1);
            }
        } else {
            next_frame += frame_ms;
            double now = SDL_GetTicks();
            if (next_frame > now) {
                SDL_Delay((Uint32)(next_frame - now));
            } else if (now - next_frame > 100) {
                next_frame = now; // fell far behind; don't try to catch up
            }
        }
    }
}
