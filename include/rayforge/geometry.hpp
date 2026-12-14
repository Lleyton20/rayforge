#pragma once
#include <cmath>
#include <memory>

#include "rayforge/hittable.hpp"

namespace rayforge {

class Sphere : public Hittable {
 public:
  Sphere(const Point3& center, double radius,
         std::shared_ptr<Material> material)
      : center_(center), radius_(radius), material_(material) {}

  bool hit(const Ray& ray, double t_min, double t_max,
           HitRecord& rec) const override {
    // Solve |P(t) - C|^2 = r^2, a quadratic in t. Using half_b keeps the
    // arithmetic tidy: discriminant = half_b^2 - a*c.
    Vec3 oc = ray.origin() - center_;
    double a = ray.direction().length_squared();
    double half_b = dot(oc, ray.direction());
    double c = oc.length_squared() - radius_ * radius_;
    double discriminant = half_b * half_b - a * c;
    if (discriminant < 0.0) return false;
    double sqrtd = std::sqrt(discriminant);

    // Nearest root inside the accepted interval.
    double root = (-half_b - sqrtd) / a;
    if (root < t_min || root > t_max) {
      root = (-half_b + sqrtd) / a;
      if (root < t_min || root > t_max) return false;
    }

    rec.t = root;
    rec.p = ray.at(rec.t);
    Vec3 outward_normal = (rec.p - center_) / radius_;
    rec.set_face_normal(ray, outward_normal);
    rec.material = material_;
    return true;
  }

  AABB bounding_box() const override {
    Vec3 r(radius_, radius_, radius_);
    return AABB(center_ - r, center_ + r);
  }

 private:
  Point3 center_;
  double radius_;
  std::shared_ptr<Material> material_;
};

// Infinite plane through `point` with unit `normal`. Kept outside the BVH
// in scenes (an infinite box would defeat the acceleration structure).
class Plane : public Hittable {
 public:
  Plane(const Point3& point, const Vec3& normal,
        std::shared_ptr<Material> material)
      : point_(point), normal_(unit_vector(normal)), material_(material) {}

  bool hit(const Ray& ray, double t_min, double t_max,
           HitRecord& rec) const override {
    double denom = dot(ray.direction(), normal_);
    if (std::fabs(denom) < 1e-12) return false;  // parallel: never hits
    double t = dot(point_ - ray.origin(), normal_) / denom;
    if (t < t_min || t > t_max) return false;
    rec.t = t;
    rec.p = ray.at(t);
    rec.set_face_normal(ray, normal_);
    rec.material = material_;
    return true;
  }

  AABB bounding_box() const override {
    Vec3 extent(1000, 1000, 1000);
    return AABB(point_ - extent, point_ + extent);
  }

 private:
  Point3 point_;
  Vec3 normal_;
  std::shared_ptr<Material> material_;
};

}  // namespace rayforge
