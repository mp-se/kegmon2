#include <gtest/gtest.h>

#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "slope_window.hpp"

// Pour trigger limits as configured in KegConfig (kg/s)
static const float POUR_SLOPE_THRESHOLD = -0.001f;
static const float MIN_POUR_SLOPE = -0.15f;   // fastest realistic pour
static const float MAX_POUR_SLOPE = -0.006f;  // slowest realistic pour (was -0.008)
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
static long replayTrigger(const Trace& t, float& steepest, bool requireBelowBaseline = true) {
  SlopeWindow w;
  int hits = 0;
  steepest = 0;
  long trigger = 0x7fffffff;
  for (size_t i = 0; i < t.relMs.size(); i++) {
    w.push(t.weight[i], static_cast<uint64_t>(t.relMs[i] + 100000));
    float s;
    const bool valid = w.slope(s);
    if (valid && s < steepest) steepest = s;
    const bool pourLike = valid && s < POUR_SLOPE_THRESHOLD &&
                          s >= MIN_POUR_SLOPE && s <= MAX_POUR_SLOPE;
    const bool belowBaseline = t.weight[i] < t.baseline - POUR_START_MIN_DROP;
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
