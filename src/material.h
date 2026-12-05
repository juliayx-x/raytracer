#ifndef MATERIAL_H
#define MATERIAL_H

#include "hittable.h"

// what happens to a ray after it hits a surface.
// scatter() returns false if the ray is absorbed, otherwise fills in the
// next ray and how much of each colour survives the bounce
class material {
public:
    virtual ~material() = default;

    virtual bool scatter(const ray& /*r_in*/, const hit_record& /*rec*/,
                         color& /*attenuation*/, ray& /*scattered*/) const {
        return false;
    }
};

// matte surface: scatter in a random direction bunched around the normal
class lambertian : public material {
public:
    lambertian(const color& albedo) : albedo_(albedo) {}

    bool scatter(const ray& /*r_in*/, const hit_record& rec,
                 color& attenuation, ray& scattered) const override {
        vec3 dir = rec.normal + random_unit_vector();

        // the random vector can (rarely) cancel the normal out -> zero direction
        if (dir.near_zero())
            dir = rec.normal;

        scattered = ray(rec.p, dir);
        attenuation = albedo_;
        return true;
    }

private:
    color albedo_;  // fraction of each colour that gets reflected
};

// shiny surface: mirror reflection, blurred by fuzz (0 = perfect mirror)
class metal : public material {
public:
    metal(const color& albedo, double fuzz) : albedo_(albedo), fuzz_(fuzz < 1 ? fuzz : 1) {}

    bool scatter(const ray& r_in, const hit_record& rec,
                 color& attenuation, ray& scattered) const override {
        vec3 reflected = reflect(r_in.direction(), rec.normal);
        // nudge the mirror direction by a random amount. normalize first so
        // fuzz is relative to a unit-length direction
        reflected = unit_vector(reflected) + fuzz_ * random_unit_vector();
        scattered = ray(rec.p, reflected);
        attenuation = albedo_;

        // the nudge can push the ray into the surface: treat that as absorbed
        return dot(scattered.direction(), rec.normal) > 0;
    }

private:
    color albedo_;
    double fuzz_;
};

#endif
