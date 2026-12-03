#ifndef CAMERA_H
#define CAMERA_H

#include "hittable.h"

class camera {
public:
    double aspect_ratio = 1.0;  // width / height
    int image_width = 100;      // in pixels

private:
    int image_height_;
    point3 eye_;            // camera position
    point3 first_pixel_;    // centre of pixel (0, 0)
    vec3 du_, dv_;          // step to the next pixel right / down

    // work out everything that depends on the public settings
    void initialize() {
        image_height_ = int(image_width / aspect_ratio);
        if (image_height_ < 1) image_height_ = 1;

        eye_ = point3(0, 0, 0);

        // viewport = the rectangle in 3D space the image gets projected onto.
        // use the real width/height ratio since height got rounded
        double focal_length = 1.0;
        double view_h = 2.0;
        double view_w = view_h * (double(image_width) / image_height_);

        // edges of the viewport. down is negative because pixel rows go top -> bottom
        vec3 across(view_w, 0, 0);
        vec3 down(0, -view_h, 0);

        du_ = across / image_width;
        dv_ = down / image_height_;

        // camera looks down -z. find the top-left corner, then nudge half a pixel
        // in so rays go through pixel centres instead of corners
        point3 top_left = eye_ - vec3(0, 0, focal_length) - across / 2 - down / 2;
        first_pixel_ = top_left + 0.5 * (du_ + dv_);
    }
};

#endif
