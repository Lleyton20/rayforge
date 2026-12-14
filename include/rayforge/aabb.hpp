#pragma once
#include <algorithm>
#include <limits>

#include "rayforge/ray.hpp"

namespace rayforge {

// Axis-aligned bounding box: the cheap "does this ray even come near this
// group of objects?" test that makes the BVH fast.
class AABB {
 public:
  Point3 minimum;
  Point3 maximum;

  AABB() = default;
  AABB(const Point3& a, const Point3& b) : minimum(a), maximum(b) {
    // Pad degenerate (flat) boxes so slab tests stay well behaved.
    for (int i = 0; i < 3; ++i) {
      if (maximum[i] - minimum[i] < 1e-4) {
        minimum[i] -= 5e-5;
        maximum[i] += 5e-5;
      }
    }
  }

  Point3 center() const { return 0.5 * (minimum + maximum); }

  // Slab method: intersect the ray with each axis slab in turn, keeping
  // the surviving t-interval. Empty interval -> miss.
  bool hit(const Ray& ray, double t_min, double t_max) const {
    for (int axis = 0; axis < 3; ++axis) {
      double inv_d = 1.0 / ray.direction()[axis];
      double t0 = (minimum[axis] - ray.origin()[axis]) * inv_d;
      double t1 = (maximum[axis] - ray.origin()[axis]) * inv_d;
      if (inv_d < 0.0) std::swap(t0, t1);
      t_min = t0 > t_min ? t0 : t_min;
      t_max = t1 < t_max ? t1 : t_max;
      if (t_max <= t_min) return false;
    }
    return true;
  }
};

inline AABB surrounding_box(const AABB& a, const AABB& b) {
  Point3 small(std::fmin(a.minimum.x(), b.minimum.x()),
               std::fmin(a.minimum.y(), b.minimum.y()),
               std::fmin(a.minimum.z(), b.minimum.z()));
  Point3 big(std::fmax(a.maximum.x(), b.maximum.x()),
             std::fmax(a.maximum.y(), b.maximum.y()),
             std::fmax(a.maximum.z(), b.maximum.z()));
  return AABB(small, big);
}

}  // namespace rayforge
