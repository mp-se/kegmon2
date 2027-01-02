#pragma once

#include <stdint.h>

/**
 * The level a pour started from.
 *
 * A pour is the difference between the weight before and after it. The drift
 * reference (slow, tau 300 s) lags a weight that is rising with the fridge
 * cycle, so it can sit 0.1 kg below the real level when the pour starts: a
 * pour of ~0.25 kg was recorded as 0.152 kg (tap 1, 2026-12-20 17:06).
 *
 * The pour is detected some seconds after it began, so the start level is found
 * by walking back from the trigger along the fall to where it began. Only calm
 * readings are kept (raw agrees with the filtered value): a jolt at the start of
 * a pour would otherwise be taken for the top of the fall.
 *
 * Pure C++ (no Arduino dependencies) so it can be unit tested natively.
 */
class PourStartLevel {
 public:
  static constexpr uint32_t SPACING_MS = 1000;   // one kept reading per second
  static constexpr uint32_t MAX_AGE_MS = 90000;  // look back at most this far
  static constexpr int CAPACITY = 100;
  static constexpr int MIN_READINGS = 3;         // fewer than this: no opinion
  // An earlier reading may be this much lower than a later one (filter noise)
  // before it counts as "the weight was rising before the fall".
  static constexpr float TOLERANCE_KG = 0.01f;

  // Tighter than the 0.05 kg calm limit of the large-increase rule: a jolt
  // drags the filtered weight up by ~0.03 kg while raw still agrees within 0.05,
  // and that would be taken for the top of the fall (tap 1, 2026-12-20 17:06:
  // 10.132 with 0.05, 10.110 with 0.03 and below; the real level was ~10.10).
  static constexpr float CALM_DEVIATION_KG = 0.03f;
  static bool isCalm(float raw, float filtered) {
    const float d = raw - filtered;
    return (d < 0 ? -d : d) < CALM_DEVIATION_KG;
  }

  void clear() { _count = 0; _head = 0; }

  // Call on every reading while the scale is Stable.
  void push(float weight, bool calm, uint64_t timestampMs) {
    if (!calm) return;
    if (_count > 0 && timestampMs - _ts[_head] < SPACING_MS) return;
    _head = (_head + 1) % CAPACITY;
    _ts[_head] = timestampMs;
    _w[_head] = weight;
    if (_count < CAPACITY) _count++;
  }

  // The level where the fall that ends at the newest reading began. Returns
  // fallback when there is not enough history.
  float level(float fallback) const {
    if (_count < MIN_READINGS) return fallback;
    float prev = _w[_head];
    float best = prev;
    for (int i = 1; i < _count; i++) {
      const int idx = (_head - i + CAPACITY) % CAPACITY;
      if (_ts[_head] - _ts[idx] > MAX_AGE_MS) break;
      if (_w[idx] < prev - TOLERANCE_KG) break;  // it was lower before: the fall began after this
      prev = _w[idx];
      if (prev > best) best = prev;
    }
    return best;
  }

 private:
  uint64_t _ts[CAPACITY] = {};
  float _w[CAPACITY] = {};
  int _head = 0;
  int _count = 0;
};
