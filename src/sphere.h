#ifndef SPHERE_H
#define SPHERE_H

#include "hittable.h"
#include "onb.h"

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
        get_sphere_uv(outward, rec.u, rec.v);
        rec.mat = mat_.get();
        return true;
    }

    aabb bounding_box() const override { return bbox_; }

    // from outside, the sphere covers a cone of directions: sample only that cone
    double pdf_value(const point3& origin, const vec3& direction) const override {
        double dist_squared = (center_ - origin).length_squared();
        if (dist_squared <= radius_ * radius_)
            return 1 / (4 * pi);   // inside: it's every direction

        hit_record rec;
        if (!hit(ray(origin, direction), interval(0.001, infinity), rec)) return 0;

        double cos_theta_max = std::sqrt(1 - radius_ * radius_ / dist_squared);
        double solid_angle = 2 * pi * (1 - cos_theta_max);
        return 1 / solid_angle;
    }

    vec3 random(const point3& origin) const override {
        vec3 direction = center_ - origin;
        double dist_squared = direction.length_squared();
        if (dist_squared <= radius_ * radius_)
            return random_unit_vector();

        onb uvw(direction);
        return uvw.transform(random_to_sphere(radius_, dist_squared));
    }

private:
    // direction inside the cone that a sphere of this radius covers, in z-up
    // coordinates (z points at the centre)
    static vec3 random_to_sphere(double radius, double dist_squared) {
        double r1 = random_double();
        double r2 = random_double();
        double z = 1 + r2 * (std::sqrt(1 - radius * radius / dist_squared) - 1);

        double phi = 2 * pi * r1;
        double x = std::cos(phi) * std::sqrt(1 - z * z);
        double y = std::sin(phi) * std::sqrt(1 - z * z);
        return vec3(x, y, z);
    }

    // map a point on the unit sphere to (u, v): u is the angle around the y axis
    // (0..1), v goes from the bottom pole (0) to the top pole (1)
    static void get_sphere_uv(const point3& p, double& u, double& v) {
        double theta = std::acos(-p.y());
        double phi = std::atan2(-p.z(), p.x()) + pi;
        u = phi / (2 * pi);
        v = theta / pi;
    }

    point3 center_;
    double radius_;
    shared_ptr<material> mat_;
    aabb bbox_;
};

#endif