# Event Logging Format

## Overview

Kegmon logs all system events to CSV files on the SD card for persistent event history, analysis, and debugging. Each event is one CSV row. Every row carries the data needed to explain **why** the state machine did what it did (reason code, baseline, delta, slopes, temperature), so a log can be analysed without access to the serial output.

A second file, `/trace.csv`, holds a weight trace around the events that need explaining (see [Weight trace](#weight-trace)).

The format is not released yet and may still change. `LOG_VERSION` stays at 1 until the first release.

## File Organization

### Log Files

- **Current log**: `/data.csv`
- **Rotation files**: `/data1.csv`, `/data2.csv`, `/data3.csv`
- **File size limit**: 32 KB (configurable via `MAX_LOG_FILE_SIZE`)
- **Max rotated files**: 4 files total (configurable via `MAX_LOG_FILES`)

### File Rotation Behavior

When `/data.csv` exceeds the size limit:
1. `/data3.csv` is deleted (oldest)
2. `/data2.csv` → `/data3.csv`
3. `/data1.csv` → `/data2.csv`
4. `/data.csv` → `/data1.csv`
5. New empty `/data.csv` is created

## CSV Format

Rows have exactly **25 columns**. Rows written by earlier firmware (18 columns) are skipped by the UI parser.

```
Version,Timestamp,Scale,EventType,BootId,UptimeMs,WeightKg,BaselineKg,DeltaKg,StableVolumeL,PrePourKg,PostPourKg,PourKg,PourVolumeL,DurationMs,SlopeAvg,SlopePeak,SlopeTrigger,Reason,TempC,RawKg,SignalQuality,VarianceKg,ConsecutiveErrors,RepeatCount
```

### Column Definitions

| # | Column | Type | Description | Units |
|---|--------|------|-------------|-------|
| 1 | **Version** | int | Schema version (stays 1 while unreleased) | - |
| 2 | **Timestamp** | string | RTC based datetime | YYYY-MM-DD HH:MM:SS |
| 3 | **Scale** | int | Scale/unit number (1-4 for U1-U4) | - |
| 4 | **EventType** | string | Event type name | - |
| 5 | **BootId** | uint | Boot counter, incremented on every start (kept in NVS) | - |
| 6 | **UptimeMs** | uint | Monotonic time since boot at the event | milliseconds |
| 7 | **WeightKg** | float | Filtered weight at the event (for `STABLE_LEVEL` the new baseline, for `POUR_COMPLETED` the settled weight) | kg |
| 8 | **BaselineKg** | float | The weight the change is measured against (previous stable level, pre-pour weight, previous keg weight) | kg |
| 9 | **DeltaKg** | float | `WeightKg - BaselineKg` | kg |
| 10 | **StableVolumeL** | float | Volume at the stable baseline (`STABLE_LEVEL` only) | L |
| 11 | **PrePourKg** | float | Weight before the pour started | kg |
| 12 | **PostPourKg** | float | Weight after the pour (`POUR_CANCELLED`: weight when cancelled) | kg |
| 13 | **PourKg** | float | Weight change during the pour | kg |
| 14 | **PourVolumeL** | float | Volume change during the pour | L |
| 15 | **DurationMs** | uint64 | Stabilization time (`STABLE_LEVEL`) or time in the pour | milliseconds |
| 16 | **SlopeAvg** | float | Average slope the pour detection works on (see note below) | kg/sec |
| 17 | **SlopePeak** | float | Steepest instantaneous slope since the slope window was reset | kg/sec |
| 18 | **SlopeTrigger** | float | Instantaneous slope at the moment of the event | kg/sec |
| 19 | **Reason** | string | Decision code that produced the event (see [Reason codes](#reason-codes)) | - |
| 20 | **TempC** | float | Temperature of the scale's sensor, empty when unavailable | °C |
| 21 | **RawKg** | float | Unfiltered reading at the event | kg |
| 22 | **SignalQuality** | uint8 | Signal quality percentage | 0-100 |
| 23 | **VarianceKg** | float | Reading variance (load cell events) | kg |
| 24 | **ConsecutiveErrors** | uint16 | Error count (load cell events) | - |
| 25 | **RepeatCount** | uint16 | Repeats collapsed into this row (see [Thinning of repeated events](#thinning-of-repeated-events)) | - |

Columns that do not apply to an event are logged as `0` (or empty for `Reason` and `TempC`).

> **Note on SlopeAvg:** the average accumulates every slope sample since the last slope reset, which happens when the scale enters `Stable`. After a long stable period it is close to zero and a pour barely moves it. Compare it with `SlopeTrigger` and `SlopePeak` when a pour was not detected.

## Event Types

| Event | Meaning |
|---|---|
| `SYSTEM_STARTUP` | System start. `Reason` is `<reset reason>;<firmware version>`, e.g. `POWERON;2.0.0`. A new `BootId` starts here. |
| `SETTLING_STARTED` | Entered `Settling` (initial, after an unrealistic drop, after a sensor error). |
| `STABLE_LEVEL` | New baseline locked. `DeltaKg` is the move against the previous `STABLE_LEVEL`. |
| `POURING` | Pour started (`SLOPE_TRIGGER`). Always closed by `POUR_COMPLETED` or `POUR_CANCELLED` (see exceptions below). |
| `POUR_COMPLETED` | Pour accepted. `PrePourKg`, `PostPourKg`, `PourKg`, `PourVolumeL`, `DurationMs`. `Reason` tells how the pour was ended. |
| `POUR_CANCELLED` | `POURING` ended without a valid pour. `Reason` tells why, `DeltaKg` is how far the weight moved. |
| `WEIGHT_CHANGE_DETECTED` | A level change that is not a pour: a large increase or a slow decrease. `BaselineKg`, `WeightKg`, `DeltaKg`, `Reason`. |
| `KEG_REMOVED` / `KEG_REPLACED` | Weight dropped below / returned above the absent threshold. `BaselineKg` is the previous weight. |
| `PERIODIC_STATUS` | Hourly snapshot of a scale in `Stable` (log only, not sent to the display, web or integrations). `WeightKg` is the current weight, `BaselineKg` the last stable level, so `DeltaKg` is the drift since then. Together with `TempC` it shows slow drift without any other event. |
| `COMMON_DISTURBANCE` | Two or more scales jumped in raw at the same moment (they share one plate). One row per scale involved, `Reason` `COMMON_MODE`. Log and weight trace only. Starting a pour is held off on all scales for 5 s after the last such pair (`src/disturbance_guard.hpp`). |
| `KEG_ABSENT_TIMEOUT` | Keg still absent. Thinned out, `RepeatCount` is the number of 30 s periods. |
| `INVALID_WEIGHT` / `SENSOR_RECOVERED` | Reading out of range / back in range. |
| `LOAD_CELL_ERROR` / `LOAD_CELL_RECOVERED` | Signal lost / restored. `Reason` is `<code>:<sensor error>`, e.g. `SIGNAL_LOST:TIMEOUT`. |
| `CALIBRATION_NEEDED` / `CALIBRATION_COMPLETE` | Scale factor missing / set. |
| `HARDWARE_DISABLED` | ADC not found at startup. |

A `POURING` always gets a closing event, except when the device restarts during the pour. A `SYSTEM_STARTUP` with a higher `BootId` after an unclosed `POURING` explains that case.

### Reason codes

| Event | Reason | Meaning |
|---|---|---|
| `SETTLING_STARTED` | `INIT` | First settle after start or calibration |
| | `UNREALISTIC_SLOPE` | Pour slope steeper than the realistic limit, treated as item removal |
| `STABLE_LEVEL` | `SLOPE_STABLE` | Slope stayed near zero for the stabilization time |
| | `STABLE_TIMEOUT` | Extended (5×) timeout reached |
| | `POUR_CANCELLED` | Level restored after a cancelled pour |
| | `KEG_REPLACEMENT_SETTLED` | New keg settled |
| `POURING` | `SLOPE_TRIGGER` | Fast filter slope crossed the pour threshold within realistic bounds |
| `POUR_COMPLETED` | `SLOPE_STABLE` / `STABLE_TIMEOUT` | Pour ended by stabilization (as above) |
| | `POUR_TIMEOUT` | Pour duration limit reached while the weight was still falling |
| `POUR_CANCELLED` | `UNREALISTIC_SLOPE` | Drop too steep for a pour |
| | `DROP_TOO_SMALL` | Total drop below the level decrease threshold |
| | `KEG_REMOVED` | Weight fell below the absent threshold |
| | `INVALID_WEIGHT` | Reading went out of range |
| `WEIGHT_CHANGE_DETECTED` | `LARGE_INCREASE` | Weight rose by the increase threshold or more, confirmed by 3 readings |
| | `SLOW_DECREASE` | Weight fell by the decrease threshold or more without triggering a pour, confirmed by 3 readings. **Not recorded as a pour.** |
| `KEG_REMOVED` | `WEIGHT_BELOW_THRESHOLD` | Weight below the absent threshold |
| `KEG_REPLACED` | `WEIGHT_PRESENT` | Weight back above the threshold |
| `KEG_ABSENT_TIMEOUT` | `KEG_ABSENT` | |
| `PERIODIC_STATUS` | `HOURLY` | One row per scale and hour while `Stable` |
| `COMMON_DISTURBANCE` | `COMMON_MODE` | Raw jump > 0.05 kg between two readings on two scales within 2 s |
| `INVALID_WEIGHT` | `WEIGHT_OUT_OF_RANGE` | |
| `SENSOR_RECOVERED` | `WEIGHT_VALID` | |
| `LOAD_CELL_ERROR` | `SIGNAL_LOST:<error>` | Sensor error: `TIMEOUT`, `NAN_VALUE`, `OUT_OF_RANGE`, `STUCK_VALUE`, `PHANTOM_SPIKE`, `EXCESSIVE_NOISE`, `CALIBRATION_INVALID` |
| `LOAD_CELL_RECOVERED` | `SIGNAL_RESTORED[:<error>]` | |
| `CALIBRATION_NEEDED` | `SCALE_FACTOR_ZERO` | |
| `CALIBRATION_COMPLETE` | `SCALE_FACTOR_SET` | |
| `SYSTEM_STARTUP` | `<reset reason>;<version>` | `POWERON`, `SW`, `PANIC`, `INT_WDT`, `TASK_WDT`, `WDT`, `BROWNOUT`, ... |

## Thinning of repeated events

To keep the rotating files from filling up with identical rows (an empty scale used to log 2 rows per minute):

- **`KEG_ABSENT_TIMEOUT`** is logged after 1, 2, 4, 8 and 16 periods of 30 s (30 s to 8 min), then every 20 periods (10 min). `RepeatCount` is the number of periods the keg has been absent. A day without a keg gives about 150 rows instead of 2880.
- **`LOAD_CELL_ERROR` / `LOAD_CELL_RECOVERED`** are logged at most once per minute per scale, except that a `LOAD_CELL_RECOVERED` is always logged when the last logged load cell event was an error. `RepeatCount` is the number of events suppressed since the previous logged one. A suppressed first error of a short outage is not logged.
- **`PERIODIC_STATUS`** is a deliberate low-rate heartbeat: one row per scale and hour while the scale is `Stable`, the first one an hour after boot. 24 rows per scale and day.

## Timestamps

- **Format**: `YYYY-MM-DD HH:MM:SS`, from the RTC (NTP) with the uptime offset from `SYSTEM_STARTUP` applied
- **Accuracy**: ±1 second
- **Ordering**: use `BootId`, then `UptimeMs`. The RTC time can jump when NTP syncs after boot and rotated files are not in time order.

## Weight trace

`/trace.csv` (rotated at 128 KB through `/trace1.csv` ... `/trace8.csv`, the oldest is dropped; about a week of captures) records the weight around events that need explaining, so a level change can be classified as a step, a ramp or slow drift.

Triggers: `WEIGHT_CHANGE_DETECTED`, `POURING`, `POUR_CANCELLED`, `POUR_COMPLETED`, `KEG_REMOVED`, `COMMON_DISTURBANCE`.

For each trigger the readings of the **60 s before** and the **60 s after** are written (a trigger inside an open window extends it, and so does `STABLE_LEVEL`, so the weight settling after a change is included). A slow pour can fall for 20+ s before it is detected and take 45+ s, which 30 s windows cut off. A pour that is held back (see held pours in `STATE_MACHINE_REQUIREMENTS.md`) triggers when it is released or dropped, which can be up to 10 min later. The scale task keeps the last 320 readings per scale in RAM (about 20 kB in total) and the main loop writes them to the card in batches.

```
BootId,UptimeMs,Scale,TriggerEvent,RelMs,WeightKg,RawKg,TempC
7,1234500,1,WEIGHT_CHANGE_DETECTED,-29900,12.1342,12.1351,3.44
...
7,1234500,1,WEIGHT_CHANGE_DETECTED,0,12.0012,12.0025,3.50
```

`RelMs` is relative to the trigger (negative = before). `WeightKg` is the filtered weight the state machine used, `RawKg` the unfiltered reading. `TempC` is the latest reading of the scale's temperature sensor (empty if it has none), logged to see how much temperature drives the weight drift. The sensor updates slowly, so the value is a step function. Rows written before this column existed have only 7 fields. Match a window to its event row with `BootId` and the event time.

## Example

Illustrative rows (values are made up to show the columns, they are not from a device):

```
1,2026-12-10 16:03:58,1,POURING,12,1203400,12.695,12.695,0,0,12.695,0,0,0,0,-0.0028,-0.0611,-0.0611,SLOPE_TRIGGER,4.3,12.7,100,0,0,0
1,2026-12-10 16:04:59,1,POUR_COMPLETED,12,1264000,12.409,12.695,-0.286,0,12.695,12.409,0.286,0.286,60565,-0.0046,-0.0611,-0.0061,STABLE_TIMEOUT,4.3,12.41,100,0,0,0
1,2026-12-11 16:48:02,1,WEIGHT_CHANGE_DETECTED,12,88402000,12.038,12.232,-0.194,0,0,0,0,0,0,-0.0001,-0.0035,-0.0031,SLOW_DECREASE,4.4,12.04,100,0,0,0
1,2026-12-11 16:48:08,1,STABLE_LEVEL,12,88408000,12.038,12.232,-0.194,0,0,0,0,0,6088,0,0,0,SLOPE_STABLE,4.4,12.04,100,0,0,0
```

Reading the last two rows: a 0.194 kg drop that did not trigger a pour (`SlopeAvg` close to zero, `SlopePeak` only -0.0035 kg/s) was handled as a level change (`SLOW_DECREASE`). The weight trace around 16:48:02 shows whether it was a step or a ramp.

## Configuration

Constants in [event_logger.hpp](../src/event_logger.hpp) and [trace_logger.hpp](../src/trace_logger.hpp):

```cpp
#define LOG_VERSION 1
#define MAX_LOG_FILE_SIZE (32 * 1024)   // per event log file
#define MAX_LOG_FILES 4                 // data.csv + 3 rotations
#define LOG_BASE_FILENAME "/data"
#define LOG_FILE_EXTENSION ".csv"

#define TRACE_PRE_MS 60000U             // before a trigger
#define TRACE_POST_MS 60000U            // after a trigger
#define TRACE_RING_SAMPLES 320          // per scale
#define TRACE_MAX_FILE_SIZE (128 * 1024)
#define TRACE_FILE_GENERATIONS 8        // trace.csv + trace1..trace8.csv
```

The thinning rules are in [event_policy.hpp](../src/event_policy.hpp) and covered by `test/event_policy_test.cpp`.

## Usage

- **Initialization**: `setup()` → `myEventLogger.init()` (increments `BootId`)
- **Logging**: main loop → `myEventLogger.logEvent(event)` and `myTrace.trigger(event, bootId)`
- **Trace samples**: scale task → `myTrace.sample(...)`; main loop → `myTrace.loop()`
- **Rotation**: automatic when the size threshold is exceeded
