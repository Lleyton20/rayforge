#pragma once
#include <cmath>

#include "rayforge/hittable.hpp"

namespace rayforge {

// How a surface responds to a ray: either absorb it, or scatter it in a
// new direction with an attenuation (color filter) applied.
class Material {
 public:
  virtual ~Material() = default;
  virtual bool scatter(const Ray& ray_in, const HitRecord& rec, Rng& rng,
                       Color& attenuation, Ray& scattered) const = 0;
};

// Matte surface. Scattered direction is the surface normal plus a random
// unit vector, which biases bounces toward the normal the way real
// diffuse reflection (Lambert's cosine law) does.
class Lambertian : public Material {
 public:
  explicit Lambertian(const Color& albedo) : albedo_(albedo) {}

  bool scatter(const Ray&, const HitRecord& rec, Rng& rng,
               Color& attenuation, Ray& scattered) const override {
    Vec3 direction = rec.normal + random_unit_vector(rng);
    if (direction.near_zero()) direction = rec.normal;
    scattered = Ray(rec.p, direction);
    attenuation = albedo_;
    return true;
  }

 private:
  Color albedo_;
};

// Two-color checkerboard diffuse, used for the ground so reflections and
// perspective are easy to see.
class Checker : public Material {
 public:
  Checker(double scale, const Color& even, const Color& odd)
      : scale_(scale), even_(even), odd_(odd) {}

  bool scatter(const Ray&, const HitRecord& rec, Rng& rng,
               Color& attenuation, Ray& scattered) const override {
    Vec3 direction = rec.normal + random_unit_vector(rng);
    if (direction.near_zero()) direction = rec.normal;
    scattered = Ray(rec.p, direction);
    long long x = static_cast<long long>(std::floor(scale_ * rec.p.x()));
    long long z = static_cast<long long>(std::floor(scale_ * rec.p.z()));
    attenuation = ((x + z) % 2 == 0) ? even_ : odd_;
    return true;
  }

 private:
  double scale_;
  Color even_;
  Color odd_;
};

// Metal: mirror reflection, blurred by `fuzz` (0 = perfect mirror).
class Metal : public Material {
 public:
  Metal(const Color& albedo, double fuzz)
      : albedo_(albedo), fuzz_(fuzz < 1.0 ? fuzz : 1.0) {}

  bool scatter(const Ray& ray_in, const HitRecord& rec, Rng& rng,
               Color& attenuation, Ray& scattered) const override {
    Vec3 reflected =
        reflect(unit_vector(ray_in.direction()), rec.normal) +
        fuzz_ * random_unit_vector(rng);
    scattered = Ray(rec.p, reflected);
    attenuation = albedo_;
    return dot(scattered.direction(), rec.normal) > 0.0;
  }

 private:
  Color albedo_;
  double fuzz_;
};

// Schlick's approximation to the Fresnel reflectance: how much light
// reflects (vs refracts) at a boundary, as a function of viewing angle.
inline double schlick_reflectance(double cosine, double eta_ratio) {
  double r0 = (1.0 - eta_ratio) / (1.0 + eta_ratio);
  r0 = r0 * r0;
  return r0 + (1.0 - r0) * std::pow(1.0 - cosine, 5.0);
}

// Glass-like dielectric. Each ray either refracts through (Snell's law)
// or reflects, chosen probabilistically by the Fresnel term. When the
// angle makes refraction impossible (total internal reflection) it
// always reflects.
class Dielectric : public Material {
 public:
  explicit Dielectric(double index_of_refraction)
      : ir_(index_of_refraction) {}

  bool scatter(const Ray& ray_in, const HitRecord& rec, Rng& rng,
               Color& attenuation, Ray& scattered) const override {
    attenuation = Color(1.0, 1.0, 1.0);
    double eta_ratio = rec.front_face ? (1.0 / ir_) : ir_;

    Vec3 unit_direction = unit_vector(ray_in.direction());
    double cos_theta = std::fmin(dot(-unit_direction, rec.normal), 1.0);
    double sin_theta = std::sqrt(1.0 - cos_theta * cos_theta);

    bool cannot_refract = eta_ratio * sin_theta > 1.0;
    Vec3 direction;
    if (cannot_refract ||
        schlick_reflectance(cos_theta, eta_ratio) > rng.uniform()) {
      direction = reflect(unit_direction, rec.normal);
    } else {
      direction = refract(unit_direction, rec.normal, eta_ratio);
    }
    scattered = Ray(rec.p, direction);
    return true;
  }

 private:
  double ir_;
};

}  // namespace rayforge
