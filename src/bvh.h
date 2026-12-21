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
        // first try: any axis will do, pick one at random
        int axis = random_int(0, 2);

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

        bbox = aabb(left->bounding_box(), right->bounding_box());
    }

    bool hit(const ray& r, interval ray_t, hit_record& rec) const override {
        if (!bbox.hit(r, ray_t)) return false;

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
};

#endif
