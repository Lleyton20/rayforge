#pragma once
#include <memory>
#include <vector>

#include "rayforge/aabb.hpp"
#include "rayforge/ray.hpp"

namespace rayforge {

class Material;

struct HitRecord {
  Point3 p;
  Vec3 normal;
  std::shared_ptr<Material> material;
  double t = 0.0;
  bool front_face = false;

  // Store the normal pointing against the incoming ray, and remember
  // whether we hit the outside (front) or inside (back) of the surface.
  // Dielectrics need this to pick the right refraction ratio.
  void set_face_normal(const Ray& ray, const Vec3& outward_normal) {
    front_face = dot(ray.direction(), outward_normal) < 0.0;
    normal = front_face ? outward_normal : -outward_normal;
  }
};

class Hittable {
 public:
  virtual ~Hittable() = default;
  virtual bool hit(const Ray& ray, double t_min, double t_max,
                   HitRecord& rec) const = 0;
  virtual AABB bounding_box() const = 0;
};

// Linear list of objects: keeps the closest hit. Correct but O(n) per ray,
// so scenes use it only for the top level (BVH + ground plane). It is also
// the brute-force reference the BVH is tested against.
class HittableList : public Hittable {
 public:
  std::vector<std::shared_ptr<Hittable>> objects;

  void add(std::shared_ptr<Hittable> object) { objects.push_back(object); }
  void clear() { objects.clear(); }

  bool hit(const Ray& ray, double t_min, double t_max,
           HitRecord& rec) const override {
    HitRecord temp;
    bool hit_anything = false;
    double closest_so_far = t_max;
    for (const auto& object : objects) {
      if (object->hit(ray, t_min, closest_so_far, temp)) {
        hit_anything = true;
        closest_so_far = temp.t;
        rec = temp;
      }
    }
    return hit_anything;
  }

  AABB bounding_box() const override {
    if (objects.empty()) return AABB(Point3(0, 0, 0), Point3(0, 0, 0));
    AABB box = objects.front()->bounding_box();
    for (size_t i = 1; i < objects.size(); ++i)
      box = surrounding_box(box, objects[i]->bounding_box());
    return box;
  }
};

}  // namespace rayforge
