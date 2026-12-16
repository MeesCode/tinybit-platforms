#ifndef RESAMPLER_H
#define RESAMPLER_H

#include <stdint.h>
#include <stddef.h>

// Streaming linear-interpolation resampler for mono int16 audio.
//
// The engine produces TB_AUDIO_FRAME_SAMPLES mono samples per frame at
// TB_AUDIO_SAMPLE_RATE (22000 Hz). The Miyoo audio device runs at a standard
// rate (44100/48000 Hz), so each engine frame is converted here. State carries
// across calls so block boundaries are seamless.
struct Resampler {
    uint64_t step;  // input samples advanced per output sample, 32.32 fixed point
    uint64_t pos;   // read position, 32.32 fixed point; 0 == the carried-over sample
    int16_t  prev;  // last input sample of the previous block
};

void resampler_init(struct Resampler* r, int in_rate, int out_rate);

// Upper bound of output samples resampler_process can produce for in_count inputs.
size_t resampler_max_output(const struct Resampler* r, size_t in_count);

// Resamples in_count samples from `in` into `out` (capacity out_cap).
// Returns the number of samples written.
size_t resampler_process(struct Resampler* r, const int16_t* in, size_t in_count,
                         int16_t* out, size_t out_cap);

#endif
