Troubleshooting
###############

This page helps you find out why a scale will not calibrate or shows wrong
weights. Most problems are in the load cell, its cable or the soldering, not in
the firmware, so the guide goes from what you see in the log to what to measure.

What you need: a multimeter (resistance and DC voltage, with a millivolt range),
a known weight and the serial log or the log page in the web interface.

Symptoms and what they mean
===========================

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - What you see
     - Likely cause
   * - Calibration "completes" but the weight jumps between several kg, even
       with nothing on the scale
     - The scale saw no signal change between tare and the known weight, so the
       saved factor is far too small. See `Calibration gives a tiny factor`_.
   * - Log shows ``Load cell error - reason=2`` followed by ``Load cell signal
       recovered``, repeating
     - Reading is outside ±50 kg (``reason=2``). This is the usual result of a
       wrong factor, not a failing load cell.
   * - State keeps changing between ``InvalidWeight``, ``Settling``,
       ``KegAbsent`` and ``ReplacingKeg`` with nothing touching the scale
     - Same cause: noise multiplied by a far too small factor.
   * - Calibration wizard stops with "did not result in a stable scale"
     - The scale never reached ``Stable`` after the factor step. Fix the signal
       first, then start over.
   * - ``HX711 not responding, disabling interface`` at startup
     - The HX711 is not detected. Check the module, its power and the data and
       clock connections.

Calibration gives a tiny factor
===============================

During calibration the log line to look at is::

    SCAL: HX711 Detecting factor for weight 6.10, raw 15.57, factor 2.55

``raw`` is the reading with the zero offset removed. With a working load cell and
a real weight it is large, typically thousands or more, and the factor is of the
same order. If ``raw`` is close to zero (a few counts up or down, even negative)
the scale did not see the weight at all. Fix the signal before trying again; a
factor from such a run is not usable.

Check these first, in order:

1. The scale was **empty** when you tared, and the weight was placed on it
   **after** the tare completed.
2. The weight rests on the load cell, in the direction the cell is made to
   measure (follow the arrow on the cell), not on the frame.
3. The calibration view shows the right scale. Scale 1 is the first choice.
4. The cell is connected to the right jack and the plug is fully seated.

If these are right and the value is still near zero, measure the hardware as
described below.

Measuring the load cell path
============================

Work from the cell to the HX711. Each step rules out one part. Compare against a
slot that works whenever possible: swapping a cell or a cable between two slots
quickly shows whether the fault follows the cell, the cable or the board.

Pinout of the RJ45 jacks on the controller board:

.. list-table::
   :header-rows: 1
   :widths: 15 25 60

   * - Jack pin
     - Signal
     - Goes to HX711 pad
   * - 1, 7
     - GND
     - GND
   * - 2
     - 3.3 V
     - VCC
   * - 3
     - BLK (E−)
     - BLK
   * - 4
     - GRN (A+)
     - GRN
   * - 5
     - WHT (A−)
     - WHT
   * - 6
     - RED (E+)
     - RED
   * - 8
     - Temperature sensor data
     - not used by the HX711

Colours follow the usual cell wiring: red and black are the excitation, white and
green are the signal. Verify against your cell if the colours differ.

1. Excitation voltage
*********************

With power on and the cell plugged in, measure between jack pin 6 (RED) and
pin 3 (BLK). It should read about 3.3 V. If not, check VCC and GND on the HX711
module and the solder joints of the jack.

2. Signal wires
***************

Measure WHT and GRN each against GND. Both should be about half the excitation
voltage (around 1.6 V) and close to each other. A wire at 0 V or at 3.3 V is
shorted or open. Note that two floating inputs can also show similar voltages, so
this test does not prove the wires are connected. Use the resistance test below.

3. Resistance of the cell wiring (power off)
********************************************

With the cell plugged in and the power off, measure between the **board-side jack
pins**:

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Between
     - Expected
   * - RED and BLK (pins 6 and 3)
     - the cell's resistance, typically a few hundred ohms to about 1 kΩ
   * - WHT and GRN (pins 5 and 4)
     - similar value
   * - RED and WHT, RED and GRN
     - similar value

The exact numbers vary with the cell. Compare with a slot that works, using the
same cell. An open reading (the meter shows megohms or "OL") on one pair means a
broken connection somewhere in that wire pair. Wiggle the plug and the cable
while measuring: a reading that jumps points to a poor contact.

4. Find where the break is
**************************

If one pair is open, probe from the jack towards the HX711 and from the cell
towards the jack:

* **Cell plug to jack pins on the board.** Measure at the plug contacts first,
  then at the jack pins on the underside. Open here means the plug or jack
  contact is bad. Reseat the plug, check that no contact in the jack is bent, and
  that no gold contact in the plug is pushed back.
* **Jack pin to HX711 pad.** Measure continuity between the jack pin and the pad
  (see the table above). Open here is a cold joint or a damaged trace. Re-solder
  the jack and the HX711 socket pins.
* **Across the HX711 pads.** If the wiring is fine up to the pads but the scale
  still reads nothing, try another HX711 module in the same slot.

5. Signal under load
********************

With excitation and continuity confirmed, measure between WHT and GRN in
millivolts, at the jack. Unloaded the voltage is a few millivolts or less. When
you press on the platform or add the weight it should change by about 1 mV or
more. If it moves at the jack but the firmware reads nothing, the problem is
after the jack (trace, socket or HX711 module). If it does not move, the cell is
not loaded correctly or is damaged.

Why a fault can look inconsistent
=================================

A single bad contact can make the problem depend on the combination of cell,
cable and jack. For example, a cell that fails in one slot but works in another,
while a different cell works in the first slot, usually points to a marginal
contact between that cell's plug and that jack, not to the scale or the port.
Measure the resistance test above in each combination and compare.

After the repair
================

1. Remove everything from the scale and run the calibration wizard from the
   start (tare first, then add the known weight).
2. Check that the logged ``raw`` is large and that the factor is of a sensible
   size.
3. Verify that the displayed weight is steady with the scale empty and follows
   the weight when you add and remove it.
