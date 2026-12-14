#pragma once
#include "rayforge/vec3.hpp"

namespace rayforge {

// A ray is P(t) = origin + t * direction. Direction is not required to be
// unit length; intersection code accounts for that.
class Ray {
 public:
  Ray() = default;
  Ray(const Point3& origin, const Vec3& direction)
      : origin_(origin), direction_(direction) {}

  const Point3& origin() const { return origin_; }
  const Vec3& direction() const { return direction_; }
  Point3 at(double t) const { return origin_ + t * direction_; }

 private:
  Point3 origin_;
  Vec3 direction_;
};

}  // namespace rayforge
