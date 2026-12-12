# Optical Sensing and Firmware Principle

## 1. Why reflection-based sensing?

Dust Diary measures settled dust on a removable glass dish rather than airborne particulate matter. A transmission arrangement places the detector in the light path through the sample; deposited particles may reduce transmitted light. Initial tests with transparent glass showed that the difference between clean and dusty conditions could be small. The later design instead uses a reflection/scattering geometry in which active LEDs illuminate the sample and the BH1750 receives redirected light.

A clean glass surface can transmit most incident light and reflect a smaller specular component away from an off-axis detector. Dust particles can redirect light into the detector's field of view through scattering and reflection. In the selected geometry this motivates a positive response: a stronger corrected signal is interpreted as greater dust accumulation. This is an empirical relationship for the particular optical layout, not a universal property of dust (Lilienfeld, 1986).

```mermaid
flowchart LR
    A[Controlled red LEDs] --> B[Glass dish and deposited particles]
    B -->|Reflected / scattered light| C[BH1750]
    C -->|I2C illuminance| D[Arduino Uno]
    D --> E[Relative dust index]
    E --> F[OLED / NeoPixel / buzzer]
```

The enclosure and LED tubes help limit stray light and maintain a repeatable LED–dish–sensor geometry. Direct LED leakage and reflection from the enclosure must be minimised.

## 2. Ambient-light compensation

The sensor measures illuminance, not dust directly. An LED-ON reading contains ambient light, the desired optical response and possible direct leakage. An OFF–ON–OFF measurement sequence estimates the ambient contribution on both sides of the illuminated sample.

```text
A = (Loff_before + Loff_after) / 2
S = Lon − A
```

Here, `L` denotes illuminance in lux and `S` the corrected optical signal. The average assumes approximately symmetric sampling times; if timing is asymmetric, a time-weighted interpolation is preferable. Background subtraction reduces slowly varying ambient contributions but does not eliminate all optical interference. Large ambient changes, saturation and invalid I²C measurements should not enter the final index.

## 3. Why `HIGHER_SIGNAL_MORE_DUST = true`?

The flag defines the direction of the empirical index mapping. For the intended reflection configuration, the dusty reference is higher than the clean reference:

```cpp
constexpr bool HIGHER_SIGNAL_MORE_DUST = true;
```

```text
S_clean = corrected signal for a clean reference dish
S_dust  = corrected signal for a dusty reference dish
DustIndex = clamp(100 × (S − S_clean) / (S_dust − S_clean), 0, 100)
```

With `S_dust > S_clean`, the slope is positive. Increasing corrected lux increases the index. For example, a clean endpoint of 60.800 lx and a dusty endpoint of 62.800 lx would map 61.800 lx to 50/100. These endpoints were recorded in an earlier stable-version document; the example is conditional and is not a verified final calibration. If the measured endpoints are reversed, the inverse mapping must be used instead. `true` is not a sensor sensitivity setting and does not mean brighter ambient light is necessarily dustier.

## 4. Measurement stability and feedback

The firmware controls illumination, acquires valid samples, rejects unreliable observations, aggregates accepted readings and maps the result to the index. Earlier iterations explored maximum selection; later stability work focused on independent captures and consistent results after dish replacement. Aggregation, thresholds and timing should match the final source in [sketches](../sketches/). Do not carry samples across confirmed dish changes. During detection, the interface indicates progress or replacement; after acceptance, the result drives the face, NeoPixels and buzzer. Feedback timing and stray light should be checked so that visual effects do not alter the optical measurement.

## 5. Interpretation and limitations

The output is a **relative optical dust index (0–100)** referenced to particular dishes, LED settings and geometry. It is not a mass percentage, particle count or PM2.5 measurement. Particle composition, size, distribution, fingerprints, glass orientation, LED brightness and ambient leakage can change the response. A positive mapping is valid only over the experimentally supported range; a display of 100 means the upper reference has been reached or exceeded, not that the dish is completely covered with dust.

See [component comparisons](test-comparison.md) and [references](references.md).
