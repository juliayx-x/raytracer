#ifndef QUAD_H
#define QUAD_H

#include "hittable.h"
#include "hittable_list.h"

// a parallelogram: corner q, two edge vectors u and v
class quad : public hittable {
public:
    quad(const point3& q, const vec3& u, const vec3& v, shared_ptr<material> mat)
        : q_(q), u_(u), v_(v), mat_(mat) {
        vec3 n = cross(u, v);
        normal_ = unit_vector(n);
        d_ = dot(normal_, q);
        area_ = n.length();
        // w turns a point on the plane into (alpha, beta) coordinates along u and v
        w_ = n / dot(n, n);

        // box around all 4 corners, padded because a flat quad has no thickness
        bbox_ = aabb(aabb(q, q + u + v), aabb(q + u, q + v));
        bbox_.pad_to_minimums();
    }

    bool hit(const ray& r, interval ray_t, hit_record& rec) const override {
        double denom = dot(normal_, r.direction());
        if (std::fabs(denom) < 1e-8) return false;   // parallel to the plane

        double t = (d_ - dot(normal_, r.origin())) / denom;
        if (!ray_t.contains(t)) return false;

        // where on the plane, in terms of the two edges. inside only if both are in [0,1]
        point3 p = r.at(t);
        vec3 planar = p - q_;
        double alpha = dot(w_, cross(planar, v_));
        double beta = dot(w_, cross(u_, planar));
        if (alpha < 0 || alpha > 1 || beta < 0 || beta > 1) return false;

        rec.t = t;
        rec.p = p;
        rec.u = alpha;
        rec.v = beta;
        rec.mat = mat_.get();
        rec.set_face_normal(r, normal_);
        return true;
    }

    aabb bounding_box() const override { return bbox_; }

    // density over directions is density over the quad's area (1/area), converted
    // to solid angle: stretch by distance squared, shrink by how edge-on we see it
    double pdf_value(const point3& origin, const vec3& direction) const override {
        hit_record rec;
        if (!hit(ray(origin, direction), interval(0.001, infinity), rec)) return 0;

        double dist_squared = rec.t * rec.t * direction.length_squared();
        double cosine = std::fabs(dot(direction, rec.normal) / direction.length());
        return dist_squared / (cosine * area_);
    }

    vec3 random(const point3& origin) const override {
        point3 p = q_ + random_double() * u_ + random_double() * v_;
        return p - origin;
    }

private:
    point3 q_;
    vec3 u_, v_;
    vec3 w_;
    vec3 normal_;
    double d_;
    double area_;
    shared_ptr<material> mat_;
    aabb bbox_;
};

// axis aligned box between two opposite corners, as 6 quads
inline shared_ptr<hittable_list> box(const point3& a, const point3& b, shared_ptr<material> mat) {
    auto sides = make_shared<hittable_list>();

    point3 lo(std::fmin(a.x(), b.x()), std::fmin(a.y(), b.y()), std::fmin(a.z(), b.z()));
    point3 hi(std::fmax(a.x(), b.x()), std::fmax(a.y(), b.y()), std::fmax(a.z(), b.z()));

    vec3 dx(hi.x() - lo.x(), 0, 0);
    vec3 dy(0, hi.y() - lo.y(), 0);
    vec3 dz(0, 0, hi.z() - lo.z());

    sides->add(make_shared<quad>(point3(lo.x(), lo.y(), hi.z()),  dx,  dy, mat));   // front
    sides->add(make_shared<quad>(point3(hi.x(), lo.y(), hi.z()), -dz,  dy, mat));   // right
    sides->add(make_shared<quad>(point3(hi.x(), lo.y(), lo.z()), -dx,  dy, mat));   // back
    sides->add(make_shared<quad>(point3(lo.x(), lo.y(), lo.z()),  dz,  dy, mat));   // left
    sides->add(make_shared<quad>(point3(lo.x(), hi.y(), hi.z()),  dx, -dz, mat));   // top
    sides->add(make_shared<quad>(point3(lo.x(), lo.y(), lo.z()),  dx,  dz, mat));   // bottom
    return sides;
}

#endif
