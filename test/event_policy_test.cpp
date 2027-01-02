// Tests for the rules that thin out repeating events in the event log
#include <gtest/gtest.h>

#include <event_policy.hpp>

TEST(KegAbsentTimeout, FirstPeriodIsLogged) {
  EXPECT_TRUE(kegAbsentTimeoutDue(1));
}

TEST(KegAbsentTimeout, NoPeriodsIsNotLogged) {
  EXPECT_FALSE(kegAbsentTimeoutDue(0));
}

TEST(KegAbsentTimeout, BacksOffWithPowersOfTwo) {
  // 30 s, 1 min, 2 min, 4 min, 8 min
  for (uint64_t p : {1, 2, 4, 8, 16}) EXPECT_TRUE(kegAbsentTimeoutDue(p)) << p;
  for (uint64_t p : {3, 5, 6, 7, 9, 10, 15, 17}) {
    EXPECT_FALSE(kegAbsentTimeoutDue(p)) << p;
  }
}

TEST(KegAbsentTimeout, EveryTenMinutesAfterwards) {
  // 20 periods = 10 min. Powers of two above 16 (32, 64) are not special.
  EXPECT_TRUE(kegAbsentTimeoutDue(20));
  EXPECT_TRUE(kegAbsentTimeoutDue(40));
  EXPECT_FALSE(kegAbsentTimeoutDue(32));
  EXPECT_FALSE(kegAbsentTimeoutDue(64));
  EXPECT_FALSE(kegAbsentTimeoutDue(21));
}

TEST(KegAbsentTimeout, OneDayAbsentLogsFewRows) {
  // 24 h = 2880 periods. The unthinned log would have 2880 rows.
  int rows = 0;
  for (uint64_t p = 1; p <= 2880; p++) {
    if (kegAbsentTimeoutDue(p)) rows++;
  }
  EXPECT_EQ(rows, 5 + 144);  // 5 backoff rows + one every 10 minutes
}

TEST(LoadCellEvent, FirstEventIsAlwaysAllowed) {
  EXPECT_TRUE(loadCellEventAllowed(0, 1));
  EXPECT_TRUE(loadCellEventAllowed(0, 5000));
}

TEST(LoadCellEvent, SuppressedWithinTheInterval) {
  EXPECT_FALSE(loadCellEventAllowed(10000, 10001));
  EXPECT_FALSE(loadCellEventAllowed(10000, 69999));
}

TEST(LoadCellEvent, AllowedAfterTheInterval) {
  EXPECT_TRUE(loadCellEventAllowed(10000, 70000));
  EXPECT_TRUE(loadCellEventAllowed(10000, 500000));
}

TEST(PeriodicStatus, NotDueBeforeTheFirstHour) {
  EXPECT_FALSE(periodicStatusDue(0, 8000));
  EXPECT_FALSE(periodicStatusDue(0, PERIODIC_STATUS_INTERVAL_MS - 1));
}

TEST(PeriodicStatus, DueAfterAnHour) {
  EXPECT_TRUE(periodicStatusDue(0, PERIODIC_STATUS_INTERVAL_MS));
  EXPECT_FALSE(periodicStatusDue(3600000, 3600000 + 3599999));
  EXPECT_TRUE(periodicStatusDue(3600000, 7200000));
}

TEST(PeriodicStatus, OneDayLogsTwentyFourRowsPerScale) {
  uint64_t last = 0;
  int rows = 0;
  for (uint64_t now = 0; now <= 24ULL * 3600 * 1000; now += 1000) {
    if (periodicStatusDue(last, now)) {
      last = now;
      rows++;
    }
  }
  EXPECT_EQ(rows, 24);
}

TEST(LoadCellEvent, CustomInterval) {
  EXPECT_FALSE(loadCellEventAllowed(1000, 1500, 1000));
  EXPECT_TRUE(loadCellEventAllowed(1000, 2000, 1000));
}
