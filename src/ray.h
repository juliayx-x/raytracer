#ifndef RAY_H
#define RAY_H

#include "vec3.h"

// a ray is a starting point plus a direction: P(t) = origin + t*dir
class ray {
    public:
        ray() : inv_dir_(1.0 / 0.0, 1.0 / 0.0, 1.0 / 0.0) {}
        // 1/dir is worked out once here, since every box test on the way down the bvh needs it
        ray(const point3& origin, const vec3& dir)
            : origin_(origin), dir_(dir), inv_dir_(1.0 / dir[0], 1.0 / dir[1], 1.0 / dir[2]) {}

        const point3& origin() const { return origin_; }
        const vec3& direction() const { return dir_; }
        const vec3& inv_direction() const { return inv_dir_; }   // inf on an axis the ray runs parallel to

        // walk t units along the ray (dir isn't normalized, so t is in units of |dir|)
        point3 at(double t) const {
            return origin_ + t * dir_;
        }

    private:
        point3 origin_;
        vec3 dir_;
        vec3 inv_dir_;
};

#endif