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

#endif
