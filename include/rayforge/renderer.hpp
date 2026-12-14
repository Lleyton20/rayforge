#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#include "rayforge/camera.hpp"
#include "rayforge/scene.hpp"

namespace rayforge {

struct RenderConfig {
  int width = 960;
  int height = 540;
  int samples_per_pixel = 64;
  int max_depth = 12;
  int threads = 0;  // 0 = hardware concurrency
  uint64_t seed = 42;
};

struct RenderResult {
  int width = 0;
  int height = 0;
  std::vector<unsigned char> rgb;  // row-major, top row first, 3 bytes/px
  uint64_t rays_traced = 0;
  double seconds = 0.0;
  int threads_used = 1;
};

// Recursive path tracing: follow the ray, and when it hits something,
// follow one scattered ray and multiply by the surface color. A ray that
// escapes to the sky picks up the sky gradient -- that gradient is the
// scene's only light source.
inline Color ray_color(const Ray& ray, const Hittable& world, int depth,
                       Rng& rng, uint64_t& ray_counter) {
  ++ray_counter;
  if (depth <= 0) return Color(0, 0, 0);

  HitRecord rec;
  if (world.hit(ray, 0.001, std::numeric_limits<double>::infinity(), rec)) {
    Ray scattered;
    Color attenuation;
    if (rec.material->scatter(ray, rec, rng, attenuation, scattered)) {
      return attenuation *
             ray_color(scattered, world, depth - 1, rng, ray_counter);
    }
    return Color(0, 0, 0);
  }

  Vec3 unit_direction = unit_vector(ray.direction());
  double t = 0.5 * (unit_direction.y() + 1.0);
  return (1.0 - t) * Color(1.0, 1.0, 1.0) + t * Color(0.45, 0.65, 1.0);
}

inline unsigned char to_byte(double linear) {
  // Gamma correction (gamma 2): displays expect roughly sqrt of the
  // linear-light value the tracer computes.
  double gamma_corrected = std::sqrt(std::max(0.0, linear));
  double clamped = std::min(0.999, std::max(0.0, gamma_corrected));
  return static_cast<unsigned char>(256.0 * clamped);
}

inline RenderResult render(const Scene& scene, const RenderConfig& config) {
  auto start = std::chrono::steady_clock::now();

  double aspect = static_cast<double>(config.width) / config.height;
  Camera camera(scene.lookfrom, scene.lookat, Vec3(0, 1, 0), scene.vfov_deg,
                aspect, scene.aperture, scene.focus_dist);

  RenderResult result;
  result.width = config.width;
  result.height = config.height;
  result.rgb.assign(static_cast<size_t>(config.width) * config.height * 3, 0);
  result.threads_used = 1;

  uint64_t ray_counter = 0;
  for (int row = 0; row < config.height; ++row) {
    int y = config.height - 1 - row;  // image rows are top-first
    for (int x = 0; x < config.width; ++x) {
      Color pixel(0, 0, 0);
      for (int s = 0; s < config.samples_per_pixel; ++s) {
        // Per-sample seeded RNG: jittered position inside the pixel is
        // the antialiasing; the seed makes it reproducible.
        Rng rng(hash_seed(config.seed, static_cast<uint64_t>(x),
                          static_cast<uint64_t>(y),
                          static_cast<uint64_t>(s)));
        double u = (x + rng.uniform()) / std::max(1, config.width - 1);
        double v = (y + rng.uniform()) / std::max(1, config.height - 1);
        pixel += ray_color(camera.get_ray(u, v, rng), *scene.world,
                           config.max_depth, rng, ray_counter);
      }
      pixel /= static_cast<double>(config.samples_per_pixel);
      size_t idx = (static_cast<size_t>(row) * config.width + x) * 3;
      result.rgb[idx] = to_byte(pixel.x());
      result.rgb[idx + 1] = to_byte(pixel.y());
      result.rgb[idx + 2] = to_byte(pixel.z());
    }
  }

  auto end = std::chrono::steady_clock::now();
  result.seconds = std::chrono::duration<double>(end - start).count();
  result.rays_traced = ray_counter;
  return result;
}

}  // namespace rayforge
