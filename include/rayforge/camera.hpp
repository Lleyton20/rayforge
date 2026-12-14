#pragma once
#include <cmath>

#include "rayforge/ray.hpp"

namespace rayforge {

// Thin-lens camera. Rays start from a random point on a disk of radius
// aperture/2 and pass through the focal plane, which produces real depth
// of field: objects at focus_dist are sharp, nearer/farther ones blur.
// Aperture 0 collapses to a pinhole camera.
class Camera {
 public:
  Camera(Point3 lookfrom, Point3 lookat, Vec3 vup, double vfov_deg,
         double aspect_ratio, double aperture, double focus_dist)
      : origin_(lookfrom), lens_radius_(aperture / 2.0) {
    double theta = vfov_deg * 3.1415926535897932385 / 180.0;
    double h = std::tan(theta / 2.0);
    double viewport_height = 2.0 * h;
    double viewport_width = aspect_ratio * viewport_height;

    w_ = unit_vector(lookfrom - lookat);       // backward
    u_ = unit_vector(cross(vup, w_));          // right
    v_ = cross(w_, u_);                        // up

    horizontal_ = focus_dist * viewport_width * u_;
    vertical_ = focus_dist * viewport_height * v_;
    lower_left_ = origin_ - horizontal_ / 2.0 - vertical_ / 2.0 -
                  focus_dist * w_;
  }

  // s, t in [0,1] across the image plane.
  Ray get_ray(double s, double t, Rng& rng) const {
    Vec3 rd = lens_radius_ * random_in_unit_disk(rng);
    Vec3 offset = u_ * rd.x() + v_ * rd.y();
    return Ray(origin_ + offset,
               lower_left_ + s * horizontal_ + t * vertical_ - origin_ -
                   offset);
  }

 private:
  Point3 origin_;
  Point3 lower_left_;
  Vec3 horizontal_;
  Vec3 vertical_;
  Vec3 u_, v_, w_;
  double lens_radius_;
};

}  // namespace rayforge
