#pragma once
#include <cmath>
#include <cstdint>
#include <rack.hpp>

namespace grotto {

constexpr float TWO_PI = 6.28318530717958647692f;

// Advance a xorshift32 state and return the new value.
inline uint32_t nextRandom(uint32_t &state) {
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

// Uniform random value in [0, 1), using the upper 24 bits of the state.
inline float randomUnit(uint32_t &state) {
  return (nextRandom(state) >> 8) * (1.f / 16777216.f);
}

// Identity inside +/-knee; smoothly saturates toward +/-2*knee beyond it.
inline float softClip(float x, float knee = 5.f) {
  const float magnitude = std::fabs(x);
  if (magnitude <= knee)
    return x;
  const float y = 2.f * knee - knee * std::exp(-(magnitude - knee) / knee);
  return x < 0.f ? -y : y;
}

// Exponential curve from minimum (position 0) over the given octaves.
inline float expRange(float minimum, float octaves, float position) {
  return minimum * rack::dsp::exp2_taylor5(position * octaves);
}

struct ExponentialRange {
  float minimum;
  float maximum;
  float octaves;

  ExponentialRange(float minimum, float maximum)
      : minimum(minimum), maximum(maximum), octaves(std::log2(maximum / minimum)) {}

  // Value at a normalized parameter position (0 to 1).
  float valueAt(float position) const {
    return expRange(minimum, octaves, position);
  }

  // Inverse of valueAt(), for parameter defaults.
  float positionFor(float value) const {
    return std::log2(value / minimum) / octaves;
  }

  // Scale factor for Rack's parameter display (maximum / minimum).
  float ratio() const {
    return maximum / minimum;
  }
};

} // namespace grotto
