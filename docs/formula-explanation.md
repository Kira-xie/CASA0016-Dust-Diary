# Measurement and Calibration

**Dust Diary · CASA0016 — Connected Sensor Systems · Jiahan Xie**

[Project README](../README.md) · [Earlier technical principles](technical-principles.md) · [Sensor and illumination comparison](test-comparison.md)

## 1. Measurement scope and firmware versions

Dust Diary uses two red illumination LEDs and a central BH1750 light sensor to detect light redirected by a removable transparent plastic Petri dish. Its output is a relative optical index (0–100), not a measurement of dust mass, particle concentration or airborne PM2.5. The positive mapping is specific to the optical geometry and reference samples.

This document separates two implementations:

- **Archived V7:** the [repository source](../sketches/v7/v7.ino) uses fixed endpoints of 59.250 and 60.600 lux with three rounds of two valid samples.
- **Final session-baseline approach:** the first complete measurement after startup sets a clean reference for the rest of the session. The intended final span is 1.0 lux, based on the approximately 1 lux separation observed across earlier development tests. The last available local session-baseline sketch uses 1.3 lux; the 1.0 lux setting should be confirmed in the actual uploaded firmware. No final-code link is included because that file is not present in the available repository snapshot.

The following derivations use the shared acquisition method and explicitly identify the version-specific mapping. Older technical notes may describe earlier calibration endpoints or glass samples; the final collection dish is plastic.

## 2. BH1750 raw reading conversion

The inspected sketches use BH1750 one-time high-resolution mode 2 (`0x21`) with measurement-time register `MTREG = 254`. The firmware converts the unsigned raw count $r$ to an illuminance reading $L$ using its sensor quantum $q$:

$$
q = \frac{69}{2.4M}
$$

$$
L = rq
$$

Here $M$ is the measurement-time register setting. At $M=254$, the nominal conversion factor is approximately 0.1132 lux per raw count. This conversion factor describes numerical quantisation in the firmware, not the absolute measurement accuracy or precision of the complete optical system. In particular, red illumination and the sensing geometry affect the optical response.

## 3. Ambient-light compensation

For each sample, the firmware acquires a fresh sequence of three readings:

| Reading | Illumination | Purpose |
| --- | --- | --- |
| OFF1 | Both detection LEDs off | Background before illumination |
| ON | Detection LEDs on | Background plus active optical response |
| OFF2 | Both detection LEDs off | Background after illumination |

The timestamps $t_{\mathrm{OFF1},i}$, $t_{\mathrm{ON},i}$ and $t_{\mathrm{OFF2},i}$ correspond to the recorded measurement start times for sample $i$. The estimated background at the ON timestamp is calculated by linear interpolation.

### 3.1 Time-weighted interpolation

When the elapsed time between the two OFF readings is non-zero, the interpolation weight is:

$$
w_i = \min(1, \max(0, \frac{t_{\mathrm{ON},i}-t_{\mathrm{OFF1},i}}{t_{\mathrm{OFF2},i}-t_{\mathrm{OFF1},i}}))
$$

The firmware uses $w_i=0.5$ if the denominator is zero. Bounding the weight between 0 and 1 prevents extrapolation.

The estimated ambient illuminance is:

$$
A_i = (1-w_i)L_{\mathrm{OFF1},i}+w_iL_{\mathrm{OFF2},i}
$$

When the sampling times are symmetric, the weight is 0.5 and this reduces to the simple mean of the two OFF readings.

### 3.2 Corrected optical signal

$$
S_i = L_{\mathrm{ON},i}-A_i
$$

$S_i$ is the corrected response in lux for one accepted sample. It may include reflections from the dish, particles and the enclosure, as well as residual direct light leakage. Background subtraction does not separate those contributions.

**Illustrative example, not recorded experimental data:** if OFF1 = 0.10 lux, ON = 60.15 lux and OFF2 = 0.20 lux, with symmetric timing, the estimated background is 0.15 lux and the corrected response is 60.00 lux.

## 4. Sample quality and dish-change detection

The difference between the two OFF readings provides a short-term ambient variation check:

$$
V_i = |L_{\mathrm{OFF2},i}-L_{\mathrm{OFF1},i}|
$$

The inspected session-baseline source and archived V7 use `MAX_AMBIENT_DRIFT = 0.35f`. A sample with variation above 0.35 lux is rejected. Other quality checks include failed I²C readings, raw counts at or above 65,530 (treated as saturation), and a corrected signal below minus two sensor quanta. These are firmware acceptance criteria, not experimentally established dust classification thresholds.

The OFF readings also provide an ambient peak used to infer whether the optical cover is open:

$$
P_i = \max(L_{\mathrm{OFF1},i}, L_{\mathrm{OFF2},i})
$$

With both OFF readings available, this is the peak used by the session-baseline sketch. Its configured opening threshold is 2.0 lux, and the closing threshold is 0.35 lux during dish-change handling. The reconstructed session-baseline sketch also waits for the normal 1,000 ms post-closure settling interval before accepting another sample. This is not an added startup warm-up.

A detected dish change or excessive ambient variation clears the current capture in the session-baseline implementation. Other invalid readings clear the incomplete round. Completed rounds may be retained after an ordinary sensor fault; discarded incomplete samples do not contribute to the final six-sample mean.

The cover state is inferred optically rather than directly measured by a mechanical switch. Its reliability therefore depends on external light conditions and enclosure shielding.

## 5. Repeated measurements and mean signal

The firmware accepts two valid samples per round and three completed rounds per result. For round $j$, the mean is:

$$
R_j = \frac{S_{2j-1}+S_{2j}}{2}
$$

The final corrected signal is the mean of the three round means:

$$
S = \frac{R_1+R_2+R_3}{3}
$$

With two samples per round, this is equivalent to:

$$
S = \frac{1}{6}\sum_{i=1}^{6} S_i
$$

The index is calculated **after** averaging the corrected signals. The firmware does not average six individually clipped dust indices. Averaging helps reduce short-term random variation but cannot remove a systematic offset shared by all samples.

## 6. Historical fixed-reference mapping (archived V7)

In the archived V7 source, `HIGHER_SIGNAL_MORE_DUST = true` selects the positive mapping. The provisional low and high endpoints are 59.250 and 60.600 lux respectively.

$$
D_{\mathrm{fixed}} = \min(100, \max(0, 100\frac{S-59.250}{60.600-59.250}))
$$

The fixed span is 1.350 lux. The clean reference maps to zero and the high reference maps to 100. Values outside the interval are clipped to the valid index range.

Development observations showed that the absolute signal could shift after uploading the sketch, restarting the device or leaving it powered on. The observed clean-to-dusty separation was often around 1 lux. Fixed endpoints could therefore become unsuitable when the entire optical response shifted.

## 7. Final session-baseline calibration

### 7.1 Establishing the baseline

A known clean reference dish must be placed in the closed chamber before the device is switched on. The first complete valid six-sample mean defines the baseline:

$$
B = S_{\mathrm{clean}}
$$

The baseline is kept in memory and must not be reset when a new dish is inserted or when remeasurement is requested with the serial command `R`. Restarting the Arduino clears it. There is no automatic assumption that a later sample is clean, and no continuous baseline tracking.

### 7.2 Relative dust index

The signal difference for a new sample is:

$$
\Delta S = S-B
$$

The intended final mapping uses a full-scale difference of 1.0 lux, selected from the approximate separation observed in earlier tests. Denote this reference span by $\Delta S_{\mathrm{ref}}$.

$$
D = \min(100, \max(0, 100\frac{\Delta S}{\Delta S_{\mathrm{ref}}}))
$$

The equivalent implementation for the intended positive mapping is:

```cpp
constexpr float DUST_SIGNAL_RANGE = 1.0f;
float delta = signal - sessionBaseline;
float index = constrain(100.0f * delta / DUST_SIGNAL_RANGE, 0.0f, 100.0f);
```

This fragment illustrates the requested configuration; it is not a replacement for the complete firmware. The available local session-baseline sketch has `DUST_SIGNAL_RANGE = 1.3f`, so the final flashed sketch should be checked for consistency with the documented 1.0 lux range.

### 7.3 Worked examples

The examples below assume a startup baseline of 60.00 lux and a full-scale difference of 1.0 lux. They are calculated examples, not experimental observations.

| Corrected signal (lux) | Difference from baseline (lux) | Relative index |
| ---: | ---: | ---: |
| 59.90 | -0.10 | 0 |
| 60.00 | 0.00 | 0 |
| 60.25 | 0.25 | 25 |
| 60.50 | 0.50 | 50 |
| 60.75 | 0.75 | 75 |
| 61.00 | 1.00 | 100 |
| 61.20 | 1.20 | 100 |

The measured startup index is exactly zero by definition. An optional random 0–5 startup display in the local UI-demo variant is explicitly cosmetic and is not used in the measurement calculation, calibration or recorded experimental results.

## 8. Baseline drift and uncertainty

The session reference compensates for an additive offset that is already present when the clean dish is measured. If the optical response changes after calibration, the same shift remains in the calculated difference. For example, a further additive drift of 0.10 lux produces an index error of 10 points at a 1.0 lux span, before clipping. An increase or decrease in illumination gain is also not automatically corrected by a single baseline.

Possible contributors include plastic scratches, electrostatic attraction, particle properties, dish positioning, light-source and power variation, and feedback-light interference. These are hypotheses rather than experimentally isolated causes.

The 1.0 lux reference span is an empirical scaling choice, not a certified accuracy or universal relationship between lux and dust mass. A displayed 100 means the selected upper reference has been reached or exceeded; it does not imply complete dust coverage.

## 9. Result locking and experimental validation

Once the final mean is accepted, the firmware locks the index and updates the OLED, NeoPixel colours and sound. A subsequent detected dish change or requested remeasurement starts a new capture without changing the session baseline. The sensor can still monitor the chamber while the displayed result is locked.

For future quantitative validation, record the actual clean baseline, individual corrected samples, three round means, final mean, relative difference, measured index, time since startup, sample identity, illumination mode and power source. Test repeated insertions, matched clean/dusty pairs, multiple power cycles and extended battery-powered sessions. Keep illustrative examples and UI-demo values separate from recorded measurements.

See [test comparison](test-comparison.md) for earlier qualitative experiments and the [tests folder](../tests/) for archived component-test sketches. Scholarly and technical references are listed in the [project README](../README.md#references).
