#pragma once

#include <cstdint>

namespace lang {

// Deterministic, portable PRNG (PRD 4.2).
//
// std::mt19937_64 itself is portable, but std::uniform_*_distribution is NOT
// bit-identical between libstdc++ (Linux) and libc++ (macOS). Since the same
// (source, config, seed) triple must reproduce the same simulation on both
// platforms, all randomness goes through this hand-rolled splitmix64-based
// generator with hand-rolled bounded/unit conversions.
class Rng {
 public:
  explicit Rng(std::uint64_t seed) : state_(seed) {}

  std::uint64_t next() {
    state_ += 0x9E3779B97F4A7C15ULL;
    std::uint64_t z = state_;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
  }

  // Uniform double in [0, 1) using the top 53 bits.
  double unit() { return static_cast<double>(next() >> 11) * 0x1.0p-53; }

  bool chance(double p) { return unit() < p; }

  // Unbiased bounded integer in [0, n) (Lemire's method, pure integer math).
  std::uint32_t below(std::uint32_t n) {
    if (n <= 1) return 0;
    std::uint64_t x = next() >> 32;
    std::uint64_t m = x * n;
    auto lo = static_cast<std::uint32_t>(m);
    if (lo < n) {
      std::uint32_t threshold = (0u - n) % n;
      while (lo < threshold) {
        x = next() >> 32;
        m = x * n;
        lo = static_cast<std::uint32_t>(m);
      }
    }
    return static_cast<std::uint32_t>(m >> 32);
  }

  double range(double lo, double hi) { return lo + (hi - lo) * unit(); }

  // Derives an independent child stream from this generator's CURRENT state
  // and a salt, without consuming from this stream. Used so that a branch's
  // random stream is a pure function of its identity (root seed + position in
  // the language tree), independent of thread scheduling.
  Rng derive(std::uint64_t salt) const {
    return Rng(mix(state_, salt));
  }

  static std::uint64_t mix(std::uint64_t a, std::uint64_t b) {
    std::uint64_t z = a ^ (b + 0x632BE59BD9B4E019ULL + (a << 6) + (a >> 2));
    z += 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
  }

  static std::uint64_t mix(std::uint64_t a, std::uint64_t b, std::uint64_t c) {
    return mix(mix(a, b), c);
  }

 private:
  std::uint64_t state_;
};

}  // namespace lang
