# Scale test results

Linearity sweeps made with step 5 of the calibration wizard (`LinearitySweep`).
Each run is kept here so runs at different HX711 sample rates can be compared.

| Test | HX711 rate | Date | Status |
|---|---|---|---|
| 1 | 10 SPS | 2026-12-21 | Done, below |
| 2 | 80 SPS | - | To be done, same weights and order |

## Method

- Scale calibrated with 6.13 kg in steps 1-3 of the wizard, then step 5.
- Reference weights 6.13, 3.86 and 0.89 kg. The sweep measures empty, all seven
  combinations going up (0.89 to 10.88 kg), the same going down, and empty
  again: 15 measurements.
- A measurement is the mean of eight new readings within 0.01 kg of each other
  (`readSettledWeight`). A repeated identical value is not counted as new.
- The **Copy results** button in step 5 puts the table on the clipboard in the
  layout used below, with the sample rate, calibration factor and offset read
  from the device, so a run can be pasted straight into this file.
- Limits in the UI: a known weight is OK within 1 % (at least 10 g) and Check
  within 3 % (at least 30 g); an empty scale is OK within 20 g and Check within
  50 g. Linearity is OK when no point is further from the fitted line than 0.1 %
  of the heaviest load (at least 10 g) and Check up to 0.3 % (at least 30 g).

## Test 1 - 10 SPS (2026-12-21)

Not recorded: device and scale input, temperature, firmware build, how long the
sweep took. Fill in for test 2 so the runs can be compared.

| # | Load | Expected kg | Measured kg | Deviation g | From line g (UI) | Result |
|---|---|---|---|---|---|---|
| 1 | Empty | 0.000 | 0.005 | +5 | +38 | OK |
| 2 | 0.89 | 0.890 | 0.865 | -25 | +13 | Check |
| 3 | 3.86 | 3.860 | 3.788 | -72 | -16 | Check |
| 4 | 3.86 + 0.89 | 4.750 | 4.667 | -83 | -21 | Check |
| 5 | 6.13 | 6.130 | 6.073 | -57 | +13 | OK |
| 6 | 6.13 + 0.89 | 7.020 | 6.953 | -67 | +8 | OK |
| 7 | 6.13 + 3.86 | 9.990 | 9.891 | -99 | -5 | OK |
| 8 | 6.13 + 3.86 + 0.89 | 10.880 | 10.777 | -103 | -4 | OK |
| 9 | 6.13 + 3.86 | 9.990 | 9.912 | -78 | +15 | OK |
| 10 | 6.13 + 0.89 | 7.020 | 6.952 | -68 | +7 | OK |
| 11 | 6.13 | 6.130 | 6.071 | -59 | +11 | OK |
| 12 | 3.86 + 0.89 | 4.750 | 4.662 | -88 | -27 | Check |
| 13 | 3.86 | 3.860 | 3.801 | -59 | -3 | Check |
| 14 | 0.89 | 0.890 | 0.830 | -60 | -22 | Fail |
| 15 | Empty | 0.000 | -0.041 | -41 | -8 | Check |

Rows 1-8 are going up, rows 9-15 going down.

### Numbers (calculated from the table)

| | Gain error | Zero offset | Largest distance from line |
|---|---|---|---|
| All 15 points | -0.60 % | -33 g | 38 g (0.35 % of 10.88 kg) |
| Loaded points only (13) | -0.46 % | -44 g | 23 g (0.21 % of 10.88 kg) |
| Going up (8) | -0.84 % | -17 g | 26 g |
| Going down, loaded (6) | -0.16 % | -60 g | 20 g |

Hysteresis, reading going down minus going up at the same load:

| Load kg | 0.89 | 3.86 | 4.75 | 6.13 | 7.02 | 9.99 |
|---|---|---|---|---|---|---|
| Difference g | -35 | +13 | -5 | -2 | -1 | +21 |

Zero: +5 g before the sweep, -41 g after it, a shift of -46 g.

### Observations

- **The scale reads low by a roughly constant 25-100 g**, 57 g at the
  calibration weight itself (6.073 kg for 6.13 kg). In an earlier wizard run on
  the same kind of board step 4 showed 6.129 kg right after calibration. If this
  sweep followed such a calibration, the reading at 6.13 kg moved by about -57 g
  (-0.9 %) between calibration and the sweep. That is not confirmed, because the
  time between calibration and sweep was not recorded.
- **The points follow a straight line well.** Without the empty readings no
  point is further than 23 g from the line (0.2 % of the heaviest load) and the
  gain error is about -0.5 %. A bent scale would show a pattern in the residuals;
  these have mixed signs and no curve.
- **The empty readings are what break the verdict.** The first empty reading
  (+5 g) is 38 g from the fitted line, which is more than the Check limit, so
  with the empty points included the linearity limit is exceeded. This is zero
  drift, not curvature.
- **Zero drifts during the run** (-46 g), which is the largest single effect. The
  empty reading after the sweep is lower than before it. Load cells recover
  slowly after a load has been on them, so some of this may be creep.
- **Up and down do not disagree in a consistent direction.** The sign of the
  difference changes with the load (-35 g at 0.89 kg, +21 g at 9.99 kg), and at
  6.13 and 7.02 kg the two passes agree within 2 g. That looks like drift of about
  +-20 g over the run rather than hysteresis.
- **Percent limits are harsh for small loads.** Row 14 fails at -6.7 % but it is
  the same -60 g as most other rows, only on a 0.89 kg load.

### What it means for Kegmon

Pours and volumes use differences between weights, so a constant offset does not
matter. What matters is the gain error (about -0.5 %, 2 g on a 0.4 kg pour) and
the drift. A drift of tens of grams within a run is larger than the 0.02 kg a
pour must fall before it can start (`POUR_START_MIN_DROP`), but the baseline
follows the drift (`DriftReference`), so slow drift is not taken for a pour.

### Conclusion test 1

At 10 SPS the scale is linear within about 0.2 % of full scale, with a gain error
of about -0.5 %, but the zero point drifts by tens of grams during a run. Whether
the 10 SPS setting or the board causes the drift is not known; test 2 at 80 SPS
on the same board and scale shows that.

## Test 2 - 80 SPS

Repeat with the same reference weights (6.13, 3.86, 0.89 kg), the same order,
the same scale input and the same board. Record before starting: device and scale
input, temperature, firmware build and the time the sweep starts and ends (Copy
results adds the date, time, sample rate and calibration). Let the
scale warm up first, and take the first empty reading after the weights have been
standing next to the scale, not just lifted off it.

Compare with test 1: gain error, largest distance from the line, zero before and
after, and the up/down differences above.

| # | Load | Expected kg | Measured kg | Deviation g | From line g | Result |
|---|---|---|---|---|---|---|
| 1 | Empty | 0.000 | | | | |
| 2 | 0.89 | 0.890 | | | | |
| 3 | 3.86 | 3.860 | | | | |
| 4 | 3.86 + 0.89 | 4.750 | | | | |
| 5 | 6.13 | 6.130 | | | | |
| 6 | 6.13 + 0.89 | 7.020 | | | | |
| 7 | 6.13 + 3.86 | 9.990 | | | | |
| 8 | 6.13 + 3.86 + 0.89 | 10.880 | | | | |
| 9 | 6.13 + 3.86 | 9.990 | | | | |
| 10 | 6.13 + 0.89 | 7.020 | | | | |
| 11 | 6.13 | 6.130 | | | | |
| 12 | 3.86 + 0.89 | 4.750 | | | | |
| 13 | 3.86 | 3.860 | | | | |
| 14 | 0.89 | 0.890 | | | | |
| 15 | Empty | 0.000 | | | | |
