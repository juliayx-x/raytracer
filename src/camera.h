#ifndef CAMERA_H
#define CAMERA_H

#include "hittable.h"

class camera {
public:
    double aspect_ratio = 1.0;  // width / height
    int image_width = 100;      // in pixels
};

#endif
