"""Measure the red valve in a native 256×192 RGB capture of the opening shot."""

import argparse
from pathlib import Path


def measure(pixels):
    width, height = 256, 192
    if len(pixels) != width*height*3:
        raise ValueError("expected a 256×192 RGB24 image")
    points = []
    for pixel in range(width*height):
        red, green, blue = pixels[pixel*3:pixel*3+3]
        if red >= 60 and red-green > 32 and red-blue > 32 and red > green*2 and red > blue*2:
            points.append((pixel%width, pixel//width))
    if not points:
        return 0, None
    x, y = zip(*points)
    return len(points), (min(x), min(y), max(x), max(y))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("frames", type=Path, nargs="+")
    args = parser.parse_args()
    for frame in args.frames:
        count, bounds = measure(frame.read_bytes())
        print(frame.name, count, bounds)


if __name__ == "__main__":
    main()
