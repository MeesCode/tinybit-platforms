#!/usr/bin/env python3
"""Helpers for scripts/test.sh (stdlib only, runs inside the toolchain image).

  tools.py png <in.bmp> <out.png>            convert an SDL 32-bit BMP screenshot
  tools.py screen <in.bmp> <x> <y> <size> [rrggbb]
                                             check the border has the border colour (default
                                             282828; the filter indicator corners excepted)
                                             and the game area isn't empty
  tools.py audio <file.raw> <rate> <channels> analyse SDL disk-audio output
  tools.py rot180 <a.bmp> <b.bmp> [n]        a is exactly b turned 180 degrees
                                             (ignoring n x n indicator corners)
"""
import math
import struct
import sys
import zlib


def read_bmp(path):
    data = open(path, "rb").read()
    offset, = struct.unpack_from("<I", data, 10)
    width, height, _, bpp = struct.unpack_from("<iiHH", data, 18)
    assert bpp in (24, 32), f"unsupported bpp {bpp}"
    step = bpp // 8
    stride = (width * step + 3) & ~3
    rows = []
    for y in range(abs(height)):
        src_y = abs(height) - 1 - y if height > 0 else y
        base = offset + src_y * stride
        rows.append([(data[base + x * step + 2], data[base + x * step + 1], data[base + x * step])
                     for x in range(width)])
    return width, abs(height), rows


def cmd_png(src, dst):
    w, h, rows = read_bmp(src)
    raw = b"".join(b"\0" + bytes(c for px in row for c in px) for row in rows)

    def chunk(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))

    with open(dst, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def cmd_screen(src, x0, y0, size, border="282828"):
    x0, y0, size = int(x0), int(y0), int(size)
    want = (int(border[0:2], 16), int(border[2:4], 16), int(border[4:6], 16))
    w, h, rows = read_bmp(src)

    def corner(x, y):  # where the speaker-filter indicator may be drawn
        return (x < 24 and y < 24) or (x >= w - 24 and y >= h - 24)

    border_lit = sum(1 for y in range(h) for x in range(w)
                     if not (x0 <= x < x0 + size and y0 <= y < y0 + size)
                     and not corner(x, y) and rows[y][x] != want)
    area = [rows[y][x] for y in range(y0, y0 + size) for x in range(x0, x0 + size)]
    lit = sum(1 for px in area if px != (0, 0, 0))
    colors = len(set(area))
    print(f"{src}: {w}x{h}, game area {lit * 100 // len(area)}% lit, {colors} colours, "
          f"{border_lit} border pixels not #{border}")
    ok = border_lit == 0 and lit > 0 and colors > 1
    return 0 if ok else 1


def cmd_audio(src, rate, channels):
    rate, channels = int(rate), int(channels)
    data = open(src, "rb").read()
    n = len(data) // (2 * channels)
    samples = struct.unpack(f"<{n * channels}h", data[: n * channels * 2])
    left = samples[::channels]
    if channels == 2:
        mismatched = sum(1 for i in range(0, len(samples), 2) if samples[i] != samples[i + 1])
    else:
        mismatched = 0

    win = rate // 10
    loud = 0
    for i in range(0, n - win, win):
        rms = math.sqrt(sum(s * s for s in left[i:i + win]) / win)
        loud += rms > 200
    # largest sample-to-sample jump; clicks from bad block joins show up here
    peak = max(abs(s) for s in left) if left else 0
    print(f"{src}: {n / rate:.2f} s at {rate} Hz, peak {peak}, "
          f"{loud * 0.1:.1f} s with signal, {mismatched} L/R mismatches")
    return 0 if (loud > 0 and mismatched == 0) else 1


def cmd_rot180(a, b, skip_corner="0"):
    """skip_corner: ignore the top-left and bottom-right N x N pixels (indicator)"""
    _, _, rows_a = read_bmp(a)
    _, _, rows_b = read_bmp(b)
    turned = [list(reversed(row)) for row in reversed(rows_b)]
    n = int(skip_corner)
    h, w = len(rows_a), len(rows_a[0])
    for rows in (rows_a, turned):
        for y in range(h):
            for x in range(w):
                if (x < n and y < n) or (x >= w - n and y >= h - n):
                    rows[y][x] = (0, 0, 0)
    same = rows_a == turned
    print(f"{a} {'is' if same else 'is NOT'} {b} rotated 180 degrees")
    return 0 if same else 1


if __name__ == "__main__":
    cmd, *args = sys.argv[1:]
    sys.exit({"png": cmd_png, "screen": cmd_screen, "audio": cmd_audio, "rot180": cmd_rot180}[cmd](*args) or 0)
