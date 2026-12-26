#!/usr/bin/env python3
"""root mean square error between two P3 ppm files, over the 0-255 channel values.
usage: scripts/rmse.py a.ppm b.ppm"""
import math
import sys


def read_ppm(path):
    tokens = open(path).read().split()
    if tokens[0] != "P3":
        sys.exit(path + ": not a P3 ppm")
    w, h = int(tokens[1]), int(tokens[2])
    values = list(map(int, tokens[4:]))
    if len(values) != w * h * 3:
        sys.exit(path + ": wrong number of pixel values")
    return w, h, values


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    wa, ha, a = read_ppm(sys.argv[1])
    wb, hb, b = read_ppm(sys.argv[2])
    if (wa, ha) != (wb, hb):
        sys.exit("images are different sizes")
    total = sum((x - y) ** 2 for x, y in zip(a, b))
    print("%.3f" % math.sqrt(total / len(a)))


main()
