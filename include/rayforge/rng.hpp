#pragma once
#include <cstdint>

// Deterministic RNG (SplitMix64). Same seed -> same stream on every
// platform, which makes renders and tests reproducible bit-for-bit.
// std::rand / <random> distributions are not portable across standard
// libraries, so the generator is implemented here from scratch.
namespace rayforge {

class Rng {
 public:
  explicit Rng(uint64_t seed = 42) : state_(seed) {}

  uint64_t next_u64() {
    uint64_t z = (state_ += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
  }

  // Uniform double in [0, 1) using the top 53 bits.
  double uniform() {
    return static_cast<double>(next_u64() >> 11) *
           (1.0 / 9007199254740992.0);
  }

  double range(double lo, double hi) { return lo + (hi - lo) * uniform(); }

  int randint(int lo, int hi_exclusive) {
    return lo + static_cast<int>(uniform() *
                                 static_cast<double>(hi_exclusive - lo));
  }

 private:
  uint64_t state_;
};

// Mix a render seed with pixel/sample coordinates so every sample gets an
// independent stream. This is what makes the output identical no matter
// how many threads render it or in what order tiles finish.
inline uint64_t hash_seed(uint64_t seed, uint64_t x, uint64_t y, uint64_t s) {
  Rng r(seed ^ 0xa0761d6478bd642fULL);
  uint64_t h = r.next_u64();
  h ^= x + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
  h ^= y + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
  h ^= s + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
  Rng finisher(h);
  return finisher.next_u64();
}

}  // namespace rayforge
