#ifndef CAMERA_H
#define CAMERA_H

#include "hittable.h"
#include "material.h"
#include "thread_pool.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <optional>
#include <thread>
#include <vector>

// how rows get split between threads
enum class schedule { static_rows, interleaved, dynamic_rows, tiles, pool };

class camera {
public:
    double aspect_ratio = 1.0;  // width / height
    int image_width = 100;      // in pixels
    int samples_per_pixel = 10; // random rays averaged per pixel
    int max_depth = 10;         // max bounces per ray

    double vfov = 90;           // vertical field of view, in degrees
    point3 lookfrom = point3(0, 0, 0);   // where the camera is
    point3 lookat = point3(0, 0, -1);    // what it's pointed at
    vec3 vup = vec3(0, 1, 0);            // which way is roughly "up"

    // what rays that hit nothing see. unset = the sky gradient; a scene lit by
    // its own lamps wants black
    std::optional<color> background;

    // shapes to aim extra rays at (the lamps). null = plain path tracing: every bounce
    // goes in a random direction and only finds a small lamp by luck
    shared_ptr<hittable> lights;

    double defocus_angle = 0;   // how wide the cone of rays through each pixel is (0 = pinhole, no blur)
    double focus_dist = 10;     // distance to the plane that's perfectly sharp

    int threads = 0;            // worker threads, 0 = one per core
    schedule mode = schedule::tiles;    // fastest in bench/results.csv
    int tile_size = 16;         // tile width/height in pixels, for schedule::tiles

    void render(const hittable& world) {
        initialize();
        auto start = std::chrono::steady_clock::now();

        // compute every pixel into memory first, write the file at the end.
        // this way the order pixels get computed in doesn't have to match the file order
        image_.assign(image_width * image_height_, color(0, 0, 0));

        int n = thread_count();
        pixels_done_ = 0;
        next_row_ = 0;
        next_tile_ = 0;
        if (mode == schedule::pool) {
            // one job per row, handed out by the pool's queue
            thread_pool pool(n);
            for (int j = 0; j < image_height_; ++j)
                pool.submit([this, j, &world] { render_row(j, world); });
            show_progress();
            pool.wait();
        } else {
            std::vector<std::thread> workers;
            for (int t = 0; t < n; ++t)
                workers.emplace_back([this, t, n, &world] { render_worker(t, n, world); });

            show_progress();
            for (std::thread& w : workers)
                w.join();   // wait for every thread to finish before using the image
        }

        std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
        std::clog << "\rDone in " << elapsed.count() << " s.          \n";

        write_image(std::cout);
    }

    // PPM header, then every pixel in row order
    void write_image(std::ostream& out) const {
        out << "P3\n" << image_width << ' ' << image_height_ << "\n255\n";
        for (const color& pixel : image_)
            write_color(out, pixel);
    }

private:
    int image_height_;
    point3 eye_;            // camera position
    point3 first_pixel_;    // centre of pixel (0, 0)
    vec3 du_, dv_;          // step to the next pixel right / down
    double pixel_samples_scale_;  // 1 / samples_per_pixel
    vec3 u_, v_, w_;        // camera axes: right, up, backward
    vec3 disk_u_, disk_v_;  // lens disk radius along u and v
    std::vector<color> image_;  // framebuffer, row by row
    std::atomic<int> pixels_done_{0};  // shared by all threads, for the progress line
    std::atomic<int> next_row_{0};   // next row nobody has claimed yet (dynamic schedule)
    std::atomic<int> next_tile_{0};  // same idea for tiles

    // work out everything that depends on the public settings
    void initialize() {
        image_height_ = int(image_width / aspect_ratio);
        if (image_height_ < 1) image_height_ = 1;

        pixel_samples_scale_ = 1.0 / samples_per_pixel;

        eye_ = lookfrom;

        // viewport = the rectangle in 3D space the image gets projected onto.
        // use the real width/height ratio since height got rounded
        // the viewport sits on the focus plane, so everything there is sharp
        double theta = degrees_to_radians(vfov);
        double h = std::tan(theta / 2);           // half-height at distance 1
        double view_h = 2 * h * focus_dist;
        double view_w = view_h * (double(image_width) / image_height_);

        // camera's own axes. w points backward (camera looks down -w),
        // u is right, v is the camera's true up. cross products keep them perpendicular
        w_ = unit_vector(lookfrom - lookat);
        u_ = unit_vector(cross(vup, w_));
        v_ = cross(w_, u_);

        // edges of the viewport. down is -v because pixel rows go top -> bottom
        vec3 across = view_w * u_;
        vec3 down = view_h * -v_;

        du_ = across / image_width;
        dv_ = down / image_height_;

        // step forward to the viewport, find the top-left corner, then nudge half
        // a pixel in so rays go through pixel centres instead of corners
        point3 top_left = eye_ - focus_dist * w_ - across / 2 - down / 2;
        first_pixel_ = top_left + 0.5 * (du_ + dv_);

        // lens size: the cone of rays with angle defocus_angle, measured at the focus plane
        double disk_radius = focus_dist * std::tan(degrees_to_radians(defocus_angle / 2));
        disk_u_ = disk_radius * u_;
        disk_v_ = disk_radius * v_;
    }

    // the main thread does the printing so workers never touch the console
    void show_progress() {
        int total = image_width * image_height_;
        while (pixels_done_ < total) {
            std::clog << "\rProgress: " << (100 * pixels_done_ / total) << "% " << std::flush;
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    }

    // how many threads to actually start
    int thread_count() const {
        int n = threads > 0 ? threads : int(std::thread::hardware_concurrency());
        return n > 0 ? n : 1;
    }

    // what each thread runs, depending on the schedule
    void render_worker(int t, int n, const hittable& world) {
        switch (mode) {
            case schedule::static_rows: render_static(t, n, world); break;
            case schedule::interleaved: render_interleaved(t, n, world); break;
            case schedule::dynamic_rows: render_dynamic(world); break;
            case schedule::tiles: render_tiles(world); break;
            case schedule::pool: break;   // handled in render()
        }
    }

    // static blocks: thread t of n gets one contiguous chunk of rows
    void render_static(int t, int n, const hittable& world) {
        int first = image_height_ * t / n;
        int last = image_height_ * (t + 1) / n;
        for (int j = first; j < last; ++j)
            render_row(j, world);
    }

    // interleaved: thread t gets rows t, t+n, t+2n, ... so every thread gets
    // a mix of cheap sky rows and expensive rows
    void render_interleaved(int t, int n, const hittable& world) {
        for (int j = t; j < image_height_; j += n)
            render_row(j, world);
    }

    // dynamic: threads grab the next unclaimed row from a shared counter when they're free.
    // fast threads (or threads that got cheap rows) just end up doing more rows
    void render_dynamic(const hittable& world) {
        // fetch_add hands out each number exactly once, even if threads ask at the same time
        for (int j = next_row_.fetch_add(1); j < image_height_; j = next_row_.fetch_add(1))
            render_row(j, world);
    }

    // tiles: like dynamic, but the work pieces are tile_size squares instead of rows.
    // neighbouring pixels hit the same objects, so a square keeps that data in cache
    void render_tiles(const hittable& world) {
        int tiles_x = (image_width + tile_size - 1) / tile_size;   // round up
        int tiles_y = (image_height_ + tile_size - 1) / tile_size;
        int count = tiles_x * tiles_y;

        for (int k = next_tile_.fetch_add(1); k < count; k = next_tile_.fetch_add(1)) {
            int x0 = (k % tiles_x) * tile_size;
            int y0 = (k / tiles_x) * tile_size;
            int x1 = std::min(x0 + tile_size, image_width);    // edge tiles can be smaller
            int y1 = std::min(y0 + tile_size, image_height_);

            for (int j = y0; j < y1; ++j)
                for (int i = x0; i < x1; ++i)
                    image_[j * image_width + i] = render_pixel(i, j, world);
            pixels_done_ += (x1 - x0) * (y1 - y0);
        }
    }

    // fill one row of the framebuffer. each row only touches its own pixels,
    // so different rows can be rendered in any order
    void render_row(int j, const hittable& world) {
        for (int i = 0; i < image_width; ++i)
            image_[j * image_width + i] = render_pixel(i, j, world);
        pixels_done_ += image_width;   // atomic, so threads finishing at the same time don't lose counts
    }

    // average a bunch of random rays through pixel (i, j)
    color render_pixel(int i, int j, const hittable& world) const {
        // restart the random sequence from a seed that depends only on the pixel.
        // then a pixel gets the same random numbers no matter which thread renders it
        // or in what order, so the image is identical for any number of threads
        rng().seed(unsigned(j * image_width + i));

        color pixel_color(0, 0, 0);
        for (int s = 0; s < samples_per_pixel; ++s) {
            ray r = get_ray(i, j);
            if (lights) {
                color c = ray_color_lit(r, max_depth, world);
                // a sample can be nan/inf when a pdf comes out 0 or tiny: drop it
                // instead of letting one bad sample turn the whole pixel black or white
                if (std::isfinite(c.x()) && std::isfinite(c.y()) && std::isfinite(c.z()))
                    pixel_color += c;
            } else {
                pixel_color += ray_color(r, max_depth, world);
            }
        }
        return pixel_samples_scale_ * pixel_color;
    }

    // a ray from a random spot on the lens through a random spot inside pixel (i, j)
    ray get_ray(int i, int j) const {
        vec3 offset = sample_square();
        point3 sample = first_pixel_ + (i + offset.x()) * du_ + (j + offset.y()) * dv_;

        point3 origin = (defocus_angle <= 0) ? eye_ : defocus_disk_sample();
        return ray(origin, sample - origin);
    }

    // random point on the lens disk around the eye
    point3 defocus_disk_sample() const {
        vec3 p = random_in_unit_disk();
        return eye_ + p.x() * disk_u_ + p.y() * disk_v_;
    }

    // random point in the square [-0.5, 0.5] x [-0.5, 0.5]
    vec3 sample_square() const {
        return vec3(random_double() - 0.5, random_double() - 0.5, 0);
    }

    color ray_color(const ray& r, int depth, const hittable& world) const {
        // bounced too many times: assume all the light was absorbed
        if (depth <= 0)
            return color(0, 0, 0);

        hit_record rec;
        // start at 0.001, not 0: a bounced ray can re-hit the surface it just left
        // because of floating point error (shadow acne)
        if (world.hit(r, interval(0.001, infinity), rec)) {
            // lamps add light of their own. everything else emits black
            color emission = rec.mat->emitted(r, rec, rec.u, rec.v, rec.p);

            // let the surface's material decide where the ray goes next
            ray scattered;
            color attenuation;
            if (rec.mat->scatter(r, rec, attenuation, scattered))
                return emission + attenuation * ray_color(scattered, depth - 1, world);
            return emission;   // absorbed
        }

        return miss_color(r);
    }

    // what a ray that hit nothing sees
    color miss_color(const ray& r) const {
        if (background)
            return *background;

        // sky: blend white -> light blue based on how far up the ray points
        vec3 dir = unit_vector(r.direction());
        double a = 0.5 * (dir.y() + 1.0);   // y is in [-1,1], squash to [0,1]
        return (1.0 - a) * color(1.0, 1.0, 1.0) + a * color(0.5, 0.7, 1.0);
    }

    // importance sampled version: half the bounces aim at a lamp, half follow the
    // material. each sample is weighted by (what the material wants) / (what we did),
    // so the average is still right, just much less noisy
    color ray_color_lit(const ray& r, int depth, const hittable& world) const {
        if (depth <= 0)
            return color(0, 0, 0);

        hit_record rec;
        if (!world.hit(r, interval(0.001, infinity), rec))
            return miss_color(r);

        color emission = rec.mat->emitted(r, rec, rec.u, rec.v, rec.p);

        scatter_record srec;
        if (!rec.mat->scatter(r, rec, srec))
            return emission;

        // mirror and glass: one possible direction, nothing to sample
        if (srec.skip_pdf)
            return emission + srec.attenuation * ray_color_lit(srec.skip_pdf_ray, depth - 1, world);

        auto light_pdf = make_shared<hittable_pdf>(*lights, rec.p);
        mixture_pdf mixed(light_pdf, srec.pdf_ptr);

        ray scattered(rec.p, mixed.generate());
        double pdf_value = mixed.value(scattered.direction());
        if (pdf_value <= 0)
            return emission;

        double scattering_pdf = rec.mat->scattering_pdf(r, rec, scattered);
        color sample = ray_color_lit(scattered, depth - 1, world);
        return emission + (srec.attenuation * scattering_pdf / pdf_value) * sample;
    }
};

#endif
