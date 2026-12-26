#include "rtweekend.h"

#include "bvh.h"
#include "obj_loader.h"
#include "camera.h"
#include "hittable.h"
#include "hittable_list.h"
#include "instance.h"
#include "material.h"
#include "quad.h"
#include "scene_loader.h"
#include "sphere.h"
#include "texture.h"

#include <cstdlib>
#include <optional>
#include <string>

// the book's final scene: random spheres on a grid, three big ones, optional mesh
static void final_scene(hittable_list& world, int grid, const std::string& obj_path) {
    auto ground = make_shared<lambertian>(color(0.5, 0.5, 0.5));
    world.add(make_shared<sphere>(point3(0, -1000, 0), 1000, ground));

    // grid of small spheres with random positions and materials
    for (int a = -grid; a < grid; a++) {
        for (int b = -grid; b < grid; b++) {
            double choose_mat = random_double();
            point3 centre(a + 0.9 * random_double(), 0.2, b + 0.9 * random_double());

            // leave room around the main metal sphere
            if ((centre - point3(4, 0.2, 0)).length() <= 0.9)
                continue;

            shared_ptr<material> mat;
            if (choose_mat < 0.8) {
                // diffuse. multiplying two randoms will skew towards darker colours
                color albedo = color::random() * color::random();
                mat = make_shared<lambertian>(albedo);
            } else if (choose_mat < 0.95) {
                color albedo = color::random(0.5, 1);
                double fuzz = random_double(0, 0.5);
                mat = make_shared<metal>(albedo, fuzz);
            } else {
                mat = make_shared<dielectric>(1.5);
            }
            world.add(make_shared<sphere>(centre, 0.2, mat));
        }
    }

    // the three big ones: glass, matte brown, polished metal
    world.add(make_shared<sphere>(point3(0, 1, 0), 1.0, make_shared<dielectric>(1.5)));
    world.add(make_shared<sphere>(point3(-4, 1, 0), 1.0, make_shared<lambertian>(color(0.4, 0.2, 0.1))));
    world.add(make_shared<sphere>(point3(4, 1, 0), 1.0, make_shared<metal>(color(0.7, 0.6, 0.5), 0.0)));

    std::cerr << "Spheres: " << world.objects.size() << '\n';

    // optional mesh, added last so the scene's random numbers don't change
    if (!obj_path.empty()) {
        auto gold = make_shared<metal>(color(0.8, 0.6, 0.2), 0.05);
        hittable_list mesh = load_obj(obj_path, gold, 0.6, vec3(2, 0.6, 2.5));
        for (const auto& tri : mesh.objects) world.add(tri);   // loose, so the bvh can split the triangles
    }
}

// textured spheres: checker ground, marble, an image-mapped planet and a metal ball
static void textures_scene(hittable_list& world, camera& cam) {
    auto checker = make_shared<checker_texture>(0.8, color(0.2, 0.3, 0.1), color(0.9, 0.9, 0.9));
    world.add(make_shared<sphere>(point3(0, -1000, 0), 1000, make_shared<lambertian>(checker)));

    // built here on the main thread: the perlin tables use the scene's random numbers
    auto marble = make_shared<noise_texture>(4);
    world.add(make_shared<sphere>(point3(-2.2, 1, 0), 1.0, make_shared<lambertian>(marble)));

    auto planet = make_shared<image_texture>("textures/planet.ppm");
    world.add(make_shared<sphere>(point3(0, 1, 0), 1.0, make_shared<lambertian>(planet)));

    world.add(make_shared<sphere>(point3(2.2, 1, 0), 1.0, make_shared<metal>(color(0.8, 0.8, 0.9), 0.05)));

    cam.vfov = 25;
    cam.lookfrom = point3(0, 2.2, 9);
    cam.lookat = point3(0, 0.9, 0);
    cam.defocus_angle = 0;
}

// the classic cornell box: a 555 unit room, red wall on the left and green on the
// right (seen from the camera), a lamp in the ceiling and two white boxes.
// lights gets the shapes worth sampling directly
static void cornell_scene(hittable_list& world, hittable_list& lights, camera& cam) {
    auto red   = make_shared<lambertian>(color(.65, .05, .05));
    auto white = make_shared<lambertian>(color(.73, .73, .73));
    auto green = make_shared<lambertian>(color(.12, .45, .15));
    auto lamp  = make_shared<diffuse_light>(color(15, 15, 15));

    world.add(make_shared<quad>(point3(555, 0, 0), vec3(0, 555, 0), vec3(0, 0, 555), red));
    world.add(make_shared<quad>(point3(0, 0, 0), vec3(0, 555, 0), vec3(0, 0, 555), green));
    // u x v points down, so the lamp shines into the room
    auto light = make_shared<quad>(point3(343, 554, 332), vec3(-130, 0, 0), vec3(0, 0, -105), lamp);
    world.add(light);
    lights.add(light);
    world.add(make_shared<quad>(point3(0, 0, 0), vec3(555, 0, 0), vec3(0, 0, 555), white));
    world.add(make_shared<quad>(point3(555, 555, 555), vec3(-555, 0, 0), vec3(0, 0, -555), white));
    world.add(make_shared<quad>(point3(0, 0, 555), vec3(555, 0, 0), vec3(0, 555, 0), white));

    shared_ptr<hittable> tall = box(point3(0, 0, 0), point3(165, 330, 165), white);
    tall = make_shared<rotate_y>(tall, 15);
    tall = make_shared<translate>(tall, vec3(265, 0, 295));
    world.add(tall);

    shared_ptr<hittable> small = box(point3(0, 0, 0), point3(165, 165, 165), white);
    small = make_shared<rotate_y>(small, -18);
    small = make_shared<translate>(small, vec3(130, 0, 65));
    world.add(small);

    cam.aspect_ratio = 1.0;
    cam.image_width = 600;
    cam.samples_per_pixel = 200;
    cam.max_depth = 50;
    cam.background = color(0, 0, 0);
    cam.vfov = 40;
    cam.lookfrom = point3(278, 278, -800);
    cam.lookat = point3(278, 278, 0);
    cam.vup = vec3(0, 1, 0);
    cam.defocus_angle = 0;
}

int main(int argc, char* argv[]) {
    //camera
    camera cam;
    cam.aspect_ratio = 16.0 / 9.0;
    cam.image_width = 1200;
    cam.samples_per_pixel = 500;
    cam.max_depth = 50;

    cam.vfov = 20;
    cam.lookfrom = point3(13, 2, 3);
    cam.lookat = point3(0, 0, 0);
    cam.vup = vec3(0, 1, 0);

    cam.defocus_angle = 0.6;
    cam.focus_dist = 10.0;


    bool use_bvh = true;
    std::string obj_path;   // optional mesh to add to the scene
    std::string scene = "final";   // final, textures, cornell or a path to a .json scene file
    // command line overrides, applied after the scene is set up so a scene file's camera
    // can't undo them and the argument order doesn't matter
    std::optional<int> width, spp, depth, threads, tile;
    bool sample_lights = true;   // aim rays at the lamps in scenes that have some
    int grid = 11;   // spheres sit on a grid of 2*grid by 2*grid cells
    // optional overrides for quick test renders, e.g. ./raytracer --width 400 --spp 20
    for (int k = 1; k + 1 < argc; k += 2) {
        std::string flag = argv[k];
        std::string arg = argv[k + 1];
        int value = std::atoi(arg.c_str());
        if (flag == "--width") width = value;
        else if (flag == "--spp") spp = value;
        else if (flag == "--depth") depth = value;
        else if (flag == "--threads") threads = value;
        else if (flag == "--tile") tile = value;
        else if (flag == "--grid") grid = value;
        else if (flag == "--obj") obj_path = arg;
        else if (flag == "--scene") {
            bool is_file = arg.size() > 5 && arg.compare(arg.size() - 5, 5, ".json") == 0;
            if (arg != "final" && arg != "textures" && arg != "cornell" && !is_file) {
                std::cerr << "unknown scene " << arg << '\n';
                return 1;
            }
            scene = arg;
        }
        else if (flag == "--sample-lights") sample_lights = value != 0;
        else if (flag == "--bvh") use_bvh = value != 0;
        else if (flag == "--schedule") {
            if (arg == "static") cam.mode = schedule::static_rows;
            else if (arg == "interleaved") cam.mode = schedule::interleaved;
            else if (arg == "dynamic") cam.mode = schedule::dynamic_rows;
            else if (arg == "tiles") cam.mode = schedule::tiles;
            else if (arg == "pool") cam.mode = schedule::pool;
            else {
                std::cerr << "unknown schedule " << arg << '\n';
                return 1;
            }
        }
        else {
            std::cerr << "unknown option " << flag << '\n';
            return 1;
        }
    }

    //world
    hittable_list world;
    hittable_list lights;   // shapes to aim extra rays at, filled by scenes with lamps
    if (scene == "textures") textures_scene(world, cam);
    else if (scene == "cornell") cornell_scene(world, lights, cam);
    else if (scene.size() > 5 && scene.compare(scene.size() - 5, 5, ".json") == 0) {
        if (!load_scene(scene, world, cam, &lights)) return 1;
    }
    else final_scene(world, grid, obj_path);

    if (sample_lights && !lights.objects.empty())
        cam.lights = make_shared<hittable_list>(lights);
    if (width) cam.image_width = *width;
    if (spp) cam.samples_per_pixel = *spp;
    if (depth) cam.max_depth = *depth;
    if (threads) cam.threads = *threads;
    if (tile) cam.tile_size = *tile;

    // sort the scene into a tree. built after the scene so the random numbers used
    // for the scene stay the same
    if (use_bvh)
        world = hittable_list(make_shared<bvh_node>(world));

    cam.render(world);
}
