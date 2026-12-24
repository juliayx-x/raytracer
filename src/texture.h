#ifndef TEXTURE_H
#define TEXTURE_H

#include "rtweekend.h"
#include "vec3.h"
#include "perlin.h"

// a colour that can change across a surface. u, v are surface coordinates in
// [0,1]; p is the hit point, for textures defined in 3d space
class texture {
public:
    virtual ~texture() = default;
    virtual color value(double u, double v, const point3& p) const = 0;
};

// the same colour everywhere, so a plain albedo is just a texture too
class solid_color : public texture {
public:
    solid_color(const color& albedo) : albedo_(albedo) {}
    solid_color(double r, double g, double b) : albedo_(color(r, g, b)) {}

    color value(double /*u*/, double /*v*/, const point3& /*p*/) const override {
        return albedo_;
    }

private:
    color albedo_;
};

// 3d checkerboard: the colour depends on which cell of a grid in space the point
// is in, so it works on any shape without needing uv
class checker_texture : public texture {
public:
    checker_texture(double scale, shared_ptr<texture> even, shared_ptr<texture> odd)
        : inv_scale_(1.0 / scale), even_(even), odd_(odd) {}

    checker_texture(double scale, const color& c1, const color& c2)
        : checker_texture(scale, make_shared<solid_color>(c1), make_shared<solid_color>(c2)) {}

    color value(double u, double v, const point3& p) const override {
        int x = int(std::floor(inv_scale_ * p.x()));
        int y = int(std::floor(inv_scale_ * p.y()));
        int z = int(std::floor(inv_scale_ * p.z()));

        // neighbouring cells always differ in parity
        bool is_even = (x + y + z) % 2 == 0;
        return is_even ? even_->value(u, v, p) : odd_->value(u, v, p);
    }

private:
    double inv_scale_;
    shared_ptr<texture> even_;
    shared_ptr<texture> odd_;
};

// marbled stripes: a sine wave along z, shaken around by turbulence
class noise_texture : public texture {
public:
    noise_texture(double scale) : scale_(scale) {}

    color value(double /*u*/, double /*v*/, const point3& p) const override {
        return color(0.5, 0.5, 0.5) * (1 + std::sin(scale_ * p.z() + 10 * noise_.turb(p, 7)));
    }

private:
    perlin noise_;
    double scale_;
};

#endif
