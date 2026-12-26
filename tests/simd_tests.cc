#include "test.h"
#include "rtweekend.h"
#include "aabb.h"

#include <random>

// the original loop, copied here with its own 1/dir so it can't drift along with src/
static bool reference_hit(const aabb& box, const ray& r, interval ray_t) {
    for (int axis = 0; axis < 3; axis++) {
        const interval& ax = box.axis_interval(axis);
        const double adinv = 1.0 / r.direction()[axis];
        double t0 = (ax.min - r.origin()[axis]) * adinv;
        double t1 = (ax.max - r.origin()[axis]) * adinv;
        if (t0 < t1) {
            if (t0 > ray_t.min) ray_t.min = t0;
            if (t1 < ray_t.max) ray_t.max = t1;
        } else {
            if (t1 > ray_t.min) ray_t.min = t1;
            if (t0 < ray_t.max) ray_t.max = t0;
        }
        if (ray_t.max <= ray_t.min) return false;
    }
    return true;
}

// random value, but often a whole number or zero so rays land exactly on slab planes
static double pick(std::mt19937& g, bool whole, double lo, double hi) {
    std::uniform_real_distribution<double> d(lo, hi);
    return whole ? std::floor(d(g)) : d(g);
}

static void compare_many(bool whole_numbers, bool parallel_axes) {
    std::mt19937 g(12345);
    std::uniform_int_distribution<int> coin(0, 2);
    int hits = 0, misses = 0, bad = 0;
    for (int i = 0; i < 20000; i++) {
        point3 a(pick(g, whole_numbers, -5, 5), pick(g, whole_numbers, -5, 5), pick(g, whole_numbers, -5, 5));
        point3 b(pick(g, whole_numbers, -5, 5), pick(g, whole_numbers, -5, 5), pick(g, whole_numbers, -5, 5));
        aabb box(a, b);
        point3 o(pick(g, whole_numbers, -8, 8), pick(g, whole_numbers, -8, 8), pick(g, whole_numbers, -8, 8));
        // aim near the box so a good share of the rays hit
        vec3 c = 0.5 * (a + b) - o;
        vec3 d(c[0] + pick(g, whole_numbers, -3, 3), c[1] + pick(g, whole_numbers, -3, 3),
               c[2] + pick(g, whole_numbers, -3, 3));
        if (parallel_axes) {
            // zero out one or two components (and sometimes -0.0)
            for (int k = 0; k < 3; k++)
                if (coin(g) == 0) d[k] = (coin(g) == 0) ? -0.0 : 0.0;
        }
        if (d[0] == 0 && d[1] == 0 && d[2] == 0) d = vec3(0, 0, 1);
        ray r(o, d);
        interval t(i % 3 == 0 ? 0.001 : 0.0, i % 2 == 0 ? infinity : pick(g, false, 0.5, 20));

        simd_box fast(box);
        bool want = reference_hit(box, r, t);
        if (fast.hit(r, t) != want) bad++;
        if (box.hit(r, t) != want) bad++;
        (want ? hits : misses)++;
    }
    CHECK(bad == 0);
    CHECK(hits > 1000);     // a test where nothing hits proves little
    CHECK(misses > 1000);
}

TEST(simd_box_matches_scalar_random_rays) { compare_many(false, false); }
TEST(simd_box_matches_scalar_axis_parallel) { compare_many(false, true); }
TEST(simd_box_matches_scalar_on_slab_planes) { compare_many(true, true); }   // 0 * inf gives nan

TEST(simd_box_empty_and_universe) {
    ray r(point3(0, 0, 0), vec3(1, 0.5, 0.25));
    interval t(0.001, infinity);
    CHECK(simd_box(aabb::empty).hit(r, t) == reference_hit(aabb::empty, r, t));
    CHECK(simd_box(aabb::universe).hit(r, t) == reference_hit(aabb::universe, r, t));
}
