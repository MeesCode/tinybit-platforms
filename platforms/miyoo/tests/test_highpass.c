// Unit tests for the speaker high-pass filter, run with `make test`.
#include <math.h>
#include <stdio.h>

#include "highpass.h"

#define RATE 48000
static int failures;

#define CHECK(cond, ...) do { \
    if (!(cond)) { failures++; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

// Level of a sine at `freq` after the filter, in dB (steady state).
static double gain_db(double cutoff, double freq) {
    struct HighPass f;
    highpass_init(&f, cutoff, RATE);
    static int16_t buf[RATE];
    for (int i = 0; i < RATE; i++) buf[i] = (int16_t)lrint(16000 * sin(2 * M_PI * freq * i / RATE));
    highpass_process(&f, buf, RATE);
    double sum = 0;
    for (int i = RATE / 2; i < RATE; i++) sum += (double)buf[i] * buf[i];
    double rms = sqrt(sum / (RATE / 2));
    return 20 * log10(rms / (16000 / sqrt(2)));
}

int main(void) {
    struct { double freq, lo, hi; } cases[] = {
        {65,   -21, -14},   // C,  -- lowest bass note in the games
        {82,   -17, -11},   // E,
        {200,  -3.5, -2.5}, // cutoff: -3 dB
        {440,  -0.6, 0.1},  // A4
        {1000, -0.1, 0.1},
        {5000, -0.1, 0.1},
    };
    printf("200 Hz high-pass\n");
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        double g = gain_db(200, cases[i].freq);
        printf("  %5.0f Hz: %+6.2f dB\n", cases[i].freq, g);
        CHECK(g >= cases[i].lo && g <= cases[i].hi, "%.0f Hz: %+.2f dB, want %.1f..%.1f",
              cases[i].freq, g, cases[i].lo, cases[i].hi);
    }

    // block boundaries must not matter
    struct HighPass a, b;
    highpass_init(&a, 200, RATE);
    highpass_init(&b, 200, RATE);
    int16_t whole[1600], parts[1600];
    for (int i = 0; i < 1600; i++) whole[i] = parts[i] = (int16_t)lrint(12000 * sin(i * 0.01) + 3000 * sin(i * 0.3));
    highpass_process(&a, whole, 1600);
    for (int i = 0; i < 1600; i += 800) highpass_process(&b, parts + i, 800);
    int same = 1;
    for (int i = 0; i < 1600; i++) same &= whole[i] == parts[i];
    CHECK(same, "result depends on block size");

    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("all high-pass tests passed\n");
    return 0;
}
