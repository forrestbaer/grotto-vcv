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

// Tap-tempo detector shared by RIPPLE and SMOKE. Counts rising edges of a
// trigger/gate input and averages the two most recent intervals.
struct TapTempo {
  rack::dsp::SchmittTrigger trigger;
  double timer = 0.0;
  double intervals[2] = {};
  int intervalCount = 0;
  bool haveTap = false;
  double period = 0.0; // seconds

  void reset() {
    trigger.reset();
    timer = 0.0;
    intervals[0] = 0.0;
    intervals[1] = 0.0;
    intervalCount = 0;
    haveTap = false;
    period = 0.0;
  }

  // Call once per sample. Returns true when a new tempo interval is acquired.
  bool process(float voltage, float sampleTime) {
    timer += sampleTime;
    if (!trigger.process(voltage, 0.1f, 1.f))
      return false;

    bool acquired = false;
    if (haveTap) {
      const double interval = timer;
      if (interval > 0.0) {
        if (intervalCount < 2)
          intervals[intervalCount++] = interval;
        else {
          intervals[0] = intervals[1];
          intervals[1] = interval;
        }
        // Use the latest interval, or the mean of the latest two, to smooth taps.
        double average = intervals[0];
        if (intervalCount > 1)
          average = (intervals[0] + intervals[1]) * 0.5;
        period = average;
        acquired = true;
      }
    }
    haveTap = true;
    timer = 0.0;
    return acquired;
  }

  bool hasTempo() const {
    return period > 0.0;
  }

  float frequency() const {
    return period > 0.0 ? (float)(1.0 / period) : 0.f;
  }

  float periodSeconds() const {
    return (float)period;
  }
};

} // namespace grotto
