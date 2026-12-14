// Hand-rolled test harness, zero dependencies. Every CHECK is counted;
// the process exits nonzero if any check fails, so CI catches regressions.
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <vector>

#include "rayforge/bvh.hpp"
#include "rayforge/camera.hpp"
#include "rayforge/geometry.hpp"
#include "rayforge/image.hpp"
#include "rayforge/material.hpp"
#include "rayforge/renderer.hpp"

using namespace rayforge;

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(cond)                                                     \
  do {                                                                  \
    ++g_checks;                                                         \
    if (!(cond)) {                                                      \
      ++g_failures;                                                     \
      std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond \
                << "\n";                                                \
    }                                                                   \
  } while (0)

static bool near(double a, double b, double eps = 1e-9) {
  return std::fabs(a - b) <= eps;
}
static bool vec_near(const Vec3& a, const Vec3& b, double eps = 1e-9) {
  return near(a.x(), b.x(), eps) && near(a.y(), b.y(), eps) &&
         near(a.z(), b.z(), eps);
}

static void test_vec_math() {
  Vec3 a(1, 2, 3), b(4, -5, 6);
  CHECK(vec_near(a + b, Vec3(5, -3, 9)));
  CHECK(vec_near(a - b, Vec3(-3, 7, -3)));
  CHECK(vec_near(a * b, Vec3(4, -10, 18)));
  CHECK(vec_near(2.0 * a, Vec3(2, 4, 6)));
  CHECK(vec_near(a / 2.0, Vec3(0.5, 1, 1.5)));
  CHECK(near(dot(a, b), 4 - 10 + 18));
  CHECK(vec_near(cross(Vec3(1, 0, 0), Vec3(0, 1, 0)), Vec3(0, 0, 1)));
  CHECK(vec_near(cross(Vec3(0, 1, 0), Vec3(1, 0, 0)), Vec3(0, 0, -1)));
  CHECK(near(Vec3(3, 4, 0).length(), 5.0));
  CHECK(near(unit_vector(Vec3(0, 3, 4)).length(), 1.0));
  CHECK(vec_near(unit_vector(Vec3(0, 3, 4)), Vec3(0, 0.6, 0.8)));
  CHECK(Vec3(0, 0, 0).near_zero());
  CHECK(!Vec3(0.1, 0, 0).near_zero());
  // Reflection: 45-degree incidence mirrors about the normal.
  CHECK(vec_near(reflect(unit_vector(Vec3(1, -1, 0)), Vec3(0, 1, 0)),
                 unit_vector(Vec3(1, 1, 0))));
  // Head-on reflection reverses the ray.
  CHECK(vec_near(reflect(Vec3(0, -1, 0), Vec3(0, 1, 0)), Vec3(0, 1, 0)));
}

static void test_rng() {
  Rng a(42), b(42), c(43);
  bool same = true, different = false, in_range = true;
  for (int i = 0; i < 10000; ++i) {
    double x = a.uniform(), y = b.uniform(), z = c.uniform();
    if (x != y) same = false;
    if (x != z) different = true;
    if (x < 0.0 || x >= 1.0) in_range = false;
  }
  CHECK(same);        // deterministic for a given seed
  CHECK(different);   // different seed, different stream
  CHECK(in_range);
  Rng d(7);
  bool range_ok = true;
  for (int i = 0; i < 10000; ++i) {
    double v = d.range(-2.0, 3.0);
    if (v < -2.0 || v >= 3.0) range_ok = false;
  }
  CHECK(range_ok);
  // Per-sample seeds differ across pixels and samples.
  CHECK(hash_seed(42, 1, 2, 0) != hash_seed(42, 1, 2, 1));
  CHECK(hash_seed(42, 1, 2, 0) != hash_seed(42, 2, 2, 0));
  CHECK(hash_seed(42, 1, 2, 0) == hash_seed(42, 1, 2, 0));
}

static void test_sphere_intersection() {
  auto mat = std::make_shared<Lambertian>(Color(1, 0, 0));
  Sphere sphere(Point3(0, 0, -5), 1.0, mat);
  HitRecord rec;
  // Straight-on hit: nearest surface at t=4, normal facing the ray.
  CHECK(sphere.hit(Ray(Point3(0, 0, 0), Vec3(0, 0, -1)), 0.001, 1e9, rec));
  CHECK(near(rec.t, 4.0));
  CHECK(vec_near(rec.p, Point3(0, 0, -4)));
  CHECK(vec_near(rec.normal, Vec3(0, 0, 1)));
  CHECK(rec.front_face);
  // Miss: ray passes 2 units to the side.
  CHECK(!sphere.hit(Ray(Point3(2, 0, 0), Vec3(0, 0, -1)), 0.001, 1e9, rec));
  // Behind the ray origin.
  CHECK(!sphere.hit(Ray(Point3(0, 0, 0), Vec3(0, 0, 1)), 0.001, 1e9, rec));
  // From inside: hits the far wall, back face, normal flipped.
  CHECK(sphere.hit(Ray(Point3(0, 0, -5), Vec3(0, 0, -1)), 0.001, 1e9, rec));
  CHECK(near(rec.t, 1.0));
  CHECK(!rec.front_face);
  CHECK(vec_near(rec.normal, Vec3(0, 0, 1)));
  // t interval is respected.
  CHECK(!sphere.hit(Ray(Point3(0, 0, 0), Vec3(0, 0, -1)), 0.001, 3.0, rec));
  CHECK(!sphere.hit(Ray(Point3(0, 0, 0), Vec3(0, 0, -1)), 6.5, 1e9, rec));
  // Non-unit direction still gives the right point.
  CHECK(sphere.hit(Ray(Point3(0, 0, 0), Vec3(0, 0, -2)), 0.001, 1e9, rec));
  CHECK(near(rec.t, 2.0));
  CHECK(vec_near(rec.p, Point3(0, 0, -4)));
}

static void test_plane_intersection() {
  auto mat = std::make_shared<Lambertian>(Color(0, 1, 0));
  Plane ground(Point3(0, 0, 0), Vec3(0, 1, 0), mat);
  HitRecord rec;
  CHECK(ground.hit(Ray(Point3(0, 5, 0), Vec3(0, -1, 0)), 0.001, 1e9, rec));
  CHECK(near(rec.t, 5.0));
  CHECK(vec_near(rec.p, Point3(0, 0, 0)));
  CHECK(rec.front_face);
  // Parallel ray never hits.
  CHECK(!ground.hit(Ray(Point3(0, 5, 0), Vec3(1, 0, 0)), 0.001, 1e9, rec));
  // Ray pointing away.
  CHECK(!ground.hit(Ray(Point3(0, 5, 0), Vec3(0, 1, 0)), 0.001, 1e9, rec));
  // From below: back face.
  CHECK(ground.hit(Ray(Point3(0, -5, 0), Vec3(0, 1, 0)), 0.001, 1e9, rec));
  CHECK(!rec.front_face);
  CHECK(vec_near(rec.normal, Vec3(0, -1, 0)));
}

static void test_refraction_and_fresnel() {
  // Head-on refraction passes straight through.
  Vec3 straight = refract(Vec3(0, -1, 0), Vec3(0, 1, 0), 1.0 / 1.5);
  CHECK(vec_near(straight, Vec3(0, -1, 0), 1e-12));
  // Snell's law: sin(theta_transmitted) = eta * sin(theta_incident).
  double theta_i = 0.6;  // radians from the normal
  Vec3 incident(std::sin(theta_i), -std::cos(theta_i), 0);
  Vec3 transmitted = refract(incident, Vec3(0, 1, 0), 1.0 / 1.5);
  CHECK(near(transmitted.length(), 1.0, 1e-12));
  CHECK(near(std::fabs(transmitted.x()),
             std::sin(theta_i) / 1.5, 1e-12));
  CHECK(transmitted.y() < 0.0);  // keeps travelling downward
  // Entering a denser medium bends toward the normal.
  CHECK(std::fabs(transmitted.x()) < std::fabs(incident.x()));
  // Leaving glass for air bends away from the normal.
  Vec3 exiting = refract(incident, Vec3(0, 1, 0), 1.5);
  CHECK(std::fabs(exiting.x()) > std::fabs(incident.x()));

  // Schlick at normal incidence for glass: ((1-1.5)/(1+1.5))^2 = 0.04.
  CHECK(near(schlick_reflectance(1.0, 1.0 / 1.5), 0.04, 1e-12));
  // Grazing angles reflect almost everything.
  CHECK(schlick_reflectance(0.0, 1.0 / 1.5) > 0.99);
  CHECK(schlick_reflectance(0.5, 1.0 / 1.5) >
        schlick_reflectance(1.0, 1.0 / 1.5));
}

static void test_materials() {
  Rng rng(123);
  HitRecord rec;
  rec.p = Point3(0, 0, 0);
  rec.normal = Vec3(0, 1, 0);
  rec.front_face = true;
  Ray scattered;
  Color attenuation;

  // Perfect metal mirrors exactly and applies its tint.
  Metal mirror(Color(0.8, 0.6, 0.4), 0.0);
  CHECK(mirror.scatter(Ray(Point3(0, 1, 0), unit_vector(Vec3(1, -1, 0))),
                       rec, rng, attenuation, scattered));
  CHECK(vec_near(unit_vector(scattered.direction()),
                 unit_vector(Vec3(1, 1, 0)), 1e-12));
  CHECK(vec_near(attenuation, Color(0.8, 0.6, 0.4)));

  // Diffuse always scatters into the hemisphere above the surface.
  Lambertian matte(Color(0.2, 0.4, 0.6));
  bool hemisphere = true;
  for (int i = 0; i < 1000; ++i) {
    matte.scatter(Ray(Point3(0, 1, 0), Vec3(0, -1, 0)), rec, rng,
                  attenuation, scattered);
    if (dot(scattered.direction(), rec.normal) <= 0.0) hemisphere = false;
  }
  CHECK(hemisphere);
  CHECK(vec_near(attenuation, Color(0.2, 0.4, 0.6)));

  // Dielectric, total internal reflection: inside glass at a steep angle
  // the ray must reflect, never refract out.
  Dielectric glass(1.5);
  HitRecord inside;
  inside.p = Point3(0, 0, 0);
  inside.normal = Vec3(0, -1, 0);  // normal flipped: ray is inside
  inside.front_face = false;
  Vec3 steep = unit_vector(Vec3(0.95, 0.31, 0));  // ~72 deg from normal
  bool always_reflects = true;
  for (int i = 0; i < 200; ++i) {
    glass.scatter(Ray(Point3(0, 0, 0), steep), inside, rng, attenuation,
                  scattered);
    Vec3 expected = reflect(steep, inside.normal);
    if (!vec_near(scattered.direction(), expected, 1e-12))
      always_reflects = false;
  }
  CHECK(always_reflects);
  CHECK(vec_near(attenuation, Color(1, 1, 1)));
}

static void test_aabb() {
  AABB box(Point3(-1, -1, -1), Point3(1, 1, 1));
  CHECK(box.hit(Ray(Point3(0, 0, 5), Vec3(0, 0, -1)), 0.001, 1e9));
  CHECK(!box.hit(Ray(Point3(5, 0, 5), Vec3(0, 0, -1)), 0.001, 1e9));
  CHECK(!box.hit(Ray(Point3(0, 0, 5), Vec3(0, 0, 1)), 0.001, 1e9));
  CHECK(box.hit(Ray(Point3(0, 0, 0), Vec3(1, 0, 0)), 0.001, 1e9));  // inside
  CHECK(!box.hit(Ray(Point3(0, 0, 5), Vec3(0, 0, -1)), 0.001, 3.0));
  AABB outer = surrounding_box(box, AABB(Point3(2, -5, 0), Point3(3, 0, 1)));
  CHECK(vec_near(outer.minimum, Point3(-1, -5, -1)));
  CHECK(vec_near(outer.maximum, Point3(3, 1, 1)));
}

static void test_bvh_matches_brute_force() {
  // The core BVH guarantee: for every ray, the BVH must return exactly
  // the same closest hit as checking every object. Random scenes and
  // random rays, several seeds.
  for (uint64_t seed : {1ULL, 42ULL, 2026ULL}) {
    Rng rng(seed);
    auto mat = std::make_shared<Lambertian>(Color(0.5, 0.5, 0.5));
    std::vector<std::shared_ptr<Hittable>> objects;
    auto brute = std::make_shared<HittableList>();
    for (int i = 0; i < 300; ++i) {
      auto sphere = std::make_shared<Sphere>(
          Point3(rng.range(-10, 10), rng.range(-3, 5), rng.range(-10, 10)),
          rng.range(0.1, 1.2), mat);
      objects.push_back(sphere);
      brute->add(sphere);
    }
    BVHNode bvh(objects);

    int mismatches = 0, hits = 0;
    for (int i = 0; i < 20000; ++i) {
      Point3 origin(rng.range(-12, 12), rng.range(0, 6), rng.range(8, 14));
      Vec3 direction = unit_vector(
          Point3(rng.range(-10, 10), rng.range(-2, 4), rng.range(-10, 0)) -
          origin);
      Ray ray(origin, direction);
      HitRecord rec_brute, rec_bvh;
      bool hit_brute = brute->hit(ray, 0.001, 1e9, rec_brute);
      bool hit_bvh = bvh.hit(ray, 0.001, 1e9, rec_bvh);
      if (hit_brute != hit_bvh) {
        ++mismatches;
      } else if (hit_brute) {
        ++hits;
        if (!near(rec_brute.t, rec_bvh.t, 1e-9) ||
            !vec_near(rec_brute.p, rec_bvh.p, 1e-9))
          ++mismatches;
      }
    }
    CHECK(mismatches == 0);
    CHECK(hits > 1000);  // the test actually exercised plenty of hits
  }
}

static void test_camera() {
  // Pinhole camera (aperture 0): center ray aims at the lookat point,
  // corner rays diverge symmetrically.
  Camera cam(Point3(0, 0, 5), Point3(0, 0, 0), Vec3(0, 1, 0), 40.0,
             16.0 / 9.0, 0.0, 5.0);
  Rng rng(9);
  Ray center = cam.get_ray(0.5, 0.5, rng);
  CHECK(vec_near(center.origin(), Point3(0, 0, 5)));
  CHECK(vec_near(unit_vector(center.direction()), Vec3(0, 0, -1), 1e-12));
  Ray top = cam.get_ray(0.5, 1.0, rng);
  Ray bottom = cam.get_ray(0.5, 0.0, rng);
  CHECK(top.direction().y() > 0.0);
  CHECK(bottom.direction().y() < 0.0);
  CHECK(near(top.direction().y(), -bottom.direction().y(), 1e-12));
  // With an aperture, ray origins spread over the lens disk.
  Camera lens(Point3(0, 0, 5), Point3(0, 0, 0), Vec3(0, 1, 0), 40.0,
              16.0 / 9.0, 0.4, 5.0);
  bool spread = false, bounded = true;
  for (int i = 0; i < 100; ++i) {
    Ray r = lens.get_ray(0.5, 0.5, rng);
    Vec3 offset = r.origin() - Point3(0, 0, 5);
    if (offset.length() > 0.01) spread = true;
    if (offset.length() > 0.2 + 1e-9) bounded = false;  // radius = ap/2
  }
  CHECK(spread);
  CHECK(bounded);
}

static void test_image_encoders() {
  // CRC32 / Adler32 known vectors.
  const unsigned char* digits =
      reinterpret_cast<const unsigned char*>("123456789");
  CHECK(crc32(digits, 9) == 0xCBF43926u);
  const unsigned char* wiki =
      reinterpret_cast<const unsigned char*>("Wikipedia");
  CHECK(adler32(wiki, 9) == 0x11E60398u);

  std::vector<unsigned char> rgb = {255, 0, 0, 0, 255, 0,
                                    0, 0, 255, 255, 255, 255};
  std::vector<unsigned char> ppm = encode_ppm(2, 2, rgb);
  CHECK(ppm.size() == std::string("P6\n2 2\n255\n").size() + 12);

  std::vector<unsigned char> png = encode_png(2, 2, rgb);
  const unsigned char signature[8] = {137, 80, 78, 71, 13, 10, 26, 10};
  bool sig_ok = png.size() > 8;
  for (int i = 0; i < 8; ++i) sig_ok = sig_ok && png[i] == signature[i];
  CHECK(sig_ok);
  // IHDR immediately after the signature, IEND at the very end.
  CHECK(png[12] == 'I' && png[13] == 'H' && png[14] == 'D' &&
        png[15] == 'R');
  size_t n = png.size();
  CHECK(png[n - 8] == 'I' && png[n - 7] == 'E' && png[n - 6] == 'N' &&
        png[n - 5] == 'D');
  // Stored blocks: a large image spans multiple 65535-byte blocks and
  // must still encode (decoder-side verification happens in CI smoke).
  std::vector<unsigned char> big(400 * 400 * 3, 128);
  std::vector<unsigned char> big_png = encode_png(400, 400, big);
  CHECK(big_png.size() > big.size());
}

static uint64_t fnv1a(const std::vector<unsigned char>& bytes) {
  uint64_t hash = 1469598103934665603ULL;
  for (unsigned char b : bytes) {
    hash ^= b;
    hash *= 1099511628211ULL;
  }
  return hash;
}

static void test_deterministic_render() {
  Scene scene = make_showcase_scene();
  RenderConfig config;
  config.width = 64;
  config.height = 36;
  config.samples_per_pixel = 8;
  config.max_depth = 8;
  config.seed = 42;

  config.threads = 1;
  RenderResult single = render(scene, config);
  config.threads = 4;
  RenderResult multi = render(scene, config);
  RenderResult repeat = render(scene, config);

  // Bit-identical across thread counts and across runs: the per-sample
  // seeding guarantee.
  CHECK(single.rgb == multi.rgb);
  CHECK(multi.rgb == repeat.rgb);
  CHECK(single.rays_traced == multi.rays_traced);
  CHECK(single.rays_traced > 64u * 36u * 8u);  // bounces happened

  uint64_t checksum = fnv1a(single.rgb);
  std::cout << "  showcase 64x36 spp=8 checksum: " << checksum << "\n";
  CHECK(checksum != 0);

  // The image is not a flat color: sky, ground and spheres all present.
  bool varied = false;
  for (size_t i = 3; i < single.rgb.size(); ++i)
    if (single.rgb[i] != single.rgb[i - 3]) varied = true;
  CHECK(varied);

  // A different seed gives a different (but equally valid) image.
  config.seed = 43;
  config.threads = 1;
  RenderResult other_seed = render(scene, config);
  CHECK(other_seed.rgb != single.rgb);
}

int main() {
  test_vec_math();
  test_rng();
  test_sphere_intersection();
  test_plane_intersection();
  test_refraction_and_fresnel();
  test_materials();
  test_aabb();
  test_bvh_matches_brute_force();
  test_camera();
  test_image_encoders();
  test_deterministic_render();

  std::cout << g_checks << " checks, " << g_failures << " failures\n";
  if (g_failures == 0) std::cout << "ALL TESTS PASSED\n";
  return g_failures == 0 ? 0 : 1;
}
