#ifndef RESAMPLER_H
#define RESAMPLER_H

#include <stdint.h>
#include <stddef.h>

// Streaming resampler for mono int16 audio.
//
// The engine produces TB_AUDIO_FRAME_SAMPLES mono samples per frame at
// TB_AUDIO_SAMPLE_RATE (22000 Hz); the Miyoo plays 48000 Hz. Each engine
// frame is converted here, with state carried across calls so block
// boundaries are seamless.
//
// When in_rate/out_rate reduces to a ratio with at most RESAMPLER_MAX_PHASES
// output phases (22000 -> 48000 is 11:24) a polyphase windowed-sinc filter is
// used: flat to ~9 kHz, >= 70 dB rejection from 11 kHz (the engine's Nyquist),
// so no mirror images of the music end up in the audible range. Other ratios
// fall back to linear interpolation.

#define RESAMPLER_TAPS 48          // filter taps per output sample
#define RESAMPLER_MAX_PHASES 2048

enum ResamplerMode { RESAMPLER_PASSTHROUGH, RESAMPLER_SINC, RESAMPLER_LINEAR };

struct Resampler {
    enum ResamplerMode mode;

    // sinc: output k reads input n = floor(k*down/up) at filter phase k*down mod up
    int    up, down;
    int    phase;
    long   index;                        // n, in "history + current block" coordinates
    float* coeffs;                       // up * RESAMPLER_TAPS, phase-major
    float  history[RESAMPLER_TAPS - 1];  // last inputs of the previous block

    // linear fallback
    uint64_t step;  // input samples per output sample, 32.32 fixed point
    uint64_t pos;
    int16_t  prev;
};

// Returns 0 on success, -1 if the filter table could not be allocated (the
// resampler then uses linear interpolation).
int resampler_init(struct Resampler* r, int in_rate, int out_rate);
void resampler_free(struct Resampler* r);

// Clears the signal history, keeping the configuration.
void resampler_reset(struct Resampler* r);

// Delay the filter adds, in input samples.
double resampler_delay(const struct Resampler* r);

// Upper bound of output samples resampler_process can produce for in_count inputs.
size_t resampler_max_output(const struct Resampler* r, size_t in_count);

// Resamples in_count samples from `in` into `out` (capacity out_cap).
// Returns the number of samples written.
size_t resampler_process(struct Resampler* r, const int16_t* in, size_t in_count,
                         int16_t* out, size_t out_cap);

#endif
