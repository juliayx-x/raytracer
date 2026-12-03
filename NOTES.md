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
