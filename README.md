<h1 align="center">Dust Diary</h1>
<p align="center"><strong>A little companion for the dust we usually overlook.</strong></p>
<p align="center">Jiahan Xie · CASA0016 — Connected Sensor Systems<br>
MSc Connected Environments · University College London · 2026</p>

<p align="center">
  <img src="images/final/perspective-view-closed.jpg" alt="Final red and black ladybird prototype" width="430">
</p>
<p align="center"><em>Final physical prototype · battery-powered optical sensing and expressive feedback</em></p>

<p align="center">
  <a href="#how-it-works">Interaction</a> · <a href="#optical-sensing">Sensing</a> · <a href="#measurement-and-calibration">Calibration</a> · <a href="#hardware-and-electronics">Hardware</a> · <a href="#mechanical-design-and-fabrication">Fabrication</a> · <a href="#evaluation-and-limitations">Evaluation</a>
</p>

---

## Project overview

Dust Diary is a ladybird-inspired desktop companion that makes settled dust more noticeable through facial expressions, coloured lights and sound. I wanted to turn an easily overlooked environmental condition into a playful everyday interaction rather than another numerical dashboard.

A removable transparent plastic Petri dish collects dust. Two red LEDs illuminate the dish, and a BH1750 light sensor measures redirected light. An Arduino Uno processes the signal and expresses a relative dust index (0–100) through an OLED, eight NeoPixels and a buzzer.

**Dust Diary is a relative settled-dust indicator, not a dust-mass, airborne PM2.5 or health-risk monitor.**

## How it works

| Closed for measurement | Open for sample replacement |
| :---: | :---: |
| <img src="images/final/top-view-closed.jpg" width="300" alt="Closed cover, top view"> | <img src="images/final/top-view-open.jpg" width="300" alt="Open cover, top view"> |

1. **Calibrate:** Insert a known clean reference dish, close the cover and power on. The first complete valid measurement establishes the session baseline.
2. **Collect:** Expose a separate matching dish at a chosen location for a recorded duration.
3. **Measure:** Replace the reference dish with the sample, close the cover and wait for six valid samples.
4. **Respond:** Read the relative index, facial expression, colour and sound.
5. **Repeat:** Compare samples collected under comparable conditions, or clean/replace the dish and measure again.

### Collection dish

The removable sample holder accepts a circular **transparent plastic Petri dish, approximately Ø60 × 12 mm**. Plastic is lightweight and easy to replace; the fixed circular holder helps maintain the optical geometry. Use matching dishes and avoid scratches, fingerprints and inconsistent positioning. The exact resin and supplier model have not been confirmed here.

## Emotional feedback

<p align="center">
  <img src="images/diagrams/oled-neopixel-feedback-states.png" width="760" alt="Six illustrative OLED feedback states with NeoPixel colour indicators">
</p>
<p align="center"><em>Four dust-index moods and two auxiliary states. AI-assisted interface illustrations, not recorded sensor results.</em></p>

| Relative index | OLED expression | NeoPixel |
| :--- | :--- | :--- |
| 0–24 | Happy — So fresh! | Green |
| 25–49 | Confused — A little dusty... | Yellow |
| 50–74 | Uncomfortable — Achoo! | Orange |
| 75–100 | Miserable — Bath time? | Red |

The four bands describe integer display values; the firmware applies thresholds at 25, 50 and 75 to the underlying index. The number of illuminated pixels increases with the index (minimum one, maximum eight). A startup greeting says **“Hello, human!”**. During sensing, blue pixels cycle from one to eight while the OLED displays the measurement progress. A result dropping from at least 75 to at most 5 triggers a heart-eyed celebration and green lights. The buzzer provides short emotional cues.

| Measurement in progress | High-index feedback |
| :---: | :---: |
| <img src="images/interaction/detecting-state.jpg" width="300" alt="Physical prototype with blue measurement lights"> | <img src="images/interaction/high-dust-state.jpg" width="300" alt="Physical prototype with red feedback lights"> |

## Optical sensing

<p align="center">
  <img src="images/diagrams/optical-reflection-principle.png" width="760" alt="Conceptual reflection and scattering geometry with two LEDs and central BH1750">
</p>
<p align="center"><em>AI-assisted conceptual diagram of the optical arrangement; not experimental evidence.</em></p>

Early transmission experiments produced limited contrast between cleaner and dustier samples. I therefore explored reflection and scattering. Two red LEDs illuminate the dish from below, while the BH1750 receives light redirected towards it. A dark chamber reduces ambient interference and a fixed holder maintains sample placement.

In the selected geometry, a larger corrected signal is mapped to a higher dust index. This empirical mapping is specific to the prototype and its calibration samples; dust properties and optical geometry can change the relationship.

<p align="center">
  <img src="images/hardware/optical-chamber.jpg" width="420" alt="Actual optical chamber with white dish holder, BH1750 and two red LEDs">
</p>
<p align="center"><em>Actual optical chamber and sensor arrangement.</em></p>

## Measurement and calibration

### 1. Ambient-light compensation

Each optical sample is measured using an LED-OFF → LED-ON → LED-OFF sequence. The background estimate is interpolated at the LED-ON measurement time.

```text
w = (tON − tOFF1) / (tOFF2 − tOFF1)
A = (1 − w) × LOFF1 + w × LOFF2
Si = LON − A
```

Here `L` is illuminance in lux, `t` is time and `Si` is the corrected sample. The interpolation weight is constrained to 0–1. Communication errors, saturation, excessive ambient drift and invalid optical samples are rejected.

### 2. Repeated measurement

Three rounds, with two accepted samples per round, produce the final mean before the index is calculated:

```text
S = (S1 + S2 + S3 + S4 + S5 + S6) / 6
```

### 3. Session-based baseline

The first completed capture using a known clean dish establishes `B`, the reference for the current power-on session. The relative index is:

```text
D = clamp(100 × (S − B) / 1.3, 0, 100)
```

The provisional full-scale difference is **1.3 lux** (`DUST_SIGNAL_RANGE`). A completed measurement is locked until the next detected dish change; subsequent captures retain the same baseline. Serial command `R` requests remeasurement without resetting it.

The method compensates for an additive offset already present at startup, not drift occurring later in the session. The actual first index is zero by definition. The optional firmware UI-demo variant shows a labelled random 0–5 greeting value only; it is not a measurement and must not be used in evaluation.

## Hardware and electronics

| Component | Quantity | Connection or role |
| --- | ---: | --- |
| Arduino Uno R3 | 1 | Main controller |
| BH1750 breakout | 1 | I²C, `0x23` |
| Red illumination LED + 220 Ω resistor | 2 | D4 and D5 |
| SSD1306 OLED, 128 × 64 | 1 | I²C, `0x3C` |
| NeoPixel strip, 8 pixels | 1 | D6, through 330 Ω data resistor |
| Compatible buzzer | 1 | D7 |
| 3.7 V battery, MT3608, switch | 1 set | Portable 5 V supply |
| Transparent plastic Petri dish | 2 recommended | Clean reference and sample |
| Printed enclosure, holder and mounts | 1 set | Optical shielding and assembly |

<p align="center">
  <img src="hardware/electronics/overall-schematic.jpg" width="560" alt="Original circuit drawing for the Arduino, boost converter, sensor and feedback outputs">
</p>
<p align="center"><em>Prototype circuit schematic.</em></p>

The BH1750 and OLED share SDA (A4), SCL (A5) and a common ground. The battery and boost module provide portable power. Check the breakout voltage compatibility, battery protection, regulated output and current capacity before connecting the circuit. Disconnect external 5 V power before USB programming; use an appropriate buzzer driver if its current exceeds GPIO limits.

## Mechanical design and fabrication

<p align="center">
  <img src="images/diagrams/cad-exploded-view-annotated.png" width="760" alt="Final CAD assembly and exploded view with labelled layers">
</p>
<p align="center"><em>Final CAD assembly, exploded to show the mechanical structure.</em></p>

The enclosure is part of the sensing system, not just decoration. Hinged light shields reduce external light, the dish carrier locates samples, and the optical platform supports the two LEDs and sensor. The lower chassis accommodates the controller, wiring and portable power; the front panel carries the OLED and NeoPixel strip.

The design progressed from SolidWorks to Autodesk Fusion, with PrusaSlicer used to prepare FDM printing on Prusa equipment. The native `.f3d` model is editable in Fusion, `.step` is suitable for CAD exchange, and `.3mf` contains printable geometry and may include slicer settings. Use the actual final 3MF settings for the relevant printer and material rather than assuming a single profile. The exact printer variant is not confirmed here.

## Development process

| Stage | Main change |
| --- | --- |
| V1 | LDR, LED and NeoPixel sensing-to-feedback pipeline |
| V2 | Added BH1750 and OLED; explored two sensing channels |
| V3 | Removed the inconsistent LDR channel |
| V4 | Dish-change detection and repeated measurements |
| V5 | Dual illumination LEDs, buzzer and battery power |
| V6 | Improved reinsertion handling and expressive feedback |
| Latest refinement | Power-on reference calibration, startup greeting and blue animation |

## Reproducing the prototype

1. Use the final CAD and 3MF files to fabricate and assemble the enclosure, dish carrier and optical platform.
2. Assemble the electronics using the schematic and pin assignments above. Keep the sensing geometry fixed and prevent feedback light from entering the chamber as far as possible.
3. Install Arduino IDE, Arduino AVR Boards, Adafruit GFX, Adafruit SSD1306 and Adafruit NeoPixel (including dependencies). The firmware communicates with the BH1750 directly using `Wire`.
4. Open the final session-baseline Arduino sketch, select Arduino Uno and upload. Use Serial Monitor at **115200 baud** for diagnostics.
5. Start with the clean reference dish. Test the lid, valid-sample progress, locked result and replacement workflow before using battery power.

## Evaluation and limitations

Initial tests revealed limited clean–dust contrast and considerable drift in the absolute signal. Clean and dusty dishes often differed by approximately 1 lux during development observations, motivating the session-based reference method. This is an observed prototype behaviour, not a validated accuracy specification.

| Challenge | Response or next step |
| --- | --- |
| Small optical contrast | Explore reflection geometry and validate discrimination against known samples |
| Startup offset | Measure a known clean reference on each power-on session |
| Within-session drift | Quantify remaining drift and improve illumination/power stability |
| Dish placement and stray light | Fixed holder and cover; test repeated insertions |
| Plastic scratches, static and dust properties | Use matching dishes and consistent collection conditions |
| No long-term record | Future location-labelled measurements and historical comparisons |

Repeated-insertion tests, battery stability and controlled dust-load experiments are necessary before making quantitative performance claims. Record actual raw signals, reference values and results separately from illustrative interface images.

## Technical resources and acknowledgements

- ROHM — BH1750FVI light-sensor datasheet.
- [Arduino Uno Rev3](https://docs.arduino.cc/hardware/uno-rev3/) — hardware documentation.
- [Adafruit NeoPixel best practices](https://learn.adafruit.com/adafruit-neopixel-uberguide/best-practices) — electrical and installation guidance.

Generative AI assisted firmware revisions, documentation and conceptual visualisations. Illustrative images and UI demo values are distinguished from physical photographs and recorded measurements. Further details of AI use are to be declared in the assessment report appendix.

<p align="center"><strong>Making the dust we overlook a little harder to ignore.</strong></p>
