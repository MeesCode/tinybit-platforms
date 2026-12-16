#!/usr/bin/env python3
"""audio_images.py <file.raw> <rate> <channels> [max_db]

Checks SDL disk-audio output for resampling artifacts. The engine runs at
22000 Hz, so it has no content above 11 kHz: anything the output holds between
11 kHz and rate/2 are mirror images left by the resampler. Fails if that band
is less than max_db (default 60) below the total.
"""
import sys
import numpy as np

path, rate, channels = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
max_db = float(sys.argv[4]) if len(sys.argv) > 4 else 60.0
x = np.fromfile(path, dtype="<i2").astype(float)[::channels]

n = 4096
w = np.hanning(n)
acc = np.zeros(n // 2 + 1)
for i in range(0, len(x) - n, n // 2):
    seg = x[i:i + n]
    if np.abs(seg).max() >= 50:
        acc += np.abs(np.fft.rfft(seg * w)) ** 2
f = np.fft.rfftfreq(n, 1 / rate)
total = acc.sum()
if total == 0:
    print(f"{path}: silent")
    sys.exit(1)
images = acc[f >= 11000].sum()
db = 10 * np.log10(images / total + 1e-30)
print(f"{path}: energy above 11 kHz is {-db:.1f} dB below total (need {max_db:.0f})")
sys.exit(0 if db <= -max_db else 1)
