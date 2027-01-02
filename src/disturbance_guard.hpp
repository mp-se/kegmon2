#pragma once

#include <math.h>
#include <stdint.h>

/**
 * Detects a disturbance that hits several scales at the same moment.
 *
 * All scales stand on one plate. 2026-12-19 19:46 all three scales jumped in
 * the same 0.6 s when a pour was started on one of them (raw -0.05..-0.11 kg on
 * each, then +1.5 kg for 2 s on the scale being poured). The other two scales
 * were then logged as false pours. The cause is not known (mechanical or
 * electrical). A filter sees one scale only and cannot tell, so the scales are
 * compared here.
 *
 * A scale "jumps" when its raw reading differs from the previous raw reading
 * by more than RAW_JUMP_KG. Noise is ~0.005 kg per reading and the fastest
 * realistic pour (-0.15 kg/s at ~0.6 s per reading) moves ~0.09 kg, a normal
 * one 0.01-0.02 kg. Two scales jumping within PAIR_WINDOW_MS of each other is a
 * common disturbance: starting a pour is held off on every scale for HOLDOFF_MS
 * after the last such pair. The hold-off only delays a pour start, the pour is
 * still measured from the level before it (drift reference).
 *
 * Pure C++ (no Arduino dependencies) so it can be unit tested natively.
 */
class DisturbanceGuard {
 public:
  static constexpr int MAX_SCALES = 4;
  static constexpr float RAW_JUMP_KG = 0.05f;
  static constexpr uint64_t PAIR_WINDOW_MS = 2000;
  static constexpr uint64_t HOLDOFF_MS = 5000;

  // A reading is calm when the raw value agrees with the filtered one (same
  // limit as the first kegmon, scaleKalmanDeviation 0.05 kg). A jolt or a
  // weight still settling makes raw and filtered differ.
  static constexpr float CALM_DEVIATION_KG = 0.05f;
  static bool isCalm(float raw, float filtered) {
    return fabsf(raw - filtered) < CALM_DEVIATION_KG;
  }

  // Feed every raw reading. Returns a bit mask of the scales involved when a new
  // common disturbance starts (bit i = scale i), otherwise 0.
  uint8_t update(int scale, float raw, float /*filtered, unused*/, uint64_t nowMs) {
    if (scale < 0 || scale >= MAX_SCALES) return 0;
    const bool hadPrev = _hasRaw[scale];
    const float prev = _prevRaw[scale];
    _prevRaw[scale] = raw;
    _hasRaw[scale] = true;
    if (!hadPrev || fabsf(raw - prev) <= RAW_JUMP_KG) return 0;

    _seen[scale] = true;
    _lastMs[scale] = nowMs;

    uint8_t mask = static_cast<uint8_t>(1U << scale);
    for (int i = 0; i < MAX_SCALES; i++) {
      if (i != scale && _seen[i] && nowMs - _lastMs[i] <= PAIR_WINDOW_MS) {
        mask |= static_cast<uint8_t>(1U << i);
      }
    }
    if (mask == (1U << scale)) return 0;  // only this scale: not common

    const bool wasActive = active(nowMs);
    _untilMs = nowMs + HOLDOFF_MS;
    _hasUntil = true;
    return wasActive ? 0 : mask;
  }

  // True while a common disturbance holds off starting pours
  bool active(uint64_t nowMs) const { return _hasUntil && nowMs < _untilMs; }

  void clear() {
    for (int i = 0; i < MAX_SCALES; i++) {
      _seen[i] = false;
      _hasRaw[i] = false;
    }
    _hasUntil = false;
  }

 private:
  bool _seen[MAX_SCALES] = {false, false, false, false};
  bool _hasRaw[MAX_SCALES] = {false, false, false, false};
  float _prevRaw[MAX_SCALES] = {0, 0, 0, 0};
  uint64_t _lastMs[MAX_SCALES] = {0, 0, 0, 0};
  uint64_t _untilMs = 0;
  bool _hasUntil = false;
};
