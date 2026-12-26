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

Options: `--width N`, `--spp N`, `--depth N`, `--threads N` (0 = one per core), `--schedule static|interleaved|dynamic|tiles|pool`, `--tile N`, `--bvh 0|1` (default 1), `--obj path` (add an OBJ mesh to the scene), `--scene final|textures|cornell|file.json` (default final; see Scene files), `--sample-lights 0|1` (default 1; aim rays at the lamps in scenes that have some), `--grid N` (sphere grid is 2N by 2N cells, default 11).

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

Final scene at 400×225, 50 spp, median of 3:

| | List | BVH | Speedup |
|---|---|---|---|
| 1 thread | 6.40 s | 2.20 s | 2.9× |
| 10 threads | 1.45 s | 0.436 s | 3.3× |

The full 1200×675, 500 spp render on 10 threads: **147 s with the list, 40 s with the BVH (3.7×)**, both timed in the same session.

The Mac ran about twice as fast in this session as when the multithreading table was measured: the milestone 6 binary itself took 6.47 s here for the run listed there as 12.46 s. Compare numbers within one table, not across tables.

## Triangle meshes

`triangle` uses Möller–Trumbore: solve for the hit distance and the barycentric coordinates in one go, with no precomputed plane. `load_obj` reads `v` and `f` lines (any `i`, `i/t`, `i/t/n` or `i//n` form, negative indices, quads and bigger faces fan-triangulated) and adds one triangle per face. The BVH treats triangles like any other object, so thousands of them stay cheap.

`--obj models/torus.obj` adds a 4096-triangle torus (from `scripts/make_torus.py`) in front of the big spheres:

![Torus mesh](renders/19-mesh.png)

400×225, 50 spp, 10 threads, median of 3, with the torus in the scene (485 spheres + 4096 triangles):

| | Time |
|---|---|
| BVH | 1.17 s |
| list (`--bvh 0`) | 62.6 s |

That is 54× faster with the BVH. Without `--obj` the image is byte-identical to before.

## Textures

Materials ask a `texture` for their colour instead of holding one. `texture::value(u, v, p)` gets the surface coordinates and the hit point, so a texture can be defined on the surface or in space. A hit record now carries `u, v` (spheres use latitude/longitude, triangles use their barycentric coordinates).

- `solid_color`: one colour everywhere. `lambertian(color)` wraps it, so old scenes are unchanged.
- `checker_texture`: alternates two textures by the parity of `floor(p / scale)`. It uses the 3D position, so it works on any shape.
- `noise_texture`: Perlin gradient noise (256 random unit vectors, permuted lattice, smoothed trilinear blend), with 7 octaves of turbulence feeding a sine, which gives the marble stripes. The tables use random numbers, so it is built on the main thread while the scene is set up.
- `image_texture`: looks up a pixel by `(u, 1 - v)`, and squares the value to go from the image's gamma encoding to linear light (the renderer encodes with sqrt). A missing file gives solid cyan.

There is no stb_image: downloading a library for one file format was not worth it, so `src/image.h` reads P3 and P6 PPM files itself (about 70 lines). `scripts/make_texture.py` generates `textures/planet.ppm` (512x256, 384 KB), a procedural planet with a red equator line and polar caps, which makes wrong orientation or a seam easy to spot.

`--scene textures` renders a checker ground, a marble sphere, the planet and a metal sphere:

![Textures](renders/20-textures.png)

600 wide, 100 spp, 10 threads, BVH: 2.56 s. Without `--scene` the image is byte-identical to before (also with `--obj`).

## Scene files

`--scene path.json` loads the camera, textures, materials and objects from a JSON file. `--width`, `--spp` and the other options still apply on top of the file, in any argument order.

```json
{ "camera":    { "aspect_ratio": 1.7777, "image_width": 400, "samples_per_pixel": 100, "max_depth": 50, "vfov": 20,
                 "lookfrom": [13,2,3], "lookat": [0,0,0], "vup": [0,1,0], "defocus_angle": 0.6, "focus_dist": 10 },
  "textures":  { "checker": { "type": "checker", "scale": 0.32, "even": [0.2,0.3,0.1], "odd": [0.9,0.9,0.9] },
                 "marble":  { "type": "noise", "scale": 4 },
                 "planet":  { "type": "image", "file": "textures/planet.ppm" } },
  "materials": { "ground": { "type": "lambertian", "texture": "checker" },
                 "red":    { "type": "lambertian", "albedo": [0.7,0.1,0.1] },
                 "gold":   { "type": "metal", "albedo": [0.8,0.6,0.2], "fuzz": 0.05 },
                 "glass":  { "type": "dielectric", "ior": 1.5 } },
  "objects":   [ { "type": "sphere", "center": [0,-1000,0], "radius": 1000, "material": "ground" },
                 { "type": "triangle", "a": [0,0,0], "b": [1,0,0], "c": [0,1,0], "material": "red" },
                 { "type": "mesh", "file": "models/torus.obj", "scale": 0.6, "offset": [2,0.6,2.5], "material": "gold" } ] }
```

Every camera field is optional (the defaults stay if it is missing). Materials and textures are referenced by name; an unknown name or type prints a message and exits. Mesh triangles are added to the world one by one so the BVH can split them. Files are looked up next to the JSON file first, then in the working directory. Textures are built in file order, before the objects, because the noise texture draws random numbers.

```bash
./build/raytracer --scene scenes/showcase.json --width 600 --spp 100 > showcase.ppm
```

![Showcase](renders/21-showcase.png)

`scenes/textures.json` reproduces `--scene textures` exactly (byte-identical output). `scenes/showcase.json` has every material, a texture of each kind, the torus, and two triangles (one is a mirror backdrop); 600 wide, 100 spp, 10 threads: 2.8 s.

The loader also knows `quad` (`q`, `u`, `v`), `box` (`a`, `b`, optional `rotate_y` in degrees and `translate`), the `diffuse_light` material (`emit`), a camera `background`, and a `lights` array of shapes to sample (see Lights and importance sampling).

The parser (`src/json.h`, 261 lines) is written by hand instead of using nlohmann/json: it is one recursive-descent class, there is nothing to download, and the project still builds from a compiler and CMake. Errors report the line and column.

## Lights and importance sampling

`diffuse_light` is a material that only emits (from its front face; the back is a dark plate), and a camera can have a `background` colour instead of the sky. The ray colour is now `emitted + attenuation * (colour of the next ray)`. `quad` (a corner and two edge vectors, hit by intersecting the plane and checking the two edge coordinates are in [0,1]) and `box` (6 quads) are the shapes for a room, `translate` and `rotate_y` move an object by moving the ray the other way. `--scene cornell` (also `scenes/cornell.json`, byte-identical output) is the classic 555 unit Cornell box with a small lamp in the ceiling.

A small lamp is a problem for plain path tracing: a bounce in a random direction only finds it by luck, so most samples are black and the image is noise. The fix is to send half the bounces at the lamp on purpose. That is biased towards the lamp, so every sample is divided by the density it was picked with (and multiplied by what the material would have picked it with, `scattering_pdf`), which keeps the average correct:

- `pdf` is a density over directions: `value(direction)` and `generate()`. `cosine_pdf` is the diffuse surface's own distribution (cos / pi around the normal, built on an orthonormal basis `onb`), `hittable_pdf` aims at a shape (`quad` converts area to solid angle, `sphere` samples the cone it covers, `hittable_list` averages its members), and `mixture_pdf` flips a coin between two of them.
- A mixture of the light pdf and the cosine pdf is used, not the light pdf alone: where the light pdf is 0 (everything that does not point at the lamp) the cosine half still covers the hemisphere, so indirect light is not lost and no sample is divided by 0.
- Mirrors and glass have one possible direction, so they skip the pdf (`scatter_record::skip_pdf`) and give the ray directly.
- Samples that come out NaN or infinite are dropped (the pixel is still divided by the full sample count).
- The camera takes an optional `lights` list. The scene file's `"lights"` array (or the built-in cornell scene) fills it, `--sample-lights 0` turns it off. Without lights the old code path runs unchanged, so every earlier scene is byte-identical (default, `--scene textures`, `scenes/*.json`, `--obj`).

300x300 Cornell box, 10 threads, RMSE against a reference rendered with light sampling at 8192 spp (166 s), over the 0-255 values (`scripts/rmse.py`):

| spp | uniform: time | uniform: RMSE | light sampling: time | light sampling: RMSE |
|----:|--------------:|--------------:|---------------------:|---------------------:|
| 16  | 0.54 s | 65.0 | 0.28 s | 17.3 |
| 64  | 2.14 s | 41.5 | 1.15 s | 9.2 |
| 256 | 9.44 s | 20.0 | 5.25 s | 4.7 |

Light sampling at 16 spp is already less noisy than uniform at 256 (17.3 vs 20.0), at a thirtieth of the time. It is also faster per sample: rays that go to the lamp end the path quickly. 64 spp, uniform (left) and light sampled (right):

![Uniform, 64 spp](renders/23-cornell-64spp-uniform.png) ![Light sampled, 64 spp](renders/24-cornell-64spp-light.png)

600x600, 1500 spp, light sampled, 10 threads: 115 s:

![Cornell box](renders/22-cornell.png)

## Tests

```bash
cmake --build build && ctest --test-dir build
```

91 tests in `tests/` (about 0.5 s): vec3 math, interval, ray, sphere and triangle hits (normals, uv, grazing, inside, `ray_t` limits), aabb slabs, reflect/refract/glass total internal reflection, lambertian scatter, textures (checker, image, perlin, missing file), BVH against the plain list on 200 random spheres and 1000 rays, the OBJ loader (quads, `i/t/n` and `i//n` tokens, negative indices, bad files), a tiny render that must be pixel-identical for 1 or 4 threads on every schedule, the JSON parser (scalars, escapes, exponents, malformed input) the scene loader, quads and boxes, instances, and the pdf classes (cosine pdf integrates to 1, quad and sphere densities, light sampling against plain path tracing).

The harness is `tests/test.h` (about 60 lines: a `TEST` macro that registers into a list, `CHECK` and `CHECK_NEAR` that report file:line and keep going) instead of Catch2 or GoogleTest, so there is nothing to download and the project still builds from a bare compiler and CMake.

## Progress

- [x] Output an image, vec3, color
- [x] Rays, camera, sphere intersection
- [x] Surface normals, hittable objects, camera class
- [x] Antialiasing, diffuse materials
- [x] Metal, glass, positionable camera, defocus blur
- [x] Multithreading
- [x] BVH
- [x] Triangle meshes + OBJ
- [x] Textures
- [x] Unit tests
- [x] JSON scene files
- [x] Lights + importance sampling
