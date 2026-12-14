#pragma once
#include <algorithm>
#include <atomic>
#include <thread>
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
  return (1.0 - t) * Color(1.0, 1.0, 1.0) + t * Color(0.25, 0.50, 0.95);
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

  // Work is handed out in 32x32 tiles through an atomic counter. Tiles
  // keep each thread writing to its own patch of the image (no locks, no
  // false sharing worth worrying about), and the atomic queue balances
  // load automatically: sky tiles finish fast, glass tiles take longer,
  // and no thread sits idle while another grinds.
  const int tile = 32;
  const int tiles_x = (config.width + tile - 1) / tile;
  const int tiles_y = (config.height + tile - 1) / tile;
  const size_t tile_count = static_cast<size_t>(tiles_x) * tiles_y;

  int thread_count = config.threads;
  if (thread_count <= 0) {
    unsigned hw = std::thread::hardware_concurrency();
    thread_count = hw == 0 ? 1 : static_cast<int>(hw);
  }
  thread_count = std::max(1, std::min(thread_count,
                                      static_cast<int>(tile_count)));
  result.threads_used = thread_count;

  std::atomic<size_t> next_tile{0};
  std::vector<uint64_t> rays_per_thread(static_cast<size_t>(thread_count), 0);

  auto worker = [&](int thread_index) {
    uint64_t ray_counter = 0;
    while (true) {
      size_t tile_index = next_tile.fetch_add(1);
      if (tile_index >= tile_count) break;
      int tile_x = static_cast<int>(tile_index % tiles_x);
      int tile_y = static_cast<int>(tile_index / tiles_x);
      int x_begin = tile_x * tile;
      int y_begin = tile_y * tile;
      int x_end = std::min(x_begin + tile, config.width);
      int y_end = std::min(y_begin + tile, config.height);

      for (int row = y_begin; row < y_end; ++row) {
        int y = config.height - 1 - row;  // image rows are top-first
        for (int x = x_begin; x < x_end; ++x) {
          Color pixel(0, 0, 0);
          for (int s = 0; s < config.samples_per_pixel; ++s) {
            // Per-sample seeded RNG: the jittered position inside the
            // pixel is the antialiasing, and because the seed depends
            // only on (x, y, sample), the image is bit-identical for
            // any thread count.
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
    }
    rays_per_thread[static_cast<size_t>(thread_index)] = ray_counter;
  };

  if (thread_count == 1) {
    worker(0);
  } else {
    std::vector<std::thread> pool;
    pool.reserve(static_cast<size_t>(thread_count));
    for (int i = 0; i < thread_count; ++i) pool.emplace_back(worker, i);
    for (auto& t : pool) t.join();
  }

  auto end = std::chrono::steady_clock::now();
  result.seconds = std::chrono::duration<double>(end - start).count();
  result.rays_traced = 0;
  for (uint64_t n : rays_per_thread) result.rays_traced += n;
  return result;
}

}  // namespace rayforge
