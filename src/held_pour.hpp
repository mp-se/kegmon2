#pragma once

#include <math.h>
#include <stdint.h>

/**
 * Decides what happens to a completed pour that is held back before it is
 * published (InfluxDB, Home Assistant, Brewspy ... cannot retract a pour).
 *
 * The fridge cycle can lift the weight 0.1-0.2 kg for several minutes and then
 * drop it again. The drop looks like a pour, but some minutes later the weight is
 * back where it was before the "pour" started. A real pour leaves the keg lighter
 * than it was before the pour.
 *
 *   Release : the weight settled clearly below the level before the pour
 *             (a real pour), or the hold time is over.
 *   Cancel  : the weight settled back at the level before the pour (net change
 *             zero) - the pour was a thermal swing.
 *   Wait    : not decided yet.
 *
 * Pure C++ (no Arduino dependencies) so it can be unit tested natively.
 */
enum class HeldPourDecision { Wait, Release, Cancel };

struct HeldPourRules {
  static constexpr uint64_t HOLD_MS = 600000;  // 10 min, longest swing seen: ~8 min
  static constexpr float RETURN_TOLERANCE_KG = 0.04f;

  // A pour that starts within this time after a held pour ended continues it
  // (poured in rounds, e.g. when the beer foams) and counts as the same pour.
  static constexpr uint64_t MERGE_MS = 20000;
  static bool continues(uint64_t sinceHeldEndMs) { return sinceHeldEndMs <= MERGE_MS; }

  // baselineBefore: stable weight before the pour started
  // weight: current weight; calm: the weight is not moving (window slope ~0)
  // releaseDropKg: how far below the baseline counts as a clear pour
  static HeldPourDecision decide(float baselineBefore, float weight, bool calm,
                                 uint64_t heldForMs, float releaseDropKg) {
    if (calm) {
      if (weight <= baselineBefore - releaseDropKg) return HeldPourDecision::Release;
      if (fabsf(weight - baselineBefore) <= RETURN_TOLERANCE_KG) return HeldPourDecision::Cancel;
    }
    if (heldForMs >= HOLD_MS) return HeldPourDecision::Release;
    return HeldPourDecision::Wait;
  }
};
