#include "test.h"
#include "rtweekend.h"
#include "material.h"
#include "quad.h"

static shared_ptr<material> mat() { return make_shared<lambertian>(color(0.5, 0.5, 0.5)); }
static const interval forward(0.001, infinity);

// unit square in the z=0 plane, corner at the origin
static quad unit_quad() { return quad(point3(0, 0, 0), vec3(1, 0, 0), vec3(0, 1, 0), mat()); }

TEST(quad_hit_gives_uv) {
    hit_record rec;
    ray r(point3(0.25, 0.75, 3), vec3(0, 0, -1));
    CHECK(unit_quad().hit(r, forward, rec));
    CHECK_NEAR(rec.t, 3, 1e-9);
    CHECK_NEAR(rec.u, 0.25, 1e-9);
    CHECK_NEAR(rec.v, 0.75, 1e-9);
    CHECK(rec.front_face);
    CHECK_NEAR(rec.normal.z(), 1, 1e-9);
}

TEST(quad_miss_outside) {
    hit_record rec;
    CHECK(!unit_quad().hit(ray(point3(1.5, 0.5, 3), vec3(0, 0, -1)), forward, rec));
    CHECK(!unit_quad().hit(ray(point3(0.5, -0.1, 3), vec3(0, 0, -1)), forward, rec));
}

TEST(quad_edge_counts_as_hit) {
    hit_record rec;
    CHECK(unit_quad().hit(ray(point3(1, 0.5, 3), vec3(0, 0, -1)), forward, rec));
    CHECK(unit_quad().hit(ray(point3(0, 0, 3), vec3(0, 0, -1)), forward, rec));
}

TEST(quad_parallel_ray_misses) {
    hit_record rec;
    CHECK(!unit_quad().hit(ray(point3(0.5, 0.5, 1), vec3(1, 0, 0)), forward, rec));
}

TEST(quad_behind_ray_misses) {
    hit_record rec;
    CHECK(!unit_quad().hit(ray(point3(0.5, 0.5, 3), vec3(0, 0, 1)), forward, rec));
}

TEST(quad_back_face) {
    hit_record rec;
    CHECK(unit_quad().hit(ray(point3(0.5, 0.5, -3), vec3(0, 0, 1)), forward, rec));
    CHECK(!rec.front_face);
    CHECK_NEAR(rec.normal.z(), -1, 1e-9);
}

TEST(quad_bounding_box_has_thickness) {
    aabb b = unit_quad().bounding_box();
    CHECK(b.z.size() > 0);
    CHECK(b.x.contains(0) && b.x.contains(1));
    CHECK(b.y.contains(0) && b.y.contains(1));
}

TEST(quad_tilted_parallelogram) {
    // u and v not perpendicular: (0.5, 0.5) in the middle is still the centre
    quad q(point3(0, 0, 0), vec3(2, 0, 0), vec3(1, 2, 0), mat());
    hit_record rec;
    CHECK(q.hit(ray(point3(1.5, 1, 2), vec3(0, 0, -1)), forward, rec));
    CHECK_NEAR(rec.u, 0.5, 1e-9);
    CHECK_NEAR(rec.v, 0.5, 1e-9);
    CHECK(!q.hit(ray(point3(0.2, 1.8, 2), vec3(0, 0, -1)), forward, rec));
}

TEST(box_has_six_sides) {
    auto b = box(point3(0, 0, 0), point3(1, 2, 3), mat());
    CHECK(b->objects.size() == 6);
}

TEST(box_hit_from_every_axis) {
    auto b = box(point3(1, 1, 1), point3(0, 0, 0), mat());   // corners in the "wrong" order
    vec3 dirs[3] = {vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1)};
    for (const vec3& d : dirs) {
        hit_record rec;
        point3 from = point3(0.5, 0.5, 0.5) - 5 * d;
        CHECK(b->hit(ray(from, d), forward, rec));
        CHECK_NEAR(rec.t, 4.5, 1e-9);
        CHECK(rec.front_face);
    }
    hit_record rec;
    CHECK(!b->hit(ray(point3(3, 3, 3), vec3(0, 0, 1)), forward, rec));
}
