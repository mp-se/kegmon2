# Scale test results

Linearity sweeps made with step 5 of the calibration wizard (`LinearitySweep`).
Each run is kept here so runs at different HX711 sample rates can be compared.

| Test | HX711 rate | Date | Status |
|---|---|---|---|
| 1 | 10 SPS | 2026-12-21 | Done, below |
| 2 | 80 SPS | 2026-12-21 | Done, below |

## Setup

The runs were made on a PCB rev 1.2 (PCBWay board) with another scale base
than the ones on tap2.local, one the user built earlier. The electronics are the
new generation, but the load cell and mechanics are a different base from
tap 1-3, so the comparison with the 1 036 g test on tap2.local is a comparison
of bases and does not isolate the PCB.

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
  the same base step 4 showed 6.129 kg right after calibration. If this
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

At 10 SPS the points lie within about 0.2 % of full scale of a straight line, with
a gain error of about -0.5 %, but the zero point drifts by tens of grams during a
run and up and down passes differ by up to 35 g. The scatter is the size of the
drift and not a curve, so it says little about the shape of the response. Whether
the 10 SPS setting or the base causes the drift is not known; test 2 at 80 SPS
on the same base shows that.

## Test 2 - 80 SPS (2026-12-21, finished 16:02)

Scale 1, HX711 at 80 SPS, calibration factor -21738.76, offset 57975 (read from
the device by Copy results). Not recorded: temperature, firmware build,
how long the sweep took or how long after calibration it was run.

| # | Load | Expected kg | Measured kg | Deviation g | From line g (UI) | Result |
|---|---|---|---|---|---|---|
| 1 | Empty | 0.000 | 0.005 | +5 | +14 | OK |
| 2 | 0.89 | 0.890 | 0.874 | -16 | +1 | Check |
| 3 | 3.86 | 3.860 | 3.841 | -19 | +24 | OK |
| 4 | 3.86 + 0.89 | 4.750 | 4.715 | -35 | +16 | OK |
| 5 | 6.13 | 6.130 | 6.116 | -14 | +49 | OK |
| 6 | 6.13 + 0.89 | 7.020 | 6.993 | -27 | +45 | OK |
| 7 | 6.13 + 3.86 | 9.990 | 9.883 | -107 | -9 | Check |
| 8 | 6.13 + 3.86 + 0.89 | 10.880 | 10.766 | -114 | -8 | Check |
| 9 | 6.13 + 3.86 | 9.990 | 9.887 | -103 | -5 | Check |
| 10 | 6.13 + 0.89 | 7.020 | 6.910 | -110 | -39 | Check |
| 11 | 6.13 | 6.130 | 6.035 | -95 | -32 | Check |
| 12 | 3.86 + 0.89 | 4.750 | 4.688 | -62 | -10 | Check |
| 13 | 3.86 | 3.860 | 3.814 | -46 | -3 | Check |
| 14 | 0.89 | 0.890 | 0.847 | -43 | -26 | Fail |
| 15 | Empty | 0.000 | -0.024 | -24 | -15 | Check |

Rows 1-8 are going up, rows 9-15 going down. The UI gave linearity Fail (largest
distance from the line 49 g, 0.45 % of 10.88 kg).

### Numbers (calculated from the table)

| | Gain error | Zero offset | Largest distance from line |
|---|---|---|---|
| All 15 points | -0.89 % | -9 g | 49 g (0.45 %) |
| Rows 1-6 only (up to 7.02 kg) | -0.33 % | -5 g | 14 g (0.20 %) |
| Rows 1-6, loaded only | -0.12 % | -17 g | 13 g (0.18 %) |
| Going up (8) | -0.99 % | +13 g | 34 g |
| Going down, loaded (6) | -0.84 % | -31 g | 20 g |

Hysteresis, reading going down minus going up at the same load:

| Load kg | 0.89 | 3.86 | 4.75 | 6.13 | 7.02 | 9.99 |
|---|---|---|---|---|---|---|
| Difference g | -27 | -27 | -27 | -81 | -83 | +4 |

Zero: +5 g before the sweep, -24 g after it, a shift of -29 g.

### Observations

- **Up to 7 kg the scale is very good.** Rows 1-6 follow a straight line with a
  gain error of -0.12 to -0.33 % and no point more than 14 g from the line. That
  is better than test 1 over the same range.
- **There is a step when 9.99 kg is put on.** The deviation goes from -27 g
  (7.02 kg, row 6) to -107 g (9.99 kg, row 7), a change of -80 g for 3 kg more
  load. The step does not go away when the load is taken off again: 7.02 kg reads
  -110 g going down against -27 g going up, and 6.13 kg reads -95 g against -14 g.
  The deviation then recovers step by step (-62, -46, -43, -24 g). This is
  history, not a bend in the response: after the heavy load the scale reads about
  80 g low and recovers slowly, as load cell creep or the mechanics settling would.
- **The single-line fit is therefore a poor description of this run.** The -0.89 %
  gain error and the Fail come from the step, not from the first part of the run.
- **Zero drift was smaller than in test 1** (-29 g against -46 g).

### Comparison

| | Test 1, 10 SPS | Test 2, 80 SPS |
|---|---|---|
| Gain error, all points | -0.60 % | -0.89 % |
| Largest distance from line | 38 g (0.35 %) | 49 g (0.45 %) |
| Zero before / after | +5 / -41 g | +5 / -24 g |
| Zero shift over the run | -46 g | -29 g |
| Up to 7 kg | deviation -25 to -83 g | deviation -14 to -35 g |
| Step after the heaviest load | not seen | -80 g |
| Up/down difference at 6.13 and 7.02 kg | 1-2 g | 81-83 g |

### Conclusion test 2

The sample rate does not explain the difference between the runs. The effect that
dominates test 2, a step of about 80 g after the heaviest load that recovers
slowly, is not in test 1, and one run at each rate cannot tell whether it comes
from 80 SPS, from the order or timing of the runs, or from the mechanics. It
comes from loading the scale to about 10 kg and looks like creep or settling in
the load cell or its mounting.

Both runs agree that the gain error is below 1 %. They do not show that the scale
is linear in a way a calibration could use: in test 2 the deviation depends on what
was on the scale before (an 80 g step after the heaviest load, 81-83 g between
going up and going down at 6-7 kg), and in test 1 it follows the zero drift. For
pours, which are differences between weights over seconds, an offset that builds
up over a heavy load and recovers over minutes matters little, and the drift
reference follows it.

### Calibration model

The results do not support a fitted-curve (multi-point) calibration. The
deviations are not a repeatable function of the load: the same load reads
differently depending on history and time, and the two runs differ in where the
error is. A curve fitted to one run would fit that run's drift and creep and would
be wrong in the next. The single-point calibration with one known weight stays,
and the sweep is a diagnostic of the scale, not an input to the calibration.

The whole range from an empty scale up is in use: plastic kegs are light, so low
loads are not outside the working range and are not left out of the test.

### To find out

- Repeat the 80 SPS run once more as it is, to see if the step comes back.
- Run a sweep that stops at 7 kg and one that starts at 10.88 kg and goes down, to
  see whether the heavy load always causes the step or only when it comes in the
  middle of a run.
- Run the same sweep at 10 SPS again. If the step appears there too, the difference
  between the runs was history and not sample rate.
- Note the time between the runs. A scale that has been loaded recently reads
  differently from one that has rested.
