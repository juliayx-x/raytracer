#ifndef AABB_H
#define AABB_H

// axis aligned bounding box: one interval per axis
class aabb {
public:
    interval x, y, z;

    aabb() {}   // empty, since intervals are empty by default

    aabb(const interval& x, const interval& y, const interval& z) : x(x), y(y), z(z) {}

    // box with a and b as opposite corners, whichever order they come in
    aabb(const point3& a, const point3& b) {
        x = (a[0] <= b[0]) ? interval(a[0], b[0]) : interval(b[0], a[0]);
        y = (a[1] <= b[1]) ? interval(a[1], b[1]) : interval(b[1], a[1]);
        z = (a[2] <= b[2]) ? interval(a[2], b[2]) : interval(b[2], a[2]);
    }

    // smallest box around two boxes
    aabb(const aabb& a, const aabb& b) {
        x = interval(a.x, b.x);
        y = interval(a.y, b.y);
        z = interval(a.z, b.z);
    }

    // a flat box (like a triangle's) has no thickness, so give thin axes a little
    void pad_to_minimums() {
        const double delta = 0.0001;
        if (x.size() < delta) x = x.expand(delta);
        if (y.size() < delta) y = y.expand(delta);
        if (z.size() < delta) z = z.expand(delta);
    }

    // which axis is the box longest along (0 = x, 1 = y, 2 = z)
    int longest_axis() const {
        if (x.size() > y.size())
            return x.size() > z.size() ? 0 : 2;
        else
            return y.size() > z.size() ? 1 : 2;
    }

    const interval& axis_interval(int n) const {
        if (n == 1) return y;
        if (n == 2) return z;
        return x;
    }

    // slab test: find where the ray is inside each pair of parallel planes.
    // it hits the box only if those t ranges all overlap
    bool hit(const ray& r, interval ray_t) const {
        const point3& origin = r.origin();
        const vec3& dir = r.direction();

        for (int axis = 0; axis < 3; axis++) {
            const interval& ax = axis_interval(axis);
            const double adinv = 1.0 / dir[axis];   // inf when parallel, still works

            double t0 = (ax.min - origin[axis]) * adinv;
            double t1 = (ax.max - origin[axis]) * adinv;

            // a negative direction reaches the far plane first
            if (t0 < t1) {
                if (t0 > ray_t.min) ray_t.min = t0;
                if (t1 < ray_t.max) ray_t.max = t1;
            } else {
                if (t1 > ray_t.min) ray_t.min = t1;
                if (t0 < ray_t.max) ray_t.max = t0;
            }

            if (ray_t.max <= ray_t.min) return false;
        }
        return true;
    }

    static const aabb empty, universe;
};

inline const aabb aabb::empty    = aabb(interval::empty, interval::empty, interval::empty);
inline const aabb aabb::universe = aabb(interval::universe, interval::universe, interval::universe);

#endif
