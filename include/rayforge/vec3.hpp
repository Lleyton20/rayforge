#pragma once
#include <cmath>
#include <iostream>

#include "rayforge/rng.hpp"

namespace rayforge {

// One type for points, directions and RGB colors: all are triples of
// doubles and the algebra is the same. Aliases below name the intent.
class Vec3 {
 public:
  double e[3];

  Vec3() : e{0, 0, 0} {}
  Vec3(double x, double y, double z) : e{x, y, z} {}

  double x() const { return e[0]; }
  double y() const { return e[1]; }
  double z() const { return e[2]; }

  Vec3 operator-() const { return Vec3(-e[0], -e[1], -e[2]); }
  double operator[](int i) const { return e[i]; }
  double& operator[](int i) { return e[i]; }

  Vec3& operator+=(const Vec3& v) {
    e[0] += v.e[0]; e[1] += v.e[1]; e[2] += v.e[2];
    return *this;
  }
  Vec3& operator*=(double t) {
    e[0] *= t; e[1] *= t; e[2] *= t;
    return *this;
  }
  Vec3& operator/=(double t) { return *this *= 1.0 / t; }

  double length_squared() const { return e[0]*e[0] + e[1]*e[1] + e[2]*e[2]; }
  double length() const { return std::sqrt(length_squared()); }

  // True when every component is (nearly) zero -- used to avoid a
  // degenerate scatter direction for diffuse surfaces.
  bool near_zero() const {
    const double s = 1e-8;
    return std::fabs(e[0]) < s && std::fabs(e[1]) < s && std::fabs(e[2]) < s;
  }
};

using Point3 = Vec3;
using Color = Vec3;

inline std::ostream& operator<<(std::ostream& out, const Vec3& v) {
  return out << v.e[0] << ' ' << v.e[1] << ' ' << v.e[2];
}
inline Vec3 operator+(const Vec3& u, const Vec3& v) {
  return Vec3(u.e[0]+v.e[0], u.e[1]+v.e[1], u.e[2]+v.e[2]);
}
inline Vec3 operator-(const Vec3& u, const Vec3& v) {
  return Vec3(u.e[0]-v.e[0], u.e[1]-v.e[1], u.e[2]-v.e[2]);
}
inline Vec3 operator*(const Vec3& u, const Vec3& v) {
  return Vec3(u.e[0]*v.e[0], u.e[1]*v.e[1], u.e[2]*v.e[2]);
}
inline Vec3 operator*(double t, const Vec3& v) {
  return Vec3(t*v.e[0], t*v.e[1], t*v.e[2]);
}
inline Vec3 operator*(const Vec3& v, double t) { return t * v; }
inline Vec3 operator/(const Vec3& v, double t) { return (1.0/t) * v; }

inline double dot(const Vec3& u, const Vec3& v) {
  return u.e[0]*v.e[0] + u.e[1]*v.e[1] + u.e[2]*v.e[2];
}
inline Vec3 cross(const Vec3& u, const Vec3& v) {
  return Vec3(u.e[1]*v.e[2] - u.e[2]*v.e[1],
              u.e[2]*v.e[0] - u.e[0]*v.e[2],
              u.e[0]*v.e[1] - u.e[1]*v.e[0]);
}
inline Vec3 unit_vector(const Vec3& v) { return v / v.length(); }

// Mirror reflection of v about surface normal n.
inline Vec3 reflect(const Vec3& v, const Vec3& n) {
  return v - 2.0 * dot(v, n) * n;
}

// Refraction by Snell's law. uv is a unit incident direction, n the unit
// surface normal, eta_ratio = eta_incident / eta_transmitted.
inline Vec3 refract(const Vec3& uv, const Vec3& n, double eta_ratio) {
  double cos_theta = std::fmin(dot(-uv, n), 1.0);
  Vec3 r_out_perp = eta_ratio * (uv + cos_theta * n);
  Vec3 r_out_parallel =
      -std::sqrt(std::fabs(1.0 - r_out_perp.length_squared())) * n;
  return r_out_perp + r_out_parallel;
}

inline Vec3 random_in_unit_sphere(Rng& rng) {
  while (true) {
    Vec3 p(rng.range(-1, 1), rng.range(-1, 1), rng.range(-1, 1));
    if (p.length_squared() < 1.0) return p;
  }
}
inline Vec3 random_unit_vector(Rng& rng) {
  return unit_vector(random_in_unit_sphere(rng));
}
inline Vec3 random_in_unit_disk(Rng& rng) {
  while (true) {
    Vec3 p(rng.range(-1, 1), rng.range(-1, 1), 0);
    if (p.length_squared() < 1.0) return p;
  }
}
inline Vec3 random_color(Rng& rng) {
  return Color(rng.uniform(), rng.uniform(), rng.uniform());
}
inline Vec3 random_color(Rng& rng, double lo, double hi) {
  return Color(rng.range(lo, hi), rng.range(lo, hi), rng.range(lo, hi));
}

}  // namespace rayforge
