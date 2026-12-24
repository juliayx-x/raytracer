#ifndef TRIANGLE_H
#define TRIANGLE_H

#include "hittable.h"

class triangle : public hittable {
public:
    triangle(const point3& a, const point3& b, const point3& c, shared_ptr<material> mat)
        : a_(a), e1_(b - a), e2_(c - a), mat_(mat) {
        normal_ = unit_vector(cross(e1_, e2_));

        // box around the 3 corners, padded because a flat triangle has no thickness
        bbox_ = aabb(aabb(a, b), aabb(a, c));
        bbox_.pad_to_minimums();
    }

    // moller-trumbore: solve a + u*e1 + v*e2 = origin + t*dir for (t, u, v)
    bool hit(const ray& r, interval ray_t, hit_record& rec) const override {
        vec3 pvec = cross(r.direction(), e2_);
        double det = dot(e1_, pvec);
        if (std::fabs(det) < 1e-8) return false;   // ray runs parallel to the plane

        double inv_det = 1.0 / det;
        vec3 tvec = r.origin() - a_;
        double u = dot(tvec, pvec) * inv_det;
        if (u < 0 || u > 1) return false;

        vec3 qvec = cross(tvec, e1_);
        double v = dot(r.direction(), qvec) * inv_det;
        if (v < 0 || u + v > 1) return false;

        double t = dot(e2_, qvec) * inv_det;
        if (!ray_t.surrounds(t)) return false;

        rec.t = t;
        rec.p = r.at(t);
        rec.u = u;   // barycentric coords double as uv for now
        rec.v = v;
        rec.set_face_normal(r, normal_);
        rec.mat = mat_.get();
        return true;
    }

    aabb bounding_box() const override { return bbox_; }

private:
    point3 a_;
    vec3 e1_, e2_, normal_;
    shared_ptr<material> mat_;
    aabb bbox_;
};

#endif
