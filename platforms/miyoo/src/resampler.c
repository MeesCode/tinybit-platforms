#include "resampler.h"

#define FRAC_BITS 32
#define ONE ((uint64_t)1 << FRAC_BITS)

void resampler_init(struct Resampler* r, int in_rate, int out_rate) {
    r->step = ((uint64_t)in_rate << FRAC_BITS) / (uint64_t)out_rate;
    r->pos = 0;
    r->prev = 0;
}

size_t resampler_max_output(const struct Resampler* r, size_t in_count) {
    return (size_t)(((uint64_t)in_count << FRAC_BITS) / r->step) + 2;
}

// The block is treated as the sample sequence s[0] = prev, s[k] = in[k-1]
// (k = 1..in_count). Output samples are taken at `pos` while pos lies in
// [0, in_count), interpolating between s[i] and s[i+1].
size_t resampler_process(struct Resampler* r, const int16_t* in, size_t in_count,
                         int16_t* out, size_t out_cap) {
    if (in_count == 0) {
        return 0;
    }

    const uint64_t end = (uint64_t)in_count << FRAC_BITS;
    size_t written = 0;

    while (r->pos < end && written < out_cap) {
        size_t i = (size_t)(r->pos >> FRAC_BITS);
        int64_t frac = (int64_t)((r->pos & (ONE - 1)) >> 16); // 16-bit fraction
        int64_t a = (i == 0) ? r->prev : in[i - 1];
        int64_t b = in[i];
        out[written++] = (int16_t)(a + (((b - a) * frac) >> 16));
        r->pos += r->step;
    }

    // If out_cap cut the block short, drop the rest of it rather than stall.
    r->pos = (r->pos >= end) ? r->pos - end : 0;
    r->prev = in[in_count - 1];
    return written;
}
