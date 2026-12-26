#include "test.h"
#include "rtweekend.h"
#include "material.h"
#include "quad.h"
#include "instance.h"
#include "scene_loader.h"

#include <filesystem>
#include <fstream>

static shared_ptr<material> mat() { return make_shared<lambertian>(color(0.5, 0.5, 0.5)); }
static const interval forward(0.001, infinity);

TEST(translate_moves_hits_and_box) {
    auto b = box(point3(0, 0, 0), point3(1, 1, 1), mat());
    translate moved(b, vec3(10, 0, 0));
    hit_record rec;
    CHECK(moved.hit(ray(point3(10.5, 0.5, 5), vec3(0, 0, -1)), forward, rec));
    CHECK_NEAR(rec.t, 4, 1e-9);
    CHECK_NEAR(rec.p.x(), 10.5, 1e-9);
    CHECK(!moved.hit(ray(point3(0.5, 0.5, 5), vec3(0, 0, -1)), forward, rec));
    CHECK(moved.bounding_box().x.contains(10.5));
    CHECK(!moved.bounding_box().x.contains(0.5));
}

TEST(rotate_y_quarter_turn) {
    // a 2 x 1 x 1 box turned 90 degrees ends up 1 x 1 x 2 (along z)
    auto b = box(point3(0, 0, 0), point3(2, 1, 1), mat());
    rotate_y turned(b, 90);
    const aabb& bb = turned.bounding_box();
    CHECK_NEAR(bb.x.size(), 1, 1e-3);
    CHECK_NEAR(bb.z.size(), 2, 1e-3);

    // the corner (0,0,0) stays, (2,0,0) goes to (0,0,-2)
    hit_record rec;
    CHECK(turned.hit(ray(point3(0.5, 0.5, -5), vec3(0, 0, 1)), forward, rec));
    CHECK_NEAR(rec.t, 3, 1e-9);                 // hits the face at z = -2
    CHECK_NEAR(rec.p.z(), -2, 1e-9);
    CHECK_NEAR(rec.normal.z(), -1, 1e-9);       // facing the ray
    CHECK(!turned.hit(ray(point3(1.5, 0.5, -5), vec3(0, 0, 1)), forward, rec));
}

TEST(rotate_then_translate_matches_bbox_hits) {
    auto b = box(point3(0, 0, 0), point3(1, 1, 1), mat());
    auto r = make_shared<rotate_y>(b, 45);
    translate t(r, vec3(5, 0, 5));
    hit_record rec;
    // a box turned 45 degrees is a diamond: its corner points straight at -z
    CHECK(t.hit(ray(point3(5, 0.5, 0), vec3(0, 0, 1)), forward, rec));
    CHECK(rec.normal.z() < 0);
}

static std::string write_temp(const std::string& name, const std::string& text) {
    std::string path = (std::filesystem::temp_directory_path() / name).string();
    std::ofstream(path) << text;
    return path;
}

TEST(scene_file_quad_box_light_background) {
    std::string p = write_temp("rt_lights.json", R"({
        "camera": { "background": [0.1, 0.2, 0.3] },
        "materials": { "lamp": { "type": "diffuse_light", "emit": [5, 5, 5] },
                       "w": { "type": "lambertian", "albedo": [1, 1, 1] } },
        "objects": [ { "type": "quad", "q": [0,0,0], "u": [1,0,0], "v": [0,1,0], "material": "lamp" },
                     { "type": "box", "a": [0,0,0], "b": [1,1,1], "rotate_y": 30, "translate": [3,0,0], "material": "w" } ],
        "lights":  [ { "type": "quad", "q": [0,0,0], "u": [1,0,0], "v": [0,1,0], "material": "lamp" } ]
    })");
    hittable_list world, lights;
    camera cam;
    CHECK(load_scene(p, world, cam, &lights));
    CHECK(world.objects.size() == 2);   // lights are not added to the scene
    CHECK(lights.objects.size() == 1);
    CHECK(cam.background.has_value());
    CHECK_NEAR(cam.background->z(), 0.3, 1e-12);
    std::filesystem::remove(p);
}

TEST(scene_file_without_background_keeps_sky) {
    std::string p = write_temp("rt_nobg.json", "{ \"camera\": { \"vfov\": 30 } }");
    hittable_list world;
    camera cam;
    CHECK(load_scene(p, world, cam));
    CHECK(!cam.background.has_value());
    std::filesystem::remove(p);
}
