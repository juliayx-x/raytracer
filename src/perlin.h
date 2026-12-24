#ifndef PERLIN_H
#define PERLIN_H

#include "rtweekend.h"
#include "vec3.h"

// gradient noise. a lattice of random unit vectors, one per (hashed) grid corner.
// the noise at a point blends the 8 surrounding corners' gradients
// uses random numbers when built, so build it while setting up the scene
class perlin {
public:
    perlin() {
        for (int i = 0; i < point_count; i++)
            ranvec_[i] = unit_vector(vec3::random(-1, 1));

        perm_x_ = perlin_generate_perm();
        perm_y_ = perlin_generate_perm();
        perm_z_ = perlin_generate_perm();
    }

    ~perlin() {
        delete[] perm_x_;
        delete[] perm_y_;
        delete[] perm_z_;
    }

    // non-copyable: owns the raw arrays
    perlin(const perlin&) = delete;
    perlin& operator=(const perlin&) = delete;

    double noise(const point3& p) const {
        double u = p.x() - std::floor(p.x());
        double v = p.y() - std::floor(p.y());
        double w = p.z() - std::floor(p.z());

        int i = int(std::floor(p.x()));
        int j = int(std::floor(p.y()));
        int k = int(std::floor(p.z()));

        vec3 c[2][2][2];
        for (int di = 0; di < 2; di++)
            for (int dj = 0; dj < 2; dj++)
                for (int dk = 0; dk < 2; dk++)
                    c[di][dj][dk] = ranvec_[perm_x_[(i + di) & 255] ^
                                            perm_y_[(j + dj) & 255] ^
                                            perm_z_[(k + dk) & 255]];

        return trilinear_interp(c, u, v, w);
    }

    // several octaves of noise added up, each finer and weaker
    double turb(const point3& p, int depth) const {
        double accum = 0.0;
        point3 temp_p = p;
        double weight = 1.0;

        for (int i = 0; i < depth; i++) {
            accum += weight * noise(temp_p);
            weight *= 0.5;
            temp_p = temp_p * 2;
        }

        return std::fabs(accum);
    }

private:
    static const int point_count = 256;
    vec3 ranvec_[point_count];
    int* perm_x_;
    int* perm_y_;
    int* perm_z_;

    static int* perlin_generate_perm() {
        int* p = new int[point_count];
        for (int i = 0; i < point_count; i++) p[i] = i;

        // shuffle
        for (int i = point_count - 1; i > 0; i--)
            std::swap(p[i], p[random_int(0, i)]);
        return p;
    }

    // smooth the weights with a hermite curve, otherwise you can see the grid
    static double trilinear_interp(const vec3 c[2][2][2], double u, double v, double w) {
        double uu = u * u * (3 - 2 * u);
        double vv = v * v * (3 - 2 * v);
        double ww = w * w * (3 - 2 * w);
        double accum = 0.0;

        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 2; j++)
                for (int k = 0; k < 2; k++) {
                    vec3 weight(u - i, v - j, w - k);
                    accum += (i * uu + (1 - i) * (1 - uu)) *
                             (j * vv + (1 - j) * (1 - vv)) *
                             (k * ww + (1 - k) * (1 - ww)) * dot(c[i][j][k], weight);
                }
        return accum;
    }
};

#endif
