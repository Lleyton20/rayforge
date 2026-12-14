#pragma once
#include <algorithm>
#include <memory>
#include <vector>

#include "rayforge/hittable.hpp"

namespace rayforge {

// Bounding Volume Hierarchy: a binary tree of nested bounding boxes.
// A ray first tests a node's box (cheap slab test); only if it passes
// does it descend. That turns per-ray cost from O(n) objects into
// roughly O(log n) box tests, which is what makes the 480-sphere field
// scene render in seconds instead of minutes.
//
// Build strategy: split objects at the median along the longest axis of
// their centroids' bounding box. Median split keeps the tree balanced by
// construction; the longest axis keeps sibling boxes compact.
class BVHNode : public Hittable {
 public:
  explicit BVHNode(std::vector<std::shared_ptr<Hittable>> objects)
      : BVHNode(objects, 0, objects.size()) {}

  BVHNode(std::vector<std::shared_ptr<Hittable>>& objects, size_t start,
          size_t end) {
    // Bounding box of centroids decides the split axis.
    AABB centroid_box = centroid(objects[start]);
    for (size_t i = start + 1; i < end; ++i)
      centroid_box = surrounding_box(centroid_box, centroid(objects[i]));
    Vec3 extent = centroid_box.maximum - centroid_box.minimum;
    int axis = 0;
    if (extent.y() > extent.x()) axis = 1;
    if (extent.z() > extent[axis]) axis = 2;

    size_t span = end - start;
    if (span == 1) {
      left_ = right_ = objects[start];
    } else if (span == 2) {
      left_ = objects[start];
      right_ = objects[start + 1];
    } else {
      std::sort(objects.begin() + static_cast<long>(start),
                objects.begin() + static_cast<long>(end),
                [axis](const std::shared_ptr<Hittable>& a,
                       const std::shared_ptr<Hittable>& b) {
                  return a->bounding_box().center()[axis] <
                         b->bounding_box().center()[axis];
                });
      size_t mid = start + span / 2;
      left_ = std::make_shared<BVHNode>(objects, start, mid);
      right_ = std::make_shared<BVHNode>(objects, mid, end);
    }
    box_ = surrounding_box(left_->bounding_box(), right_->bounding_box());
  }

  bool hit(const Ray& ray, double t_min, double t_max,
           HitRecord& rec) const override {
    if (!box_.hit(ray, t_min, t_max)) return false;
    bool hit_left = left_->hit(ray, t_min, t_max, rec);
    // Narrow the interval so the right subtree only wins if it is closer.
    bool hit_right =
        right_->hit(ray, t_min, hit_left ? rec.t : t_max, rec);
    return hit_left || hit_right;
  }

  AABB bounding_box() const override { return box_; }

 private:
  static AABB centroid(const std::shared_ptr<Hittable>& object) {
    Point3 c = object->bounding_box().center();
    return AABB(c, c);
  }

  std::shared_ptr<Hittable> left_;
  std::shared_ptr<Hittable> right_;
  AABB box_;
};

}  // namespace rayforge
