#ifndef HITTABLE_H
#define HITTABLE_H

#class hit_record {
    public:
point3 p;
vec3 normal;      // always points against the ray
double t;
bool front_face;  // true if the ray hit the outside

// outward_normal must be unit length
void set_face_normal(const ray& r, const vec3& outward_normal) {
    front_face = dot(r.direction(), outward_normal) < 0;
    normal = front_face ? outward_normal : -outward_normal;
}
};