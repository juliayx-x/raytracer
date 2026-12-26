#ifndef ONB_H
#define ONB_H

#include "rtweekend.h"

// orthonormal basis: three perpendicular unit vectors, built around one axis.
// lets us sample a direction in "z is up" coordinates and turn it into world space
class onb {
public:
    // w becomes the given axis (any length)
    onb(const vec3& n) {
        axis_[2] = unit_vector(n);
        // any vector that isn't parallel to w works for building the other two
        vec3 a = (std::fabs(axis_[2].x()) > 0.9) ? vec3(0, 1, 0) : vec3(1, 0, 0);
        axis_[1] = unit_vector(cross(axis_[2], a));
        axis_[0] = cross(axis_[2], axis_[1]);
    }

    const vec3& u() const { return axis_[0]; }
    const vec3& v() const { return axis_[1]; }
    const vec3& w() const { return axis_[2]; }

    // basis-space coordinates -> world space
    vec3 transform(const vec3& local) const {
        return local[0] * u() + local[1] * v() + local[2] * w();
    }

private:
    vec3 axis_[3];
};

#endif
