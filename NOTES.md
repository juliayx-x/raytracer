# Dev notes

## Milestone 1: pixels out (ch 2–3)
- PPM writer + progress indicator. progress goes to std::clog so it doesn't end up in the image file.
- bug: added the progress loop as a second copy of the render loop, so every pixel got written twice under a 256x256 header. fix was one loop with the clog line at the top.
- .gitignore lines had leading spaces so none of the rules matched (.idea and image.ppm were still tracked).
- vec3 + color: color and point3 are just aliases of vec3, operator overloading makes the math read like the formulas.

## Milestone 2: first rays (ch 4–5)
- ray = origin + t*dir. camera at origin looking down -z, viewport 2 units tall at z = -1.
- viewport v vector is negative because image rows go top -> bottom but y points up.
- sphere hit test: plug the ray into |P - C|^2 = r^2, get a quadratic in t, discriminant tells hit/miss.

## Milestone 3: scene structure (ch 6–7)
- shade by normal: 0.5 * (n + 1) maps each component from [-1,1] to [0,1]. quick way to see if normals are right.
- simplified quadratic with b = -2h, so t = (h - sqrt(h*h - a*c)) / a.
- hittable = abstract base class with a virtual hit(). sphere and hittable_list both implement it, so ray_color doesn't care what it's hitting.
- hittable_list keeps the closest hit by shrinking the interval max to the closest t so far.
- normals always point against the ray, front_face remembers which side was hit (needed later for glass).
- ground = sphere of radius 100 centred at y = -100.5.
- moved all the camera/viewport code into a camera class. checked with cmp that the output was byte-identical to before.

## Milestone 4: light transport (ch 8–9)
- antialiasing: average samples_per_pixel random rays through each pixel (box filter). only ~350 pixels changed, all on the sphere's outline.
- random_double uses std::mt19937 with the default seed, so the same code always gives the same image (cmp works). it's a static shared generator though, so it has to become thread_local before multithreading.
- diffuse: on a hit, bounce in a random direction and return 0.5 * whatever that ray sees. recursion stops at max_depth and returns black.
- shadow acne: bounced rays re-hit the surface they started on because of floating point error. fixed with interval(0.001, inf). sphere pixels went from ~36 to ~61, and render time dropped from 2.6s to 1s since rays stopped wasting bounces.
- lambertian (normal + random_unit_vector) instead of uniform hemisphere: directions bunch around the normal (cos theta). contact shadow under the sphere got darker.
- gamma: maths is in linear light, sqrt only when writing the file. without it the image looks way too dark (sphere went from 61 to 125).
- baseline: 400x225, 100 spp, max depth 50, release build: 0.96s (median of 3) on Apple M5, 10 cores.

## Milestone 5: materials and camera (ch 10–14)
- material is its own abstract class with scatter(). sphere holds a shared_ptr<material>, hit_record carries it to the camera. camera just calls rec.mat->scatter() and doesn't know about any specific material.
- moving diffuse into lambertian was byte-identical to the milestone 4 render. same for adding vfov and lookfrom/lookat with default settings.
- near_zero: normal + random_unit_vector can cancel out, fall back to the normal.
- metal: reflect = v - 2*dot(v,n)*n. fuzz adds a random nudge, rays nudged into the surface get absorbed.
- glass: refract with snell's law, front_face picks 1/1.5 vs 1.5. total internal reflection when ratio*sin(theta) > 1. schlick gives the chance of reflecting instead. hollow glass = inner sphere with index 1/1.5 (air inside glass).
- camera basis: w = unit(lookfrom - lookat), u = unit(cross(vup, w)), v = cross(w, u).
- defocus: rays start from a random point on a lens disk and aim at the focus plane, so only things at focus_dist are sharp.
- final scene: ~480 spheres, 1200x675, 500 spp, depth 50. 1105s (18m25s) single-threaded release on Apple M5. this is the baseline for multithreading.

## Milestone 6: multithreading
- framebuffer first: render into a vector<color>, write the PPM at the end. single-threaded and byte-identical (cmp), so the structure change was proven before any threads.
- also split render into render_row / render_pixel, and added --width/--spp/--threads/--schedule flags so test renders are quick.
- rng: thread_local generator, then reseed it per pixel from j*width+i. a pixel gets the same random numbers whatever thread renders it, so every schedule and thread count gives the exact same image (scripts/check.sh). the image changed once (new seeds), that became the new reference. reseeding costs ~3% at 20 spp, nothing at 500.
- first try at threads gave no speedup at all: a python replace silently didn't match, so the loop was still single-threaded. user time = real time gave it away.
- schedules: static blocks, interleaved rows, dynamic rows (atomic fetch_add counter), 16x16 tiles, thread pool (mutex + condition_variable queue, one job per row).
- progress: workers bump an atomic pixel counter, only the main thread prints.
- tsan: 0 races on every schedule. sanity check: put the static shared rng back in a scratch copy and tsan reported thousands of races, so the tool does work here.
- hit_record held a shared_ptr<material>, so every hit did atomic ref count updates on counters shared by all threads. switched to a borrowed material* (scene owns materials and outlives the render). 10 threads: 3.30s -> 2.91s, image identical.
- bench (400x225, 50 spp, median of 3): 1 thread 12.46s. at 10 threads static 2.90s, interleaved 2.74, dynamic 2.71, tiles 2.68 (4.66x), pool 2.72. static is worst because the top of the image is cheap sky (1.74x at 2 threads vs 2.0x for the rest).
- ceiling ~4.6x on 10 cores: M5 has 4 performance + 6 efficiency cores and clocks drop under all-core load. 2 threads 2.0x, 4 threads 3.1x, 8 threads 4.6x.
- final scene with tiles on 10 threads: 254s vs 1105s single-threaded (4.35x).
- didn't try openmp: apple clang has no libomp unless installed (brew install libomp).

## Milestone 7: BVH
- aabb is one interval per axis. slab test: for each axis find the t range where the ray is between the two planes, shrink ray_t to the overlap, miss as soon as the range is empty. 1/direction is inf when parallel to an axis, and the comparisons still work out.
- every hittable gets bounding_box(). sphere is center +- radius, list grows its box in add().
- bvh_node splits a group in two and keeps the box around both. a ray that misses a node's box skips the whole subtree, so a hit is about log(n) box tests instead of n sphere tests. leaf with one object points both children at it, so hit() never checks for null.
- hit(): the right child gets the interval shrunk to the left hit, same as the list does with closest.
- first version split on a random axis, then switched to the longest axis of the group's box. both give the same image. longest axis also takes the random numbers out of the build.
- byte-identical to the plain list at 400x20spp, before and after both versions, and with --bvh 0. the closest hit doesn't depend on search order. the bvh is built after the scene so random_int doesn't shift the scene's random numbers.
- main had to parse the cli before building the scene so --grid and --bvh could work. also now prints "Spheres: N" to stderr.
- scaling bench first used 10 spp, but bvh times all landed on ~0.025s: that's the 20 ms sleep in the progress loop, not the render. reran at 100 spp: 20 spheres 0.095s list vs 0.104s bvh, 484: 0.92 vs 0.28, 1939: 4.09 vs 0.36, 7745: 17.7 vs 0.43 (41x). list is linear, bvh is almost flat. below ~100 spheres there's no gain.
- standard bench (400x225, 50spp): 1 thread 6.40s -> 2.20s, 10 threads 1.45s -> 0.436s.
- final scene 1200x675 500spp on 10 threads, same session: 147s list vs 40.0s bvh (3.7x).
- surprising: the list baseline took 6.4s at 1 thread where milestone 6 measured 12.46s. rebuilt the milestone 6 commit and it also took 6.47s, so the machine was just slower that day (power mode / heat), not the code. only compare numbers measured in the same session.
- check.sh passes with the bvh, tsan reports 0 races on every schedule.

## Milestone 8: triangle meshes
- triangle is moller-trumbore: edges e1, e2 from vertex a, solve origin + t*dir = a + u*e1 + v*e2 with cross products. parallel rays (|det| < 1e-8) miss. normal is cross(e1,e2), set_face_normal flips it for back hits.
- a flat triangle has a zero-thickness box on an axis and the slab test can miss it, so aabb got pad_to_minimums() (0.0001 on any thin axis).
- load_obj handles v and f only, f tokens i, i/t, i/t/n, i//n, negative indices, fan triangulation for quads and up. everything else is ignored. a bad index drops that face.
- models/torus.obj comes from scripts/make_torus.py: 64x32 quads written as 4-vertex faces = 4096 triangles, so the fan code runs.
- sanity check before wiring it up: one red triangle in the scene rendered and showed up (also in the reflections).
- without --obj the image is byte-identical to the previous commit (cmp at 400 wide, 20 spp). mesh is added after the scene so random numbers don't shift.
- first version added the loaded list as one object, which made the bvh treat all 4096 triangles as a single leaf (linear scan). adding the triangles to the world one by one lets the bvh split them.
- bench (400x225, 50spp, 10 threads, median of 3, torus scene): bvh 1.17s vs list 62.6s (54x).
- 600 wide, 100 spp torus render: 5.9s. check.sh passes, tsan 0 races on every schedule.

## Milestone 9: textures
- texture is a base class with value(u, v, p). solid_color, checker_texture (floor(p/scale) parity, works in 3d so no uv needed), noise_texture, image_texture. lambertian holds a shared_ptr<texture>; the color constructor wraps a solid_color.
- hit_record got u, v. sphere uses the book's theta/phi mapping on the outward normal. triangle just puts its barycentric u, v there (no vertex uvs from the obj yet, so meshes can't carry an image properly).
- perlin: gradient noise with 256 random unit vectors, 3 permutation tables, hermite-smoothed trilinear blend, turbulence of 7 octaves. it draws random numbers when built, so it is only built in the textures scene and the default scene's random sequence is untouched.
- no stb_image (no downloads). wrote a ppm reader for P3 and P6 in src/image.h. handles comments and maxval below 255. picture comes from scripts/make_texture.py: 512x256 planet from sine sums of the 3d position so the longitude seam and poles wrap cleanly, red equator line to show orientation. file is 384 KB.
- image values are squared to get linear colour, since the output is gamma-encoded with sqrt.
- default render and --obj render are byte-identical to the commit before (cmp at 400 wide, 20 spp). check.sh passes, tsan 0 races on every schedule (and on the textures scene, pool, 100 wide).
- textures scene 600 wide, 100 spp, 10 threads: 2.56 s. planet came out upright with the north cap on top on the first try (v is flipped when sampling).
- my first png converter failed on the output: the renderer writes P3 ascii, not P6, so it printed noise until I parsed ascii.
- main.cc: the final scene moved into final_scene(), textures_scene() sits next to it, --scene picks one.

## Milestone 10: unit tests
- no catch2/googletest (no downloads): tests/test.h is a registry plus TEST, CHECK, CHECK_NEAR (~60 lines). checks record file:line and keep going, test_main prints ok/FAIL per test and returns 1 on any failure. ctest runs it as one test, `unit`.
- 44 tests in 5 files, whole suite about 0.3 s. debug and release both build with 0 warnings. main raytracer target untouched.
- the camera writes the image to std::cout, but swapping cout/clog rdbufs in the test captures it, so the determinism check (1 thread vs 4, every schedule, 16 px wide, 2 spp) runs as a unit test too. scripts/check.sh still covers full-size images.
- bvh vs list: exact equality of t on 1000 rays against 200 spheres, as expected since the closest hit doesn't depend on order. my first scene was too sparse (under 100 rays hit anything), so the test would have proved little; shrank the region.
- the checker and image tests rely on floor and clamp behaviour, so negative coordinates and u=1 / v=0 are checked on purpose.
- no bugs found in src/.

## Milestone 11: scene files
- no nlohmann/json (no downloads). src/json.h is a recursive-descent parser: json value is a tagged struct (type, bool, double, string, items, members). objects are a vector of key/value pairs, not a map, so keys stay in file order.
- errors throw runtime_error with line and column (computed from the position when it fails, so the happy path doesn't count lines). handles escapes incl. \uXXXX (written out as utf-8, surrogate pairs not combined), exponents, nesting, trailing garbage.
- scene_loader.h reads camera (all fields optional), named textures, named materials, then objects (sphere, triangle, mesh). any bad name, type or file prints the reason and load_scene returns false; main exits 1.
- textures are built in file order before the objects: the noise texture draws random numbers, so the rng sequence matches the hardcoded textures scene.
- mesh triangles are added one at a time, same reason as before (a nested list is one bvh leaf).
- file paths: next to the json file first, then the working directory. scenes/textures.json says textures/planet.ppm and finds it through the fallback.
- main.cc: the cli values (--width, --spp, --depth, --threads, --tile) now go into optionals and are applied after the scene is loaded, so a scene's camera can't override them and the argument order doesn't matter.
- checks: --scene scenes/textures.json is byte-identical to --scene textures (400 wide, 20 spp), also with the flags in the other order. default scene and --obj render are byte-identical to the build before this milestone.
- scenes/showcase.json first render had the camera too close and cropped the mirror sphere and a triangle; pulled back and raised the vfov. 600 wide, 100 spp: 2.8 s.
- 57 tests now (json parser, loader, mesh paths, bad material/type/syntax/missing file).

## Milestone 12: lights
- quad is the book's: plane n = cross(u,v), D = dot(n,q), w = n/dot(n,n); alpha = dot(w, cross(p-q, v)), beta = dot(w, cross(u, p-q)), inside if both in [0,1]. box is a hittable_list of 6 quads. flat boxes are padded by pad_to_minimums like the triangle.
- translate and rotate_y move the ray instead of the object. rotate_y's box is the box of the 8 rotated corners, so a rotated box has a looser bbox (and test sizes need 1e-3 slack because of the padding).
- material::emitted defaults to black, diffuse_light emits from the front face only. camera got an optional background (std::optional<color>), unset = sky, so old scenes are untouched.
- emitted takes (r_in, rec, u, v, p) like the later book version, not (u, v, p), so the lamp can check front_face.
- cornell: first render had green on the left. camera right is -x with this lookfrom, so green at x=555 lands on the left. swapped so red is left, which is the classic picture. the scene is built in main.cc and in scenes/cornell.json, cmp says they are byte-identical.
- scene file "lights" are built like objects but go to a separate list, not the world, so a lamp has to be listed twice (objects and lights).
- onb, pdf.h: cosine/sphere/hittable/mixture. hittable got pdf_value and random with defaults 0 and (1,0,0), so shapes that cannot be sampled are just never hit by a light ray. quad is dist^2/(cos*area), sphere samples the cone. sphere when the origin is inside falls back to uniform (the cone formula would take sqrt of a negative).
- new scatter(r, rec, scatter_record&) next to the old one, so the old path (and its random number use) is exactly as before. metal and dielectric reuse their old scatter and set skip_pdf. only lambertian makes a cosine_pdf.
- ray_color_lit is used only when the camera has lights. non finite samples are dropped per sample (the pixel still divides by spp), I did not count how often that happens. pdf_value <= 0 returns just the emission.
- unit test: light sampling and plain path tracing on a lamp over a floor agree within 6 byte values at 6000 spp.
- existing scenes (default, textures, showcase.json, textures.json, --obj torus) are byte-identical to the build before this milestone (cmp at 400 wide, 20 spp).
- measured on the cornell box at 300x300, rmse vs 8192 spp light sampled reference (166 s): uniform 65.0 / 41.5 / 20.0 at 16 / 64 / 256 spp, light sampling 17.3 / 9.2 / 4.7. light sampling is also about 1.8x faster per sample since rays that hit the lamp end the path.
- the uniform images have a lower mean byte value (56.1 vs 59.4 for the reference at 256 spp): sqrt gamma of a noisy linear average is lower, not a bias in the integrator (the unit test compares the two renderers on a small lamp scene).

## Milestone 13: simd
- profile (sample, final 400x225 50 spp, 1 thread, worker thread only): aabb::hit 52%, bvh_node::hit 13%, random_double 7%, sphere::hit 6%, atan2+acos 6%, lambertian::scatter 4%. so the box test is the thing to vectorize.
- simd_box: 4-lane double vector (vector_size(32), not ext_vector_type, so gcc works too) holding lo/hi corners; origin and inverse direction loaded per call. 4th lane is -inf/+inf padding. selects `(t0 < t1) ? t0 : t1` copy the scalar if-chain, so nan from 0*inf is skipped the same way. final horizontal step is a 3 iteration loop.
- ray now stores 1/dir (computed in the constructor). aabb::hit uses it too, so the scalar reference and the vector version see the same input. bvh_node keeps a packed simd_box next to bbox.
- early return per axis in the scalar loop is not needed in the vector version: tmin only grows and tmax only shrinks, so checking once at the end gives the same answer.
- cmp byte-identical vs the pre-simd binary: final, textures, showcase.json, cornell, cornell --sample-lights. also identical with SIMD=OFF.
- numbers (median of 5): scalar 4.53 / 0.908 / 1.22 s (final 1t, final 10t, cornell 10t), simd 3.46 / 0.749 / 1.12. about 24% / 17% / 8% faster. precomputing 1/dir alone gave almost nothing (pre-simd binary 4.60 s on 1 thread).
- surprise: -mcpu=native is useless, neon is already baseline on arm64. simd+native = simd. fast-math gave no speedup beyond noise and identical images here, left off anyway.
- surprise: my first scalar_native number looked fast (3.44 s) because the build dir did not actually get the option, caught by reading flags.make. bench_simd.sh builds each config fresh.
- 95 tests (4 new: simd box vs a copy of the old loop on random rays, axis-parallel rays, and integer rays that sit exactly on slab planes; all need >1000 hits and >1000 misses so they can't pass on a one-sided set).

