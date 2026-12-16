#include "highpass.h"

#include <math.h>

// RBJ audio-EQ-cookbook high-pass with Q = 1/sqrt(2) (Butterworth).
void highpass_init(struct HighPass* f, double cutoff_hz, int rate) {
    double w0 = 2.0 * M_PI * cutoff_hz / rate;
    double cosw = cos(w0);
    double alpha = sin(w0) / (2.0 * M_SQRT1_2);
    double a0 = 1.0 + alpha;

    f->b0 = (float)((1.0 + cosw) / 2.0 / a0);
    f->b1 = (float)(-(1.0 + cosw) / a0);
    f->b2 = f->b0;
    f->a1 = (float)(-2.0 * cosw / a0);
    f->a2 = (float)((1.0 - alpha) / a0);
    highpass_reset(f);
}

void highpass_reset(struct HighPass* f) {
    f->x1 = f->x2 = f->y1 = f->y2 = 0.0f;
}

void highpass_process(struct HighPass* f, int16_t* samples, size_t count) {
    for (size_t i = 0; i < count; i++) {
        float x = samples[i];
        float y = f->b0 * x + f->b1 * f->x1 + f->b2 * f->x2 - f->a1 * f->y1 - f->a2 * f->y2;
        f->x2 = f->x1;
        f->x1 = x;
        f->y2 = f->y1;
        f->y1 = y;
        samples[i] = (int16_t)(y > 32767.0f ? 32767 : y < -32768.0f ? -32768 : lrintf(y));
    }
}
