#ifndef INSTANCE_H
#define INSTANCE_H

#include "hittable.h"

// an object moved by an offset. instead of moving the object, move the ray the
// other way, hit the untouched object, then move the hit point back
class translate : public hittable {
public:
    translate(shared_ptr<hittable> object, const vec3& offset)
        : object_(object), offset_(offset) {
        const aabb& b = object_->bounding_box();
        bbox_ = aabb(interval(b.x.min + offset.x(), b.x.max + offset.x()),
                     interval(b.y.min + offset.y(), b.y.max + offset.y()),
                     interval(b.z.min + offset.z(), b.z.max + offset.z()));
    }

    bool hit(const ray& r, interval ray_t, hit_record& rec) const override {
        ray moved(r.origin() - offset_, r.direction());
        if (!object_->hit(moved, ray_t, rec)) return false;
        rec.p += offset_;
        return true;
    }

    aabb bounding_box() const override { return bbox_; }

private:
    shared_ptr<hittable> object_;
    vec3 offset_;
    aabb bbox_;
};

// an object turned around the y axis (degrees, counter-clockwise seen from above).
// same trick: rotate the ray into the object's space, rotate the hit back out
class rotate_y : public hittable {
public:
    rotate_y(shared_ptr<hittable> object, double angle) : object_(object) {
        double radians = degrees_to_radians(angle);
        sin_ = std::sin(radians);
        cos_ = std::cos(radians);

        // a rotated box isn't axis aligned: rotate all 8 corners and box those
        const aabb& b = object_->bounding_box();
        point3 lo(infinity, infinity, infinity);
        point3 hi(-infinity, -infinity, -infinity);
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 2; j++)
                for (int k = 0; k < 2; k++) {
                    double x = i * b.x.max + (1 - i) * b.x.min;
                    double y = j * b.y.max + (1 - j) * b.y.min;
                    double z = k * b.z.max + (1 - k) * b.z.min;

                    double nx = cos_ * x + sin_ * z;
                    double nz = -sin_ * x + cos_ * z;
                    vec3 corner(nx, y, nz);
                    for (int c = 0; c < 3; c++) {
                        lo[c] = std::fmin(lo[c], corner[c]);
                        hi[c] = std::fmax(hi[c], corner[c]);
                    }
                }
        bbox_ = aabb(lo, hi);
    }

    bool hit(const ray& r, interval ray_t, hit_record& rec) const override {
        // world -> object space
        point3 origin(cos_ * r.origin().x() - sin_ * r.origin().z(),
                      r.origin().y(),
                      sin_ * r.origin().x() + cos_ * r.origin().z());
        vec3 dir(cos_ * r.direction().x() - sin_ * r.direction().z(),
                 r.direction().y(),
                 sin_ * r.direction().x() + cos_ * r.direction().z());

        if (!object_->hit(ray(origin, dir), ray_t, rec)) return false;

        // object -> world space
        rec.p = point3(cos_ * rec.p.x() + sin_ * rec.p.z(),
                       rec.p.y(),
                       -sin_ * rec.p.x() + cos_ * rec.p.z());
        rec.normal = vec3(cos_ * rec.normal.x() + sin_ * rec.normal.z(),
                          rec.normal.y(),
                          -sin_ * rec.normal.x() + cos_ * rec.normal.z());
        return true;
    }

    aabb bounding_box() const override { return bbox_; }

private:
    shared_ptr<hittable> object_;
    double sin_, cos_;
    aabb bbox_;
};

#endif
