#ifndef CAMERA_H
#define CAMERA_H

#include "hittable.h"

class camera {
public:
    double aspect_ratio = 1.0;  // width / height
    int image_width = 100;      // in pixels

private:
    int image_height_;

    // work out everything that depends on the public settings
    void initialize() {
        image_height_ = int(image_width / aspect_ratio);
        if (image_height_ < 1) image_height_ = 1;
    }
};

#endif
