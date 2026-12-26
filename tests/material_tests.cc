#include "test.h"

#include <filesystem>
#include <fstream>

#include "rtweekend.h"
#include "material.h"
#include "texture.h"
#include "perlin.h"

// a hit on a surface facing +y, ray coming down from the front
static hit_record flat_hit(bool front) {
    hit_record rec;
    rec.p = point3(0, 0, 0);
    rec.normal = vec3(0, 1, 0);
    rec.front_face = front;
    rec.u = 0.5;
    rec.v = 0.5;
    rec.mat = nullptr;
    rec.t = 1;
    return rec;
}

TEST(lambertian_scatters_into_normal_hemisphere) {
    rng().seed(1234);
    lambertian m(color(0.5, 0.5, 0.5));
    hit_record rec = flat_hit(true);
    ray in(point3(0, 1, 0), vec3(0, -1, 0));
    int bad = 0;
    for (int i = 0; i < 2000; i++) {
        color att;
        ray out;
        CHECK(m.scatter(in, rec, att, out));
        if (dot(out.direction(), rec.normal) < -1e-9) bad++;
    }
    CHECK(bad == 0);
}

TEST(metal_zero_fuzz_is_mirror) {
    metal m(color(0.8, 0.8, 0.8), 0.0);
    hit_record rec = flat_hit(true);
    color att;
    ray out;
    CHECK(m.scatter(ray(point3(-1, 1, 0), vec3(1, -1, 0)), rec, att, out));
    vec3 d = unit_vector(out.direction());
    CHECK_NEAR(d.x(), std::sqrt(0.5), 1e-9);
    CHECK_NEAR(d.y(), std::sqrt(0.5), 1e-9);
}

TEST(dielectric_total_internal_reflection) {
    // leaving glass (ratio 1.5) at ~60 degrees from the normal: sin = 0.87, 1.5 * 0.87 > 1
    dielectric glass(1.5);
    hit_record rec = flat_hit(false);   // normal already flipped against the ray
    rec.normal = vec3(0, -1, 0);        // ray travels up, hits the surface from below
    vec3 dir = unit_vector(vec3(std::sin(degrees_to_radians(60)), std::cos(degrees_to_radians(60)), 0));
    rng().seed(7);
    for (int i = 0; i < 50; i++) {
        color att;
        ray out;
        CHECK(glass.scatter(ray(point3(0, -1, 0), dir), rec, att, out));
        // always reflected: y component flips, x stays
        CHECK_NEAR(out.direction().x(), dir.x(), 1e-9);
        CHECK_NEAR(out.direction().y(), -dir.y(), 1e-9);
    }
}

TEST(dielectric_normal_incidence_goes_straight) {
    dielectric glass(1.5);
    hit_record rec = flat_hit(true);
    rng().seed(7);
    int straight = 0;
    for (int i = 0; i < 200; i++) {
        color att;
        ray out;
        glass.scatter(ray(point3(0, 1, 0), vec3(0, -1, 0)), rec, att, out);
        if (out.direction().y() < -0.99) straight++;   // refracted rather than reflected
    }
    CHECK(straight > 180);   // schlick reflects only ~4% at normal incidence
}

TEST(solid_color_is_constant) {
    solid_color s(0.1, 0.2, 0.3);
    color c = s.value(0.3, 0.7, point3(5, 6, 7));
    CHECK_NEAR(c.x(), 0.1, 1e-12);
    CHECK_NEAR(c.y(), 0.2, 1e-12);
    CHECK_NEAR(c.z(), 0.3, 1e-12);
}

TEST(checker_alternates_across_cell_boundary) {
    checker_texture ck(1.0, color(1, 1, 1), color(0, 0, 0));
    color a = ck.value(0, 0, point3(0.5, 0.5, 0.5));
    color b = ck.value(0, 0, point3(1.5, 0.5, 0.5));
    color c = ck.value(0, 0, point3(1.5, 1.5, 0.5));
    CHECK(a.x() != b.x());
    CHECK(a.x() == c.x());
    // negative side uses floor, so -0.5 is the cell next to 0.5
    CHECK(ck.value(0, 0, point3(-0.5, 0.5, 0.5)).x() != a.x());
}

TEST(image_texture_missing_file_is_cyan) {
    image_texture t("/no/such/file.ppm");
    color c = t.value(0.5, 0.5, point3(0, 0, 0));
    CHECK_NEAR(c.x(), 0, 0);
    CHECK_NEAR(c.y(), 1, 0);
    CHECK_NEAR(c.z(), 1, 0);
}

TEST(image_texture_clamps_edges) {
    std::string path = (std::filesystem::temp_directory_path() / "rt_test_tex.ppm").string();
    {
        std::ofstream f(path);
        f << "P3\n2 2\n255\n255 0 0  0 255 0\n0 0 255  255 255 255\n";
    }
    image_texture t(path);
    // u = 1 and v = 0 index one past the edge without the clamp: must not crash
    color c = t.value(1.0, 0.0, point3(0, 0, 0));   // bottom right pixel: white
    CHECK_NEAR(c.x(), 1, 1e-9);
    color tl = t.value(0.0, 1.0, point3(0, 0, 0));  // top left: red (squared to linear)
    CHECK_NEAR(tl.x(), 1, 1e-9);
    CHECK_NEAR(tl.y(), 0, 1e-9);
    std::filesystem::remove(path);
}

TEST(perlin_noise_and_turb_ranges) {
    rng().seed(99);
    perlin p;
    for (int i = 0; i < 500; i++) {
        point3 q = vec3::random(-20, 20);
        double n = p.noise(q);
        CHECK(n >= -1.0 && n <= 1.0);
        CHECK(p.turb(q, 7) >= 0);
    }
}

TEST(plain_materials_emit_black) {
    hit_record rec = flat_hit(true);
    ray r(point3(0, 1, 0), vec3(0, -1, 0));
    color e = lambertian(color(1, 1, 1)).emitted(r, rec, 0.5, 0.5, rec.p);
    CHECK_NEAR(e.x() + e.y() + e.z(), 0, 1e-12);
    e = metal(color(1, 1, 1), 0).emitted(r, rec, 0.5, 0.5, rec.p);
    CHECK_NEAR(e.x() + e.y() + e.z(), 0, 1e-12);
}

TEST(diffuse_light_only_from_front) {
    diffuse_light lamp(color(4, 3, 2));
    ray r(point3(0, 1, 0), vec3(0, -1, 0));
    hit_record front = flat_hit(true);
    color e = lamp.emitted(r, front, 0.5, 0.5, front.p);
    CHECK_NEAR(e.x(), 4, 1e-12);
    CHECK_NEAR(e.z(), 2, 1e-12);

    hit_record back = flat_hit(false);
    e = lamp.emitted(r, back, 0.5, 0.5, back.p);
    CHECK_NEAR(e.x() + e.y() + e.z(), 0, 1e-12);

    // a lamp doesn't scatter
    color att;
    ray out;
    CHECK(!lamp.scatter(r, front, att, out));
}

TEST(lambertian_scatter_record_uses_cosine_pdf) {
    hit_record rec = flat_hit(true);
    ray r(point3(0, 1, 0), vec3(0, -1, 0));
    lambertian m(color(0.2, 0.4, 0.6));
    scatter_record srec;
    CHECK(m.scatter(r, rec, srec));
    CHECK(!srec.skip_pdf);
    CHECK(srec.pdf_ptr != nullptr);
    CHECK_NEAR(srec.attenuation.y(), 0.4, 1e-12);
    // straight along the normal: cos = 1
    CHECK_NEAR(srec.pdf_ptr->value(vec3(0, 1, 0)), 1 / pi, 1e-9);
    CHECK_NEAR(m.scattering_pdf(r, rec, ray(rec.p, vec3(0, 2, 0))), 1 / pi, 1e-9);
    CHECK_NEAR(m.scattering_pdf(r, rec, ray(rec.p, vec3(0, -1, 0))), 0, 1e-12);   // into the surface
}

TEST(metal_and_glass_skip_the_pdf) {
    rng().seed(5);
    hit_record rec = flat_hit(true);
    ray r(point3(-1, 1, 0), vec3(1, -1, 0));
    scatter_record srec;
    CHECK(metal(color(1, 1, 1), 0).scatter(r, rec, srec));
    CHECK(srec.skip_pdf);
    CHECK(srec.pdf_ptr == nullptr);
    // perfect mirror: goes up and to the right
    CHECK_NEAR(unit_vector(srec.skip_pdf_ray.direction()).y(), std::sqrt(0.5), 1e-9);

    scatter_record g;
    CHECK(dielectric(1.5).scatter(r, rec, g));
    CHECK(g.skip_pdf);
    CHECK_NEAR(g.attenuation.x(), 1, 1e-12);
}
