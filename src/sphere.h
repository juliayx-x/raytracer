#ifndef SPHERE_H
#define SPHERE_H

#include "hittable.h"

class sphere : public hittable {
public:
    sphere(const point3& center, double radius, shared_ptr<material> mat)
        : center_(center), radius_(std::fmax(0, radius)), mat_(mat) {
        // box that just fits the sphere
        vec3 rvec(radius_, radius_, radius_);
        bbox_ = aabb(center_ - rvec, center_ + rvec);
    }

    bool hit(const ray& r, interval ray_t, hit_record& rec) const override {
        vec3 oc = center_ - r.origin();
        double a = r.direction().length_squared();
        double h = dot(r.direction(), oc);
        double c = oc.length_squared() - radius_ * radius_;

        double disc = h * h - a * c;
        if (disc < 0) return false;
        double sqrtd = std::sqrt(disc);

        // try the closer root first, fall back to the far one
        double root = (h - sqrtd) / a;
        if (!ray_t.surrounds(root)) {
            root = (h + sqrtd) / a;
            if (!ray_t.surrounds(root)) return false;
        }

        rec.t = root;
        rec.p = r.at(root);
        vec3 outward = (rec.p - center_) / radius_;   // dividing by r makes it unit length
        rec.set_face_normal(r, outward);
        rec.mat = mat_.get();
        return true;
    }

    aabb bounding_box() const override { return bbox_; }

private:
    point3 center_;
    double radius_;
    shared_ptr<material> mat_;
    aabb bbox_;
};

#endif