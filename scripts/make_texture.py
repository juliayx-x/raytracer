#!/usr/bin/env python3
# makes textures/planet.ppm: a procedural planet, 512x256, equirectangular (u = longitude, v = latitude).
# stdlib only. usage: python3 scripts/make_texture.py
import math

W, H = 512, 256

def lerp(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))

def height(lon, lat):
    # sum of sines of the 3d position, so it wraps around the seam and the poles
    x = math.cos(lat) * math.cos(lon)
    y = math.sin(lat)
    z = math.cos(lat) * math.sin(lon)
    h = 0.0
    for k, (fx, fy, fz, amp) in enumerate([(2.1, 1.3, 1.7, 1.0), (4.3, 3.1, 2.7, 0.5),
                                           (8.7, 6.9, 7.3, 0.25), (17.0, 13.0, 15.0, 0.12)]):
        h += amp * math.sin(fx * x + 0.7 * k) * math.sin(fy * y + 1.3 * k) * math.sin(fz * z + 2.1 * k)
    return h

rows = []
for j in range(H):
    v = j / (H - 1)                 # 0 = top row = north pole
    lat = (0.5 - v) * math.pi       # +pi/2 .. -pi/2
    row = bytearray()
    for i in range(W):
        lon = (i / W) * 2 * math.pi
        h = height(lon, lat)
        if h < 0.05:
            c = lerp((10, 30, 110), (30, 90, 170), min(1, max(0, (h + 0.5) / 0.55)))   # ocean
        elif h < 0.12:
            c = (225, 205, 140)                                                      # beach
        else:
            c = lerp((40, 140, 50), (110, 90, 60), min(1, (h - 0.12) / 0.5))         # land to hills
        # polar caps
        if abs(lat) > 1.2 + 0.08 * math.sin(7 * lon):
            c = (245, 245, 250)
        # a red band on the equator row so orientation and wrapping are obvious
        if abs(lat) < 0.02:
            c = (200, 30, 30)
        row += bytes(int(max(0, min(255, x))) for x in c)
    rows.append(bytes(row))

with open("textures/planet.ppm", "wb") as f:
    f.write(b"P6\n%d %d\n255\n" % (W, H))
    for r in rows:
        f.write(r)
