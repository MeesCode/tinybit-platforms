// Unit tests for the streaming resampler, run with `make test`.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "resampler.h"

#define IN_RATE 22000
#define FRAME 367 // TB_AUDIO_FRAME_SAMPLES

static int failures;

#define CHECK(cond, ...) do { \
    if (!(cond)) { failures++; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

// Output count over many frames must track the exact rate ratio.
static void test_rate(int out_rate) {
    struct Resampler r;
    resampler_init(&r, IN_RATE, out_rate);
    int16_t in[FRAME] = {0};
    int16_t out[4096];
    long total = 0;
    const int frames = 6000; // ~100 s of audio
    for (int f = 0; f < frames; f++) {
        size_t n = resampler_process(&r, in, FRAME, out, sizeof(out) / sizeof(out[0]));
        CHECK(n <= resampler_max_output(&r, FRAME), "%d Hz: block exceeds max_output", out_rate);
        total += (long)n;
    }
    double expected = (double)frames * FRAME * out_rate / IN_RATE;
    double drift = fabs(total - expected);
    printf("  %5d Hz: %ld samples, expected %.1f, drift %.2f\n", out_rate, total, expected, drift);
    CHECK(drift <= 2.0, "%d Hz: drift %.2f samples", out_rate, drift);
}

// A sine wave split into engine-sized blocks must come out as a clean sine:
// compares every output sample with the analytic signal.
static void test_continuity(int out_rate) {
    const double freq = 440.0;
    struct Resampler r;
    resampler_init(&r, IN_RATE, out_rate);
    int16_t in[FRAME];
    int16_t out[4096];
    long in_index = 0, out_index = 0;
    double max_err = 0;

    for (int f = 0; f < 120; f++) {
        for (int i = 0; i < FRAME; i++, in_index++) {
            in[i] = (int16_t)(16000 * sin(2 * M_PI * freq * in_index / IN_RATE));
        }
        size_t n = resampler_process(&r, in, FRAME, out, sizeof(out) / sizeof(out[0]));
        for (size_t i = 0; i < n; i++, out_index++) {
            // output sample k sits at input position k*in/out, one sample behind
            // because the first interpolation starts from the carried "prev"
            double t = ((double)out_index * IN_RATE / out_rate - 1.0) / IN_RATE;
            if (t < 0) continue;
            double expected = 16000 * sin(2 * M_PI * freq * t);
            double err = fabs(out[i] - expected);
            if (err > max_err) max_err = err;
        }
    }
    printf("  %5d Hz: max error %.1f of 16000\n", out_rate, max_err);
    // linear interpolation of a 440 Hz tone at 22 kHz stays within ~0.5%
    CHECK(max_err < 120, "%d Hz: max error %.1f", out_rate, max_err);
}

static void test_identity(void) {
    struct Resampler r;
    resampler_init(&r, IN_RATE, IN_RATE);
    int16_t in[FRAME], out[FRAME * 2];
    for (int i = 0; i < FRAME; i++) in[i] = (int16_t)(i * 50 - 9000);
    size_t n1 = resampler_process(&r, in, FRAME, out, FRAME * 2);
    size_t n2 = resampler_process(&r, in, FRAME, out, FRAME * 2);
    CHECK(n1 == FRAME && n2 == FRAME, "identity: %zu/%zu samples", n1, n2);
    // second block: out[k] = s[k] where s[0] = last of previous block
    CHECK(out[0] == in[FRAME - 1] && out[1] == in[0], "identity: wrong alignment");
}

// Full-scale alternating input: every output must match a double-precision
// linear interpolation (catches integer overflow in the interpolation).
static void test_extremes(void) {
    const int out_rate = 48000;
    struct Resampler r;
    resampler_init(&r, IN_RATE, out_rate);
    int16_t in[FRAME], out[4096];
    for (int i = 0; i < FRAME; i++) in[i] = (i & 1) ? 32767 : -32768;
    size_t n = resampler_process(&r, in, FRAME, out, 4096);

    double max_err = 0;
    for (size_t k = 0; k < n; k++) {
        double pos = (double)k * IN_RATE / out_rate; // s[0] = prev (0), s[j] = in[j-1]
        int i = (int)pos;
        double frac = pos - i;
        double a = (i == 0) ? 0 : in[i - 1];
        double b = in[i];
        double err = fabs(out[k] - (a + (b - a) * frac));
        if (err > max_err) max_err = err;
    }
    printf("  full scale: max error %.2f\n", max_err);
    CHECK(n > 0 && max_err <= 2.0, "full-scale input: max error %.2f", max_err);
}

int main(void) {
    printf("rate accuracy\n");
    test_rate(22050);
    test_rate(32000);
    test_rate(44100);
    test_rate(48000);
    printf("block continuity\n");
    test_continuity(44100);
    test_continuity(48000);
    printf("identity / extremes\n");
    test_identity();
    test_extremes();

    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("all resampler tests passed\n");
    return 0;
}
