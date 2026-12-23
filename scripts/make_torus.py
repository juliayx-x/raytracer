#!/usr/bin/env python3
# writes a torus as an obj file, with quad faces. usage: scripts/make_torus.py [out.obj]
import math
import sys

big_r, small_r = 1.0, 0.4     # ring radius, tube radius
nu, nv = 64, 32               # segments around the ring, around the tube
out = sys.argv[1] if len(sys.argv) > 1 else "models/torus.obj"

with open(out, "w") as f:
    f.write("# torus, %d x %d quads\n" % (nu, nv))
    for i in range(nu):
        a = 2 * math.pi * i / nu
        for j in range(nv):
            b = 2 * math.pi * j / nv
            r = big_r + small_r * math.cos(b)
            f.write("v %.5f %.5f %.5f\n" % (r * math.cos(a), small_r * math.sin(b), r * math.sin(a)))
    for i in range(nu):
        for j in range(nv):
            # counter-clockwise seen from outside, wrapping around at the ends
            v00 = i * nv + j + 1
            v10 = ((i + 1) % nu) * nv + j + 1
            v11 = ((i + 1) % nu) * nv + (j + 1) % nv + 1
            v01 = i * nv + (j + 1) % nv + 1
            f.write("f %d %d %d %d\n" % (v00, v01, v11, v10))
