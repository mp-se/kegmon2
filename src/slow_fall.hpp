#pragma once

#include <stdint.h>

/**
 * Detects a slow but steady fall of the weight (a slow or foamy pour).
 *
 * The 5 s sliding window (slope_window.hpp) needs -0.005 kg/s. A slow pour that
 * starts at -0.0025 kg/s and takes a minute for 0.16 kg is not that steep, but
 * it is steady, which a fridge ramp is not: tap 1, 2026-12-20 17:36 showed
 * POURING only when half of the pour was done. Over 15 s a pour is a straight
 * line (r2 >= 0.9) that drops at least 0.03 kg; thermal swings and noise are
 * not, or are far slower.
 *
 * Pure C++ (no Arduino dependencies) so it can be unit tested natively.
 */
class SlowFall {
 public:
  static constexpr uint32_t SPACING_MS = 1000;   // one reading kept per second
  static constexpr uint32_t WINDOW_MS = 15000;   // line fitted over this span
  static constexpr int CAPACITY = 24;            // 24 s of history
  static constexpr int MIN_READINGS = 10;        // within the window
  static constexpr float MAX_SLOPE = -0.002f;    // kg/s, at least this steep
  static constexpr float MIN_R2 = 0.90f;         // how straight the fall is
  static constexpr float MIN_DROP_KG = 0.03f;    // from the highest point in the window

  void clear() { _count = 0; _head = 0; }

  void push(float weight, uint64_t timestampMs) {
    if (_count > 0 && timestampMs - _ts[_head] < SPACING_MS) return;
    _head = (_head + 1) % CAPACITY;
    _ts[_head] = timestampMs;
    _w[_head] = weight;
    if (_count < CAPACITY) _count++;
  }

  // True when the last WINDOW_MS is a steady fall.
  bool detected() const {
    if (_count < MIN_READINGS) return false;
    const uint64_t tNewest = _ts[_head];
    int n = 0;
    uint64_t oldest = tNewest;
    float highest = _w[_head];
    double sx = 0, sy = 0, sxx = 0, sxy = 0, syy = 0;
    for (int i = 0; i < _count; i++) {
      const int idx = (_head - i + CAPACITY) % CAPACITY;
      const uint64_t age = tNewest - _ts[idx];
      if (age > WINDOW_MS) break;
      const double x = -static_cast<double>(age) / 1000.0;  // seconds before the newest
      const double y = _w[idx];
      sx += x; sy += y; sxx += x * x; sxy += x * y; syy += y * y;
      if (_w[idx] > highest) highest = _w[idx];
      oldest = _ts[idx];
      n++;
    }
    if (n < MIN_READINGS || tNewest - oldest < (WINDOW_MS * 7) / 10) return false;
    const double vx = sxx - sx * sx / n;
    const double vy = syy - sy * sy / n;
    const double cxy = sxy - sx * sy / n;
    if (vx <= 0.0 || vy <= 0.0) return false;
    const double slope = cxy / vx;
    const double r2 = cxy * cxy / (vx * vy);
    return slope <= MAX_SLOPE && r2 >= MIN_R2 && (highest - _w[_head]) >= MIN_DROP_KG;
  }

 private:
  uint64_t _ts[CAPACITY] = {};
  float _w[CAPACITY] = {};
  int _head = 0;
  int _count = 0;
};
