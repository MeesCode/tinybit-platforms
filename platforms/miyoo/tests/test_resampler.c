// Unit tests for the streaming resampler, run with `make test`.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "resampler.h"

#define IN_RATE 22000
#define FRAME 367 // TB_AUDIO_FRAME_SAMPLES
#define MAX_OUT 4096

static int failures;

#define CHECK(cond, ...) do { \
    if (!(cond)) { failures++; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

// Feeds `frames` engine frames of a sine at `freq` (amplitude `amp`) and
// collects the output; returns the number of output samples.
static size_t run_sine(struct Resampler* r, double freq, double amp, int frames,
                       int16_t* out, size_t out_cap) {
    int16_t in[FRAME];
    long t = 0;
    size_t total = 0;
    for (int f = 0; f < frames; f++) {
        for (int i = 0; i < FRAME; i++, t++) {
            in[i] = (int16_t)lrint(amp * sin(2 * M_PI * freq * t / IN_RATE));
        }
        int16_t block[MAX_OUT];
        size_t n = resampler_process(r, in, FRAME, block, MAX_OUT);
        for (size_t i = 0; i < n && total < out_cap; i++) {
            out[total++] = block[i];
        }
    }
    return total;
}

// Power of one frequency component (Goertzel), as amplitude.
static double tone_amplitude(const int16_t* x, size_t n, double freq, int rate) {
    double w = 2 * M_PI * freq / rate, c = 2 * cos(w), s1 = 0, s2 = 0;
    for (size_t i = 0; i < n; i++) {
        // Hann window to keep leakage from the main tone out of the image bins
        double win = 0.5 - 0.5 * cos(2 * M_PI * i / (n - 1));
        double s0 = x[i] * win + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    double re = s1 - s2 * cos(w), im = s2 * sin(w);
    return sqrt(re * re + im * im) / (n / 4.0);
}

// Output count over many frames must track the exact rate ratio.
static void test_rate(int out_rate) {
    struct Resampler r;
    resampler_init(&r, IN_RATE, out_rate);
    int16_t in[FRAME] = {0};
    int16_t out[MAX_OUT];
    long total = 0;
    const int frames = 6000; // ~100 s of audio
    for (int f = 0; f < frames; f++) {
        size_t n = resampler_process(&r, in, FRAME, out, MAX_OUT);
        CHECK(n <= resampler_max_output(&r, FRAME), "%d Hz: block exceeds max_output", out_rate);
        total += (long)n;
    }
    double expected = (double)frames * FRAME * out_rate / IN_RATE;
    double drift = fabs(total - expected);
    printf("  %5d Hz (mode %d): %ld samples, expected %.1f, drift %.2f\n",
           out_rate, r.mode, total, expected, drift);
    CHECK(drift <= 2.0, "%d Hz: drift %.2f samples", out_rate, drift);
    resampler_free(&r);
}

// A sine split into engine-sized blocks must come out as the same sine,
// delayed by the filter: compares every output sample with the analytic signal.
static void test_continuity(int out_rate, double freq) {
    struct Resampler r;
    resampler_init(&r, IN_RATE, out_rate);
    static int16_t out[200000];
    size_t n = run_sine(&r, freq, 16000, 120, out, sizeof(out) / sizeof(out[0]));
    double delay = resampler_delay(&r);
    double max_err = 0;
    for (size_t k = 2000; k < n; k++) {
        double t = (double)k * IN_RATE / out_rate - delay;
        double expected = 16000 * sin(2 * M_PI * freq * t / IN_RATE);
        double err = fabs(out[k] - expected);
        if (err > max_err) max_err = err;
    }
    printf("  %5d Hz, %5.0f Hz tone: max error %.1f of 16000 (%.0f dB)\n",
           out_rate, freq, max_err, 20 * log10(max_err / 16000 + 1e-12));
    CHECK(max_err < 16000 * 0.004, "%d Hz/%.0f Hz: max error %.1f", out_rate, freq, max_err);
    resampler_free(&r);
}

// Upsampling creates mirror images at in_rate - f and in_rate + f; the filter
// must push them at least 60 dB below the tone.
static void test_images(int out_rate, double freq) {
    struct Resampler r;
    resampler_init(&r, IN_RATE, out_rate);
    static int16_t out[200000];
    size_t n = run_sine(&r, freq, 16000, 60, out, sizeof(out) / sizeof(out[0]));
    const int16_t* x = out + 4000; // skip the start-up transient
    n -= 4000;
    double tone = tone_amplitude(x, n, freq, out_rate);
    double img1 = tone_amplitude(x, n, IN_RATE - freq, out_rate);
    double img2 = tone_amplitude(x, n, IN_RATE + freq, out_rate);
    double worst = 20 * log10(fmax(img1, img2) / tone);
    printf("  %5d Hz, %5.0f Hz tone: images at %.0f/%.0f Hz are %.1f dB down\n",
           out_rate, freq, IN_RATE - freq, IN_RATE + freq, -worst);
    CHECK(worst < -60, "%d Hz/%.0f Hz: images only %.1f dB down", out_rate, freq, -worst);
    resampler_free(&r);
}

// Tones up to 8 kHz must keep their level (within 0.5 dB).
static void test_passband(void) {
    const double freqs[] = {100, 1000, 4000, 8000};
    for (size_t i = 0; i < sizeof(freqs) / sizeof(freqs[0]); i++) {
        struct Resampler r;
        resampler_init(&r, IN_RATE, 48000);
        static int16_t out[200000];
        size_t n = run_sine(&r, freqs[i], 16000, 60, out, sizeof(out) / sizeof(out[0]));
        double level = 20 * log10(tone_amplitude(out + 4000, n - 4000, freqs[i], 48000) / 16000);
        printf("  48000 Hz, %5.0f Hz tone: level %+.2f dB\n", freqs[i], level);
        CHECK(fabs(level) < 0.5, "%.0f Hz: level %+.2f dB", freqs[i], level);
        resampler_free(&r);
    }
}

static void test_passthrough(void) {
    struct Resampler r;
    resampler_init(&r, IN_RATE, IN_RATE);
    int16_t in[FRAME], out[FRAME * 2];
    for (int i = 0; i < FRAME; i++) in[i] = (int16_t)(i * 50 - 9000);
    size_t n = resampler_process(&r, in, FRAME, out, FRAME * 2);
    int same = n == FRAME;
    for (int i = 0; same && i < FRAME; i++) same = out[i] == in[i];
    CHECK(same, "passthrough changed the signal");
    resampler_free(&r);
}

// A full-scale 100 Hz square wave makes the filter overshoot (Gibbs); the
// output must clamp, never wrap around to the opposite sign.
static void test_clamping(void) {
    struct Resampler r;
    resampler_init(&r, IN_RATE, 48000);
    int16_t in[FRAME], out[MAX_OUT];
    const double delay = resampler_delay(&r);
    long t = 0, k = 0;
    int wrapped = 0, peak = 0;
    for (int f = 0; f < 30; f++) {
        for (int i = 0; i < FRAME; i++, t++) in[i] = ((t / 110) % 2) ? 32767 : -32768;
        size_t n = resampler_process(&r, in, FRAME, out, MAX_OUT);
        for (size_t i = 0; i < n; i++, k++) {
            double pos = (double)k * IN_RATE / 48000 - delay; // input time of this sample
            double into_half = fmod(pos, 110.0);
            if (pos < 0 || into_half < 4 || into_half > 106) continue; // near an edge
            int high = ((long)floor(pos / 110.0) % 2) != 0;
            if ((high && out[i] < 0) || (!high && out[i] > 0)) wrapped++;
            if (abs(out[i]) > peak) peak = abs(out[i]);
        }
    }
    printf("  full-scale square: peak %d, %d wrong-sign samples\n", peak, wrapped);
    CHECK(!wrapped, "full-scale square wrapped %d times", wrapped);
    resampler_free(&r);
}

int main(void) {
    printf("rate accuracy\n");
    test_rate(22050);
    test_rate(32000);
    test_rate(44100);
    test_rate(48000);
    test_rate(47999); // no small ratio: linear fallback
    printf("block continuity\n");
    test_continuity(48000, 440);
    test_continuity(48000, 3000);
    test_continuity(44100, 440);
    printf("mirror images\n");
    test_images(48000, 1000);
    test_images(48000, 3000);
    test_images(48000, 8000);
    test_images(44100, 3000);
    printf("passband\n");
    test_passband();
    printf("passthrough / clamping\n");
    test_passthrough();
    test_clamping();

    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("all resampler tests passed\n");
    return 0;
}
