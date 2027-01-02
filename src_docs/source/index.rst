.. KegMon documentation master file, created by
   sphinx-quickstart on Tue Jun  7 09:29:30 2022.
   You can adapt this file completely to your liking, but it should at least
   contain the root `toctree` directive.

Welcome to KegMon2 - Keg Level Monitor
--------------------------------------

.. note::
  Reflects the current v2.0.0 (beta 1).

Introduction
============

KegMon2 is an open-source keg monitoring system for tracking beer levels,
pours, and scale conditions. It supports up to four scales on the Lolin
ESP32-S3 PRO and provides a TFT display and browser-based interface.
Integrations include Home Assistant over MQTT, Brewfather, BrewSpy, BrewGraph,
Barhelper, and InfluxDB v2; their supported data flows differ.

The system features two primary interfaces: a graphical TFT display on the device and a web-based interface accessible from any browser. It uses advanced filtering algorithms to compensate for the unpredictability of inexpensive load cells, ensuring stable and accurate readings.

To detect level changes, KegMon employs a dual-filter approach: a fast filter triggers the system into a "pouring" state upon initial weight changes, while slower filters validate the event by measuring the weight drop per second (slope). This helps distinguish genuine pours from minor fluctuations.

The per-scale state machine detects pouring from weight-slope changes and waits
for the load to settle before committing a new stable baseline. It distinguishes
events such as keg removal/replacement, invalid weight, load-cell errors, and
calibration problems. A scale whose HX711 is not detected at startup is disabled
for that session. The currently implemented firmware supports up to four scales.

The v2.0.0 update is backward-compatible with scales from previous versions, requiring only a controller upgrade. The project includes:

* Software for managing scales, processing readings, and providing interfaces.
* Hardware designs using standard HX711 AD converters, load cells, and temperature sensors.
* 3D models for keg bases and display enclosures.

Hardware Options
================

Board
*****

The current version exclusively supports the Lolin ESP32 S3 PRO board, which provides the dual-core processing needed for background tasks and advanced filtering. It includes an onboard SD card slot and connectors for the TFT display.

.. image:: images/esp32s3_pro.jpg
  :width: 600
  :alt: ESP32 S3 PRO board

Display
*******

The current firmware builds support these TFT controller variants:

* ILI9341 at 240 x 320 pixels, with or without SD-card support.
* ILI9488 at 480 x 320 pixels, with SD-card support.

The Lolin 2.4-inch ILI9341 display is the documented reference display.

.. image:: images/tft_24.jpg
  :width: 400
  :alt: Lolin TFT 2.4" display

HX711
*****

For the ADC (HX711 board), use a module whose pinout matches the controller
PCB. The firmware measures whether each detected HX711 is operating at 10 or
80 samples per second; it does not require a particular sampling-rate variant.

.. image:: images/hx711-options.png
  :width: 800
  :alt: HX711 boards

Verify the module's pinout and wiring before powering the controller. A module
that does not respond during startup leaves that scale disabled.

Temperature Sensor
******************

The system supports DS18B20 one-wire temperature sensors, with the ability to use one per scale base for precise monitoring of each keg's environment.

Pressure Sensor
***************

An optional gas line pressure sensor can be connected to the extension
connector (J6, *Extension 1* on the PCB). It is an XIDIBEI XDB401 gauge pressure
sensor with an I2C interface (address 0x7F). The sensor is connected as follows:

====  =========  =====================================  ===============
Pin   PCB label  Function                               Sensor
====  =========  =====================================  ===============
1     GND        Ground                                 GND
2     DATA       GPIO 2, used as SDA                    SDA
3     PWR        GPIO 4 (toggle), used as SCL           SCL
4     3.3V       +3.3 V supply                          VCC
====  =========  =====================================  ===============

Choose a sensor with the smallest measuring range that covers what you want to
measure, since the accuracy is relative to the full scale:

* Serving pressure is normally 0.8 - 1.2 bar. A 0 - 0.2 MPa (2 bar) sensor is
  enough if you only want to monitor serving pressure.
* To also follow carbonation pressure, which can be up to 3 bar, use a
  0 - 0.4 MPa (4 bar) sensor.

Sensors with a larger range are not supported since the resolution is too poor
in the normal pressure range.

Sponsor
=======

.. image:: images/pcbway.png
  :width: 250
  :alt: PCBWay logo
  :target: https://www.pcbway.com/

`PCBWay <https://www.pcbway.com/>`_ has sponsored this project with PCBs for the
KegMon controller and scale boards. Thank you for supporting open source
hardware for home brewing!

Credits
=======
Thanks to the following projects and libraries that made KegMon possible:

* https://github.com/mp-se/espframework
* https://github.com/thijse/Arduino-Log
* https://github.com/bblanchon/ArduinoJson
* https://getbootstrap.com
* https://chartjs.org
* https://modelviewer.dev/
* https://github.com/pstolarz/OneWireNg
* https://github.com/pstolarz/Arduino-Temperature-Control-Library
* https://github.com/ESP32Async/ESPAsyncWebServer
* https://github.com/ESP32Async/AsyncTCP
* https://github.com/Bodmer/TFT_eSPI
* https://github.com/RobTillaart/HX711
* https://github.com/lvgl/lvgl

.. toctree::
   :maxdepth: 2
   :caption: Contents:

   
   functionality
   releases
   building
   installation
   configuration
   license
   development
   troubleshooting
   q_and_a


Indices and tables
==================

* :ref:`genindex`
* :ref:`modindex`
* :ref:`search`
