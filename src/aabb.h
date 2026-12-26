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

        for (int axis = 0; axis < 3; axis++) {
            const interval& ax = axis_interval(axis);
            const double adinv = r.inv_direction()[axis];   // inf when parallel, still works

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

// the same slab test as aabb::hit, all three axes at once. same answers, including for nan
// (a ray lying in a slab plane gives 0 * inf): every compare-and-keep below mirrors the scalar
// if-chain, so a nan never gets picked. needs the ray's precomputed inverse direction.
// vector_size works on both clang and gcc: neon on arm, sse/avx on x86. no extension (or -DRT_NO_SIMD), no vectors
#if !defined(RT_NO_SIMD) && (defined(__clang__) || defined(__GNUC__))
#define RT_SIMD 1
typedef double double4 __attribute__((vector_size(32)));
#else
#define RT_SIMD 0
#endif

class simd_box {
public:
    simd_box() : simd_box(aabb::empty) {}

    explicit simd_box(const aabb& b) {
        for (int i = 0; i < 3; i++) {
            lo_[i] = b.axis_interval(i).min;
            hi_[i] = b.axis_interval(i).max;
        }
        lo_[3] = -infinity;   // 4th lane never narrows anything
        hi_[3] = +infinity;
    }

    bool hit(const ray& r, interval ray_t) const {
#if RT_SIMD
        const point3& o = r.origin();
        const vec3& inv = r.inv_direction();
        const double4 origin = {o[0], o[1], o[2], 0.0};
        const double4 inv_d = {inv[0], inv[1], inv[2], 1.0};

        const double4 t0 = (lo_ - origin) * inv_d;
        const double4 t1 = (hi_ - origin) * inv_d;

        // a negative direction reaches the far plane first. no branches, just selects
        const double4 near_t = (t0 < t1) ? t0 : t1;
        const double4 far_t  = (t0 < t1) ? t1 : t0;

        // horizontal step: entry is the latest near, exit is the earliest far
        double tmin = ray_t.min, tmax = ray_t.max;
        for (int i = 0; i < 3; i++) {
            tmin = (near_t[i] > tmin) ? near_t[i] : tmin;
            tmax = (far_t[i] < tmax) ? far_t[i] : tmax;
        }
        return !(tmax <= tmin);
#else
        for (int axis = 0; axis < 3; axis++) {
            const double adinv = r.inv_direction()[axis];
            double t0 = (lo_[axis] - r.origin()[axis]) * adinv;
            double t1 = (hi_[axis] - r.origin()[axis]) * adinv;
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
#endif
    }

private:
#if RT_SIMD
    double4 lo_, hi_;
#else
    double lo_[4], hi_[4];
#endif
};

inline const aabb aabb::empty    = aabb(interval::empty, interval::empty, interval::empty);
inline const aabb aabb::universe = aabb(interval::universe, interval::universe, interval::universe);

#endif
