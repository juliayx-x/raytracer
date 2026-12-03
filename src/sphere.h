#ifndef SPHERE_H
#define SPHERE_H

#include "hittable.h"

class sphere : public hittable {
public:
    sphere(const point3& center, double radius)
        : center_(center), radius_(std::fmax(0, radius)) {}




};

#endif