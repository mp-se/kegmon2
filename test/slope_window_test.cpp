#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "disturbance_guard.hpp"
#include "drift_reference.hpp"
#include "held_pour.hpp"
#include "pour_start_level.hpp"
#include "slope_window.hpp"
#include "slow_fall.hpp"

// Pour trigger limits as configured in KegConfig (kg/s)
static const float POUR_SLOPE_THRESHOLD = -0.001f;
static const float MIN_POUR_SLOPE = -0.15f;   // fastest realistic pour
static const float MAX_POUR_SLOPE = -0.005f;  // slowest realistic pour (was -0.008, then -0.006)
// A pour only starts once the weight is this far below the baseline (ChangeDetection)
static const float POUR_START_MIN_DROP = 0.02f;
static const float OLD_MAX_POUR_SLOPE = -0.008f;  // limit the old cumulative rule was tuned with

TEST(SlopeWindowTest, NoSlopeUntilWindowMostlyFilled) {
  SlopeWindow w;
  float s;
  for (int i = 0; i < 17; i++) w.push(10.0f - 0.01f * i, i * 200);  // 3.2 s
  EXPECT_FALSE(w.slope(s));
  for (int i = 17; i < 20; i++) w.push(10.0f - 0.01f * i, i * 200);  // 3.8 s
  EXPECT_TRUE(w.slope(s));
}

TEST(SlopeWindowTest, LinearRampGivesExactSlope) {
  SlopeWindow w;
  float s = 0;
  for (int i = 0; i < 100; i++) w.push(12.0f - 0.01f * i, i * 200);  // -0.05 kg/s
  ASSERT_TRUE(w.slope(s));
  EXPECT_NEAR(s, -0.05f, 1e-4f);
}

TEST(SlopeWindowTest, OnlyRecentSecondsCount) {
  // Steady for a long time, then a pour: the slope must reflect the pour, not
  // the average over the whole period (the old cumulative behaviour).
  SlopeWindow w;
  float s = 0;
  int t = 0;
  for (; t < 3000; t++) w.push(12.0f, t * 200);  // 10 minutes steady
  for (int i = 0; i < 30; i++, t++) w.push(12.0f - 0.01f * i, t * 200);
  ASSERT_TRUE(w.slope(s));
  EXPECT_NEAR(s, -0.05f, 2e-3f);
}

TEST(SlopeWindowTest, ClearForgetsHistory) {
  SlopeWindow w;
  float s;
  for (int i = 0; i < 40; i++) w.push(12.0f - 0.01f * i, i * 200);
  ASSERT_TRUE(w.slope(s));
  w.clear();
  EXPECT_FALSE(w.slope(s));
}

TEST(SlopeWindowTest, DecimatesFastInput) {
  SlopeWindow w;
  float s = 0;
  for (int i = 0; i < 1000; i++) w.push(12.0f - 0.0005f * i, i * 20);  // 50 Hz, -0.025 kg/s
  ASSERT_TRUE(w.slope(s));
  EXPECT_NEAR(s, -0.025f, 1e-3f);
}

// --- Replay of real traces recorded by the device (test/data/trace_replay.csv) ---

struct Trace {
  std::string label;
  std::string id;
  std::vector<long> relMs;
  std::vector<float> weight;
  float baseline = 0;  // stable weight the pour would be measured against
};

static std::vector<Trace> loadTraces() {
  std::vector<Trace> out;
  std::ifstream f(std::string(TEST_DATA_DIR) + "/trace_replay.csv");
  std::string line;
  std::getline(f, line);  // header
  std::map<std::string, size_t> index;
  while (std::getline(f, line)) {
    std::stringstream ss(line);
    std::string label, boot, scale, start, rel, weight, baseline;
    std::getline(ss, label, ',');
    std::getline(ss, boot, ',');
    std::getline(ss, scale, ',');
    std::getline(ss, start, ',');
    std::getline(ss, rel, ',');
    std::getline(ss, weight, ',');
    std::getline(ss, baseline, ',');
    const std::string id = boot + "/s" + scale + "/" + start;
    if (!index.count(id)) {
      index[id] = out.size();
      out.push_back({label, id, {}, {}, std::stof(baseline)});
    }
    Trace& t = out[index[id]];
    t.relMs.push_back(std::stol(rel));
    t.weight.push_back(std::stof(weight));
  }
  return out;
}

// Same rule as ChangeDetection::isPourDetected + two consecutive hits.
// Returns trigger time (rel_ms) or LONG_MAX. steepest = steepest window slope seen.
static long replayTrigger(const Trace& t, float& steepest, bool requireBelowBaseline = true,
                          float maxSlope = MAX_POUR_SLOPE) {
  SlopeWindow w;
  DriftReference drift;
  int hits = 0;
  steepest = 0;
  long trigger = 0x7fffffff;
  for (size_t i = 0; i < t.relMs.size(); i++) {
    const uint32_t now = static_cast<uint32_t>(t.relMs[i] + 100000);
    const float ref = drift.update(t.baseline, t.weight[i], now);
    w.push(t.weight[i], now);
    float s;
    const bool valid = w.slope(s);
    if (valid && s < steepest) steepest = s;
    const bool pourLike = valid && s < POUR_SLOPE_THRESHOLD &&
                          s >= MIN_POUR_SLOPE && s <= maxSlope;
    const bool belowBaseline = t.weight[i] < ref - POUR_START_MIN_DROP;
    hits = (pourLike && (belowBaseline || !requireBelowBaseline)) ? hits + 1 : 0;
    if (hits >= 2 && trigger == 0x7fffffff) trigger = t.relMs[i];
  }
  return trigger;
}

// The old rule: mean slope since the trace start (= since Stable began)
static bool oldRuleTriggers(const Trace& t) {
  for (size_t i = 3; i < t.relMs.size(); i++) {
    const float m = (t.weight[i] - t.weight[0]) / ((t.relMs[i] - t.relMs[0]) / 1000.0f);
    if (m < POUR_SLOPE_THRESHOLD && m >= MIN_POUR_SLOPE && m <= OLD_MAX_POUR_SLOPE) return true;
  }
  return false;
}

TEST(TraceReplayTest, PoursAreDetectedBeforeTheRecordedEvent) {
  int pours = 0;
  for (const Trace& t : loadTraces()) {
    if (t.label != "pour") continue;
    pours++;
    float steepest;
    const long trigger = replayTrigger(t, steepest);
    // rel_ms 0 is when the old code fired its (late) WEIGHT_CHANGE_DETECTED
    EXPECT_LE(trigger, 0) << t.id << " pour not detected in time";
    EXPECT_GE(trigger, -29000) << t.id;
  }
  EXPECT_EQ(pours, 4);
}

TEST(TraceReplayTest, OldCumulativeRuleMissedThesePours) {
  int missed = 0;
  for (const Trace& t : loadTraces())
    if (t.label == "pour" && !oldRuleTriggers(t)) missed++;
  EXPECT_EQ(missed, 4);  // documents why the window was introduced
}

TEST(TraceReplayTest, ThermalRampsAndQuietTracesDoNotTrigger) {
  int checked = 0;
  for (const Trace& t : loadTraces()) {
    if (t.label != "thermal" && t.label != "quiet") continue;
    checked++;
    float steepest;
    EXPECT_EQ(replayTrigger(t, steepest), 0x7fffffff) << t.id << " false pour trigger";
  }
  EXPECT_EQ(checked, 6);
}

TEST(TraceReplayTest, WindowSlopeStaysWithinRealisticPourRates) {
  // Bumps (keg handled, glass put down) must not look like item removal
  // (slope steeper than -0.15 kg/s) over a 5 s window.
  for (const Trace& t : loadTraces()) {
    float steepest;
    replayTrigger(t, steepest);
    EXPECT_GT(steepest, MIN_POUR_SLOPE) << t.id;
  }
}

TEST(TraceReplayTest, WeightAboveBaselineFallingBackIsNotAPour) {
  // Recorded 2026-12-18: weight sat 0.05-0.12 kg ABOVE the baseline (thermal
  // swing), stepped down 0.05 kg in ~3 s and flattened out. Slope alone looked
  // like a pour; four false POURING events came from this.
  int phantoms = 0, wouldTriggerWithoutRule = 0;
  for (const Trace& t : loadTraces()) {
    if (t.label != "phantom") continue;
    phantoms++;
    float steepest;
    EXPECT_EQ(replayTrigger(t, steepest), 0x7fffffff) << t.id << " false pour trigger";
    if (replayTrigger(t, steepest, false) != 0x7fffffff) wouldTriggerWithoutRule++;
  }
  EXPECT_EQ(phantoms, 4);
  EXPECT_EQ(wouldTriggerWithoutRule, 4);  // documents why the baseline rule exists
}

// --- Drift reference (synthetic: fridge cycle moves the weight, then a pour) ---

struct Sim {
  SlopeWindow w;
  DriftReference drift;
  int hits = 0;
  uint32_t t = 100000;
  float baseline;
  long triggerAtMs = -1;
  float prePour = 0;
  explicit Sim(float b) : baseline(b) {}
  // Feed one reading (every 600 ms like the real device)
  void feed(float weight) {
    const float ref = drift.update(baseline, weight, t);
    w.push(weight, t);
    float s;
    const bool pourLike = w.slope(s) && s < POUR_SLOPE_THRESHOLD && s >= MIN_POUR_SLOPE && s <= MAX_POUR_SLOPE;
    hits = (pourLike && weight < ref - POUR_START_MIN_DROP) ? hits + 1 : 0;
    if (hits >= 2 && triggerAtMs < 0) { triggerAtMs = t; prePour = ref; }
    t += 600;
  }
};

TEST(DriftReferenceTest, PourFromDriftedUpLevelIsDetectedEarly) {
  // 2026-12-18: baseline 11.676, fridge drifted the weight up ~0.2 kg over 30 min,
  // then a half glass (0.22 kg) was poured at ~0.012 kg/s.
  Sim sim(11.676f);
  for (int i = 0; i < 3000; i++) sim.feed(11.676f + 0.2f * i / 3000.0f);  // 30 min drift up
  const float start = 11.876f;
  for (int i = 0; i < 40; i++) sim.feed(start);  // calm
  const uint32_t pourStart = sim.t;
  for (int i = 0; i < 31; i++) sim.feed(start - 0.0072f * i);  // 0.22 kg over 18 s
  ASSERT_GE(sim.triggerAtMs, 0);
  EXPECT_LT(sim.triggerAtMs - pourStart, 8000u);     // detected within a few seconds
  EXPECT_NEAR(sim.prePour, start, 0.05f);  // reference lags a ramp by tau*rate (~0.03 kg here)
}

TEST(DriftReferenceTest, OldBaselineWouldHaveWaitedUntilTheEnd) {
  // Same scenario against the fixed baseline: trigger needs weight < baseline-0.02
  Sim sim(11.676f);
  for (int i = 0; i < 40; i++) sim.feed(11.876f);
  for (int i = 0; i < 31; i++) {
    const float wgt = 11.876f - 0.0072f * i;
    sim.w.push(wgt, sim.t);
    float s;
    const bool pourLike = sim.w.slope(s) && s <= MAX_POUR_SLOPE && s >= MIN_POUR_SLOPE;
    sim.hits = (pourLike && wgt < sim.baseline - POUR_START_MIN_DROP) ? sim.hits + 1 : 0;
    sim.t += 600;
  }
  EXPECT_LT(sim.hits, 2);  // never triggered before the pour was over
}

TEST(DriftReferenceTest, ShortBumpAboveBaselineStillNotAPour) {
  // Keg touched: +0.08 kg for 30 s, then back down 0.06 kg in 3 s
  Sim sim(18.3536f);
  for (int i = 0; i < 100; i++) sim.feed(18.3536f);
  for (int i = 0; i < 50; i++) sim.feed(18.3536f + 0.08f);
  for (int i = 0; i < 6; i++) sim.feed(18.3536f + 0.08f - 0.012f * (i + 1));
  for (int i = 0; i < 30; i++) sim.feed(18.3536f + 0.008f);
  EXPECT_LT(sim.triggerAtMs, 0);
}

TEST(DriftReferenceTest, ReseedsWhenBaselineChanges) {
  DriftReference d;
  d.update(10.0f, 10.0f, 1000);
  for (int i = 0; i < 100; i++) d.update(10.0f, 10.5f, 1000 + i * 600);
  EXPECT_GT(d.value(), 10.0f);
  EXPECT_FLOAT_EQ(d.update(12.0f, 12.0f, 200000), 12.0f);
}

// --- Held pour: real cases from the device log 2026-12-19 ---

static const float RELEASE_DROP = 0.1f;  // _levelDecreaseThreshold
static HeldPourDecision held(float base, float w, bool calm, uint64_t ms) {
  return HeldPourRules::decide(base, w, calm, ms, RELEASE_DROP);
}

TEST(HeldPourTest, RealHalfGlassIsReleasedImmediately) {
  // tap 1 16:47: baseline 11.124, settled at 10.9423
  EXPECT_TRUE(held(11.124f, 10.9423f, true, 600) == HeldPourDecision::Release);
}

TEST(HeldPourTest, ThermalSwingWaitsThenIsDroppedWhenWeightReturns) {
  // tap 2 14:43: baseline 18.2718, "pour" settled at 18.3674, 8 min later 18.2673
  EXPECT_TRUE(held(18.2718f, 18.3674f, true, 600) == HeldPourDecision::Wait);
  EXPECT_TRUE(held(18.2718f, 18.3674f, true, 300000) == HeldPourDecision::Wait);
  EXPECT_TRUE(held(18.2718f, 18.2673f, true, 462000) == HeldPourDecision::Cancel);
}

TEST(HeldPourTest, PourEndingAtTheOldBaselineIsDroppedAtOnce) {
  // tap 2 17:15: baseline 18.3581 (accepted after the 16:30 cancel), settled 18.3593
  EXPECT_TRUE(held(18.3581f, 18.3593f, true, 600) == HeldPourDecision::Cancel);
}

TEST(HeldPourTest, NotDecidedWhileTheWeightIsMoving) {
  EXPECT_TRUE(held(18.2718f, 18.2673f, false, 5000) == HeldPourDecision::Wait);
  EXPECT_TRUE(held(11.124f, 10.9423f, false, 5000) == HeldPourDecision::Wait);
}

TEST(HeldPourTest, ReleasedWhenHoldTimeIsOverAndWeightDidNotReturn) {
  // Small pour from a drifted-up level: ends between the two limits
  EXPECT_TRUE(held(18.2718f, 18.2f, true, 599999) == HeldPourDecision::Wait);
  EXPECT_TRUE(held(18.2718f, 18.2f, true, 600000) == HeldPourDecision::Release);
}

// --- Slow foamy pour from a drifted-up level, recorded 2026-12-19 17:35 (tap 1) ---
// Baseline 10.7007, weight had drifted up to ~10.96; the pour fell at a steady
// -0.007 kg/s for 47 s. The device (drift reference lagging 0.09 kg behind the
// rising weight) triggered late and recorded 0.312 L instead of ~0.41 L.

TEST(SlowDriftPourTest, TraceDocumentsLateTriggerAndUndercount) {
  int found = 0;
  for (const Trace& t : loadTraces()) {
    if (t.label != "pour_slow_drift") continue;
    found++;
    float peak = 0;
    for (size_t i = 0; i < t.relMs.size(); i++)
      if (t.relMs[i] >= -30000 && t.relMs[i] <= 0 && t.weight[i] > peak) peak = t.weight[i];
    const float last = 10.5624f;  // settled weight from data.csv; the trace ends 17 s earlier
    EXPECT_NEAR(peak, 10.9745f, 0.005f);          // where the pour really started
    EXPECT_GT(peak - last, 0.40f);                 // real pour
    EXPECT_GT((peak - last) - 0.3118f, 0.08f);     // what the device recorded was too low
    float steepest;
    replayTrigger(t, steepest);
    EXPECT_LT(steepest, MAX_POUR_SLOPE);           // only just inside the pour limit
    EXPECT_GT(steepest, -0.0075f);
    EXPECT_TRUE(held(t.baseline, last, true, 600) == HeldPourDecision::Release);
  }
  EXPECT_EQ(found, 1);
}

// --- Poured in rounds (foam), tap 3 2026-12-19 19:46 ---
// Two pours 5 s apart (0.336 L, 0.092 L) are one pour for the user.

TEST(HeldPourTest, PourStartingSoonAfterAHeldPourContinuesIt) {
  EXPECT_TRUE(HeldPourRules::continues(5000));
  EXPECT_TRUE(HeldPourRules::continues(20000));
  EXPECT_FALSE(HeldPourRules::continues(20001));
  EXPECT_FALSE(HeldPourRules::continues(600000));
}

// --- Disturbance on several scales at once, 2026-12-19 19:46 (taps 1-3) ---
// A pour was started on tap 3. At the same moment all three scales jumped in raw
// (-0.05..-0.11 kg), tap 3 then read +1.5 kg for 2 s. Taps 1 and 2 were logged
// as false pours. Data: test/data/disturbance_replay.csv (scale 0-based).

struct Sample { int scale; uint64_t t; float filtered; float raw; };

static std::vector<Sample> loadDisturbance() {
  std::vector<Sample> out;
  std::ifstream f(std::string(TEST_DATA_DIR) + "/disturbance_replay.csv");
  std::string line;
  std::getline(f, line);  // header
  while (std::getline(f, line)) {
    std::stringstream ss(line);
    std::string a, b, c, d;
    std::getline(ss, a, ','); std::getline(ss, b, ',');
    std::getline(ss, c, ','); std::getline(ss, d, ',');
    out.push_back({std::stoi(a), std::stoull(b), std::stof(c), std::stof(d)});
  }
  return out;
}

TEST(DisturbanceGuardTest, RealEventIsDetectedWhenTheScalesJumpTogether) {
  DisturbanceGuard g;
  uint64_t first = 0;
  uint8_t mask = 0;
  for (const Sample& s : loadDisturbance()) {
    const uint8_t m = g.update(s.scale, s.raw, s.filtered, s.t);
    if (m && !first) { first = s.t; mask = m; }
  }
  ASSERT_TRUE(first != 0);
  EXPECT_GE(first, 95103000u);   // nothing before the jump
  EXPECT_LE(first, 95104500u);
  EXPECT_GE(__builtin_popcount(mask), 2);
  // Held off when the old firmware started the false pours (tap 2, tap 1)
  DisturbanceGuard g2;
  bool at105010 = false, at105651 = false;
  for (const Sample& s : loadDisturbance()) {
    g2.update(s.scale, s.raw, s.filtered, s.t);
    if (s.t == 95105010 && s.scale == 1) at105010 = g2.active(s.t);
    if (s.t == 95105651 && s.scale == 1) at105651 = g2.active(s.t);
  }
  EXPECT_TRUE(at105010);
  EXPECT_TRUE(at105651);
}

TEST(DisturbanceGuardTest, QuietPeriodAndSingleScaleDoNotTrigger) {
  DisturbanceGuard all, alone;
  int quiet = 0, single = 0;
  for (const Sample& s : loadDisturbance()) {
    if (s.t < 95103000u && all.update(s.scale, s.raw, s.filtered, s.t)) quiet++;
    // tap 3 alone has +1.5 kg and +1.0 kg raw spikes, but nothing else moves
    if (s.scale == 2 && alone.update(s.scale, s.raw, s.filtered, s.t)) single++;
  }
  EXPECT_EQ(quiet, 0);
  EXPECT_EQ(single, 0);
}

TEST(DisturbanceGuardTest, TwoNormalPoursAtOnceAreNotADisturbance) {
  DisturbanceGuard g;
  int fired = 0;
  for (int i = 0; i < 100; i++) {  // two scales pouring -0.03 kg/s, one reading per 0.6 s
    const uint64_t t = 1000000 + i * 600;
    fired += g.update(0, 10.0f - 0.018f * i, 10.0f, t) != 0;
    fired += g.update(1, 18.0f - 0.018f * i, 18.0f, t + 100) != 0;
  }
  EXPECT_EQ(fired, 0);
}

TEST(DisturbanceGuardTest, HoldOffEndsAfterTheLastJump) {
  DisturbanceGuard g;
  g.update(0, 10.0f, 10.0f, 1000);
  g.update(1, 18.0f, 18.0f, 1000);
  EXPECT_EQ(g.update(0, 10.2f, 10.0f, 5000), 0);   // one scale only
  EXPECT_NE(g.update(1, 18.2f, 18.0f, 5500), 0);   // second scale within 2 s
  EXPECT_TRUE(g.active(10499));
  EXPECT_FALSE(g.active(10500));
}

// The pour trigger as in ChangeDetection, with the guard holding off pour hits.
// Returns trigger time (0 = none) for one scale inside [from, to).
static uint64_t replayWithGuard(int scale, float baseline, bool useGuard,
                                uint64_t from, uint64_t to,
                                float maxSlope = MAX_POUR_SLOPE) {
  DisturbanceGuard g;
  SlopeWindow w;
  DriftReference drift;
  int hits = 0;
  float seed = 0;  // the weight had sat above the old baseline for hours: the
                   // drift reference had followed it, it starts at the level before the event
  for (const Sample& s : loadDisturbance()) {
    g.update(s.scale, s.raw, s.filtered, s.t);
    if (s.scale != scale) continue;
    const uint32_t now = static_cast<uint32_t>(s.t - 95000000);
    if (seed == 0) seed = s.filtered;
    const float ref = drift.update(seed, s.filtered, now);
    (void)baseline;
    w.push(s.filtered, now);
    float sl;
    const bool valid = w.slope(sl);
    const bool pourLike = valid && sl < POUR_SLOPE_THRESHOLD && sl >= MIN_POUR_SLOPE && sl <= maxSlope;
    const bool below = s.filtered < ref - POUR_START_MIN_DROP;
    const bool held = useGuard && g.active(s.t);
    hits = (!held && pourLike && below) ? hits + 1 : 0;
    if (hits >= 2 && s.t >= from && s.t < to) return s.t;
  }
  return 0;
}

TEST(DisturbanceGuardTest, FalsePoursOnTap1And2AreHeldOffButTap3IsStillDetected) {
  const uint64_t from = 95100000, to = 95140000;
  // Without the guard the two other scales start a pour (what the old firmware logged)
  EXPECT_NE(replayWithGuard(0, 10.3023f, false, from, to), 0u);
  EXPECT_NE(replayWithGuard(1, 18.2564f, false, from, to), 0u);
  // With the guard they do not
  EXPECT_EQ(replayWithGuard(0, 10.3023f, true, from, to), 0u);
  EXPECT_EQ(replayWithGuard(1, 18.2564f, true, from, to), 0u);
  // The real pour on tap 3 is still detected while it is falling
  const uint64_t t3 = replayWithGuard(2, 7.2287f, true, from, to);
  EXPECT_NE(t3, 0u);
  EXPECT_LT(t3, 95123000u);  // the pour ends ~122.7 s
}

// --- Pour with a jolt at the start, tap 1, 2026-12-19 20:09 ---
// The weight had drifted up to ~10.59 kg (old baseline 10.2954). The pour began,
// a jolt added +0.15 kg to the filtered weight for ~4 s. The old rule compared
// with the old baseline (10.2954 + 0.4 = 10.6954), saw a "large increase" and
// Settling swallowed the pour (no pour logged). Data: test/data/jolt_pour_replay.csv

struct JoltSample { uint64_t t; float filtered; float raw; };

static std::vector<JoltSample> loadJolt() {
  std::vector<JoltSample> out;
  std::ifstream f(std::string(TEST_DATA_DIR) + "/jolt_pour_replay.csv");
  std::string line;
  std::getline(f, line);
  while (std::getline(f, line)) {
    std::stringstream ss(line);
    std::string a, b, c;
    std::getline(ss, a, ','); std::getline(ss, b, ','); std::getline(ss, c, ',');
    out.push_back({std::stoull(a), std::stof(b), std::stof(c)});
  }
  return out;
}

// Longest run of consecutive readings at or above ref + threshold
static int largeIncreaseRun(bool followDrift) {
  const float baseline = 10.2954f, threshold = 0.4f;
  DriftReference drift;
  float seed = 0;
  int run = 0, longest = 0;
  for (const JoltSample& s : loadJolt()) {
    if (seed == 0) seed = s.filtered;  // the weight had sat at this level for a while
    const float ref = drift.update(seed, s.filtered, static_cast<uint32_t>(s.t - 96000000));
    const float level = followDrift ? ref : baseline;
    run = (s.filtered >= level + threshold) ? run + 1 : 0;
    if (run > longest) longest = run;
  }
  return longest;
}

TEST(JoltPourTest, OldRuleSawALargeIncrease) {
  EXPECT_GE(largeIncreaseRun(false), 3);  // what the device did
}

TEST(JoltPourTest, DriftLevelRuleDoesNotSeeALargeIncrease) {
  EXPECT_LT(largeIncreaseRun(true), 3);
}

TEST(JoltPourTest, PourIsStillDetectedAndStartsFromTheDriftedLevel) {
  DriftReference drift;
  SlopeWindow w;
  float seed = 0;
  int hits = 0;
  uint64_t trigger = 0;
  float preLevel = 0, last = 0;
  for (const JoltSample& s : loadJolt()) {
    if (seed == 0) seed = s.filtered;
    const uint32_t now = static_cast<uint32_t>(s.t - 96000000);
    const float ref = drift.update(seed, s.filtered, now);
    w.push(s.filtered, now);
    float sl;
    const bool pourLike = w.slope(sl) && sl < POUR_SLOPE_THRESHOLD && sl >= MIN_POUR_SLOPE && sl <= MAX_POUR_SLOPE;
    hits = (pourLike && s.filtered < ref - POUR_START_MIN_DROP) ? hits + 1 : 0;
    if (hits >= 2 && !trigger) { trigger = s.t; preLevel = ref; }
    last = s.filtered;
  }
  ASSERT_TRUE(trigger != 0);
  EXPECT_NEAR(preLevel, 10.59f, 0.03f);    // measured from where the weight sat
  EXPECT_GT(preLevel - last, 0.25f);       // a real drop follows (trace ends before it settles)
}

// Longest time the filtered weight stayed continuously at or above the old limit
static uint64_t longestAboveOldLimitMs() {
  const float limit = 10.2954f + 0.4f;
  uint64_t since = 0, longest = 0;
  bool above = false;
  for (const JoltSample& s : loadJolt()) {
    if (s.filtered >= limit) {
      if (!above) { since = s.t; above = true; }
      if (s.t - since > longest) longest = s.t - since;
    } else {
      above = false;
    }
  }
  return longest;
}

TEST(JoltPourTest, TheJoltIsTooShortToChangeTheStableLevel) {
  const uint64_t ms = longestAboveOldLimitMs();
  EXPECT_GT(ms, 1000u);   // it did exceed the limit (this is what fooled the old rule)
  EXPECT_LT(ms, 8000u);   // but far shorter than the 8 s a real addition must hold
}

// The Stable large-increase confirmation as in ChangeDetection: only calm
// readings count, they must span 8 s and be at least 3. Returns the time the
// increase is confirmed (0 = never).
struct IncSample { uint64_t t; float filtered; float raw; };

static uint64_t increaseConfirmedAt(const std::vector<IncSample>& v, float limit) {
  int readings = 0;
  uint64_t since = 0;
  for (const IncSample& s : v) {
    if (s.filtered >= limit) {
      if (DisturbanceGuard::isCalm(s.raw, s.filtered)) {
        if (readings == 0) since = s.t;
        readings++;
        if (readings >= 3 && s.t - since >= 8000) return s.t;
      }
    } else {
      readings = 0;
    }
  }
  return 0;
}

TEST(JoltPourTest, CalmRuleRejectsTheJoltEvenAgainstTheOldLimit) {
  std::vector<IncSample> v;
  for (const JoltSample& s : loadJolt()) v.push_back({s.t, s.filtered, s.raw});
  EXPECT_EQ(increaseConfirmedAt(v, 10.2954f + 0.4f), 0u);
}

TEST(JoltPourTest, WeightReallyAddedIsConfirmedAfterItSettles) {
  // +0.6 kg step at 20 s; the filter follows with a lag, raw is steady
  std::vector<IncSample> v;
  float filt = 10.0f;
  uint64_t confirmed = 0;
  for (int i = 0; i < 120; i++) {  // one reading per 0.6 s, 72 s
    const uint64_t t = 1000000 + i * 600;
    const float raw = i < 33 ? 10.0f : 10.6f;
    filt += (raw - filt) * 0.15f;
    v.push_back({t, filt, raw});
  }
  confirmed = increaseConfirmedAt(v, 10.0f + 0.4f);
  ASSERT_TRUE(confirmed != 0);
  EXPECT_LT(confirmed - (1000000 + 33 * 600), 30000u);  // within 30 s of the step
}

// --- Slow pour from a drifted-up level, tap 1, 2026-12-20 17:06 (device time) ---
// A 35 cl glass. The weight had crept up ~0.13 kg above the stable level
// (9.96) with the fridge cycle, two common disturbances hit just before the
// pour, then the weight fell steadily at -0.0055 kg/s for ~45 s. That is just
// above the -0.006 limit, so POURING was not shown until the pour was almost
// over (weight 9.889 of a fall from ~10.10 to 9.857) and the drift reference
// (10.0105, lagging the rising weight) made the recorded pour 0.152 L instead of
// ~0.24 L. Data: test/data/slow_pour_replay.csv (all taps, scale 0-based).
//
// A sweep of the limit over every trace on the device (boots 7-11, one week,
// 17 recorded pours) gave the number of triggers without a recorded pour:
//   -0.006: 1   -0.005: 1   -0.004: 2   -0.0035: 3   -0.003: 4   -0.0025/-0.002: 5
// (-0.005 added no false trigger, -0.004 added the first one.)

static std::vector<Sample> loadSlowPour() {
  std::vector<Sample> out;
  std::ifstream f(std::string(TEST_DATA_DIR) + "/slow_pour_replay.csv");
  std::string line;
  std::getline(f, line);  // header
  while (std::getline(f, line)) {
    std::stringstream ss(line);
    std::string a, b, c, d;
    std::getline(ss, a, ','); std::getline(ss, b, ',');
    std::getline(ss, c, ','); std::getline(ss, d, ',');
    out.push_back({std::stoi(a), std::stoull(b), std::stof(c), std::stof(d)});
  }
  return out;
}

// Pour trigger for tap 1 as ChangeDetection does it. The drift reference is the
// value the device had (prePour 10.0105 in data.csv); the window is too short
// to rebuild it.
static uint64_t slowPourTrigger(float maxSlope) {
  const float deviceRef = 10.0105f;
  DisturbanceGuard g;
  SlopeWindow w;
  int hits = 0;
  for (const Sample& s : loadSlowPour()) {
    g.update(s.scale, s.raw, s.filtered, s.t);
    if (s.scale != 0) continue;
    w.push(s.filtered, s.t);
    float sl;
    const bool pourLike = w.slope(sl) && sl < POUR_SLOPE_THRESHOLD &&
                          sl >= MIN_POUR_SLOPE && sl <= maxSlope;
    const bool below = s.filtered < deviceRef - POUR_START_MIN_DROP;
    hits = (!g.active(s.t) && pourLike && below) ? hits + 1 : 0;
    if (hits >= 2) return s.t;
  }
  return 0;
}

TEST(SlowPourLimitTest, ReplayReproducesTheLateTriggerOfTheDevice) {
  EXPECT_EQ(slowPourTrigger(-0.006f), 24613761u);  // POURING in data.csv
}

TEST(SlowPourLimitTest, LimitMinus0005TriggersAbout18SecondsEarlier) {
  const uint64_t now = slowPourTrigger(-0.006f);
  const uint64_t earlier = slowPourTrigger(-0.005f);
  ASSERT_NE(earlier, 0u);
  EXPECT_GE(now - earlier, 15000u);
  EXPECT_LE(now - earlier, 20000u);
  // still after the pour began (~24.575 M ms, 24.57 M is the start jolt)
  EXPECT_GT(earlier, 24575000u);
}

TEST(SlowPourLimitTest, LowerLimitsDoNotHelpThisPourFurther) {
  // From here the weight must be 0.02 kg below the reference, which it only is
  // at 9.99 kg. The reference, not the limit, now decides.
  const uint64_t at5 = slowPourTrigger(-0.005f);
  EXPECT_EQ(slowPourTrigger(-0.004f), at5);
  EXPECT_EQ(slowPourTrigger(-0.003f), at5);
  EXPECT_EQ(slowPourTrigger(-0.002f), at5);
}

TEST(SlowPourLimitTest, TheRealFallIsLargerThanTheRecordedPour) {
  float before = 0, last = 0;
  for (const Sample& s : loadSlowPour()) {
    if (s.scale != 0) continue;
    if (s.t <= 24544246u) before = s.filtered;  // calm, just before the jolts
    last = s.filtered;
  }
  EXPECT_NEAR(before, 10.094f, 0.005f);
  EXPECT_NEAR(last, 9.858f, 0.005f);
  // the device recorded 0.152 kg (10.0105 -> 9.858): the reference lagged
  EXPECT_GT(before - last, 0.152f + 0.07f);
}

TEST(SlowPourLimitTest, LimitMinus0005StillIgnoresRecordedThermalAndQuietTraces) {
  int checked = 0, poursFound = 0;
  for (const Trace& t : loadTraces()) {
    float steepest;
    const long trig = replayTrigger(t, steepest, true, -0.005f);
    if (t.label == "thermal" || t.label == "quiet" || t.label == "phantom") {
      checked++;
      EXPECT_EQ(trig, 0x7fffffff) << t.id << " false pour trigger";
    } else if (t.label == "pour") {
      poursFound++;
      EXPECT_LE(trig, 0) << t.id << " pour not detected in time";
    }
  }
  EXPECT_EQ(checked, 10);
  EXPECT_EQ(poursFound, 4);
}

TEST(SlowPourLimitTest, LimitMinus0005StillHoldsOffTheJoltFalsePours) {
  const uint64_t from = 95100000, to = 95140000;
  EXPECT_EQ(replayWithGuard(0, 10.3023f, true, from, to, -0.005f), 0u);
  EXPECT_EQ(replayWithGuard(1, 18.2564f, true, from, to, -0.005f), 0u);
  EXPECT_NE(replayWithGuard(2, 7.2287f, true, from, to, -0.005f), 0u);
}

// --- Level a pour started from (PourStartLevel) ---

// Replays a recorded pour and returns the start level found at the trigger.
// ref = drift reference at the trigger.
static float startLevelAtTrigger(const Trace& t, float& ref) {
  SlopeWindow w;
  DriftReference drift;
  PourStartLevel psl;
  int hits = 0;
  for (size_t i = 0; i < t.relMs.size(); i++) {
    const uint32_t now = static_cast<uint32_t>(t.relMs[i] + 100000);
    ref = drift.update(t.baseline, t.weight[i], now);
    w.push(t.weight[i], now);
    psl.push(t.weight[i], true, now);  // these traces have no raw column
    float s;
    const bool pourLike = w.slope(s) && s < POUR_SLOPE_THRESHOLD && s >= MIN_POUR_SLOPE && s <= MAX_POUR_SLOPE;
    hits = (pourLike && t.weight[i] < ref - POUR_START_MIN_DROP) ? hits + 1 : 0;
    if (hits >= 2) return psl.level(ref);
  }
  return -1;
}

TEST(PourStartLevelTest, NormalPoursStartWhereTheReferenceAlreadyIs) {
  int n = 0;
  for (const Trace& t : loadTraces()) {
    if (t.label != "pour") continue;
    n++;
    float ref = 0;
    const float level = startLevelAtTrigger(t, ref);
    EXPECT_NEAR(level, ref, 0.01f) << t.id;
  }
  EXPECT_EQ(n, 4);
}

TEST(PourStartLevelTest, SlowPourFromADriftedUpLevelStartsAtTheRealTop) {
  // 2026-12-19 17:35: the reference lagged 0.25 kg behind a weight that had
  // drifted up, the pour really started at 10.9745 (the recorded pour 0.312 L,
  // the real one ~0.41 L).
  int n = 0;
  for (const Trace& t : loadTraces()) {
    if (t.label != "pour_slow_drift") continue;
    n++;
    float ref = 0;
    const float level = startLevelAtTrigger(t, ref);
    EXPECT_NEAR(level, 10.9745f, 0.01f);
    EXPECT_GT(level - ref, 0.2f);
  }
  EXPECT_EQ(n, 1);
}

TEST(PourStartLevelTest, JoltBeforeThePourIsNotTakenForTheTop) {
  // 2026-12-20 17:06 tap 1: the filtered weight was dragged +0.03 kg by a jolt.
  // The weight before the jolts was ~10.094, the real fall began at ~10.10.
  PourStartLevel psl;
  PourStartLevel loose;  // calm limit of the large-increase rule (0.05)
  uint64_t trigger = 0;
  {
    DisturbanceGuard g;
    SlopeWindow w;
    int hits = 0;
    for (const Sample& s : loadSlowPour()) {
      g.update(s.scale, s.raw, s.filtered, s.t);
      if (s.scale != 0) continue;
      w.push(s.filtered, s.t);
      psl.push(s.filtered, PourStartLevel::isCalm(s.raw, s.filtered), s.t);
      loose.push(s.filtered, DisturbanceGuard::isCalm(s.raw, s.filtered), s.t);
      float sl;
      const bool pourLike = w.slope(sl) && sl < POUR_SLOPE_THRESHOLD && sl >= MIN_POUR_SLOPE && sl <= -0.005f;
      hits = (!g.active(s.t) && pourLike && s.filtered < 10.0105f - POUR_START_MIN_DROP) ? hits + 1 : 0;
      if (hits >= 2) { trigger = s.t; break; }
    }
  }
  ASSERT_NE(trigger, 0u);
  EXPECT_NEAR(psl.level(10.0105f), 10.10f, 0.02f);
  EXPECT_GT(loose.level(10.0105f), 10.12f);  // documents why the limit is 0.03, not 0.05
  // vs the 9.858 kg the weight ended at: ~0.24 kg, the drift reference gave 0.152
  EXPECT_GT(psl.level(10.0105f) - 9.858f, 0.23f);
}

TEST(PourStartLevelTest, SteadyWeightThenFallGivesTheSteadyLevel) {
  PourStartLevel psl;
  uint64_t t = 1000000;
  for (int i = 0; i < 60; i++, t += 1000) psl.push(12.0f, true, t);
  for (int i = 0; i < 20; i++, t += 1000) psl.push(12.0f - 0.01f * i, true, t);
  EXPECT_NEAR(psl.level(11.5f), 12.0f, 0.001f);
}

TEST(PourStartLevelTest, RisingThermalDriftBeforeThePourIsFollowedToTheTop) {
  PourStartLevel psl;
  uint64_t t = 1000000;
  for (int i = 0; i < 60; i++, t += 1000) psl.push(12.0f + 0.0005f * i, true, t);  // +0.03 kg
  const float top = 12.0f + 0.0005f * 59;
  for (int i = 0; i < 20; i++, t += 1000) psl.push(top - 0.01f * (i + 1), true, t);
  EXPECT_NEAR(psl.level(11.0f), top, 0.001f);
}

TEST(PourStartLevelTest, NotCalmReadingsAreIgnored) {
  PourStartLevel psl;
  uint64_t t = 1000000;
  for (int i = 0; i < 30; i++, t += 1000) psl.push(12.0f, true, t);
  psl.push(12.5f, false, t); t += 1000;  // spike
  for (int i = 0; i < 10; i++, t += 1000) psl.push(12.0f - 0.01f * i, true, t);
  EXPECT_NEAR(psl.level(11.0f), 12.0f, 0.001f);
}

TEST(PourStartLevelTest, TooLittleHistoryFallsBackToTheReference) {
  PourStartLevel psl;
  EXPECT_FLOAT_EQ(psl.level(7.5f), 7.5f);
  psl.push(8.0f, true, 1000);
  psl.push(8.0f, true, 2000);
  EXPECT_FLOAT_EQ(psl.level(7.5f), 7.5f);
  psl.push(8.0f, true, 3000);
  EXPECT_FLOAT_EQ(psl.level(7.5f), 8.0f);
  psl.clear();
  EXPECT_FLOAT_EQ(psl.level(7.5f), 7.5f);
}

TEST(PourStartLevelTest, WeightThatWasLowerBeforeTheFallIsNotPartOfIt) {
  // 5 min at 10.0, a step up to 10.3 (keg touched), then a fall: the pour
  // started from the step, not from the old level.
  PourStartLevel psl;
  uint64_t t = 1000000;
  for (int i = 0; i < 30; i++, t += 1000) psl.push(10.0f, true, t);
  for (int i = 0; i < 30; i++, t += 1000) psl.push(10.3f, true, t);
  for (int i = 0; i < 15; i++, t += 1000) psl.push(10.3f - 0.01f * (i + 1), true, t);
  EXPECT_NEAR(psl.level(10.0f), 10.3f, 0.001f);
}

// --- Slow, steady fall (SlowFall) ---
// tap 1, 2026-12-20 17:36 (device time): a 40 cl glass poured very slowly. The
// weight fell from 9.603 to 9.438 kg over ~60 s, first at only -0.0023 kg/s,
// later -0.005. The 5 s window needs -0.005, so POURING came at 122.7 s with
// half of the fall already done. Case 0 of test/data/slow_fall_replay.csv.
// Cases 1 and 2: tap 1, 2026-12-19 20:56 and 2026-12-20 17:28 - a steady fall
// of ~0.2 kg over 1-1.5 min at -0.0034 kg/s that the device logged as
// WEIGHT_CHANGE_DETECTED / SLOW_DECREASE (no pour). The slope is the same.

struct FallSample { int cs; uint64_t t; float filtered; float raw; };

static std::vector<FallSample> loadSlowFall(int cs) {
  std::vector<FallSample> out;
  std::ifstream f(std::string(TEST_DATA_DIR) + "/slow_fall_replay.csv");
  std::string line;
  std::getline(f, line);  // header
  while (std::getline(f, line)) {
    std::stringstream ss(line);
    std::string a, b, c, d;
    std::getline(ss, a, ','); std::getline(ss, b, ',');
    std::getline(ss, c, ','); std::getline(ss, d, ',');
    if (std::stoi(a) == cs) out.push_back({cs, std::stoull(b), std::stof(c), std::stof(d)});
  }
  return out;
}

// First time SlowFall reports a fall (0 = never)
static uint64_t slowFallAt(int cs) {
  SlowFall sf;
  for (const FallSample& s : loadSlowFall(cs)) {
    sf.push(s.filtered, s.t);
    if (sf.detected()) return s.t;
  }
  return 0;
}

// The pour trigger of the device (5 s window, below the reference, two hits),
// optionally with SlowFall as a second way to see a pour.
static uint64_t slowPour2Trigger(bool withSlowFall) {
  SlopeWindow w;
  SlowFall sf;
  DriftReference drift;
  int hits = 0;
  for (const FallSample& s : loadSlowFall(0)) {
    const float ref = drift.update(9.5827f, s.filtered, static_cast<uint32_t>(s.t));
    w.push(s.filtered, s.t);
    sf.push(s.filtered, s.t);
    float sl;
    const bool a = w.slope(sl) && sl < POUR_SLOPE_THRESHOLD && sl >= MIN_POUR_SLOPE && sl <= MAX_POUR_SLOPE;
    const bool b = withSlowFall && sf.detected();
    hits = ((a || b) && s.filtered < ref - POUR_START_MIN_DROP) ? hits + 1 : 0;
    if (hits >= 2) return s.t;
  }
  return 0;
}

TEST(SlowFallTest, ReplayReproducesTheLateTriggerOfTheDevice) {
  EXPECT_EQ(slowPour2Trigger(false), 122718u);  // POURING in data.csv
}

TEST(SlowFallTest, SteadySlowPourIsSeenAbout10SecondsEarlier) {
  const uint64_t late = slowPour2Trigger(false);
  const uint64_t early = slowPour2Trigger(true);
  ASSERT_NE(early, 0u);
  EXPECT_GE(late - early, 8000u);
  EXPECT_GT(early, 100000u);  // not before the pour began (the top is at ~96 s)
}

TEST(SlowFallTest, SteadyFallsOfTheTwoSlowDecreasesAreSeenToo) {
  EXPECT_NE(slowFallAt(1), 0u);
  EXPECT_NE(slowFallAt(2), 0u);
}

TEST(SlowFallTest, NothingBeforeThePourStartsInTheTrace) {
  // 62-94 s of case 0 is flat / rising (thermal), no fall may be reported
  SlowFall sf;
  for (const FallSample& s : loadSlowFall(0)) {
    if (s.t > 98000) break;
    sf.push(s.filtered, s.t);
    EXPECT_FALSE(sf.detected()) << s.t;
  }
}

TEST(SlowFallTest, FridgeRampsAndNoiseAreNotAFall) {
  // a thermal ramp down of 0.3 kg in 10 min (-0.0005 kg/s) with noise
  SlowFall sf;
  int seen = 0;
  for (int i = 0; i < 600; i++) {
    const float noise = 0.004f * ((i * 7919) % 11 - 5) / 5.0f;
    sf.push(12.0f - 0.0005f * i + noise, 1000000 + i * 1000);
    seen += sf.detected();
  }
  EXPECT_EQ(seen, 0);
  // a quiet weight with noise
  SlowFall quiet;
  for (int i = 0; i < 300; i++) {
    const float noise = 0.01f * ((i * 7919) % 11 - 5) / 5.0f;
    quiet.push(12.0f + noise, 2000000 + i * 1000);
    EXPECT_FALSE(quiet.detected());
  }
}

TEST(SlowFallTest, RisingWeightIsNotAFall) {
  SlowFall sf;
  for (int i = 0; i < 60; i++) {
    sf.push(12.0f + 0.003f * i, 1000000 + i * 1000);
    EXPECT_FALSE(sf.detected());
  }
}

TEST(SlowFallTest, ShortStepDownAndFlatIsNotAFall) {
  // keg touched: -0.06 kg in 3 s, then flat. Not a straight line over 15 s.
  SlowFall sf;
  for (int i = 0; i < 40; i++) sf.push(12.0f, 1000000 + i * 1000);
  for (int i = 0; i < 3; i++) sf.push(12.0f - 0.02f * (i + 1), 1040000 + i * 1000);
  int seen = 0;
  for (int i = 0; i < 40; i++) {
    sf.push(11.94f, 1043000 + i * 1000);
    seen += sf.detected();
  }
  EXPECT_EQ(seen, 0);
}

TEST(SlowFallTest, NeedsAFullWindowAndSmallFallsDoNotCount) {
  SlowFall sf;
  for (int i = 0; i < 9; i++) sf.push(12.0f - 0.01f * i, 1000000 + i * 1000);  // 8 s
  EXPECT_FALSE(sf.detected());
  SlowFall small;
  for (int i = 0; i < 30; i++) small.push(12.0f - 0.0015f * i, 1000000 + i * 1000);  // -0.0015 kg/s
  EXPECT_FALSE(small.detected());
  SlowFall exact;
  for (int i = 0; i < 30; i++) exact.push(12.0f - 0.004f * i, 1000000 + i * 1000);  // 0.06 kg in 15 s
  EXPECT_TRUE(exact.detected());
}

// --- 40 cl pour on tap 2 that was swallowed by Settling, 2026-12-21 19:35 UTC ---
// Pouring started a jolt that hit all three scales and went on for ~28 s (raw of
// tap 2 swinging +-0.5 kg, the other two scales jumping with it). The common
// disturbance guard therefore held off the pour start for ~29 s. Meanwhile the
// weight of tap 2 fell 0.1 kg below the stable level (18.3245) and the Stable
// state's "slow decrease" rule (3 readings below stable - 0.1 kg) sent it to
// Settling with no pour logged; the new stable level 17.9253 was adopted
// silently, 0.399 kg (40 cl) lower.
// Data: test/data/disturbed_pour_replay.csv (device trace, all scales, 0-based) and
// test/data/disturbed_pour_device_timeline.csv (what the device reported meanwhile,
// from InfluxDB: Stable -> Settling at 19:35:43.9 -> Stable at 19:36:19).

static std::vector<Sample> loadDisturbedPour() {
  std::vector<Sample> out;
  std::ifstream f(std::string(TEST_DATA_DIR) + "/disturbed_pour_replay.csv");
  std::string line;
  std::getline(f, line);  // header
  while (std::getline(f, line)) {
    std::stringstream ss(line);
    std::string a, b, c, d;
    std::getline(ss, a, ','); std::getline(ss, b, ',');
    std::getline(ss, c, ','); std::getline(ss, d, ',');
    out.push_back({std::stoi(a), std::stoull(b), std::stof(c), std::stof(d)});
  }
  return out;
}

struct StableOutcome {
  uint64_t pourAt = 0;      // POURING triggered (0 = never)
  uint64_t settlingAt = 0;  // sent to Settling by the slow decrease rule (0 = never)
  float startLevel = 0;     // level the pour is measured from
};

// The Stable state of ChangeDetection for one scale (pour trigger and the slow
// decrease rule), fed with the recorded readings of all scales. Stops at the
// first outcome. gateSlowDecrease: the slow decrease rule does not count while a
// common disturbance holds off pour starts.
static StableOutcome replayStable(int scale, float stable, float driftSeed, bool useGuard,
                                  bool gateSlowDecrease) {
  StableOutcome o;
  DisturbanceGuard g;
  SlopeWindow w;
  SlowFall sf;
  DriftReference drift;
  PourStartLevel psl;
  int hits = 0, steep = 0;
  for (const Sample& s : loadDisturbedPour()) {
    g.update(s.scale, s.raw, s.filtered, s.t);
    if (s.scale != scale) continue;
    const float ref = drift.update(driftSeed, s.filtered, static_cast<uint32_t>(s.t));
    w.push(s.filtered, s.t);
    sf.push(s.filtered, s.t);
    psl.push(s.filtered, PourStartLevel::isCalm(s.raw, s.filtered), s.t);
    float sl;
    const bool pourLike = w.slope(sl) && sl < POUR_SLOPE_THRESHOLD && sl >= MIN_POUR_SLOPE && sl <= MAX_POUR_SLOPE;
    const bool held = useGuard && g.active(s.t);
    const bool below = s.filtered < ref - POUR_START_MIN_DROP;
    hits = (!held && (pourLike || sf.detected()) && below) ? hits + 1 : 0;
    if (hits >= 2) {
      o.pourAt = s.t;
      o.startLevel = psl.level(ref);
      return o;
    }
    if (s.filtered <= stable - 0.1f) {
      steep = (gateSlowDecrease && held) ? 0 : steep + 1;
      if (steep >= 3) {
        o.settlingAt = s.t;
        return o;
      }
    } else {
      steep = 0;
    }
  }
  return o;
}

static const float DP_STABLE = 18.3245f;  // stable weight of tap 2 before the pour
static const float DP_SEED = 18.2894f;    // drift reference of tap 2 before the event (InfluxDB)
static const float DP_FINAL = 17.9253f;   // stable weight after the pour

TEST(DisturbedPourTest, ReplayReproducesWhatTheDeviceDid) {
  // Slow decrease rule, no gate: Settling at 19:35:43.9 = trace uptime ~5182 s
  const StableOutcome o = replayStable(1, DP_STABLE, DP_SEED, true, false);
  EXPECT_EQ(o.pourAt, 0u);
  EXPECT_NE(o.settlingAt, 0u);
  EXPECT_NEAR(static_cast<double>(o.settlingAt), 5181535.0, 1500.0);
}

TEST(DisturbedPourTest, PourIsDetectedWhenTheSlowDecreaseRuleWaitsForTheHoldOff) {
  const StableOutcome o = replayStable(1, DP_STABLE, DP_SEED, true, true);
  EXPECT_EQ(o.settlingAt, 0u);
  ASSERT_NE(o.pourAt, 0u);
  EXPECT_GT(o.pourAt, 5192000u);          // after the hold-off ended (~5192.3 s)
  EXPECT_LT(o.pourAt, 5200000u);          // while the weight is still falling
  // Pour measured from the level before it: 40 cl poured, 0.399 kg lost
  EXPECT_NEAR(o.startLevel, 18.30f, 0.03f);
  EXPECT_NEAR(o.startLevel - DP_FINAL, 0.38f, 0.04f);
}

TEST(DisturbedPourTest, WithoutTheGuardTap2IsSeenEarlierAndTheNeighboursStayQuiet) {
  // In this event the neighbours would not start a pour even without the guard,
  // so it is the guard's hold-off (29 s here) that delays tap 2, not a needed
  // protection. The guard is still needed for 2026-12-19, where taps 1 and 2 were
  // logged as false pours (FalsePoursOnTap1And2AreHeldOff... above).
  const StableOutcome t2 = replayStable(1, DP_STABLE, DP_SEED, false, false);
  ASSERT_NE(t2.pourAt, 0u);
  EXPECT_LT(t2.pourAt, 5180000u);  // ~14 s after the jolt, 12 s earlier than with the guard
  EXPECT_NEAR(t2.startLevel, 18.30f, 0.03f);
  EXPECT_EQ(replayStable(0, 9.1912f, 9.19f, false, false).pourAt, 0u);
  EXPECT_EQ(replayStable(2, 6.8990f, 6.90f, false, false).pourAt, 0u);
}

TEST(DisturbedPourTest, NeighbouringTapsDoNotStartAPour) {
  // Tap 1 (9.19 kg) and tap 3 (6.90 kg) are only shaken, they must not pour
  EXPECT_EQ(replayStable(0, 9.1912f, 9.19f, true, true).pourAt, 0u);
  EXPECT_EQ(replayStable(2, 6.8990f, 6.90f, true, true).pourAt, 0u);
}

// --- Keg-to-keg transfer from tap 2, 2026-12-23 11:47-12:09 UTC ---
// About 3 kg moved from tap 2 to a small keg (user's estimate 3.5 L). The CO2 ran
// out near the end, the pressure dropped and the cartridge was changed. The
// couplings were hard to get loose; the coupling is pressed onto the keg, which
// adds load for a moment (raw +0.2..+17 kg) and shakes all scales. The flow then came in bursts because the pressure in the
// receiving vessel was released by hand. Not a normal pour: a worst case of
// jolts, stops and restarts. The device (build 7120233) registered, on tap 2:
//   POUR_COMPLETED 2.320 L (split into six 0.387 L events), 0.164, 0.112,
//   0.430 (two events), 0.312 = 3.338 L in total,
// and on tap 3 three pours of 0.74 L in total (its weight really fell 0.73 kg
// while tap 1 gained 0.7 kg; the cause is not known, probably the rack or hoses). From the trace tap 2 lost ~3.0 kg: the registered volume is ~0.3 L too
// much because the big pour was measured from 18.136 kg while the weight had sat
// at 17.90 kg before it: after the first jolt (11:54:14) the reading stayed
// ~0.16 kg too high for 25+ s with raw and filtered agreeing, so PourStartLevel
// took it for the real level (see StartLevelTakesTheLiftedReading below).
// Data: test/data/co2_transfer_replay.csv (device trace, scale 0-based, gaps of up
// to 80 s where no event trace was running) and test/data/co2_transfer_events.csv
// (event log rows of the period; column 3 scale, 4 type, 14 pour volume in L).

static std::vector<Sample> loadSamples(const char* file) {
  std::vector<Sample> out;
  std::ifstream f(std::string(TEST_DATA_DIR) + "/" + file);
  std::string line;
  std::getline(f, line);  // header
  while (std::getline(f, line)) {
    std::stringstream ss(line);
    std::string a, b, c, d;
    std::getline(ss, a, ','); std::getline(ss, b, ',');
    std::getline(ss, c, ','); std::getline(ss, d, ',');
    out.push_back({std::stoi(a), std::stoull(b), std::stof(c), std::stof(d)});
  }
  return out;
}

static float medianFiltered(const std::vector<Sample>& v, int scale, uint64_t from, uint64_t to) {
  std::vector<float> w;
  for (const Sample& s : v) if (s.scale == scale && s.t >= from && s.t <= to) w.push_back(s.filtered);
  if (w.empty()) return NAN;
  std::sort(w.begin(), w.end());
  return w[w.size() / 2];
}

static double registeredPourLitres(int scale) {
  std::ifstream f(std::string(TEST_DATA_DIR) + "/co2_transfer_events.csv");
  std::string line;
  double sum = 0;
  while (std::getline(f, line)) {
    std::vector<std::string> c;
    std::stringstream ss(line);
    std::string x;
    while (std::getline(ss, x, ',')) c.push_back(x);
    if (c.size() > 13 && c[3] == "POUR_COMPLETED" && std::stoi(c[2]) == scale) sum += std::stod(c[13]);
  }
  return sum;
}

TEST(Co2TransferTest, Tap2LostAbout3KgAccordingToTheScale) {
  const std::vector<Sample> v = loadSamples("co2_transfer_replay.csv");
  const float before = medianFiltered(v, 1, 2317000, 2345000);  // quiet, before the jolts
  const float after = medianFiltered(v, 1, 3320000, 3345000);   // after the last pour
  EXPECT_NEAR(before, 17.90f, 0.03f);
  EXPECT_NEAR(after, 14.89f, 0.03f);
  EXPECT_NEAR(before - after, 3.01f, 0.06f);
}

TEST(Co2TransferTest, EventLogTotalsOfTheDeviceBuild7120233) {
  EXPECT_NEAR(registeredPourLitres(2), 3.338, 0.001);
  EXPECT_NEAR(registeredPourLitres(3), 0.737, 0.001);
}

// KNOWN DEVIATION: the registered volume is more than the weight lost. When the
// pour start level is taken from the quiet weight (17.90 instead of 18.136 kg)
// this should be within 0.1 L: change the bounds to 0.0..0.1 then.
TEST(Co2TransferTest, RegisteredVolumeIsAbout03LitresMoreThanTheWeightLost) {
  const std::vector<Sample> v = loadSamples("co2_transfer_replay.csv");
  const double lost = medianFiltered(v, 1, 2317000, 2345000) - medianFiltered(v, 1, 3320000, 3345000);
  const double over = registeredPourLitres(2) - lost;
  EXPECT_GT(over, 0.2);
  EXPECT_LT(over, 0.4);
}

TEST(Co2TransferTest, AllThreeScalesAreShakenManyTimes) {
  DisturbanceGuard g;
  int starts = 0;
  float maxRawSwing = 0;
  float prev[3] = {NAN, NAN, NAN};
  for (const Sample& s : loadSamples("co2_transfer_replay.csv")) {
    if (g.update(s.scale, s.raw, s.filtered, s.t)) starts++;
    if (!std::isnan(prev[s.scale])) maxRawSwing = std::max(maxRawSwing, fabsf(s.raw - prev[s.scale]));
    prev[s.scale] = s.raw;
  }
  printf("common disturbance starts: %d, largest raw step %f\n", starts, maxRawSwing);
  EXPECT_GE(starts, 5);
  EXPECT_GT(maxRawSwing, 2.0f);
}

// KNOWN LIMIT: PourStartLevel keeps only calm readings and walks back from the
// trigger (2471201 ms) to the top of the fall. The lifted weight after the jolt
// is calm (raw ~ filtered), so the start level is 18.13 kg, not the 17.90 kg of
// before. The same rule is right when the weight really rose (tap 1, 2026-12-20,
// slow_pour_replay), so it cannot simply be capped near the stable level.
TEST(Co2TransferTest, StartLevelTakesTheLiftedReading) {
  PourStartLevel psl;
  for (const Sample& s : loadSamples("co2_transfer_replay.csv")) {
    if (s.scale != 1 || s.t > 2471201) continue;
    psl.push(s.filtered, PourStartLevel::isCalm(s.raw, s.filtered), s.t);
  }
  EXPECT_NEAR(psl.level(17.98f), 18.13f, 0.03f);
}
