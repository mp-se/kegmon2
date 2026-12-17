#pragma once

#include <cstdint>

/*
 * Sliding-window slope (kg/s) over the last few seconds of a weight signal.
 *
 * Pour detection used to average the slope since the scale last became Stable.
 * That is just (weight drop) / (time since stable), so a pour minutes or hours
 * after the last stable level never reached the -0.008 kg/s pour limit. A short
 * window keeps the slope local to what the scale is doing right now.
 *
 * Pure C++ (no Arduino dependencies) so it can be unit tested natively.
 */
class SlopeWindow {
 public:
  static constexpr uint32_t WINDOW_MS = 5000;      // slope is measured over this span
  static constexpr uint32_t MIN_SPACING_MS = 200;  // decimate faster input
  static constexpr int CAPACITY = 40;              // 40 * 200 ms = 8 s of history

  void clear() { _count = 0; _head = 0; }

  void push(float weight, uint64_t timestampMs) {
    if (_count > 0 && timestampMs - _ts[_newest()] < MIN_SPACING_MS) return;
    _head = (_head + 1) % CAPACITY;
    _ts[_head] = timestampMs;
    _w[_head] = weight;
    if (_count < CAPACITY) _count++;
  }

  // Slope over the last WINDOW_MS. Returns false until at least 70 % of the
  // window is filled (so a fresh or just-cleared window never reports a slope).
  bool slope(float& kgPerSec) const {
    if (_count < 2) return false;
    const int newest = _newest();
    int oldest = newest;
    for (int i = 1; i < _count; i++) {
      const int idx = (newest - i + CAPACITY) % CAPACITY;
      if (_ts[newest] - _ts[idx] > WINDOW_MS) break;
      oldest = idx;
    }
    const uint64_t dt = _ts[newest] - _ts[oldest];
    if (dt < (WINDOW_MS * 7) / 10) return false;
    kgPerSec = (_w[newest] - _w[oldest]) / (dt / 1000.0f);
    return true;
  }

 private:
  int _newest() const { return _head; }

  uint64_t _ts[CAPACITY] = {};
  float _w[CAPACITY] = {};
  int _head = 0;
  int _count = 0;
};
