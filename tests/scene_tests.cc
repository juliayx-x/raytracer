#include "test.h"

#include <filesystem>
#include <fstream>
#include <sstream>

#include "rtweekend.h"
#include "material.h"
#include "sphere.h"
#include "bvh.h"
#include "obj_loader.h"
#include "camera.h"
#include "scene_loader.h"
#include "quad.h"

TEST(bvh_matches_list) {
    rng().seed(42);
    auto m = make_shared<lambertian>(color(0.5, 0.5, 0.5));
    hittable_list list;
    for (int i = 0; i < 200; i++) {
        point3 c = vec3::random(-8, 8);
        list.add(make_shared<sphere>(c, random_double(0.5, 1.5), m));
    }
    bvh_node tree(list);   // copies the list, so the plain list stays in its own order

    int hits = 0, mismatches = 0;
    for (int i = 0; i < 1000; i++) {
        ray r(vec3::random(-10, 10), random_unit_vector());
        hit_record a, b;
        bool ha = list.hit(r, interval(0.001, infinity), a);
        bool hb = tree.hit(r, interval(0.001, infinity), b);
        if (ha) hits++;
        if (ha != hb || (ha && a.t != b.t)) mismatches++;
    }
    CHECK(mismatches == 0);
    CHECK(hits > 100);   // the scene is dense enough that the test means something
}

// writes text to a temp file and returns its path
static std::string write_temp(const std::string& name, const std::string& text) {
    std::string path = (std::filesystem::temp_directory_path() / name).string();
    std::ofstream(path) << text;
    return path;
}

TEST(obj_quad_becomes_two_triangles) {
    auto m = make_shared<lambertian>(color(1, 1, 1));
    std::string p = write_temp("rt_quad.obj", "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3 4\n");
    CHECK(load_obj(p, m).objects.size() == 2);
    std::filesystem::remove(p);
}

TEST(obj_face_token_forms) {
    auto m = make_shared<lambertian>(color(1, 1, 1));
    std::string p = write_temp("rt_tokens.obj",
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvn 0 0 1\n"
        "f 1/1/1 2/1/1 3/1/1\n"
        "f 1//1 2//1 3//1\n"
        "f 1/1 2/1 3/1\n");
    CHECK(load_obj(p, m).objects.size() == 3);
    std::filesystem::remove(p);
}

TEST(obj_negative_indices) {
    auto m = make_shared<lambertian>(color(1, 1, 1));
    std::string p = write_temp("rt_neg.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf -3 -2 -1\n");
    hittable_list mesh = load_obj(p, m);
    CHECK(mesh.objects.size() == 1);
    hit_record rec;
    CHECK(mesh.hit(ray(point3(0.2, 0.2, 1), vec3(0, 0, -1)), interval(0.001, infinity), rec));
    std::filesystem::remove(p);
}

TEST(obj_bad_index_drops_face) {
    auto m = make_shared<lambertian>(color(1, 1, 1));
    std::string p = write_temp("rt_bad.obj", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 9\nf 1 2 3\n");
    CHECK(load_obj(p, m).objects.size() == 1);
    std::filesystem::remove(p);
}

TEST(obj_missing_file_is_empty) {
    auto m = make_shared<lambertian>(color(1, 1, 1));
    CHECK(load_obj("/no/such/file.obj", m).objects.empty());
}

// renders a tiny scene and returns the ppm text that camera wrote to cout
static std::string render_tiny(int threads, schedule mode) {
    rng().seed(5);
    hittable_list world;
    world.add(make_shared<sphere>(point3(0, 0, -2), 1, make_shared<lambertian>(color(0.7, 0.3, 0.3))));
    world.add(make_shared<sphere>(point3(0, -101, -2), 100, make_shared<metal>(color(0.5, 0.5, 0.5), 0.3)));

    camera cam;
    cam.aspect_ratio = 2.0;
    cam.image_width = 16;
    cam.samples_per_pixel = 2;
    cam.max_depth = 5;
    cam.threads = threads;
    cam.mode = mode;
    cam.tile_size = 4;

    // camera writes the image to cout and progress to clog: capture both
    std::ostringstream out, log;
    std::streambuf* old_out = std::cout.rdbuf(out.rdbuf());
    std::streambuf* old_log = std::clog.rdbuf(log.rdbuf());
    cam.render(world);
    std::cout.rdbuf(old_out);
    std::clog.rdbuf(old_log);
    return out.str();
}

TEST(render_identical_for_any_threads_and_schedule) {
    std::string base = render_tiny(1, schedule::static_rows);
    CHECK(base.size() > 100);
    CHECK(render_tiny(4, schedule::static_rows) == base);
    CHECK(render_tiny(4, schedule::interleaved) == base);
    CHECK(render_tiny(3, schedule::dynamic_rows) == base);
    CHECK(render_tiny(4, schedule::tiles) == base);
    CHECK(render_tiny(4, schedule::pool) == base);
}

TEST(scene_file_loads) {
    std::string p = write_temp("rt_scene.json", R"({
        "camera": { "image_width": 123, "vfov": 40, "lookfrom": [1, 2, 3] },
        "textures": { "c": { "type": "checker", "scale": 0.5, "even": [0, 0, 0], "odd": [1, 1, 1] } },
        "materials": {
            "floor": { "type": "lambertian", "texture": "c" },
            "gold": { "type": "metal", "albedo": [0.8, 0.6, 0.2], "fuzz": 0.1 },
            "glass": { "type": "dielectric", "ior": 1.5 }
        },
        "objects": [
            { "type": "sphere", "center": [0, -100, 0], "radius": 100, "material": "floor" },
            { "type": "sphere", "center": [0, 1, 0], "radius": 1, "material": "glass" },
            { "type": "triangle", "a": [0, 0, 0], "b": [1, 0, 0], "c": [0, 1, 0], "material": "gold" }
        ] })");
    hittable_list world;
    camera cam;
    double default_depth = cam.max_depth;
    CHECK(load_scene(p, world, cam));
    CHECK(world.objects.size() == 3);
    CHECK(cam.image_width == 123);
    CHECK_NEAR(cam.vfov, 40, 1e-12);
    CHECK_NEAR(cam.lookfrom.y(), 2, 1e-12);
    CHECK_NEAR(cam.max_depth, default_depth, 1e-12);   // not in the file, so unchanged
    std::filesystem::remove(p);
}

TEST(scene_file_mesh_adds_each_triangle) {
    std::string obj = write_temp("rt_scene_mesh.obj", "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3 4\n");
    std::string p = write_temp("rt_scene_mesh.json", R"({
        "materials": { "m": { "type": "lambertian", "albedo": [1, 0, 0] } },
        "objects": [ { "type": "mesh", "file": "rt_scene_mesh.obj", "material": "m" } ] })");   // found next to the json
    hittable_list world;
    camera cam;
    CHECK(load_scene(p, world, cam));
    CHECK(world.objects.size() == 2);
    std::filesystem::remove(p);
    std::filesystem::remove(obj);
}

TEST(scene_file_errors) {
    camera cam;
    std::string p = write_temp("rt_bad_material.json", R"({
        "materials": { "m": { "type": "metal", "albedo": [1, 1, 1] } },
        "objects": [ { "type": "sphere", "center": [0, 0, 0], "radius": 1, "material": "nope" } ] })");
    hittable_list a;
    CHECK(!load_scene(p, a, cam));
    std::filesystem::remove(p);

    p = write_temp("rt_bad_type.json", R"({
        "materials": { "m": { "type": "plastic" } } })");
    hittable_list b;
    CHECK(!load_scene(p, b, cam));
    std::filesystem::remove(p);

    p = write_temp("rt_bad_syntax.json", "{ \"objects\": [ ");
    hittable_list c;
    CHECK(!load_scene(p, c, cam));

    hittable_list d;
    CHECK(!load_scene("/no/such/scene.json", d, cam));
    std::filesystem::remove(p);
}

// renders an empty scene and returns the first pixel line of the ppm
static std::string empty_scene_pixel(std::optional<color> background) {
    hittable_list world;
    camera cam;
    cam.image_width = 2;
    cam.samples_per_pixel = 1;
    cam.threads = 1;
    cam.background = background;
    std::ostringstream out, log;
    std::streambuf* old_out = std::cout.rdbuf(out.rdbuf());
    std::streambuf* old_log = std::clog.rdbuf(log.rdbuf());
    cam.render(world);
    std::cout.rdbuf(old_out);
    std::clog.rdbuf(old_log);
    std::string text = out.str();
    return text.substr(text.find("255\n") + 4);
}

TEST(background_replaces_sky) {
    std::string sky = empty_scene_pixel(std::nullopt);
    std::string black = empty_scene_pixel(color(0, 0, 0));
    CHECK(black.substr(0, 6) == "0 0 0\n");
    CHECK(sky.substr(0, 6) != "0 0 0\n");   // the gradient is never pure black
}

// white floor lit only by a lamp overhead. returns the mean of every channel byte
static double lit_floor_mean(bool sample_lights, int spp) {
    auto white = make_shared<lambertian>(color(0.7, 0.7, 0.7));
    auto lamp = make_shared<diffuse_light>(color(8, 8, 8));
    hittable_list world;
    world.add(make_shared<quad>(point3(-5, 0, -5), vec3(10, 0, 0), vec3(0, 0, 10), white));
    auto light = make_shared<quad>(point3(1, 3, 1), vec3(-2, 0, 0), vec3(0, 0, -2), lamp);   // faces down
    world.add(light);

    camera cam;
    cam.image_width = 4;
    cam.samples_per_pixel = spp;
    cam.max_depth = 3;
    cam.threads = 1;
    cam.vfov = 10;
    cam.lookfrom = point3(0, 2, 8);
    cam.lookat = point3(0, 0, 0);
    cam.background = color(0, 0, 0);
    if (sample_lights) cam.lights = make_shared<hittable_list>(light);

    std::ostringstream out, log;
    std::streambuf* old_out = std::cout.rdbuf(out.rdbuf());
    std::streambuf* old_log = std::clog.rdbuf(log.rdbuf());
    cam.render(world);
    std::cout.rdbuf(old_out);
    std::clog.rdbuf(old_log);

    std::istringstream in(out.str());
    std::string magic;
    int w, h, maxval;
    in >> magic >> w >> h >> maxval;
    double sum = 0;
    for (int i = 0; i < w * h * 3; i++) { int v; in >> v; sum += v; }
    return sum / (w * h * 3);
}

TEST(light_sampling_agrees_with_plain_path_tracing) {
    // same expected image, much less noise: the means must land close together
    double plain = lit_floor_mean(false, 6000);
    double lit = lit_floor_mean(true, 6000);
    CHECK(lit > 20);   // the floor is actually lit
    CHECK_NEAR(plain, lit, 6);
}
