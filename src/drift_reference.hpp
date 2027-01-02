#pragma once

#include <stdint.h>

/**
 * Slowly follows the weight of a Stable scale.
 *
 * The baseline (stableWeight) is fixed when the scale settles, but the fridge
 * cycle moves the weight by 0.2-0.4 kg over an hour. A pour that starts from a
 * drifted level has to be measured against where the weight was just before the
 * pour, not against a baseline that may be an hour old. The reference follows
 * the weight with a long time constant: slow thermal drift is tracked, while
 * bumps and pours (seconds) barely move it.
 *
 * Pure C++ (no Arduino dependencies) so it can be unit tested natively.
 */
class DriftReference {
 public:
  static constexpr float TAU_S = 300.0f;   // follow time constant
  static constexpr float MAX_STEP_S = 2.0f; // longest gap counted as one step

  void clear() { _valid = false; }

  // Call on every update while Stable. Re-seeds from the baseline when it
  // changes. Returns the current reference level.
  float update(float baseline, float weight, uint32_t nowMs) {
    if (!_valid || _base != baseline) {
      _base = baseline;
      _ref = baseline;
      _valid = true;
    } else {
      float dt = static_cast<float>(nowMs - _ts) / 1000.0f;
      if (dt > MAX_STEP_S) dt = MAX_STEP_S;
      if (dt > 0.0f) _ref += (weight - _ref) * dt / (TAU_S + dt);
    }
    _ts = nowMs;
    return _ref;
  }

  float value() const { return _ref; }
  bool isValid() const { return _valid; }

 private:
  float _ref = 0.0f;
  float _base = 0.0f;
  uint32_t _ts = 0;
  bool _valid = false;
};
