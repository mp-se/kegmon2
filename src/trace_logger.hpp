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
#ifndef SRC_TRACE_LOGGER_HPP_
#define SRC_TRACE_LOGGER_HPP_

#include <Arduino.h>
#include <freertos/FreeRTOS.h>

#include <changedetection.hpp>
#include <cstdint>

// Window kept before a trigger and captured after it. A slow pour can fall for
// 20+ s before it is detected and last 45+ s, so 30 s lost the start and end.
#define TRACE_PRE_MS 60000U
#define TRACE_POST_MS 60000U
// Samples kept per scale (60 s at up to 5 readings per second)
#define TRACE_RING_SAMPLES 320
// Rotation: trace.csv -> trace1.csv -> ... -> trace8.csv (the oldest is dropped).
// Fridge swings trigger a capture every hour or two, so one file used to be
// overwritten within hours; 9 x 128 kB keeps about a week.
#define TRACE_MAX_FILE_SIZE (128 * 1024)
#define TRACE_FILE_GENERATIONS 8
#define TRACE_FILENAME "/trace.csv"

/**
 * Weight trace around interesting events.
 *
 * The scale task feeds every reading into a small ring buffer per scale
 * (sample()). When an event that needs explaining fires (a weight change, a
 * pour start, a cancelled pour, a removed keg) the main loop calls trigger():
 * the last TRACE_PRE_MS of readings are written to trace.csv together with
 * the following TRACE_POST_MS. This shows whether a level change was a step,
 * a ramp or a slow drift, which the event rows alone cannot tell.
 *
 * Threading: sample() runs in the scale task, trigger() and loop() run in the
 * main loop (the same context that writes the event log to the SD card). The
 * ring buffers are protected by a spinlock.
 *
 * File format (CSV, one row per sample):
 *   boot_id,uptime_ms,scale,trigger_event,rel_ms,weight_kg,raw_kg,temp_c
 * rel_ms is relative to the trigger (negative = before). temp_c is the
 * temperature sensor of the scale (empty if none); older rows have no such
 * column.
 */
class TraceLogger {
 public:
  TraceLogger() = default;

  // Scale task: store a reading
  // tempC is the latest cached reading of the scale's temperature sensor
  // (NAN when there is none)
  void sample(UnitIndex idx, uint32_t timestampMs, float weightKg, float rawKg,
              float tempC = NAN);

  // Main loop: an event fired, open (or extend) a capture window
  void trigger(const ChangeDetectionEvent& event, uint32_t bootId);

  // Main loop: write pending samples of open capture windows
  void loop();

  // True for the event types that open a capture window
  static bool isTrigger(ChangeDetectionEventType type);

  // True for event types that only extend a window that is already open
  // (the weight settling after a change shows how it ended)
  static bool extendsWindow(ChangeDetectionEventType type);

 private:
  struct Sample {
    uint32_t ms = 0;
    float weight = 0.0f;
    float raw = 0.0f;
    float temp = NAN;
  };

  struct Ring {
    Sample samples[TRACE_RING_SAMPLES];
    uint32_t seq = 0;  // Total number of samples written
  };

  struct Capture {
    bool active = false;
    uint32_t triggerMs = 0;  // Time of the first trigger of the window
    uint32_t untilMs = 0;    // Capture continues until this time
    uint32_t flushedSeq = 0; // Next sample sequence number to write
    uint32_t bootId = 0;
    const char* eventName = "";
  };

  Ring _rings[MAX_SCALES];
  Capture _captures[MAX_SCALES];
  mutable portMUX_TYPE _lock = portMUX_INITIALIZER_UNLOCKED;

  bool hasCard() const;
  void rotateIfNeeded();
  static String fileName(int generation);
  void flush(int scaleIdx);
};

extern TraceLogger myTrace;

#endif  // SRC_TRACE_LOGGER_HPP_

// EOF
