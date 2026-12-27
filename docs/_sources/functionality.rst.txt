.. _functionality:

Functionality
=============

KegMon is a comprehensive keg monitoring system designed for homebrewers, providing real-time tracking of beer levels, pours, and environmental conditions. Key features include:

* **Modern Web-Based Interface**

  A modern HTML5 web interface accessible from any device, enabling easy configuration of settings, real-time monitoring of keg status, and management of beer data without needing direct hardware access.

* **Graphical Interface on TFT Screen**

  An adaptive graphical user interface displayed on the device's TFT screen, which dynamically adjusts based on the number of installed scales to provide clear, intuitive navigation and data visualization.

* **3-Step Easy Scale Calibration**

  A straightforward 3-step calibration process performed entirely through the web interface: tare the scale to zero, calculate the calibration factor using a known weight, and verify accuracy for reliable measurements.

* **3D Printable Bases for Kegs**

  Includes 3D models for custom keg bases, or compatibility with other commercially available load cell bases, allowing flexible hardware setup for various keg sizes and types.

* **Hardware Support for Up to 4 Scales**

  Designed to support up to 4 scales simultaneously, with each scale capable of displaying real-time statistics on an attached display, enabling monitoring of multiple kegs in a single system.

* **Stable Level Detection and Keg Lifecycle States**

  Each scale has an independent state machine for settling, stable monitoring,
  pouring, keg absence/replacement, calibration-required, invalid readings and
  load-cell errors. A new baseline is committed only after the signal has
  settled, which avoids locking an intermediate post-pour weight.

* **Pour Detection and Event History**

  Dual-filter slope analysis detects realistic downward flow, tracks the pour,
  and records completion data. Events are available in the web interface; when
  SD-card support is enabled and the card mounts, persistent CSV event history
  is also available.

* **Volume Estimation**

  Calculates remaining beer volume in terms of glasses or pints, factoring in the keg's weight, final gravity, and the pre-configured weight of an empty keg for precise inventory management.

* **Home Assistant Integration**

  Publishes scale readings and state transitions over MQTT, including entering
  the pouring state and other supported state events. Configure the broker
  under **Integrations → Home Assistant**.

* **BrewSpy Integration**

  Connects to BrewSpy to fetch and import brew data, automatically updating keg levels and beer information when batches are changed or new brews are added.

* **BrewLogger and Barhelper Integrations**

  Sends keg and pour information to the configured BrewLogger endpoint and can
  publish keg information to configured Barhelper monitors.

* **BrewGraph Integration**

  Sends per-keg volume and pour updates to BrewGraph and can fetch beer
  metadata for the tap list. Configure the base URL and a token for each scale.

* **Brewfather Integration**

  Fetches recent brews for selection and beer metadata import. Available data
  depends on the Brewfather response and configured credentials.

* **Easy Software Updates**

  Supports over-the-air software updates directly through the web UI, ensuring the device stays current with the latest features and bug fixes without physical access.

* **Temperature Sensors**

  Supports DS18B20 sensors on the shared OneWire bus. A sensor ID can be
  assigned to each tap for per-keg temperature display and integrations.

* **Gas Line Pressure Sensor**

  Optional XIDIBEI XDB401 pressure sensor on the extension connector. The
  pressure is read every 30 seconds, shown on the index page, available in
  ``/api/status`` and sent to InfluxDB. The zero point is set with the
  *Calibrate zero* button on the Sensor page.

* **Backup and Restore of Settings**

  Allows full backup and restore of device configurations as JSON files, useful for recovery from hardware issues or replicating setups across multiple devices by editing the "id" fields to match each unit's unique ID (available on the index page).

* **Unit Preferences**

  Flexible unit selection for temperature (Celsius or Fahrenheit), weight (kg or lbs), and volume (cl, UK fl. oz, or US fl. oz), and pressure (kPa, bar, or PSI), with all internal calculations using metric units (Celsius, kg, cl, kPa) and automatic conversion for display.
