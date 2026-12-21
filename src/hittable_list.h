#ifndef HITTABLE_LIST_H
#define HITTABLE_LIST_H

#include "hittable.h"

#include <vector>

// a whole scene is also something a ray can hit
class hittable_list : public hittable {
public:
    std::vector<shared_ptr<hittable>> objects;

    hittable_list() {}
    hittable_list(shared_ptr<hittable> object) { add(object); }

    void clear() { objects.clear(); }
    void add(shared_ptr<hittable> object) {
        objects.push_back(object);
        bbox_ = aabb(bbox_, object->bounding_box());   // grow to keep covering everything
    }

    aabb bounding_box() const override { return bbox_; }

    // check every object, keep the closest hit
    bool hit(const ray& r, interval ray_t, hit_record& rec) const override {
        hit_record temp;
        bool hit_anything = false;
        double closest = ray_t.max;

        for (const auto& object : objects) {
            if (object->hit(r, interval(ray_t.min, closest), temp)) {
                hit_anything = true;
                closest = temp.t;
                rec = temp;
            }
        }
        return hit_anything;
    }

private:
    aabb bbox_;
};

#endif
