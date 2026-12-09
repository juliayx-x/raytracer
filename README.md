# raytracer

A C++ path tracer, built following [Ray Tracing in One Weekend](https://raytracing.github.io/books/RayTracingInOneWeekend.html).
Work in progress.

![Final render](renders/18-final-threaded.png)

*1200×675, 500 samples per pixel, max depth 50, on an Apple M5 (4 performance + 6 efficiency cores): 18 min 25 s single-threaded, 4 min 14 s on 10 threads (4.35×).*

## Build and run

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/raytracer > image.ppm
```

The image is written to stdout as PPM; progress and render time go to stderr.

Options: `--width N`, `--spp N`, `--depth N`, `--threads N` (0 = one per core), `--schedule static|interleaved|dynamic|tiles|pool`, `--tile N`.

## Multithreading

Each pixel's random numbers are seeded from its position, so the image is byte-identical for every thread count and schedule (`scripts/check.sh`). `scripts/tsan.sh` runs every schedule under ThreadSanitizer with no races reported.

Final scene at 400×225, 50 spp, median of 3 runs (`scripts/bench.sh`):

| Schedule | 1 thread | 2 | 4 | 6 | 8 | 10 | Speedup at 10 |
|---|---|---|---|---|---|---|---|
| static blocks | 12.46 s | 7.16 | 4.63 | 3.69 | 3.06 | 2.90 | 4.29× |
| interleaved rows | 12.46 s | 6.21 | 3.97 | 3.25 | 2.76 | 2.74 | 4.55× |
| dynamic rows | 12.46 s | 6.21 | 4.07 | 3.24 | 2.74 | 2.71 | 4.61× |
| 16×16 tiles | 12.46 s | 6.18 | 3.99 | 3.25 | 2.70 | 2.68 | **4.66×** |
| thread pool (rows) | 12.46 s | 6.25 | 4.04 | 3.30 | 2.76 | 2.72 | 4.58× |

![Speedup plot](bench/speedup.svg)

- Static blocks fall behind because the top of the image is mostly cheap sky: at 2 threads it's 1.74× while the others reach 2.0×.
- Nothing reaches 10× because 6 of the 10 cores are efficiency cores and clock speeds drop when every core is busy. Up to 4 threads (the performance cores) scaling is close to linear.
- Switching hit records from `shared_ptr<material>` to a borrowed `material*` (no atomic ref counting per hit) took 10 threads from 3.30 s to 2.91 s with dynamic rows.

## Progress

- [x] Output an image, vec3, color
- [x] Rays, camera, sphere intersection
- [x] Surface normals, hittable objects, camera class
- [x] Antialiasing, diffuse materials
- [x] Metal, glass, positionable camera, defocus blur
- [x] Multithreading
