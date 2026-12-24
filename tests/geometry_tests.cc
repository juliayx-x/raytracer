#include "test.h"
#include "rtweekend.h"
#include "material.h"
#include "sphere.h"
#include "triangle.h"

static shared_ptr<material> mat() { return make_shared<lambertian>(color(0.5, 0.5, 0.5)); }
static const interval forward(0.001, infinity);

// unit sphere at the origin
static sphere unit_sphere() { return sphere(point3(0, 0, 0), 1, mat()); }

TEST(sphere_hit_straight_on) {
    hit_record rec;
    ray r(point3(0, 0, 5), vec3(0, 0, -1));
    CHECK(unit_sphere().hit(r, forward, rec));
    CHECK_NEAR(rec.t, 4, 1e-9);
    CHECK_NEAR(rec.normal.z(), 1, 1e-9);
    CHECK(rec.front_face);
}

TEST(sphere_miss) {
    hit_record rec;
    ray r(point3(0, 2, 5), vec3(0, 0, -1));
    CHECK(!unit_sphere().hit(r, forward, rec));
}

TEST(sphere_graze) {
    hit_record rec;
    ray inside(point3(0, 0.999, 5), vec3(0, 0, -1));
    ray outside(point3(0, 1.001, 5), vec3(0, 0, -1));
    CHECK(unit_sphere().hit(inside, forward, rec));
    CHECK(!unit_sphere().hit(outside, forward, rec));
}

TEST(sphere_ray_from_inside) {
    hit_record rec;
    ray r(point3(0, 0, 0), vec3(0, 0, -1));
    CHECK(unit_sphere().hit(r, forward, rec));
    CHECK_NEAR(rec.t, 1, 1e-9);
    CHECK(!rec.front_face);
    CHECK(dot(rec.normal, r.direction()) < 0);   // normal flipped against the ray
    CHECK_NEAR(rec.normal.z(), 1, 1e-9);
}

TEST(sphere_respects_ray_t) {
    hit_record rec;
    ray behind(point3(0, 0, -5), vec3(0, 0, -1));   // sphere is behind the origin
    CHECK(!unit_sphere().hit(behind, forward, rec));
    ray r(point3(0, 0, 5), vec3(0, 0, -1));
    CHECK(!unit_sphere().hit(r, interval(0.001, 3), rec));   // hit at t=4 is too far
}

TEST(sphere_bounding_box) {
    sphere s(point3(1, 2, 3), 2, mat());
    aabb b = s.bounding_box();
    CHECK_NEAR(b.x.min, -1, 1e-12);
    CHECK_NEAR(b.x.max, 3, 1e-12);
    CHECK_NEAR(b.y.min, 0, 1e-12);
    CHECK_NEAR(b.z.max, 5, 1e-12);
}

TEST(sphere_uv_known_points) {
    hit_record rec;
    // top pole: v = 1
    CHECK(unit_sphere().hit(ray(point3(0, 5, 0), vec3(0, -1, 0)), forward, rec));
    CHECK_NEAR(rec.v, 1, 1e-9);
    // bottom pole: v = 0
    CHECK(unit_sphere().hit(ray(point3(0, -5, 0), vec3(0, 1, 0)), forward, rec));
    CHECK_NEAR(rec.v, 0, 1e-9);
    // +x on the equator: u = 0.5 (atan2(-0, 1) + pi), v = 0.5
    CHECK(unit_sphere().hit(ray(point3(5, 0, 0), vec3(-1, 0, 0)), forward, rec));
    CHECK_NEAR(rec.u, 0.5, 1e-9);
    CHECK_NEAR(rec.v, 0.5, 1e-9);
}

// triangle in the z = 0 plane, counter-clockwise seen from +z, so the normal is +z
static triangle tri() {
    return triangle(point3(0, 0, 0), point3(1, 0, 0), point3(0, 1, 0), mat());
}

TEST(triangle_hit_inside) {
    hit_record rec;
    ray r(point3(0.25, 0.5, 2), vec3(0, 0, -1));
    CHECK(tri().hit(r, forward, rec));
    CHECK_NEAR(rec.t, 2, 1e-9);
    CHECK_NEAR(rec.normal.z(), 1, 1e-9);
    CHECK(rec.front_face);
    CHECK_NEAR(rec.u, 0.25, 1e-9);   // barycentric coords along e1, e2
    CHECK_NEAR(rec.v, 0.5, 1e-9);
}

TEST(triangle_miss_outside) {
    hit_record rec;
    CHECK(!tri().hit(ray(point3(0.75, 0.75, 2), vec3(0, 0, -1)), forward, rec));   // past the hypotenuse
    CHECK(!tri().hit(ray(point3(-0.1, 0.2, 2), vec3(0, 0, -1)), forward, rec));
    CHECK(!tri().hit(ray(point3(0.2, -0.1, 2), vec3(0, 0, -1)), forward, rec));
}

TEST(triangle_parallel_ray_misses) {
    hit_record rec;
    CHECK(!tri().hit(ray(point3(0.2, 0.2, 1), vec3(1, 0, 0)), forward, rec));
    CHECK(!tri().hit(ray(point3(0.2, 0.2, 0), vec3(1, 0, 0)), forward, rec));   // lying in the plane
}

TEST(triangle_back_face) {
    hit_record rec;
    CHECK(tri().hit(ray(point3(0.25, 0.25, -2), vec3(0, 0, 1)), forward, rec));
    CHECK(!rec.front_face);
    CHECK_NEAR(rec.normal.z(), -1, 1e-9);   // flipped against the ray
}

TEST(triangle_bbox_has_thickness) {
    aabb b = tri().bounding_box();
    CHECK(b.z.size() > 0);
    CHECK_NEAR(b.x.max, 1, 1e-9);
    CHECK_NEAR(b.y.max, 1, 1e-9);
}

TEST(aabb_slab_hit_miss) {
    aabb box(point3(-1, -1, -1), point3(1, 1, 1));
    CHECK(box.hit(ray(point3(0, 0, 5), vec3(0, 0, -1)), forward));
    CHECK(!box.hit(ray(point3(3, 0, 5), vec3(0, 0, -1)), forward));
    CHECK(!box.hit(ray(point3(0, 0, 5), vec3(0, 0, 1)), forward));   // pointing away
    CHECK(box.hit(ray(point3(5, 5, 5), vec3(-1, -1, -1)), forward));   // diagonal
}

TEST(aabb_parallel_to_axis) {
    aabb box(point3(-1, -1, -1), point3(1, 1, 1));
    // direction x is 0, origin x inside the slab: still hits
    CHECK(box.hit(ray(point3(0.5, 0, 5), vec3(0, 0, -1)), forward));
    // direction x is 0, origin x outside the slab: never hits
    CHECK(!box.hit(ray(point3(1.5, 0, 5), vec3(0, 0, -1)), forward));
}

TEST(aabb_longest_axis) {
    CHECK(aabb(point3(0, 0, 0), point3(5, 1, 2)).longest_axis() == 0);
    CHECK(aabb(point3(0, 0, 0), point3(1, 5, 2)).longest_axis() == 1);
    CHECK(aabb(point3(0, 0, 0), point3(1, 2, 5)).longest_axis() == 2);
}
