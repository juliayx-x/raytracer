#ifndef IMAGE_H
#define IMAGE_H

#include "rtweekend.h"

#include <cctype>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

// a tiny ppm reader (P3 ascii and P6 binary, maxval up to 255), so textures
// need no outside library like stb_image. pixels are stored as rgb bytes
class rtw_image {
public:
    rtw_image() {}
    rtw_image(const std::string& filename) { load(filename); }

    bool load(const std::string& filename) {
        std::ifstream in(filename, std::ios::binary);
        if (!in) return false;

        std::string magic;
        int w, h, maxval;
        if (!(in >> magic) || (magic != "P3" && magic != "P6")) return false;
        if (!read_int(in, w) || !read_int(in, h) || !read_int(in, maxval)) return false;
        if (w <= 0 || h <= 0 || maxval <= 0 || maxval > 255) return false;

        std::vector<unsigned char> data(size_t(w) * h * 3);
        if (magic == "P6") {
            in.get();   // the single whitespace after maxval
            in.read(reinterpret_cast<char*>(data.data()), data.size());
            if (size_t(in.gcount()) != data.size()) return false;
        } else {
            for (auto& b : data) {
                int v;
                if (!read_int(in, v)) return false;
                b = (unsigned char)v;
            }
        }

        // rescale to 0..255 if the file used a smaller maxval
        if (maxval != 255)
            for (auto& b : data) b = (unsigned char)(b * 255 / maxval);

        width_ = w;
        height_ = h;
        data_ = std::move(data);
        return true;
    }

    bool loaded() const { return !data_.empty(); }
    int width() const { return width_; }
    int height() const { return height_; }

    // rgb of one pixel, 3 bytes. x and y are clamped to the image
    const unsigned char* pixel_data(int x, int y) const {
        x = x < 0 ? 0 : (x >= width_ ? width_ - 1 : x);
        y = y < 0 ? 0 : (y >= height_ ? height_ - 1 : y);
        return &data_[(size_t(y) * width_ + x) * 3];
    }

private:
    int width_ = 0, height_ = 0;
    std::vector<unsigned char> data_;

    // reads the next integer, skipping whitespace and # comments
    static bool read_int(std::istream& in, int& out) {
        int c = in.peek();
        while (c != EOF && (std::isspace(c) || c == '#')) {
            if (c == '#') in.ignore(100000, '\n');
            else in.get();
            c = in.peek();
        }
        return bool(in >> out);
    }
};

#endif
