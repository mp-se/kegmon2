/*
 * KegMon
 * Copyright (c) 2022-2026 Magnus
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Alternatively, this software may be used under the terms of a
 * commercial license. See LICENSE_COMMERCIAL for details.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 */
#ifndef SRC_EVENT_POLICY_HPP_
#define SRC_EVENT_POLICY_HPP_

#include <cstdint>

// Rules that keep repeating events from flooding the event log. Pure
// functions without Arduino dependencies so they can be unit tested natively.

// KEG_ABSENT_TIMEOUT is generated every 30 s while a keg is absent. Log it for
// periods 1,2,4,8,16 (30 s .. 8 min) and then every 20 periods (10 min). The
// period count is stored with the event so the duration is still known.
inline bool kegAbsentTimeoutDue(uint64_t periods) {
  if (periods == 0) return false;
  const bool powerOfTwo = (periods & (periods - 1)) == 0;
  return (periods <= 16 && powerOfTwo) || periods % 20 == 0;
}

// LOAD_CELL_ERROR / LOAD_CELL_RECOVERED are logged at most once per interval
// and scale. lastEventMs == 0 means nothing has been logged yet.
inline bool loadCellEventAllowed(uint64_t lastEventMs, uint64_t nowMs,
                                 uint64_t minIntervalMs = 60U * 1000U) {
  return lastEventMs == 0 || nowMs - lastEventMs >= minIntervalMs;
}

// PERIODIC_STATUS: one weight snapshot per scale and hour while the scale is
// Stable, so slow drift can be followed in the log without any other event.
// lastStatusMs == 0 means none has been logged since boot, so the first row
// comes one interval after boot.
constexpr uint64_t PERIODIC_STATUS_INTERVAL_MS = 60ULL * 60ULL * 1000ULL;

inline bool periodicStatusDue(uint64_t lastStatusMs, uint64_t nowMs,
                              uint64_t intervalMs = PERIODIC_STATUS_INTERVAL_MS) {
  return nowMs - lastStatusMs >= intervalMs;
}

#endif  // SRC_EVENT_POLICY_HPP_

// EOF
