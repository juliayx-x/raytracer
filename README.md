# raytracer

A C++ path tracer, built following [Ray Tracing in One Weekend](https://raytracing.github.io/books/RayTracingInOneWeekend.html).
Work in progress.

![Final render](renders/17-final.png)

*1200×675, 500 samples per pixel, max depth 50. Single-threaded: 18 min 25 s on an Apple M5.*

## Build and run

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/raytracer > image.ppm
```

The image is written to stdout as PPM; progress goes to stderr.

## Progress

- [x] Output an image, vec3, color
- [x] Rays, camera, sphere intersection
- [x] Surface normals, hittable objects, camera class
- [x] Antialiasing, diffuse materials
- [x] Metal, glass, positionable camera, defocus blur
- [ ] Multithreading
