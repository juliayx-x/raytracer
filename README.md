# raytracer

A C++ path tracer, built following [Ray Tracing in One Weekend](https://raytracing.github.io/books/RayTracingInOneWeekend.html).
Work in progress.

![Final render](renders/18-final-threaded.png)

*1200×675, 500 samples per pixel, max depth 50, on an Apple M5 (4 performance + 6 efficiency cores): 18 min 25 s single-threaded, 4 min 14 s on 10 threads (4.35×, measured together). In a later session: 147 s on 10 threads without the BVH, 40 s with it.*

## Build and run

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/raytracer > image.ppm
```

The image is written to stdout as PPM; progress and render time go to stderr.

Options: `--width N`, `--spp N`, `--depth N`, `--threads N` (0 = one per core), `--schedule static|interleaved|dynamic|tiles|pool`, `--tile N`, `--bvh 0|1` (default 1), `--grid N` (sphere grid is 2N by 2N cells, default 11).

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
- Nothing reaches 10× because 6 of the 10 cores are efficiency cores and clock speeds drop when every core is busy. 2 threads scale almost perfectly (2.0×), 4 threads give 3.1×.
- Switching hit records from `shared_ptr<material>` to a borrowed `material*` (no atomic ref counting per hit) took 10 threads from 3.30 s to 2.91 s with dynamic rows.

## BVH

Without a BVH every ray tests every sphere. `bvh_node` sorts the scene into a binary tree of axis-aligned bounding boxes (split along the longest axis of each group, at the median), so a ray that misses a box skips everything inside it and a hit costs roughly log(n) box tests. It returns exactly the same closest hits as the plain list: the image is byte-identical with `--bvh 0` and `--bvh 1` (checked in `scripts/check.sh`).

Time against scene size, 200×112, 100 spp, 10 threads, median of 3 (`scripts/bench_bvh.sh`; `--grid N` scales the sphere count):

| Spheres | List | BVH | Speedup |
|---|---|---|---|
| 20 | 0.095 s | 0.104 s | 0.9× |
| 100 | 0.203 s | 0.163 s | 1.2× |
| 484 | 0.919 s | 0.276 s | 3.3× |
| 1939 | 4.09 s | 0.364 s | 11× |
| 7745 | 17.7 s | 0.431 s | 41× |

The list grows linearly with the sphere count; the BVH grows roughly with log(n). With only 20 spheres the extra box tests cost more than they save.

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
- Nothing reaches 10× because 6 of the 10 cores are efficiency cores and clock speeds drop when every core is busy. 2 threads scale almost perfectly (2.0×), 4 threads give 3.1×.
- Switching hit records from `shared_ptr<material>` to a borrowed `material*` (no atomic ref counting per hit) took 10 threads from 3.30 s to 2.91 s with dynamic rows.

## BVH

Without a BVH every ray tests every sphere. `bvh_node` sorts the scene into a binary tree of axis-aligned bounding boxes (split along the longest axis of each group, at the median), so a ray that misses a box skips everything inside it and a hit costs roughly log(n) box tests. It returns exactly the same closest hits as the plain list: the image is byte-identical with `--bvh 0` and `--bvh 1` (checked in `scripts/check.sh`).

Time against scene size, 200×112, 10 spp, 10 threads, median of 3 (`scripts/bench_bvh.sh`; `--grid N` scales the sphere count):

| Spheres | List | BVH | Speedup |
|---|---|---|---|
| 20 | 0.021 s | 0.025 s | 0.9× |
| 100 | 0.025 s | 0.025 s | 1.0× |
| 484 | 0.075 s | 0.025 s | 3.0× |
| 1939 | 0.315 s | 0.047 s | 6.8× |
| 7745 | 1.146 s | 0.052 s | 22× |

The list grows linearly with the sphere count and the BVH barely moves. At the small sizes the run is dominated by fixed costs, so the BVH shows no gain (the 0.025 s floor is the same in both columns).

Final scene at 400×225, 50 spp, median of 3:

| | List | BVH | Speedup |
|---|---|---|---|
| 1 thread | 6.40 s | 2.20 s | 2.9× |
| 10 threads | 1.45 s | 0.436 s | 3.3× |

The full 1200×675, 500 spp render on 10 threads: **147 s with the list, 40 s with the BVH (3.7×)**, both timed in the same session.

The Mac ran about twice as fast in this session as when the multithreading table was measured: the milestone 6 binary itself took 6.47 s here for the run listed there as 12.46 s. Compare numbers within one table, not across tables.

## Progress

- [x] Output an image, vec3, color
- [x] Rays, camera, sphere intersection
- [x] Surface normals, hittable objects, camera class
- [x] Antialiasing, diffuse materials
- [x] Metal, glass, positionable camera, defocus blur
- [x] Multithreading
- [x] BVH
