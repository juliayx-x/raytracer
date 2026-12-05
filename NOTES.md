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
