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
#include <cstdio>
#include <sdcard_mmc.hpp>
#include <sdcard_sd.hpp>
#include <trace_logger.hpp>

TraceLogger myTrace;

#if defined(ENABLE_MMC)
extern SdCardMMC mySdStorage;
#elif defined(ENABLE_SD)
extern SdCardSD mySdStorage;
#endif

namespace {
// Write at least this many samples per SD access (batching keeps the card
// from being opened ten times a second)
constexpr uint32_t kMinBatch = 10;
// Samples copied out of the ring per access
constexpr uint32_t kMaxBatch = 64;
// Give up on a window if the scale stopped delivering samples
constexpr int32_t kStallMs = 5000;

const char* triggerName(ChangeDetectionEventType type) {
  switch (type) {
    case ChangeDetectionEventType::WEIGHT_CHANGE_DETECTED:
      return "WEIGHT_CHANGE_DETECTED";
    case ChangeDetectionEventType::POURING:
      return "POURING";
    case ChangeDetectionEventType::POUR_CANCELLED:
      return "POUR_CANCELLED";
    case ChangeDetectionEventType::KEG_REMOVED:
      return "KEG_REMOVED";
    case ChangeDetectionEventType::POUR_COMPLETED:
      return "POUR_COMPLETED";  // the end of a long pour is otherwise cut off
    case ChangeDetectionEventType::COMMON_DISTURBANCE:
      return "COMMON_DISTURBANCE";
    default:
      return "";
  }
}
}  // namespace

bool TraceLogger::extendsWindow(ChangeDetectionEventType type) {
  return type == ChangeDetectionEventType::STABLE_LEVEL;
}

bool TraceLogger::isTrigger(ChangeDetectionEventType type) {
  return triggerName(type)[0] != '\0';
}

bool TraceLogger::hasCard() const {
#if defined(ENABLE_MMC) || defined(ENABLE_SD)
  return mySdStorage.hasCard();
#else
  return false;
#endif
}

void TraceLogger::sample(UnitIndex idx, uint32_t timestampMs, float weightKg,
                         float rawKg, float tempC) {
  const int i = static_cast<int>(idx);
  if (i < 0 || i >= MAX_SCALES) return;

  portENTER_CRITICAL(&_lock);
  Ring& ring = _rings[i];
  Sample& s = ring.samples[ring.seq % TRACE_RING_SAMPLES];
  s.ms = timestampMs;
  s.weight = weightKg;
  s.raw = rawKg;
  s.temp = tempC;
  ring.seq++;
  portEXIT_CRITICAL(&_lock);
}

void TraceLogger::trigger(const ChangeDetectionEvent& event, uint32_t bootId) {
  if ((!isTrigger(event.type) && !extendsWindow(event.type)) || !hasCard()) return;

  const int i = static_cast<int>(event.unitIndex);
  if (i < 0 || i >= MAX_SCALES) return;

  const uint32_t eventMs = static_cast<uint32_t>(event.timestampMs);
  Capture& cap = _captures[i];

  // A settling event never opens a window by itself
  if (!cap.active && !isTrigger(event.type)) return;

  if (cap.active) {
    // Already capturing: extend the window and keep the first trigger as the
    // reference, the extra event is only noted by the longer window
    const uint32_t newUntil = eventMs + TRACE_POST_MS;
    if (static_cast<int32_t>(newUntil - cap.untilMs) > 0) cap.untilMs = newUntil;
    return;
  }

  // Open a window that starts TRACE_PRE_MS before the event
  portENTER_CRITICAL(&_lock);
  const Ring& ring = _rings[i];
  uint32_t first = ring.seq > TRACE_RING_SAMPLES ? ring.seq - TRACE_RING_SAMPLES : 0;
  uint32_t start = ring.seq;
  while (start > first) {
    const Sample& s = ring.samples[(start - 1) % TRACE_RING_SAMPLES];
    if (static_cast<int32_t>(eventMs - s.ms) > static_cast<int32_t>(TRACE_PRE_MS)) break;
    start--;
  }
  cap.flushedSeq = start;
  portEXIT_CRITICAL(&_lock);

  cap.active = true;
  cap.triggerMs = eventMs;
  cap.untilMs = eventMs + TRACE_POST_MS;
  cap.bootId = bootId;
  cap.eventName = triggerName(event.type);
}

String TraceLogger::fileName(int generation) {
  if (generation <= 0) return TRACE_FILENAME;
  return String("/trace") + generation + ".csv";
}

void TraceLogger::rotateIfNeeded() {
#if defined(ENABLE_MMC) || defined(ENABLE_SD)
  File file = mySdStorage.open(TRACE_FILENAME, FILE_READ);
  if (!file) return;
  const size_t size = file.size();
  file.close();

  if (size > TRACE_MAX_FILE_SIZE) {
    // trace7 -> trace8 ... trace -> trace1, the oldest generation is dropped
    mySdStorage.remove(fileName(TRACE_FILE_GENERATIONS));
    for (int g = TRACE_FILE_GENERATIONS - 1; g >= 0; g--) {
      if (mySdStorage.exists(fileName(g))) {
        mySdStorage.rename(fileName(g), fileName(g + 1));
      }
    }
  }
#endif
}

void TraceLogger::flush(int scaleIdx) {
#if defined(ENABLE_MMC) || defined(ENABLE_SD)
  Capture& cap = _captures[scaleIdx];

  Sample batch[kMaxBatch];
  uint32_t count = 0;
  uint32_t newestMs = 0;
  uint32_t seq = 0;

  portENTER_CRITICAL(&_lock);
  const Ring& ring = _rings[scaleIdx];
  seq = ring.seq;
  // Fell behind: the ring wrapped, skip what is gone
  if (seq - cap.flushedSeq > TRACE_RING_SAMPLES) {
    cap.flushedSeq = seq - TRACE_RING_SAMPLES;
  }
  if (seq > 0) newestMs = ring.samples[(seq - 1) % TRACE_RING_SAMPLES].ms;
  while (count < kMaxBatch && cap.flushedSeq + count < seq) {
    batch[count] = ring.samples[(cap.flushedSeq + count) % TRACE_RING_SAMPLES];
    count++;
  }
  portEXIT_CRITICAL(&_lock);

  const bool windowOver =
      seq > 0 && static_cast<int32_t>(newestMs - cap.untilMs) > 0;
  const bool stalled =
      static_cast<int32_t>(millis() - cap.untilMs) > kStallMs;

  // Batch writes unless the window is closing
  if (count < kMinBatch && !windowOver && !stalled) return;

  uint32_t written = 0;
  bool reachedEnd = false;  // A sample past the end of the window was seen
  bool cardError = false;
  if (count > 0) {
    rotateIfNeeded();
    File file = mySdStorage.open(TRACE_FILENAME, FILE_APPEND);
    if (file) {
      char row[112];
      for (uint32_t k = 0; k < count; k++) {
        if (static_cast<int32_t>(batch[k].ms - cap.untilMs) > 0) {
          reachedEnd = true;
          break;
        }
        char temp[12] = "";  // empty when there is no sensor
        if (!isnan(batch[k].temp)) snprintf(temp, sizeof(temp), "%.2f", batch[k].temp);
        snprintf(row, sizeof(row), "%lu,%lu,%d,%s,%ld,%g,%g,%s",
                 static_cast<unsigned long>(cap.bootId),
                 static_cast<unsigned long>(batch[k].ms), scaleIdx + 1,
                 cap.eventName,
                 static_cast<long>(static_cast<int32_t>(batch[k].ms - cap.triggerMs)),
                 batch[k].weight, batch[k].raw, temp);
        file.println(row);
        written++;
      }
      file.close();
    } else {
      // Card problem: drop this window rather than retrying forever
      cardError = true;
    }
  }

  cap.flushedSeq += written;

  // The window is done when its end was reached, or when everything pending
  // has been written and the window time is over (or the scale went silent)
  const bool drained = count < kMaxBatch;
  if (cardError || reachedEnd || (drained && (windowOver || stalled))) {
    cap.active = false;
  }
#endif
}

void TraceLogger::loop() {
  if (!hasCard()) return;
  for (int i = 0; i < MAX_SCALES; i++) {
    if (_captures[i].active) flush(i);
  }
}
