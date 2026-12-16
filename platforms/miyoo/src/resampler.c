#include "resampler.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FRAC_BITS 32
#define ONE ((uint64_t)1 << FRAC_BITS)

#define CUTOFF_RATIO 0.4545    // passband edge as a fraction of the input rate (10 kHz at 22 kHz)
#define KAISER_BETA 6.76       // ~70 dB stopband

static int gcd(int a, int b) {
    while (b) {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}

// Zeroth-order modified Bessel function of the first kind (series expansion).
static double bessel_i0(double x) {
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 50; k++) {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
        if (term < sum * 1e-12) {
            break;
        }
    }
    return sum;
}

// Prototype low-pass at the upsampled rate (up * in_rate), cut at
// CUTOFF_RATIO * in_rate, Kaiser windowed, split into `up` phases of
// RESAMPLER_TAPS taps. Each phase is normalised to unity DC gain.
static int build_filter(struct Resampler* r, int in_rate) {
    const int taps = RESAMPLER_TAPS;
    const int len = taps * r->up;
    r->coeffs = malloc(sizeof(float) * (size_t)len);
    if (!r->coeffs) {
        return -1;
    }

    const double center = (len - 1) / 2.0;
    const double fc = CUTOFF_RATIO * in_rate / ((double)r->up * in_rate); // cycles per upsampled sample
    const double norm = bessel_i0(KAISER_BETA);

    for (int p = 0; p < r->up; p++) {
        double sum = 0.0;
        for (int j = 0; j < taps; j++) {
            int i = p + j * r->up;
            double t = i - center;
            double sinc = (t == 0.0) ? 2.0 * fc : sin(2.0 * M_PI * fc * t) / (M_PI * t);
            double w = 2.0 * i / (len - 1) - 1.0;
            double window = bessel_i0(KAISER_BETA * sqrt(1.0 - w * w)) / norm;
            r->coeffs[p * taps + j] = (float)(sinc * window);
            sum += sinc * window;
        }
        for (int j = 0; j < taps; j++) {
            r->coeffs[p * taps + j] = (float)(r->coeffs[p * taps + j] / sum);
        }
    }
    return 0;
}

void resampler_reset(struct Resampler* r) {
    r->phase = 0;
    r->index = RESAMPLER_TAPS - 1;
    memset(r->history, 0, sizeof(r->history));
    r->pos = 0;
    r->prev = 0;
}

int resampler_init(struct Resampler* r, int in_rate, int out_rate) {
    memset(r, 0, sizeof(*r));
    int g = gcd(in_rate, out_rate);
    r->up = out_rate / g;
    r->down = in_rate / g;
    r->step = ((uint64_t)in_rate << FRAC_BITS) / (uint64_t)out_rate;
    resampler_reset(r);

    if (in_rate == out_rate) {
        r->mode = RESAMPLER_PASSTHROUGH;
        return 0;
    }
    if (r->up <= RESAMPLER_MAX_PHASES && build_filter(r, in_rate) == 0) {
        r->mode = RESAMPLER_SINC;
        return 0;
    }
    r->mode = RESAMPLER_LINEAR;
    return r->up <= RESAMPLER_MAX_PHASES ? -1 : 0;
}

void resampler_free(struct Resampler* r) {
    free(r->coeffs);
    r->coeffs = NULL;
}

double resampler_delay(const struct Resampler* r) {
    switch (r->mode) {
    case RESAMPLER_SINC:   return (RESAMPLER_TAPS * r->up - 1) / 2.0 / r->up;
    case RESAMPLER_LINEAR: return 1.0;
    default:               return 0.0;
    }
}

size_t resampler_max_output(const struct Resampler* r, size_t in_count) {
    return (size_t)(((uint64_t)in_count << FRAC_BITS) / r->step) + 2;
}

static int16_t clamp16(float v) {
    if (v >= 32767.0f) return 32767;
    if (v <= -32768.0f) return -32768;
    return (int16_t)lrintf(v);
}

static size_t process_sinc(struct Resampler* r, const int16_t* in, size_t in_count,
                           int16_t* out, size_t out_cap) {
    const int taps = RESAMPLER_TAPS;
    const long end = (long)(taps - 1 + in_count);
    float work[RESAMPLER_TAPS - 1 + in_count];

    memcpy(work, r->history, sizeof(r->history));
    for (size_t i = 0; i < in_count; i++) {
        work[taps - 1 + i] = in[i];
    }

    size_t written = 0;
    while (r->index < end && written < out_cap) {
        const float* h = &r->coeffs[r->phase * taps];
        const float* x = &work[r->index];  // x[-j] is input n - j
        float acc = 0.0f;
        for (int j = 0; j < taps; j++) {
            acc += h[j] * x[-j];
        }
        out[written++] = clamp16(acc);

        r->phase += r->down;
        while (r->phase >= r->up) {
            r->phase -= r->up;
            r->index++;
        }
    }

    if (r->index < end) {
        r->index = end; // out_cap cut the block short: drop the rest rather than stall
    }
    r->index -= (long)in_count;
    memcpy(r->history, &work[in_count], sizeof(r->history));
    return written;
}

// The block is treated as s[0] = prev, s[k] = in[k-1]; output samples are
// taken at `pos` while it lies in [0, in_count).
static size_t process_linear(struct Resampler* r, const int16_t* in, size_t in_count,
                             int16_t* out, size_t out_cap) {
    const uint64_t end = (uint64_t)in_count << FRAC_BITS;
    size_t written = 0;

    while (r->pos < end && written < out_cap) {
        size_t i = (size_t)(r->pos >> FRAC_BITS);
        int64_t frac = (int64_t)((r->pos & (ONE - 1)) >> 16);
        int64_t a = (i == 0) ? r->prev : in[i - 1];
        int64_t b = in[i];
        out[written++] = (int16_t)(a + (((b - a) * frac) >> 16));
        r->pos += r->step;
    }

    r->pos = (r->pos >= end) ? r->pos - end : 0;
    r->prev = in[in_count - 1];
    return written;
}

size_t resampler_process(struct Resampler* r, const int16_t* in, size_t in_count,
                         int16_t* out, size_t out_cap) {
    if (in_count == 0) {
        return 0;
    }
    switch (r->mode) {
    case RESAMPLER_SINC:
        return process_sinc(r, in, in_count, out, out_cap);
    case RESAMPLER_LINEAR:
        return process_linear(r, in, in_count, out, out_cap);
    default: {
        size_t n = in_count < out_cap ? in_count : out_cap;
        memcpy(out, in, n * sizeof(int16_t));
        return n;
    }
    }
}
