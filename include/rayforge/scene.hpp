#pragma once
#include <memory>
#include <vector>

#include "rayforge/bvh.hpp"
#include "rayforge/geometry.hpp"
#include "rayforge/material.hpp"

namespace rayforge {

struct Scene {
  std::shared_ptr<Hittable> world;
  Point3 lookfrom;
  Point3 lookat;
  double vfov_deg = 40.0;
  double aperture = 0.1;
  double focus_dist = 10.0;
};

inline std::shared_ptr<Material> diffuse(double r, double g, double b) {
  return std::make_shared<Lambertian>(Color(r, g, b));
}
inline std::shared_ptr<Material> metal(double r, double g, double b,
                                       double fuzz) {
  return std::make_shared<Metal>(Color(r, g, b), fuzz);
}
inline std::shared_ptr<Material> glass(double ir = 1.5) {
  return std::make_shared<Dielectric>(ir);
}
inline std::shared_ptr<Hittable> ground_plane() {
  auto checker = std::make_shared<Checker>(
      0.55, Color(0.85, 0.86, 0.88), Color(0.32, 0.36, 0.42));
  return std::make_shared<Plane>(Point3(0, 0, 0), Vec3(0, 1, 0), checker);
}

// Hero scene: one sphere of each material family up front, smaller accent
// spheres in front, a row behind for reflections to play with.
inline Scene make_showcase_scene() {
  std::vector<std::shared_ptr<Hittable>> spheres;
  auto add = [&](Point3 c, double r, std::shared_ptr<Material> m) {
    spheres.push_back(std::make_shared<Sphere>(c, r, m));
  };

  add(Point3(0.0, 1.0, 0.0), 1.0, glass(1.5));                 // center glass
  add(Point3(-2.3, 1.0, -0.4), 1.0, diffuse(0.10, 0.45, 0.55));  // teal matte
  add(Point3(2.3, 1.0, -0.4), 1.0, metal(0.85, 0.65, 0.25, 0.05));  // gold
  add(Point3(-0.95, 0.35, 1.7), 0.35, metal(0.90, 0.90, 0.92, 0.0));
  add(Point3(1.05, 0.30, 1.8), 0.30, diffuse(0.80, 0.25, 0.20));
  add(Point3(0.05, 0.25, 2.15), 0.25, glass(1.5));
  add(Point3(-3.6, 0.6, -2.2), 0.6, diffuse(0.55, 0.30, 0.65));
  add(Point3(-1.4, 0.5, -2.8), 0.5, metal(0.70, 0.75, 0.80, 0.25));
  add(Point3(1.5, 0.55, -2.7), 0.55, diffuse(0.25, 0.60, 0.30));
  add(Point3(3.7, 0.65, -2.3), 0.65, glass(1.5));
  add(Point3(0.2, 0.45, -3.4), 0.45, metal(0.80, 0.45, 0.30, 0.1));

  auto world = std::make_shared<HittableList>();
  world->add(ground_plane());
  world->add(std::make_shared<BVHNode>(spheres));

  Scene scene;
  scene.world = world;
  scene.lookfrom = Point3(0.0, 2.1, 7.6);
  scene.lookat = Point3(0.0, 0.9, 0.0);
  scene.vfov_deg = 38.0;
  scene.aperture = 0.12;
  scene.focus_dist = 7.7;
  return scene;
}

// A field of ~480 randomly placed small spheres (seeded, so the layout is
// identical every run) with three large spheres behind them. This is the
// scene that makes the BVH earn its keep.
inline Scene make_field_scene(uint64_t seed = 42) {
  Rng rng(seed);
  std::vector<std::shared_ptr<Hittable>> spheres;
  auto add = [&](Point3 c, double r, std::shared_ptr<Material> m) {
    spheres.push_back(std::make_shared<Sphere>(c, r, m));
  };

  for (int a = -11; a < 11; ++a) {
    for (int b = -11; b < 11; ++b) {
      double choose = rng.uniform();
      Point3 center(a + 0.9 * rng.uniform(), 0.2, b + 0.9 * rng.uniform());
      if ((center - Point3(4, 0.2, 0)).length() <= 0.9) continue;
      if (choose < 0.8) {
        Color albedo = random_color(rng) * random_color(rng);
        add(center, 0.2, std::make_shared<Lambertian>(albedo));
      } else if (choose < 0.95) {
        Color albedo = random_color(rng, 0.5, 1.0);
        add(center, 0.2,
            std::make_shared<Metal>(albedo, rng.range(0.0, 0.5)));
      } else {
        add(center, 0.2, glass(1.5));
      }
    }
  }
  add(Point3(0, 1, 0), 1.0, glass(1.5));
  add(Point3(-4, 1, 0), 1.0, diffuse(0.4, 0.2, 0.1));
  add(Point3(4, 1, 0), 1.0, metal(0.7, 0.6, 0.5, 0.0));

  auto world = std::make_shared<HittableList>();
  world->add(ground_plane());
  world->add(std::make_shared<BVHNode>(spheres));

  Scene scene;
  scene.world = world;
  scene.lookfrom = Point3(13, 2, 3);
  scene.lookat = Point3(0, 0, 0);
  scene.vfov_deg = 20.0;
  scene.aperture = 0.1;
  scene.focus_dist = 10.0;
  return scene;
}

}  // namespace rayforge
