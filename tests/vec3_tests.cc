#include "test.h"
#include "rtweekend.h"

// helper: compare two vectors component by component
static bool same(const vec3& a, const vec3& b, double eps = 1e-12) {
    return std::fabs(a.x() - b.x()) < eps && std::fabs(a.y() - b.y()) < eps &&
           std::fabs(a.z() - b.z()) < eps;
}

TEST(vec3_add_sub) {
    CHECK(same(vec3(1, 2, 3) + vec3(4, 5, 6), vec3(5, 7, 9)));
    CHECK(same(vec3(4, 5, 6) - vec3(1, 2, 3), vec3(3, 3, 3)));
    CHECK(same(-vec3(1, -2, 3), vec3(-1, 2, -3)));
}

TEST(vec3_scale_divide) {
    CHECK(same(vec3(1, 2, 3) * 2, vec3(2, 4, 6)));
    CHECK(same(2 * vec3(1, 2, 3), vec3(2, 4, 6)));
    CHECK(same(vec3(2, 4, 6) / 2, vec3(1, 2, 3)));
    CHECK(same(vec3(1, 2, 3) * vec3(2, 3, 4), vec3(2, 6, 12)));
}

TEST(vec3_dot) {
    CHECK_NEAR(dot(vec3(1, 2, 3), vec3(4, -5, 6)), 12, 1e-12);
    CHECK_NEAR(dot(vec3(1, 0, 0), vec3(0, 1, 0)), 0, 1e-12);
}

TEST(vec3_cross_right_handed) {
    CHECK(same(cross(vec3(1, 0, 0), vec3(0, 1, 0)), vec3(0, 0, 1)));
    CHECK(same(cross(vec3(0, 1, 0), vec3(0, 0, 1)), vec3(1, 0, 0)));
    CHECK(same(cross(vec3(0, 1, 0), vec3(1, 0, 0)), vec3(0, 0, -1)));
}

TEST(vec3_length_and_unit) {
    CHECK_NEAR(vec3(3, 4, 0).length(), 5, 1e-12);
    CHECK_NEAR(vec3(3, 4, 0).length_squared(), 25, 1e-12);
    CHECK_NEAR(unit_vector(vec3(3, 4, 12)).length(), 1, 1e-12);
}

TEST(vec3_near_zero) {
    CHECK(vec3(0, 0, 0).near_zero());
    CHECK(vec3(1e-9, -1e-9, 1e-9).near_zero());
    CHECK(!vec3(1e-3, 0, 0).near_zero());
}

TEST(ray_at) {
    ray r(point3(1, 2, 3), vec3(0, 0, -2));
    CHECK(same(r.at(0), point3(1, 2, 3)));
    CHECK(same(r.at(1.5), point3(1, 2, 0)));
}

TEST(interval_contains_surrounds) {
    interval i(1, 3);
    CHECK(i.contains(1) && i.contains(3) && i.contains(2));
    CHECK(!i.surrounds(1) && !i.surrounds(3) && i.surrounds(2));
    CHECK(!i.contains(0.99) && !i.contains(3.01));
}

TEST(interval_clamp_size_expand) {
    interval i(1, 3);
    CHECK_NEAR(i.clamp(0), 1, 0);
    CHECK_NEAR(i.clamp(5), 3, 0);
    CHECK_NEAR(i.clamp(2), 2, 0);
    CHECK_NEAR(i.size(), 2, 0);
    interval e = i.expand(2);   // grows by 1 on each side
    CHECK_NEAR(e.min, 0, 1e-12);
    CHECK_NEAR(e.max, 4, 1e-12);
}

TEST(interval_union_empty_universe) {
    interval u(interval(0, 1), interval(5, 6));
    CHECK_NEAR(u.min, 0, 0);
    CHECK_NEAR(u.max, 6, 0);
    CHECK(!interval::empty.contains(0) && !interval::empty.surrounds(0));
    CHECK(interval::universe.contains(1e300) && interval::universe.contains(-1e300));
    // union with empty changes nothing
    interval w(interval::empty, interval(2, 3));
    CHECK_NEAR(w.min, 2, 0);
    CHECK_NEAR(w.max, 3, 0);
}

TEST(reflect_45_degrees) {
    vec3 v = unit_vector(vec3(1, -1, 0));
    vec3 r = reflect(v, vec3(0, 1, 0));
    CHECK(same(r, unit_vector(vec3(1, 1, 0))));
}

TEST(refract_normal_incidence) {
    vec3 r = refract(vec3(0, -1, 0), vec3(0, 1, 0), 1.0 / 1.5);
    CHECK(same(r, vec3(0, -1, 0)));
}

TEST(refract_obeys_snell) {
    double theta1 = degrees_to_radians(40);
    vec3 in(std::sin(theta1), -std::cos(theta1), 0);
    double ratio = 1.0 / 1.5;
    vec3 out = refract(in, vec3(0, 1, 0), ratio);
    double sin1 = std::sin(theta1);
    double sin2 = std::fabs(out.x()) / out.length();
    CHECK_NEAR(sin1, 1.5 * sin2, 1e-9);   // n1 sin1 = n2 sin2 with n1 = 1, n2 = 1.5
    CHECK(out.y() < 0);
}
