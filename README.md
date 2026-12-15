<h1 align="center">Dust Diary</h1>
<p align="center"><strong>A little companion for the dust we usually overlook.</strong></p>
<p align="center">Jiahan Xie · CASA0016 — Making, Designing and Building Connected Sensor Systems<br>
MSc Connected Environments · University College London · 2026</p>

<p align="center">
  <img src="images/final/overall-view-1.jpg" width="48.4%" alt="Final prototype with the light shields closed">
  <img src="images/final/overall-view-2.jpg" width="49.5%" alt="Final prototype with the light shields open">
</p>

<p align="center">
  <em>Final physical prototype — closed for measurement and open for sample access.</em>
</p>

<p align="center">
  <a href="#interaction">Interaction</a> ·
  <a href="#optical-sensing">Sensing</a> ·
  <a href="#measurement-and-calibration">Calibration</a> ·
  <a href="#hardware-and-electronics">Electronics</a> ·
  <a href="#mechanical-design-and-fabrication">Fabrication</a> ·
  <a href="#reproduction">Reproduction</a>
</p>

<h2 align="center">Final Demonstration</h2>

<p align="center">
  The video demonstrates the complete interaction,
  from startup calibration and dust measurement
  to emotional feedback and cleaning celebration.
</p>

<p align="center">
  <a href="https://github.com/Kira-xie/CASA0016-Dust-Diary/releases/tag/v1.0.0">
    <img src="https://img.shields.io/badge/Watch-Final%20Demonstration-C62828?style=for-the-badge&logo=youtube&logoColor=white">
  </a>
</p>

---

## Project overview

Dust Diary is a ladybird-inspired desktop companion that makes settled dust more noticeable through facial expressions, colour and sound. I wanted to turn an easily overlooked environmental condition into a playful everyday interaction rather than another numerical dashboard.

Two red LEDs illuminate a removable transparent plastic Petri dish. A central BH1750 measures redirected light, and an Arduino Uno converts the corrected signal into a relative optical dust index (0–100). An OLED, eight NeoPixels and a buzzer communicate the result.

**The index describes a relative optical response to settled dust. It is not a measurement of dust mass, airborne PM2.5 or health risk.**

## Interaction

| Closed optical chamber | Open optical chamber |
| :---: | :---: |
| <img src="images/final/top-view-closed.jpg" width="340" alt="Top view with the covers closed"> | <img src="images/final/top-view-open.jpg" width="340" alt="Top view with the covers open"> |

1. Expose a clean collection dish at a chosen location and record the exposure time.
2. Insert the sample into the holder and close the light shields.
3. Wait for the six valid samples to be collected.
4. Read the locked dust index, facial expression, colour and sound.
5. Replace or clean the dish and compare samples collected under comparable conditions.

### Collection dish

The prototype uses a removable, circular **transparent plastic Petri dish, approximately Ø60 × 12 mm**. Its lightweight, replaceable design and fixed position in the holder support comparative measurements. Use matching dishes and avoid scratches, fingerprints and inconsistent positioning. The exact polymer and supplier model are not documented in this repository.

### Emotional feedback

<p align="center">
  <img src="images/diagrams/oled-neopixel-feedback-states.png" width="740" alt="Illustrative OLED expressions and corresponding NeoPixel colours">
</p>

| Relative index | OLED message | NeoPixel |
| --- | --- | --- |
| 0 to below 25 | Happy — So fresh! | 🟢 Green |
| 25 to below 50 | Confused — A little dusty... | 🟡 Yellow |
| 50 to below 75 | Uncomfortable — Achoo! | 🟠 Orange |
| 75–100 | Miserable — Bath time? | 🔴 Red |

The illuminated pixel count increases with the index (one to eight). During measurement, the blue pixels cycle from one to eight and the OLED shows six progress cells corresponding to accepted samples. The archived V7 also includes blinking, curious glances, sneezing, tears and a heart-eyed cleaning celebration.

The V7 celebration is triggered after a detected dish change in the same illumination mode when the previous index is at least 50, the new index is at most 25, and the decrease is at least 30 points.

*AI-assisted interface illustration: the heart-eyed face is a cleaning reward, not the startup greeting, despite the upper-left label in the diagram. Example scores and LED counts are illustrative rather than experimental data. Refer to the source code for the implemented behaviour.*

## Optical sensing

<p align="center">
  <img src="images/diagrams/optical-reflection-principle.png" width="760" alt="Conceptual diagram of reflected and scattered light from a dust collection dish">
</p>
<p align="center"><em>AI-assisted conceptual illustration of the optical geometry.</em></p>

Initial transmission experiments showed limited contrast between cleaner and dustier samples. I explored reflection and scattering instead. Two red LEDs illuminate the dish from below, while a central BH1750 receives redirected light. The dark chamber reduces external light and the dish holder helps maintain repeatable optical geometry.

For this arrangement, a higher corrected signal is mapped to a higher dust index. This is an empirical, geometry-specific relationship rather than a universal property of dust.

<p align="center">
  <img src="images/optical-chamber.jpg" width="320" alt="Actual optical chamber with the sensor, illumination LEDs and white dish holder">
</p>
<p align="center"><em>Actual optical chamber and sensor arrangement.</em></p>

Further reading: [Technical principles](docs/technical-principles.md) · [Sensor and illumination comparison](docs/test-comparison.md).

## Measurement and calibration

### 1. Ambient-light compensation

Each optical sample uses an OFF–ON–OFF sequence. Background illuminance is interpolated at the LED-ON measurement time:

```text
w = clamp((tON − tOFF1) / (tOFF2 − tOFF1), 0, 1)
A = (1 − w) × LOFF1 + w × LOFF2
Si = LON − A
```

Here `L` is illuminance in lux, `A` is estimated ambient light and `Si` is the corrected signal. Invalid readings, saturation and excessive ambient variation are rejected.

### 2. Repeated measurements

Three rounds of two valid samples produce the mean optical signal before index mapping:

```text
S = (S1 + S2 + S3 + S4 + S5 + S6) / 6
```

### 3. Relative index

The newest firmware **currently archived in this repository**, [V7](sketches/v7/v7.ino), uses provisional fixed endpoints of 59.250 lux and 60.600 lux for the positive mapping:

```text
D = clamp(100 × (S − 59.250) / (60.600 − 59.250), 0, 100)
```

The fixed values are editable in `LOW_REFERENCE` and `HIGH_REFERENCE`. Results are locked until the next detected dish change or a requested remeasurement.

A subsequent development refinement uses a known clean dish at power-on to establish a session baseline `B`, with a provisional 1.3 lux full-scale difference:

```text
D = clamp(100 × (S − B) / 1.3, 0, 100)
```

This addresses offsets already present at startup, but not drift occurring after calibration. **The session-baseline refinement and startup greeting are not yet included in the archived V7 source.** The first calibrated index is zero by definition; any simulated greeting value is not experimental evidence.

See [Technical principles](docs/technical-principles.md) and the [archived firmware](sketches/v7/v7.ino). Earlier documentation describes historical reference values and optical materials; the final dish specification is transparent plastic.

## Hardware and electronics

| Component | Quantity | Connection / function |
| --- | ---: | --- |
| Arduino Uno R3 | 1 | Main controller |
| BH1750 light sensor | 1 | I²C, `0x23` |
| Red illumination LED with 220 Ω resistor | 2 | D4, D5 |
| SSD1306 OLED (128 × 64) | 1 | I²C, `0x3C` |
| NeoPixel strip (8 pixels) | 1 | D6 through 330 Ω data resistor |
| Compatible buzzer | 1 | D7 |
| 3.7 V battery, MT3608 and switch | 1 set | Portable 5 V supply |
| 5 µF capacitor | 1 | Supply filtering, as drawn in schematic |
| Transparent plastic Petri dish | 2 recommended | Reference and sample |
| Printed enclosure and mounts | 1 set | Shielding and positioning |

<p align="center">
  <img src="hardware/electronics/overall-schematic.jpg" width="420" alt="Original hand-drawn circuit schematic">
</p>
<p align="center"><em>Hand-drawn system schematic.</em></p>

<p align="center">
  <img src="hardware/electronics/breadboard-circuit.png" width="740" alt="Breadboard wiring illustration">
</p>
<p align="center"><em>Breadboard wiring illustration.</em></p>

The BH1750 and OLED share A4 (SDA), A5 (SCL) and common ground. The MT3608 boosts the battery supply to 5 V. Confirm module voltage compatibility, battery protection, regulated output and current capacity before powering the circuit. Disconnect external 5 V power before USB programming; use a suitable buzzer driver if required.

Files: [Electronics folder](hardware/electronics/) · [Circuit schematic](hardware/electronics/overall-schematic.jpg) · [Breadboard circuit](hardware/electronics/breadboard-circuit.png).

## Mechanical design and fabrication

<p align="center">
  <img src="images/diagrams/exploded-view.png" width="760" alt="Assembled CAD model and labelled exploded mechanical structure">
</p>
<p align="center"><em>Final CAD assembly and exploded view.</em></p>

The enclosure is a functional part of the sensing system. The hinged shields limit external light, the dish deck locates the sample, the optical platform supports the LEDs and sensor, and the lower chassis contains the electronics. The front panel carries the OLED and NeoPixels.

| Front view | Rear view and power switch |
| :---: | :---: |
| <img src="images/final/front-view.jpg" width="280" alt="Front view showing OLED and NeoPixels"> | <img src="images/final/rear-view.jpg" width="245" alt="Rear view showing power switch"> |

The design progressed from SolidWorks to Autodesk Fusion, followed by FDM fabrication using PrusaSlicer.

### CAD and printing files

- [Final editable Fusion model (.f3d)](hardware/3d-design/final/ladybug-shell-final.f3d)
- [Earlier CAD iterations](hardware/3d-design/)
- [Seven PrusaSlicer manufacturing projects (.3mf)](hardware/3d-printing/)

### Saved printing configuration

All seven archived 3MF projects contain the following common slicer settings. These describe the **saved project profiles**, not independently verified settings of every physical print.

| Parameter | Saved configuration |
| --- | --- |
| Printer profile | Prusa CORE One |
| Nozzle | 0.4 mm |
| Filament profile | Prusament PLA @COREONE |
| Layer height | 0.20 mm |
| Infill | 15% |
| Perimeters | 2 |

| Printable component | 3MF project |
| --- | --- |
| Curved enclosure | [01-curved-enclosure.3mf](hardware/3d-printing/01-curved-enclosure.3mf) |
| Dish deck | [02-dish-deck.3mf](hardware/3d-printing/02-dish-deck.3mf) |
| Top wing | [03-top-wing.3mf](hardware/3d-printing/03-top-wing.3mf) |
| Second layer | [04-second-layer.3mf](hardware/3d-printing/04-second-layer.3mf) |
| Shutter | [05-shutter.3mf](hardware/3d-printing/05-shutter.3mf) |
| LED tube | [06-led-tube.3mf](hardware/3d-printing/06-led-tube.3mf) |
| Base | [07-base.3mf](hardware/3d-printing/07-base.3mf) |

See [3D printing settings](docs/3d-printing-settings.md) for fabrication guidance. Its suggested settings are starting points; the archived 3MF profiles above provide the saved configurations.

## Development process

| Stage | Development | Firmware |
| --- | --- | --- |
| V1 | LDR, LED and NeoPixel sensing loop | [Source](sketches/v1/v1.ino) |
| V2 | Added BH1750 and OLED | [Source](sketches/v2/v2.ino) |
| V3 | Removed inconsistent LDR channel | [Source](sketches/v3/v3.ino) |
| V4 | Dish-change detection and repeated readings | [Source](sketches/v4/v4.ino) |
| V5 | Dual LEDs, buzzer and portable power | [Source](sketches/v5/v5.ino) |
| V6 | Reinsertion stability and refined expressions | [Source](sketches/v6/v6.ino) |
| V7 archive | Mean-based capture and richer emotional interaction | [Source](sketches/v7/v7.ino) |

The stages describe the design milestones; experimental version names and comments may differ. See [Design and development process](docs/design-process.md).

## Reproduction

1. Open the [final Fusion model](hardware/3d-design/final/ladybug-shell-final.f3d) and [3MF projects](hardware/3d-printing/). Verify the profiles, orientations and part fit before printing.
2. Assemble the dish holder, optical platform, light shields and lower enclosure. Maintain the LED–dish–sensor geometry.
3. Wire the components using the [electronics diagrams](hardware/electronics/).
4. Install Arduino IDE, Arduino AVR Boards, Adafruit GFX, Adafruit SSD1306 and Adafruit NeoPixel, including dependencies. The BH1750 uses `Wire` directly.
5. Open [v7.ino](sketches/v7/v7.ino), select Arduino Uno and upload. Set Serial Monitor to **115200 baud**. Send `R` to restart capture; `1`, `2` or `3` selects the illumination mode. Recheck the reference endpoints for the selected mode.
6. Test clean and dusty samples repeatedly before standalone battery operation.

Individual component checks: [LDR](tests/ldr_test/ldr_test.ino) · [Light sensor](tests/light_sensor_test/light_sensor_test.ino) · [NeoPixel](tests/neopixel_test.ino/neopixel_test.ino) · [OLED](tests/oled_test/oled_test.ino).

## Evaluation and limitations

Early testing showed that combining LDR and BH1750 readings complicated interpretation, while changing illumination geometry affected optical contrast. Later development observations found that absolute corrected signals could drift even when clean–dust differences remained small. These observations motivated the session-baseline refinement.

The fixed holder, shielding and repeated measurements are intended to improve consistency, but repeatability, discrimination, battery stability and within-session drift still require quantitative validation. Plastic scratches, static charge, particle properties, dish placement and feedback-light interference may all affect the reading.

The [tests folder](tests/) contains component-test sketches, not a complete quantitative dataset. Qualitative comparisons are documented in [Sensor and illumination comparison](docs/test-comparison.md). Future work includes controlled dust-load testing, improved reference stability and location-labelled measurement history.

## Repository guide

| Directory | Contents |
| --- | --- |
| [docs/](docs/) | Four technical and development documents |
| [hardware/](hardware/) | Electronics diagrams, CAD iterations and seven print projects |
| [images/](images/) | Prototype photographs, concept sketch and diagrams |
| [sketches/](sketches/) | Arduino firmware V1–V7 |
| [tests/](tests/) | Four component-test sketches |

**Documentation:** [Design process](docs/design-process.md) · [Technical principles](docs/technical-principles.md) · [Test comparison](docs/test-comparison.md) · [3D printing settings](docs/3d-printing-settings.md).

## Acknowledgements

Technical resources include the ROHM BH1750FVI datasheet, Arduino Uno documentation, Adafruit display and NeoPixel libraries, and PrusaSlicer documentation. Generative AI assisted firmware revisions, documentation and conceptual illustrations. Illustrative graphics and UI demonstrations are distinguished from actual prototype photographs and experimental measurements. Further AI-use details are declared in the assessment report appendix.
