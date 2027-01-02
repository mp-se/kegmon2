.. _releases:

Releases 
########

v2.0.0 - beta 1
===============

This is the first beta. The focus since alfa 1 has been pour detection. Please
report pours that are missed, counted twice or registered with the wrong volume.

Pour detection

* Reworked detection that tracks thermal drift and uses a sliding window for the slope.
* Slow pours at low pressure are detected.
* A pour is published once the weight has settled, and foamy pours in several
  rounds are merged into one.
* Better handling of jolts and disturbances that hit several scales at once.

New features

* Support for a gas line pressure sensor (XIDIBEI XDB401, 0.2, 0.4 or 0.5 MPa).
* A *Scale test* page with live weights, zeroing without losing the calibration
  factor and measurements with known weights.
* Optional linearity sweep in the calibration wizard.
* BrewGraph integration.
* InfluxDB now also receives live weight, drift reference, calibration values
  and gas line pressure.
* Hourly status events with a weight snapshot, and an extended event log format.
* The web interface is prepared for translations (English only for now).
* The firmware upload page rejects files built for another chip or board variant.
* 3D models for the case base and lid.

Fixes

* Beer volume calculations in integrations, CSV events and recent events.
* Restoring a backup now restores the scale calibration.
* A scale whose HX711 is not ready at startup is retried before it is disabled.
* Statistics, "last pour" and event timestamps show correct values.

Removed

* BrewLogger integration.

v2.0.0 - alfa 1
===============

* New redesigned hardware and PCB for supporting more than 2 scales (PCB v1.1 required)
* New scale reading and filtering engine to improve accuracy and pour detection.
* Event based engine so now its possible to send notification to HA when entering pouring state or any other state.
* Upgraded dependencies to latest versions

Dropped support for

* DHT22 and BME temperature sensors (use DS18B20 instead).
* LiquidCrystal I2C displays.
* OLED displays.
* ESP8266 and ESP32 mini boards

Not yet completed:

* BLE temperature sensor support
* Additional TFT display options
