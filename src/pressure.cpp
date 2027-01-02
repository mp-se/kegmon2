#include <log.hpp>
#include <pressure.hpp>

namespace {
constexpr uint8_t XIDIBEI_I2C_ADDRESS = 0x7F;
constexpr uint32_t CONVERSION_MS = 50;
constexpr float KPA_PER_PSI = 6.894757f;
}  // namespace

bool PressureSensor::setup(TwoWire* wire, int sda, int scl, float rangeKpa,
                           float offsetKpa) {
  _active = false;
  _pressureKpa = NAN;
  _temperatureC = NAN;
  _wire = wire;
  _rangeKpa = rangeKpa;
  _offsetKpa = offsetKpa;

  if (_wire == nullptr || _rangeKpa <= 0) return false;

  _wire->begin(sda, scl);
  _wire->beginTransmission(XIDIBEI_I2C_ADDRESS);
  _active = (_wire->endTransmission() == 0);

  Log.notice(F("PRES: Sensor on SDA=%d SCL=%d range=%F kPa found=%s." CR), sda,
             scl, _rangeKpa, _active ? "yes" : "no");
  return _active;
}

bool PressureSensor::applyConfig(TwoWire* wire, int sda, int scl,
                                 float rangeKpa, float offsetKpa) {
  if (rangeKpa == _rangeKpa) {
    _offsetKpa = offsetKpa;
    return false;
  }
  setup(wire, sda, scl, rangeKpa, offsetKpa);
  return true;
}

bool PressureSensor::read() {
  if (!_active) return false;

  _pressureKpa = NAN;
  _temperatureC = NAN;
  _rawKpa = NAN;

  // Start a pressure + temperature conversion
  _wire->beginTransmission(XIDIBEI_I2C_ADDRESS);
  _wire->write(0x30);
  _wire->write(0x0A);
  if (_wire->endTransmission() != 0) {
    Log.error(F("PRES: Failed to start conversion." CR));
    return false;
  }

  delay(CONVERSION_MS);

  // Read 3 bytes of pressure and 2 bytes of temperature
  _wire->beginTransmission(XIDIBEI_I2C_ADDRESS);
  _wire->write(0x06);
  if (_wire->endTransmission() != 0 || _wire->requestFrom(XIDIBEI_I2C_ADDRESS, 5) != 5) {
    Log.error(F("PRES: Failed to read the result." CR));
    return false;
  }

  uint8_t p[3], t[2];
  for (auto& b : p) b = _wire->read();
  for (auto& b : t) b = _wire->read();

  // 24 bit signed pressure, 16 bit signed temperature (1/256 degree C)
  int32_t rawP = (static_cast<int32_t>(p[0]) << 16) |
                 (static_cast<int32_t>(p[1]) << 8) | p[2];
  if (rawP & 0x00800000) rawP |= 0xFF000000;
  const int16_t rawT = static_cast<int16_t>((t[0] << 8) | t[1]);

  _rawKpa = static_cast<float>(rawP) / 0x800000 * _rangeKpa;
  _pressureKpa = _rawKpa + _offsetKpa;
  _temperatureC = static_cast<float>(rawT) / 256.0f;

  // A gauge sensor cannot read far outside its range: treat as a bus error
  if (_pressureKpa > _rangeKpa * 1.1f || _pressureKpa < -_rangeKpa * 0.1f) {
    Log.warning(F("PRES: Reading %F kPa is outside the range." CR),
                _pressureKpa);
    _pressureKpa = NAN;
    return false;
  }

  Log.notice(F("PRES: %F kPa, %F C." CR), _pressureKpa, _temperatureC);
  return true;
}

bool PressureSensor::calibrate(float& offsetKpa) {
  constexpr int SAMPLES = 5;
  _calibrateRequested = false;
  if (!_active) return false;

  float sum = 0;
  for (int i = 0; i < SAMPLES; i++) {
    // read() can reject a value that is outside the range with the old
    // offset, so only the raw value matters here.
    read();
    if (isnan(_rawKpa)) return false;
    sum += _rawKpa;
    delay(100);
  }

  _offsetKpa = -(sum / SAMPLES);
  _pressureKpa = _rawKpa + _offsetKpa;
  offsetKpa = _offsetKpa;
  Log.notice(F("PRES: Calibrated zero, offset = %F kPa." CR), _offsetKpa);
  return true;
}

float PressureSensor::getPressure(const char* unit) const {
  if (isnan(_pressureKpa)) return NAN;
  if (unit != nullptr && strcmp(unit, PRESSURE_KPA) == 0) return _pressureKpa;
  if (unit != nullptr && strcmp(unit, PRESSURE_PSI) == 0)
    return _pressureKpa / KPA_PER_PSI;
  return _pressureKpa / 100.0f;  // bar
}

PressureSensor myPressure;

// EOF
