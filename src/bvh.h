#ifndef BVH_H
#define BVH_H

#include "hittable.h"
#include "hittable_list.h"

#include <algorithm>
#include <vector>

// a tree of bounding boxes. a ray that misses a box can skip everything inside it,
// so a hit costs about log(n) box tests instead of n sphere tests
class bvh_node : public hittable {
public:
    bvh_node(hittable_list list) : bvh_node(list.objects, 0, list.objects.size()) {}

    // builds the tree over objects[start, end). reorders that part of the vector
    bvh_node(std::vector<shared_ptr<hittable>>& objects, size_t start, size_t end) {
        // split along the axis the objects are most spread out on, so the two halves
        // end up as small and separate as possible. also makes the build deterministic
        bbox = aabb::empty;
        for (size_t i = start; i < end; i++)
            bbox = aabb(bbox, objects[i]->bounding_box());
        int axis = bbox.longest_axis();

        auto comparator = [axis](const shared_ptr<hittable>& a, const shared_ptr<hittable>& b) {
            return a->bounding_box().axis_interval(axis).min < b->bounding_box().axis_interval(axis).min;
        };

        size_t span = end - start;
        if (span == 1) {
            left = right = objects[start];   // both children the same keeps hit() free of null checks
        } else if (span == 2) {
            left = objects[start];
            right = objects[start + 1];
        } else {
            std::sort(objects.begin() + start, objects.begin() + end, comparator);
            size_t mid = start + span / 2;
            left = make_shared<bvh_node>(objects, start, mid);
            right = make_shared<bvh_node>(objects, mid, end);
        }

        fast_box = simd_box(bbox);   // packed copy for the hot box test, bbox stays the reference
    }

    bool hit(const ray& r, interval ray_t, hit_record& rec) const override {
        if (!fast_box.hit(r, ray_t)) return false;

        bool hit_left = left->hit(r, ray_t, rec);
        // the right side only matters if it's closer than what the left found
        bool hit_right = right->hit(r, interval(ray_t.min, hit_left ? rec.t : ray_t.max), rec);
        return hit_left || hit_right;
    }

    aabb bounding_box() const override { return bbox; }

private:
    shared_ptr<hittable> left;
    shared_ptr<hittable> right;
    aabb bbox;
    simd_box fast_box;
};

#endif
