#ifndef HIGHPASS_H
#define HIGHPASS_H

#include <stdint.h>
#include <stddef.h>

// Second-order Butterworth high-pass (biquad, direct form I) for int16 audio.
//
// The Mini+'s small speaker cannot move enough air below a few hundred Hz;
// sine bass lines at 65-150 Hz (TinyBit music goes that low) push the cone
// to its limits and it rattles, which sounds like buzz. Removing what the
// speaker cannot play anyway keeps the rest clean.
struct HighPass {
    float b0, b1, b2, a1, a2;
    float x1, x2, y1, y2;
};

void highpass_init(struct HighPass* f, double cutoff_hz, int rate);
void highpass_reset(struct HighPass* f);
void highpass_process(struct HighPass* f, int16_t* samples, size_t count);

#endif
