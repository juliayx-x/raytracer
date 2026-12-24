#ifndef TEXTURE_H
#define TEXTURE_H

#include "rtweekend.h"
#include "vec3.h"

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

#endif
