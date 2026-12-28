#pragma once

#include <cstdint>

namespace spacelizer {

/** Chance, the same on every computer: the standard library's distributions are not. */
class Random {
public:
  explicit Random(uint64_t seed = 1) : mState(seed) {}

  /** 0 up to, but not including, 1. */
  double next() {
    // SplitMix64: any seed is a good one.
    uint64_t z = mState += 0x9E3779B97F4A7C15u;
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9u;
    z = (z ^ z >> 27) * 0x94D049BB133111EBu;
    return static_cast<double>((z ^ z >> 31) >> 11) * 0x1p-53;
  }
  /** 0 up to, but not including, `count`. */
  int below(int count) { return static_cast<int>(next() * count); }
  /** Whether something happens that does so in `share` of all cases, 0..1. */
  bool chance(double share) { return next() < share; }

private:
  uint64_t mState;
};

}  // namespace spacelizer
