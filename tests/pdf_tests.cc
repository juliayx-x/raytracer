#include "test.h"
#include "rtweekend.h"
#include "material.h"
#include "quad.h"
#include "sphere.h"
#include "triangle.h"
#include "pdf.h"

static shared_ptr<material> mat() { return make_shared<lambertian>(color(0.5, 0.5, 0.5)); }

TEST(onb_is_orthonormal) {
    rng().seed(3);
    for (int i = 0; i < 50; i++) {
        onb b(random_unit_vector() * random_double(0.5, 4));
        CHECK_NEAR(b.u().length(), 1, 1e-9);
        CHECK_NEAR(b.v().length(), 1, 1e-9);
        CHECK_NEAR(b.w().length(), 1, 1e-9);
        CHECK_NEAR(dot(b.u(), b.v()), 0, 1e-9);
        CHECK_NEAR(dot(b.u(), b.w()), 0, 1e-9);
        CHECK_NEAR(dot(b.v(), b.w()), 0, 1e-9);
    }
    // axis along x takes the other branch
    onb b(vec3(1, 0, 0));
    CHECK_NEAR(dot(b.u(), b.w()), 0, 1e-9);
}

// integral of the pdf over the sphere = mean of value() over uniform directions * 4 pi
static double integrate(const pdf& p, int n) {
    double sum = 0;
    for (int i = 0; i < n; i++) sum += p.value(random_unit_vector());
    return 4 * pi * sum / n;
}

TEST(cosine_pdf_integrates_to_one) {
    rng().seed(11);
    cosine_pdf p(vec3(0.3, 1, -0.2));
    CHECK_NEAR(integrate(p, 400000), 1, 0.02);
}

TEST(sphere_pdf_integrates_to_one) {
    rng().seed(12);
    sphere_pdf p;
    CHECK_NEAR(integrate(p, 1000), 1, 1e-9);
}

TEST(cosine_pdf_generates_the_hemisphere) {
    rng().seed(13);
    vec3 n = unit_vector(vec3(1, 2, -1));
    cosine_pdf p(n);
    double mean_cos = 0;
    for (int i = 0; i < 20000; i++) {
        vec3 d = p.generate();
        CHECK_NEAR(d.length(), 1, 1e-9);
        CHECK(dot(d, n) >= 0);
        mean_cos += dot(d, n);
    }
    // E[cos] under density cos/pi is 2/3
    CHECK_NEAR(mean_cos / 20000, 2.0 / 3.0, 0.01);
    CHECK_NEAR(p.value(n), 1 / pi, 1e-9);
    CHECK_NEAR(p.value(-n), 0, 1e-12);
}

TEST(quad_pdf_toward_and_away) {
    quad q(point3(-1, -1, 4), vec3(2, 0, 0), vec3(0, 2, 0), mat());
    point3 o(0, 0, 0);
    // straight at the middle: dist^2 / (cos * area) = 16 / (1 * 4)
    CHECK_NEAR(q.pdf_value(o, vec3(0, 0, 1)), 4.0, 1e-9);
    CHECK_NEAR(q.pdf_value(o, vec3(0, 0, -1)), 0, 1e-12);   // away
    CHECK_NEAR(q.pdf_value(o, vec3(1, 0, 0.1)), 0, 1e-12);  // misses
}

TEST(quad_random_points_at_the_quad) {
    rng().seed(14);
    quad q(point3(-1, -1, 4), vec3(2, 0, 0), vec3(0, 2, 0), mat());
    point3 o(0.5, 0, 0);
    for (int i = 0; i < 500; i++) {
        vec3 d = q.random(o);
        CHECK(q.pdf_value(o, d) > 0);
    }
}

TEST(quad_pdf_integrates_to_one) {
    rng().seed(15);
    quad q(point3(-1, -1, 3), vec3(2, 0, 0), vec3(0, 2, 0), mat());
    point3 o(0, 0, 0);
    double sum = 0;
    int n = 600000;
    for (int i = 0; i < n; i++) sum += q.pdf_value(o, random_unit_vector());
    CHECK_NEAR(4 * pi * sum / n, 1, 0.06);
}

TEST(sphere_pdf_cone) {
    sphere s(point3(0, 0, 5), 1, mat());
    point3 o(0, 0, 0);
    double cos_max = std::sqrt(1 - 1.0 / 25);
    CHECK_NEAR(s.pdf_value(o, vec3(0, 0, 1)), 1 / (2 * pi * (1 - cos_max)), 1e-9);
    CHECK_NEAR(s.pdf_value(o, vec3(0, 1, 0)), 0, 1e-12);

    rng().seed(16);
    for (int i = 0; i < 500; i++)
        CHECK(s.pdf_value(o, s.random(o)) > 0);   // every sample lands inside the cone
}

TEST(sphere_pdf_inside_is_uniform) {
    sphere s(point3(0, 0, 0), 2, mat());
    CHECK_NEAR(s.pdf_value(point3(0, 0, 0.5), vec3(1, 0, 0)), 1 / (4 * pi), 1e-12);
}

TEST(list_pdf_is_the_average) {
    auto a = make_shared<quad>(point3(-1, -1, 4), vec3(2, 0, 0), vec3(0, 2, 0), mat());
    auto b = make_shared<quad>(point3(-1, -1, 8), vec3(2, 0, 0), vec3(0, 2, 0), mat());
    hittable_list lamps;
    lamps.add(a);
    lamps.add(b);
    point3 o(0, 0, 0);
    vec3 d(0, 0, 1);
    CHECK_NEAR(lamps.pdf_value(o, d), 0.5 * a->pdf_value(o, d) + 0.5 * b->pdf_value(o, d), 1e-12);
    CHECK_NEAR(hittable_list().pdf_value(o, d), 0, 1e-12);
}

TEST(non_lights_have_zero_pdf) {
    // a triangle doesn't implement sampling, so it falls back to the defaults
    triangle t(point3(-1, -1, 4), point3(1, -1, 4), point3(0, 1, 4), mat());
    CHECK_NEAR(t.pdf_value(point3(0, 0, 0), vec3(0, 0, 1)), 0, 1e-12);
    CHECK_NEAR(t.random(point3(0, 0, 0)).x(), 1, 1e-12);
}

TEST(mixture_pdf_is_half_and_half) {
    rng().seed(17);
    auto cos = make_shared<cosine_pdf>(vec3(0, 1, 0));
    auto uni = make_shared<sphere_pdf>();
    mixture_pdf mix(cos, uni);
    vec3 d(0, 1, 0);
    CHECK_NEAR(mix.value(d), 0.5 / pi + 0.5 / (4 * pi), 1e-12);
    CHECK_NEAR(integrate(mix, 400000), 1, 0.02);
    // below the surface only the uniform half contributes
    CHECK_NEAR(mix.value(-d), 0.5 / (4 * pi), 1e-12);
}

TEST(hittable_pdf_uses_the_shape) {
    rng().seed(18);
    quad q(point3(-1, -1, 4), vec3(2, 0, 0), vec3(0, 2, 0), mat());
    point3 o(0, 0, 0);
    hittable_pdf p(q, o);
    CHECK_NEAR(p.value(vec3(0, 0, 1)), 4.0, 1e-9);
    CHECK(p.value(p.generate()) > 0);
}
