#ifndef HITTABLE_H
#define HITTABLE_H

#include "rtweekend.h"
#include "aabb.h"

class material;  // defined in material.h, which includes this file

// everything we know about a ray-object hit
class hit_record {
public:
    point3 p;
    vec3 normal;      // always points against the ray
    // what the hit object is made of. a plain pointer: the scene owns the material
    // and outlives every hit record, so the record only borrows it. copying a
    // shared_ptr here meant every thread kept bumping the same atomic ref counts
    material* mat;
    double t;
    double u, v;      // surface coordinates for textures, both in [0,1]
    bool front_face;  // true if the ray hit the outside

    // outward_normal must be unit length
    void set_face_normal(const ray& r, const vec3& outward_normal) {
        front_face = dot(r.direction(), outward_normal) < 0;
        normal = front_face ? outward_normal : -outward_normal;
    }
};

// anything a ray can hit: sphere, list of objects, later triangles etc.
class hittable {
public:
    virtual ~hittable() = default;
    virtual bool hit(const ray& r, interval ray_t, hit_record& rec) const = 0;

    // box around the object, so a bvh can skip it cheaply
    virtual aabb bounding_box() const = 0;

    // for shapes that can be sampled as a light. pdf_value is the density of
    // picking this direction from origin (0 if it misses), random() picks a
    // direction from origin towards the shape. the defaults mean "not sampleable"
    virtual double pdf_value(const point3& /*origin*/, const vec3& /*direction*/) const { return 0.0; }
    virtual vec3 random(const point3& /*origin*/) const { return vec3(1, 0, 0); }
};

#endif 