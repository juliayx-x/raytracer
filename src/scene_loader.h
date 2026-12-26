#ifndef SCENE_LOADER_H
#define SCENE_LOADER_H

// scene files: a json description of the camera, textures, materials and objects.
//
// {
//   "camera":    { "aspect_ratio", "image_width", "samples_per_pixel", "max_depth", "vfov",
//                  "lookfrom", "lookat", "vup", "defocus_angle", "focus_dist" }   all optional
//   "textures":  { "name": { "type": "checker", "scale": s, "even": [r,g,b], "odd": [r,g,b] },
//                  "name": { "type": "noise", "scale": s },
//                  "name": { "type": "image", "file": "path.ppm" } }
//   "materials": { "name": { "type": "lambertian", "albedo": [r,g,b] },   or "texture": "name"
//                  "name": { "type": "metal", "albedo": [r,g,b], "fuzz": f },
//                  "name": { "type": "dielectric", "ior": n } }
//   "objects":   [ { "type": "sphere", "center": [x,y,z], "radius": r, "material": "name" },
//                  { "type": "triangle", "a": [..], "b": [..], "c": [..], "material": "name" },
//                  { "type": "mesh", "file": "path.obj", "scale": s, "offset": [x,y,z], "material": "name" } ]
// }
//
// textures are built in file order (the noise texture uses random numbers), then objects.
// relative file paths are tried next to the scene file first, then the working directory

#include "camera.h"
#include "hittable_list.h"
#include "json.h"
#include "material.h"
#include "obj_loader.h"
#include "sphere.h"
#include "texture.h"
#include "triangle.h"

#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>

class scene_loader {
public:
    scene_loader(const std::string& scene_path, hittable_list& world, camera& cam)
        : dir_(std::filesystem::path(scene_path).parent_path()), world_(world), cam_(cam) {}

    void load(const json& root) {
        if (!root.is_object()) throw std::runtime_error("the scene must be a json object");
        if (const json* c = root.find("camera")) read_camera(*c);
        if (const json* t = root.find("textures"))
            for (const auto& m : t->members) textures_[m.first] = make_texture(m.first, m.second);
        if (const json* m = root.find("materials"))
            for (const auto& e : m->members) materials_[e.first] = make_material(e.first, e.second);
        if (const json* o = root.find("objects"))
            for (size_t i = 0; i < o->size(); i++) add_object(i, (*o)[i]);
    }

private:
    std::filesystem::path dir_;
    hittable_list& world_;
    camera& cam_;
    std::map<std::string, shared_ptr<texture>> textures_;
    std::map<std::string, shared_ptr<material>> materials_;

    // the key is optional: keep the old value if the scene doesn't set it
    static void number_into(const json& obj, const char* key, double& out) {
        if (const json* v = obj.find(key)) out = v->as_number();
    }
    static void number_into(const json& obj, const char* key, int& out) {
        if (const json* v = obj.find(key)) out = (int)v->as_number();
    }
    static void vec_into(const json& obj, const char* key, vec3& out) {
        if (const json* v = obj.find(key)) out = v->as_vec3();
    }

    void read_camera(const json& c) {
        number_into(c, "aspect_ratio", cam_.aspect_ratio);
        number_into(c, "image_width", cam_.image_width);
        number_into(c, "samples_per_pixel", cam_.samples_per_pixel);
        number_into(c, "max_depth", cam_.max_depth);
        number_into(c, "vfov", cam_.vfov);
        vec_into(c, "lookfrom", cam_.lookfrom);
        vec_into(c, "lookat", cam_.lookat);
        vec_into(c, "vup", cam_.vup);
        number_into(c, "defocus_angle", cam_.defocus_angle);
        number_into(c, "focus_dist", cam_.focus_dist);
    }

    // next to the scene file if it's there, otherwise as given (relative to the working directory)
    std::string resolve(const std::string& file) const {
        std::filesystem::path p(file);
        if (p.is_relative() && std::filesystem::exists(dir_ / p)) return (dir_ / p).string();
        if (std::filesystem::exists(p)) return p.string();
        throw std::runtime_error("can't find file " + file);
    }

    shared_ptr<texture> make_texture(const std::string& name, const json& t) {
        std::string type = t.at("type").as_string();
        if (type == "checker")
            return make_shared<checker_texture>(t.at("scale").as_number(), t.at("even").as_vec3(), t.at("odd").as_vec3());
        if (type == "noise")
            return make_shared<noise_texture>(t.at("scale").as_number());
        if (type == "image")
            return make_shared<image_texture>(resolve(t.at("file").as_string()));
        throw std::runtime_error("texture \"" + name + "\": unknown type \"" + type + "\"");
    }

    shared_ptr<material> make_material(const std::string& name, const json& m) {
        std::string type = m.at("type").as_string();
        if (type == "lambertian") {
            if (m.contains("texture")) {
                std::string tex = m.at("texture").as_string();
                auto it = textures_.find(tex);
                if (it == textures_.end())
                    throw std::runtime_error("material \"" + name + "\": unknown texture \"" + tex + "\"");
                return make_shared<lambertian>(it->second);
            }
            return make_shared<lambertian>(m.at("albedo").as_vec3());
        }
        if (type == "metal") {
            double fuzz = 0;
            number_into(m, "fuzz", fuzz);
            return make_shared<metal>(m.at("albedo").as_vec3(), fuzz);
        }
        if (type == "dielectric")
            return make_shared<dielectric>(m.at("ior").as_number());
        throw std::runtime_error("material \"" + name + "\": unknown type \"" + type + "\"");
    }

    shared_ptr<material> find_material(const json& o) const {
        std::string name = o.at("material").as_string();
        auto it = materials_.find(name);
        if (it == materials_.end()) throw std::runtime_error("unknown material \"" + name + "\"");
        return it->second;
    }

    void add_object(size_t index, const json& o) {
        try {
            std::string type = o.at("type").as_string();
            auto mat = find_material(o);
            if (type == "sphere") {
                world_.add(make_shared<sphere>(o.at("center").as_vec3(), o.at("radius").as_number(), mat));
            } else if (type == "triangle") {
                world_.add(make_shared<triangle>(o.at("a").as_vec3(), o.at("b").as_vec3(), o.at("c").as_vec3(), mat));
            } else if (type == "mesh") {
                double scale = 1.0;
                vec3 offset(0, 0, 0);
                number_into(o, "scale", scale);
                vec_into(o, "offset", offset);
                hittable_list mesh = load_obj(resolve(o.at("file").as_string()), mat, scale, offset);
                // added one by one so the bvh can split the triangles
                for (const auto& tri : mesh.objects) world_.add(tri);
            } else {
                throw std::runtime_error("unknown object type \"" + type + "\"");
            }
        } catch (const std::runtime_error& e) {
            throw std::runtime_error("object " + std::to_string(index) + ": " + e.what());
        }
    }
};

// fills the world and camera from a scene file. prints the reason and returns false on any error
inline bool load_scene(const std::string& path, hittable_list& world, camera& cam) {
    try {
        scene_loader(path, world, cam).load(load_json_file(path));
    } catch (const std::runtime_error& e) {
        std::cerr << path << ": " << e.what() << '\n';
        return false;
    }
    return true;
}

#endif
