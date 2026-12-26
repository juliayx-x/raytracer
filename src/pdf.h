#ifndef PDF_H
#define PDF_H

#include "hittable.h"
#include "onb.h"

// a probability density over directions. value() says how likely a direction is,
// generate() picks one. dividing a sample by its pdf is what keeps a biased
// choice of directions from biasing the image
class pdf {
public:
    virtual ~pdf() = default;
    virtual double value(const vec3& direction) const = 0;
    virtual vec3 generate() const = 0;
};

// direction in z-up coordinates, more likely near the top: density cos(theta) / pi
inline vec3 random_cosine_direction() {
    double r1 = random_double();
    double r2 = random_double();

    double phi = 2 * pi * r1;
    double x = std::cos(phi) * std::sqrt(r2);
    double y = std::sin(phi) * std::sqrt(r2);
    double z = std::sqrt(1 - r2);
    return vec3(x, y, z);
}

// every direction equally likely
class sphere_pdf : public pdf {
public:
    double value(const vec3& /*direction*/) const override { return 1 / (4 * pi); }
    vec3 generate() const override { return random_unit_vector(); }
};

// matches a diffuse surface: most light comes in near the normal
class cosine_pdf : public pdf {
public:
    cosine_pdf(const vec3& w) : uvw_(w) {}

    double value(const vec3& direction) const override {
        double cosine = dot(unit_vector(direction), uvw_.w());
        return cosine <= 0 ? 0 : cosine / pi;   // nothing goes below the surface
    }

    vec3 generate() const override { return uvw_.transform(random_cosine_direction()); }

private:
    onb uvw_;
};

// aims at a shape (a lamp) as seen from a point
class hittable_pdf : public pdf {
public:
    hittable_pdf(const hittable& objects, const point3& origin)
        : objects_(objects), origin_(origin) {}

    double value(const vec3& direction) const override {
        return objects_.pdf_value(origin_, direction);
    }

    vec3 generate() const override { return objects_.random(origin_); }

private:
    const hittable& objects_;
    point3 origin_;
};

// flip a coin between two pdfs. wherever either one is likely the mix is too,
// so it never starves a direction the other one would have found
class mixture_pdf : public pdf {
public:
    mixture_pdf(shared_ptr<pdf> p0, shared_ptr<pdf> p1) : p_{p0, p1} {}

    double value(const vec3& direction) const override {
        return 0.5 * p_[0]->value(direction) + 0.5 * p_[1]->value(direction);
    }

    vec3 generate() const override {
        return random_double() < 0.5 ? p_[0]->generate() : p_[1]->generate();
    }

private:
    shared_ptr<pdf> p_[2];
};

#endif
