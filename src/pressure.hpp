/*
 * Pressure sensor for the gas line (XIDIBEI XDB401, I2C).
 *
 * The protocol follows the vendor application note and the PressureMon
 * project. Everything is kept in kPa internally; conversion to the unit
 * chosen in the configuration is done on output.
 *
 * The sensor is read every ~30 s from the main loop. A read blocks for the
 * 50 ms conversion time, which is fine at that rate but must not be moved
 * to the scale task.
 */
#ifndef SRC_PRESSURE_HPP_
#define SRC_PRESSURE_HPP_

#include <Arduino.h>
#include <Wire.h>

constexpr auto PRESSURE_BAR = "bar";
constexpr auto PRESSURE_KPA = "kpa";
constexpr auto PRESSURE_PSI = "psi";

class PressureSensor {
 private:
  TwoWire* _wire = nullptr;
  float _rangeKpa = 0;  // Full scale of the sensor, 0 = no sensor
  float _offsetKpa = 0;
  float _rawKpa = NAN;  // Reading without the offset
  volatile bool _calibrateRequested = false;
  float _pressureKpa = NAN;
  float _temperatureC = NAN;
  bool _active = false;

 public:
  // rangeKpa is the sensor's full scale (e.g. 400 for a 0-0.4 MPa sensor)
  bool setup(TwoWire* wire, int sda, int scl, float rangeKpa, float offsetKpa);
  bool read();
  bool isActive() const { return _active; }

  // Zero calibration: schedule from the web handler, run from the main loop.
  // Averages a few readings with no pressure applied and stores the negated
  // mean as the offset. Returns false if the readings failed.
  void scheduleCalibrate() { _calibrateRequested = true; }
  bool isCalibrateRequested() const { return _calibrateRequested; }
  bool calibrate(float& offsetKpa);

  // Gauge pressure in kPa, NAN if there is no valid reading
  float getPressureKpa() const { return _pressureKpa; }
  float getTemperatureC() const { return _temperatureC; }

  // Pressure in "bar", "kpa" or "psi" (anything else is treated as bar)
  float getPressure(const char* unit) const;
};

extern PressureSensor myPressure;

#endif  // SRC_PRESSURE_HPP_

// EOF
