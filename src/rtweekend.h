#ifndef RTWEEKEND_H
#define RTWEEKEND_H

#include <cmath>
#include <iostream>
#include <limits>
#include <memory>
#include <random>

using std::make_shared;
using std::shared_ptr;

const double infinity = std::numeric_limits<double>::infinity();
const double pi = 3.1415926535897932385;

inline double degrees_to_radians(double degrees) {
    return degrees * pi / 180.0;
}

// thread_local; every thread gets its own generator, so that threads never share
// (or corrupt) one. fixed default seed, so every run gives the same image
inline std::mt19937& rng() {
    thread_local std::mt19937 gen;
    return gen;
}

// random double in [0, 1)
inline double random_double() {
    thread_local std::uniform_real_distribution<double> dist(0.0, 1.0);
    return dist(rng());
}

// random double in [min, max)
inline double random_double(double min, double max) {
    return min + (max - min) * random_double();
}

// random int in [min, max]
inline int random_int(int min, int max) {
    return int(random_double(min, max + 1));
}



#include "color.h"
#include "interval.h"
#include "ray.h"
#include "vec3.h"

#endif