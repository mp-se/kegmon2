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
#include <Arduino.h>

#include <Preferences.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <event_logger.hpp>
#include <kegconfig.hpp>
#include <sdcard_mmc.hpp>
#include <sdcard_sd.hpp>
#include <temp_mgr.hpp>

EventLogger myEventLogger;

// External SD card storage (declared in main.cpp)
#if defined(ENABLE_MMC)
extern SdCardMMC mySdStorage;
#elif defined(ENABLE_SD)
extern SdCardSD mySdStorage;
#endif

void EventLogger::init() {
  _systemStartupMs = 0;
  _startupLogged = false;

  // Persistent boot counter (NVS), incremented once per start
  Preferences prefs;
  if (prefs.begin("kegmon-log", false)) {
    _bootId = prefs.getUInt("boot_id", 0) + 1;
    prefs.putUInt("boot_id", _bootId);
    prefs.end();
  }
}

static const char* signalErrorReasonName(SignalErrorReason reason) {
  switch (reason) {
    case SignalErrorReason::TIMEOUT: return "TIMEOUT";
    case SignalErrorReason::NAN_VALUE: return "NAN_VALUE";
    case SignalErrorReason::OUT_OF_RANGE: return "OUT_OF_RANGE";
    case SignalErrorReason::STUCK_VALUE: return "STUCK_VALUE";
    case SignalErrorReason::PHANTOM_SPIKE: return "PHANTOM_SPIKE";
    case SignalErrorReason::EXCESSIVE_NOISE: return "EXCESSIVE_NOISE";
    case SignalErrorReason::CALIBRATION_INVALID: return "CALIBRATION_INVALID";
    default: return "UNKNOWN";
  }
}

bool EventLogger::hasCard() const {
#if defined(ENABLE_MMC) || defined(ENABLE_SD)
  return mySdStorage.hasCard();
#else
  return false;
#endif
}

const char* EventLogger::getCurrentLogPath() const {
  return LOG_BASE_FILENAME LOG_FILE_EXTENSION;
}

void EventLogger::getLogPathByIndex(int index, char* buffer,
                                    size_t bufferSize) const {
  if (index == 0) {
    snprintf(buffer, bufferSize, "%s%s", LOG_BASE_FILENAME, LOG_FILE_EXTENSION);
  } else {
    snprintf(buffer, bufferSize, "%s%d%s", LOG_BASE_FILENAME, index,
             LOG_FILE_EXTENSION);
  }
}

void EventLogger::formatTimestamp(const ChangeDetectionEvent& event,
                                  char* buffer, size_t bufferSize) {
  // If this is SYSTEM_STARTUP, use current time
  if (event.type == ChangeDetectionEventType::SYSTEM_STARTUP) {
    time_t now = time(nullptr);
    struct tm* timeinfo = localtime(&now);
    strftime(buffer, bufferSize, "%Y-%m-%d %H:%M:%S", timeinfo);
  } else {
    // Calculate elapsed time since SYSTEM_STARTUP
    uint64_t elapsedMs = event.timestampMs - _systemStartupMs;

    // Get current RTC time and system uptime
    time_t now = time(nullptr);
    uint32_t currentUptimeMs = millis();

    // Calculate how much uptime has passed since SYSTEM_STARTUP
    uint64_t uptimeSinceStartupMs = currentUptimeMs - _systemStartupMs;

    // Event time = now - (uptime since SYSTEM_STARTUP) + (elapsed since event)
    time_t eventTime = now - (uptimeSinceStartupMs / 1000) + (elapsedMs / 1000);
    struct tm* timeinfo = localtime(&eventTime);
    strftime(buffer, bufferSize, "%Y-%m-%d %H:%M:%S", timeinfo);
  }
}

const char* EventLogger::getEventTypeString(
    ChangeDetectionEventType type) const {
  // Use the global display name and convert it to ENUM_FORMAT
  // (spaces -> underscores, uppercase)
  const char* displayName = getEventTypeDisplayName(type);
  static char buffer[32];
  
  int i = 0;
  while (displayName[i] != '\0' && i < (int)sizeof(buffer) - 1) {
    if (displayName[i] == ' ') {
      buffer[i] = '_';
    } else if (displayName[i] >= 'a' && displayName[i] <= 'z') {
      buffer[i] = displayName[i] - 32;  // Convert to uppercase
    } else if (displayName[i] >= 'A' && displayName[i] <= 'Z') {
      buffer[i] = displayName[i];
    } else {
      buffer[i] = displayName[i];
    }
    i++;
  }
  buffer[i] = '\0';
  
  return buffer;
}

void EventLogger::formatEventRow(const ChangeDetectionEvent& event,
                                 char* buffer, size_t bufferSize) {
  // Columns (25 columns, see spec/EVENT_LOGGING_FORMAT.md):
  //  1 version        2 timestamp      3 scale          4 event_type
  //  5 boot_id        6 uptime_ms      7 weight_kg      8 baseline_kg
  //  9 delta_kg      10 stable_volume_l
  // 11 pre_pour_kg   12 post_pour_kg  13 pour_kg       14 pour_volume_l
  // 15 duration_ms   16 slope_avg     17 slope_peak    18 slope_trigger
  // 19 reason        20 temp_c        21 raw_kg        22 signal_quality
  // 23 variance_kg   24 consecutive_errors              25 repeat_count
  char timestamp[32];
  formatTimestamp(event, timestamp, sizeof(timestamp));

  const char* eventType = getEventTypeString(event.type);
  const int scale = static_cast<int>(event.unitIndex) + 1;  // U1-U4
  const bool isLoadCell =
      event.type == ChangeDetectionEventType::LOAD_CELL_ERROR ||
      event.type == ChangeDetectionEventType::LOAD_CELL_RECOVERED;
  const bool isPour = event.type == ChangeDetectionEventType::POURING ||
                      event.type == ChangeDetectionEventType::POUR_COMPLETED ||
                      event.type == ChangeDetectionEventType::POUR_CANCELLED;

  // Stable volume is only meaningful for a stable level
  float stableVolume = 0.0f;
  uint64_t durationMs = 0;
  if (event.type == ChangeDetectionEventType::STABLE_LEVEL) {
    WeightVolumeConverter volumeConverter(event.unitIndex);
    stableVolume = volumeConverter.weightToVolume(
        event.stable.stableWeightKg - myConfig.getKegWeight(event.unitIndex));
    durationMs = event.stable.durationMs;
  } else if (isPour) {
    durationMs = event.pour.durationMs;
  }

  // Reason: the decision that produced the event. Load cell events append the
  // sensor error reason (REASON:SENSOR_ERROR).
  char reason[48];
  if (isLoadCell) {
    snprintf(reason, sizeof(reason), "%s:%s", event.diag.reason,
             signalErrorReasonName(event.loadCell.reason));
  } else {
    snprintf(reason, sizeof(reason), "%s", event.diag.reason);
  }

  // Temperature of the scale, empty when no sensor reading is available
  char temp[12] = "";
  const float tempC =
      myTemp.getLastTempByIdC(myConfig.getTempSensorId(event.unitIndex));
  if (!isnan(tempC)) snprintf(temp, sizeof(temp), "%.1f", tempC);

  const uint8_t signalQuality = isLoadCell
                                    ? event.loadCell.signalQualityPercent
                                    : event.diag.signalQualityPercent;

  // %g keeps the rows short; a negative zero is normalised to 0
  auto z = [](float v) { return v == 0.0f ? 0.0f : v; };

  snprintf(buffer, bufferSize,
           "%d,%s,%d,%s,%lu,%lu,%g,%g,%g,%g,%g,%g,%g,%g,%llu,%g,%g,%g,%s,%s,%g,%d,%g,%d,%d",
           LOG_VERSION, timestamp, scale, eventType,
           static_cast<unsigned long>(_bootId),
           static_cast<unsigned long>(event.timestampMs),
           z(event.diag.weightKg), z(event.diag.baselineKg),
           z(event.diag.deltaKg), z(stableVolume),
           z(isPour ? event.pour.prePourWeightKg : 0.0f),
           z(isPour ? event.pour.postPourWeightKg : 0.0f),
           z(isPour ? event.pour.pourWeightKg : 0.0f),
           z(isPour ? event.pour.pourVolumeL : 0.0f),
           static_cast<unsigned long long>(durationMs),
           z(event.diag.slopeAvg), z(event.diag.slopePeak),
           z(event.diag.slopeTrigger), reason, temp, z(event.diag.rawKg),
           signalQuality, z(isLoadCell ? event.loadCell.varianceKg : 0.0f),
           isLoadCell ? event.loadCell.consecutiveErrors : 0,
           event.diag.repeatCount);
}

void EventLogger::writeToFile(const char* row) {
  if (!hasCard()) {
    return;
  }

#if defined(ENABLE_MMC) || defined(ENABLE_SD)
  const char* filePath = getCurrentLogPath();
  File file = mySdStorage.open(filePath, FILE_APPEND);

  if (!file) {
    // Error opening file, silently fail (non-blocking)
    return;
  }

  file.println(row);
  file.close();
#endif
}

bool EventLogger::shouldRotate() const {
  if (!hasCard()) {
    return false;
  }

#if defined(ENABLE_MMC) || defined(ENABLE_SD)
  const char* filePath = getCurrentLogPath();
  File file = mySdStorage.open(filePath, FILE_READ);

  if (!file) {
    // File doesn't exist yet, no rotation needed
    return false;
  }

  size_t fileSize = file.size();
  file.close();

  return fileSize > MAX_LOG_FILE_SIZE;
#endif

  return false;
}

void EventLogger::rotateFiles() {
  if (!hasCard()) {
    return;
  }

#if defined(ENABLE_MMC) || defined(ENABLE_SD)
  // Rotate files: data3.csv deleted, data2->data3, data1->data2, data->data1
  for (int i = MAX_LOG_FILES - 1; i >= 1; --i) {
    char oldPath[64];
    char newPath[64];

    getLogPathByIndex(i - 1, oldPath, sizeof(oldPath));
    getLogPathByIndex(i, newPath, sizeof(newPath));

    // Remove old destination if exists
    mySdStorage.remove(newPath);

    // Rename old file to new location
    if (mySdStorage.exists(oldPath)) {
      mySdStorage.rename(oldPath, newPath);
    }
  }
#endif
}

void EventLogger::logEvent(const ChangeDetectionEvent& event) {
  // Capture system startup timestamp as baseline for subsequent events
  if (event.type == ChangeDetectionEventType::SYSTEM_STARTUP) {
    _systemStartupMs = event.timestampMs;
    _startupLogged = true;
  }

  if (!hasCard()) {
    return;
  }

  // Check if rotation is needed before writing
  if (shouldRotate()) {
    rotateFiles();
  }

  // Format and write the event row
  char row[768];
  formatEventRow(event, row, sizeof(row));
  writeToFile(row);
}
