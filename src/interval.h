#ifndef INTERVAL_H
#define INTERVAL_H

// uses infinity from rtweekend.h, so include that instead of this file directly

// a range [min, max] of t values. default is empty (min > max, so nothing fits)
class interval {
public:
    double min, max;
    interval() : min(+infinity), max(-infinity) {}
    interval(double min, double max) : min(min), max(max) {}

    double size() const { return max - min; }

    bool contains(double x) const { return min <= x && x <= max; }   // ends count
    bool surrounds(double x) const { return min < x && x < max; }    // ends don't

    double clamp(double x) const {
        if (x < min) return min;
        if (x > max) return max;
        return x;
    }

    static const interval empty, universe;
};

inline const interval interval::empty    = interval(+infinity, -infinity);
inline const interval interval::universe = interval(-infinity, +infinity);

#endif