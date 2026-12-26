#ifndef MATERIAL_H
#define MATERIAL_H

#include "hittable.h"
#include "pdf.h"
#include "texture.h"

// what a material decides on a hit, for the importance sampled renderer.
// a matte surface hands over a pdf (where it likes to send rays) and the renderer
// picks the direction. a mirror or glass has exactly one direction, so it skips the
// pdf and gives the ray directly
struct scatter_record {
    color attenuation;
    shared_ptr<pdf> pdf_ptr;
    bool skip_pdf = false;
    ray skip_pdf_ray;
};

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

    // same question for the importance sampled renderer (needs a camera with lights)
    virtual bool scatter(const ray& /*r_in*/, const hit_record& /*rec*/, scatter_record& /*srec*/) const {
        return false;
    }

    // density the material itself would pick this scattered direction with.
    // the renderer divides it by the density it really used. 0 for specular
    virtual double scattering_pdf(const ray& /*r_in*/, const hit_record& /*rec*/,
                                  const ray& /*scattered*/) const {
        return 0;
    }

    // light given off by the surface itself. most things glow with nothing
    virtual color emitted(const ray& /*r_in*/, const hit_record& /*rec*/,
                          double /*u*/, double /*v*/, const point3& /*p*/) const {
        return color(0, 0, 0);
    }
};

// matte surface: scatter in a random direction bunched around the normal
class lambertian : public material {
public:
    lambertian(const color& albedo) : tex_(make_shared<solid_color>(albedo)) {}
    lambertian(shared_ptr<texture> tex) : tex_(tex) {}

    bool scatter(const ray& /*r_in*/, const hit_record& rec,
                 color& attenuation, ray& scattered) const override {
        vec3 dir = rec.normal + random_unit_vector();

        // the random vector can (rarely) cancel the normal out -> zero direction
        if (dir.near_zero())
            dir = rec.normal;

        scattered = ray(rec.p, dir);
        attenuation = tex_->value(rec.u, rec.v, rec.p);
        return true;
    }

    bool scatter(const ray& /*r_in*/, const hit_record& rec, scatter_record& srec) const override {
        srec.attenuation = tex_->value(rec.u, rec.v, rec.p);
        srec.pdf_ptr = make_shared<cosine_pdf>(rec.normal);
        srec.skip_pdf = false;
        return true;
    }

    // lambert's law: brightness falls off with the cosine to the normal, /pi so it integrates to 1
    double scattering_pdf(const ray& /*r_in*/, const hit_record& rec, const ray& scattered) const override {
        double cosine = dot(rec.normal, unit_vector(scattered.direction()));
        return cosine < 0 ? 0 : cosine / pi;
    }

private:
    shared_ptr<texture> tex_;  // fraction of each colour that gets reflected, per point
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

    bool scatter(const ray& r_in, const hit_record& rec, scatter_record& srec) const override {
        ray scattered;
        if (!scatter(r_in, rec, srec.attenuation, scattered)) return false;
        srec.pdf_ptr = nullptr;
        srec.skip_pdf = true;
        srec.skip_pdf_ray = scattered;
        return true;
    }

private:
    color albedo_;
    double fuzz_;
};

// glass, water etc: the ray bends as it passes through the surface
class dielectric : public material {
public:
    // refraction index relative to the material around it (glass ~1.5)
    dielectric(double refraction_index) : refraction_index_(refraction_index) {}

    bool scatter(const ray& r_in, const hit_record& rec,
                 color& attenuation, ray& scattered) const override {
        attenuation = color(1.0, 1.0, 1.0);   // clear glass absorbs nothing

        // entering the glass: air -> glass. leaving: glass -> air
        double ratio = rec.front_face ? (1.0 / refraction_index_) : refraction_index_;

        vec3 unit_dir = unit_vector(r_in.direction());
        double cos_theta = std::fmin(dot(-unit_dir, rec.normal), 1.0);
        double sin_theta = std::sqrt(1.0 - cos_theta * cos_theta);

        // snell's law has no solution when ratio * sin(theta) > 1:
        // the light can't get out, so it reflects (total internal reflection)
        bool cannot_refract = ratio * sin_theta > 1.0;

        // even when it can refract, some light reflects (more at steep angles).
        // pick reflect vs refract randomly with that probability
        vec3 dir;
        if (cannot_refract || reflectance(cos_theta, ratio) > random_double())
            dir = reflect(unit_dir, rec.normal);
        else
            dir = refract(unit_dir, rec.normal, ratio);

        scattered = ray(rec.p, dir);
        return true;
    }

    bool scatter(const ray& r_in, const hit_record& rec, scatter_record& srec) const override {
        ray scattered;
        scatter(r_in, rec, srec.attenuation, scattered);
        srec.pdf_ptr = nullptr;
        srec.skip_pdf = true;
        srec.skip_pdf_ray = scattered;
        return true;
    }

private:
    double refraction_index_;

    // schlick's approximation: fraction of light reflected at this angle
    static double reflectance(double cosine, double ratio) {
        double r0 = (1 - ratio) / (1 + ratio);
        r0 = r0 * r0;
        return r0 + (1 - r0) * std::pow(1 - cosine, 5);
    }
};

// a lamp. it only glows from its front face and doesn't reflect anything
class diffuse_light : public material {
public:
    diffuse_light(const color& emit) : tex_(make_shared<solid_color>(emit)) {}
    diffuse_light(shared_ptr<texture> tex) : tex_(tex) {}

    color emitted(const ray& /*r_in*/, const hit_record& rec,
                  double u, double v, const point3& p) const override {
        // from behind it's a dark plate, so a light quad can't light a room from the wrong side
        if (!rec.front_face) return color(0, 0, 0);
        return tex_->value(u, v, p);
    }

private:
    shared_ptr<texture> tex_;
};

#endif
