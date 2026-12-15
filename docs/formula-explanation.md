# Measurement and Calibration

**Dust Diary · CASA0016 — Connected Sensor Systems · Jiahan Xie**

[Project README](../README.md) · [Technical principles](technical-principles.md) · [Test comparison](test-comparison.md)

## 1. Optical measurement

Two red LEDs illuminate a transparent plastic Petri dish. A central BH1750 measures redirected light. In this optical arrangement, a higher corrected signal is mapped to a higher relative dust index (0–100), rather than dust mass or airborne PM2.5.

The inspected firmware uses BH1750 one-time high-resolution mode 2 (`0x21`) with `MTREG = 254`. The raw count $r$ is converted to illuminance $L$ (lux):

$$
L = r\frac{69}{2.4M},\qquad M=254
$$

The nominal conversion factor is approximately 0.1132 lux per count; this is not the accuracy of the complete sensing system.

## 2. Ambient-light compensation

Each sample follows an **OFF–ON–OFF** sequence. The two LED-OFF readings estimate background illumination at the LED-ON measurement time using linear interpolation:

$$
w_i=\min(1,\max(0,\frac{t_{\mathrm{ON},i}-t_{\mathrm{OFF1},i}}{t_{\mathrm{OFF2},i}-t_{\mathrm{OFF1},i}}))
$$

If the denominator is zero, the firmware uses $w_i=0.5$.

$$
A_i=(1-w_i)L_{\mathrm{OFF1},i}+w_iL_{\mathrm{OFF2},i}
$$

$$
S_i=L_{\mathrm{ON},i}-A_i
$$

Here $A_i$ is the estimated background and $S_i$ is the corrected optical signal. Samples with excessive ambient variation (above 0.35 lux), I²C errors, saturation or abnormal negative signals are rejected.

## 3. Repeated measurements

Three rounds of two valid samples produce the mean corrected signal:

$$
S=\frac{1}{6}\sum_{i=1}^{6}S_i
$$

The firmware averages signals before calculating the index. Averaging reduces short-term random variation but does not remove systematic drift.

## 4. Session-based calibration

The [archived V7 firmware](../sketches/v7/v7.ino) used fixed endpoints of 59.250 and 60.600 lux. Development tests showed that absolute signals could drift after uploading or restarting the Arduino, while the clean-to-dusty difference was often approximately 1 lux.

The final approach uses a known clean dish at startup. Its first complete six-sample mean establishes the baseline:

$$
B=S_{\mathrm{clean}}
$$

Subsequent samples are compared with this baseline:

$$
D=\min(100,\max(0,100\frac{S-B}{\Delta S_{\mathrm{ref}}}))
$$

Here $D$ is the relative dust index and the intended final full-scale difference is $\Delta S_{\mathrm{ref}}=1.0$ lux, selected from earlier development observations.

**Calculated example (not experimental data):**

| Baseline (lux) | Sample signal (lux) | Dust index |
| ---: | ---: | ---: |
| 60.00 | 60.00 | 0 |
| 60.00 | 60.25 | 25 |
| 60.00 | 60.50 | 50 |
| 60.00 | 61.00 | 100 |

The baseline remains unchanged during dish replacement and remeasurement. Each result is locked until the next measurement. Restarting the Arduino establishes a new baseline. The measured startup index is zero by definition; optional random UI-demo values are cosmetic only.

> Firmware note: the last inspected session-baseline sketch uses 1.3 lux. Confirm that `DUST_SIGNAL_RANGE` is set to `1.0f` in the final uploaded sketch.

## 5. Limitations

Startup calibration compensates for additive offsets present at the time of calibration, not subsequent drift or changes in illumination gain. At a 1.0 lux span, a further 0.10 lux offset causes a 10-point index error before clipping. Plastic scratches, electrostatic attraction, particle properties, dish placement, power variation and feedback-light interference are possible contributors.

Repeatability, clean–dust discrimination and battery-powered stability require further quantitative validation. The 1.0 lux span is an empirical scaling choice, not a certified accuracy or a measure of dust coverage.
