#!/usr/bin/env python3
"""Compare a full-detail idle F7 screen from smoke.py to tests/film.c sample.

The first frame in PIPE.RAW is an idling engine with a stationary tire.
The puff and status strip depend on timing. Check every other displayed
pixel, including the repeats at fractional vertical scaling.
"""
import argparse
from pathlib import Path


def rgb(index):
    base = 85 if index & 8 else 0
    if index == 6:
        return (170, 85, 0)
    return tuple(base + (170 if index & bit else 0) for bit in (4, 2, 1))


def check(first, image):
    magic, size, maximum, data = image.read_bytes().split(b"\n", 3)
    width, height = map(int, size.split())
    if (magic != b"P6" or maximum != b"255" or
            (width, height) not in ((320, 200), (640, 350), (640, 480)) or
            len(data) != width * height * 3):
        raise ValueError(f"Unexpected QEMU image format in {image}")
    # QEMU's conversion from six-bit DAC values can round 85 / 170
    # to 87 / 168. The closest alternative palette channel is 85 away.
    palette = [rgb(i) for i in range(16)]
    count = 0
    for y in range(182):
        for x in range(320):
            if x < 96 and 76 <= y < 116:
                continue
            pair = first[y * 160 + x // 2]
            color = palette[(pair & 15) if x & 1 else (pair >> 4)]
            for j in range(y * height // 200, (y + 1) * height // 200):
                for i in range(x * width // 320, (x + 1) * width // 320):
                    pos = (j * width + i) * 3
                    if any(abs(data[pos + c] - color[c]) > 3 for c in range(3)):
                        raise ValueError(f"{image} differs at display ({i}, {j}) "
                                         f"from camera ({x}, {y})")
                    count += 1
    print(f"{image} matched {count:,} static image pixels at {width}x{height}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("images", type=Path, nargs="+")
    args = parser.parse_args()
    with args.trace.open("rb") as f:
        frame = f.read(32000)
    if len(frame) != 32000:
        parser.error("Missing first packed frame")
    for path in args.images:
        check(frame, path)
