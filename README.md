<h1 align="center">Dust Diary</h1>
<p align="center"><strong>A little companion for the dust we usually overlook.</strong></p>
<p align="center">Jiahan Xie · CASA0016 — Connected Sensor Systems<br>
MSc Connected Environments · University College London · 2026</p>

<p align="center">
  <img src="images/final/overall-view-1.jpg" width="48.4%" alt="Final red and black ladybird prototype with the light shields closed">
  <img src="images/final/overall-view-2.jpg" width="49.5%" alt="Final prototype with its light shields open">
</p>
<p align="center"><em>Final physical prototype — closed for measurement and open for sample access.</em></p>

<p align="center">
  <a href="#interaction">Interaction</a> ·
  <a href="#optical-sensing">Sensing</a> ·
  <a href="#measurement-and-calibration">Calibration</a> ·
  <a href="#hardware-and-electronics">Electronics</a> ·
  <a href="#mechanical-design-and-fabrication">Fabrication</a> ·
  <a href="#reproduction">Reproduction</a> ·
  <a href="#references">References</a>
</p>

---

<p align="center"><strong>Final demonstration</strong> · <a href="https://github.com/Kira-xie/CASA0016-Dust-Diary/releases/tag/v1.0.0">View the video release (v1.0.0)</a></p>

## Project overview

Dust Diary is a desktop companion for measuring dust that makes settled dust more noticeable through facial expressions, colour and sound. I wanted to turn an easily overlooked environmental condition into a playful everyday interaction, translating dust that is difficult to see into a visible numerical output.

Its core sensing technique is based on light reflection. Two red LEDs illuminate a removable transparent plastic Petri dish. A central BH1750 measures redirected light, and an Arduino Uno converts the corrected signal into a relative optical dust index (0–100). An OLED, eight NeoPixels and a buzzer communicate the result.

**The index describes a relative optical response to settled dust. It is not a measurement of dust mass, airborne PM2.5 or health risk.**

## Interaction

<table width="100%">
  <thead>
    <tr>
      <th width="50%" align="center">Closed optical chamber</th>
      <th width="50%" align="center">Open optical chamber</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="center"><img src="images/final/top-view-closed.jpg" width="340" alt="Top view with the covers closed"></td>
      <td align="center"><img src="images/final/top-view-open.jpg" width="340" alt="Top view with the covers open"></td>
    </tr>
  </tbody>
</table>

1. Expose a clean collection dish at a chosen location and record the exposure time.
2. With the session-baseline firmware, insert the cleanest known reference dish, close the light shields and switch on the device. The first complete valid measurement establishes the reference.
3. Replace the reference with the collected sample and close the light shields.
4. Wait for six valid samples, then read the locked index, expression, colour and sound.
5. Replace or clean the dish and compare samples collected under comparable conditions.

### Collection dish

The prototype uses a removable, circular **transparent plastic Petri dish, approximately Ø60 × 12 mm**. Its lightweight, replaceable design and fixed position in the holder support comparative measurements. Use matching dishes and avoid scratches, fingerprints and inconsistent positioning. The exact polymer and supplier model are not documented in this repository.

### Emotional feedback

<p align="center">
  <img src="images/diagrams/oled-neopixel-feedback-states.png" width="740" alt="Illustrative OLED expressions and corresponding NeoPixel colours">
</p>

<table width="100%">
  <thead>
    <tr>
      <th width="26%" align="left">Relative index</th>
      <th width="49%" align="left">OLED message</th>
      <th width="25%" align="left">NeoPixel</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="left">0 to below 25</td>
      <td align="left">Happy — So fresh!</td>
      <td align="left">🟢 Green</td>
    </tr>
    <tr>
      <td align="left">25 to below 50</td>
      <td align="left">Confused — A little dusty...</td>
      <td align="left">🟡 Yellow</td>
    </tr>
    <tr>
      <td align="left">50 to below 75</td>
      <td align="left">Uncomfortable — Achoo!</td>
      <td align="left">🟠 Orange</td>
    </tr>
    <tr>
      <td align="left">75–100</td>
      <td align="left">Miserable — Bath time?</td>
      <td align="left">🔴 Red</td>
    </tr>
  </tbody>
</table>

The illuminated pixel count increases with the index (one to eight). The use of light and sound as everyday information channels relates to the idea of ambient media described by Ishii and Ullmer (1997). During measurement, the blue pixels cycle from one to eight and the OLED shows six progress cells corresponding to accepted samples. The archived V7 also includes blinking, curious glances, sneezing, tears and a heart-eyed cleaning celebration.

The V7 celebration is triggered after a detected dish change in the same illumination mode when the previous index is at least 50, the new index is at most 25, and the decrease is at least 30 points.

*AI-assisted interface illustration: the heart-eyed face is a cleaning reward, not the startup greeting, despite the upper-left label in the diagram. Example scores and LED counts are illustrative rather than experimental data. Refer to the source code for the implemented behaviour.*

## Optical sensing

<p align="center">
  <img src="images/diagrams/optical-reflection-principle.png" width="760" alt="Conceptual diagram of reflected and scattered light from a dust collection dish">
</p>
<p align="center"><em>AI-assisted conceptual illustration of the optical geometry.</em></p>

When red light reaches the transparent plastic Petri dish, part of the light is transmitted and part is reflected at its surfaces. A relatively smooth, clean surface produces mainly specular reflection, which follows a defined direction. Dust particles on the surface scatter incident light into multiple directions, some of which reach the centrally positioned BH1750 below the dish (Lilienfeld, 1986).

The two red LEDs illuminate the dish obliquely from below, while the central sensor measures light redirected towards it. In the selected optical geometry, a cleaner dish tends to produce a weaker corrected signal, whereas a dustier dish can produce a stronger signal. The dark chamber limits stray light, and the holder keeps the dish in a consistent position. This is a geometry-specific optical response, not a universal relationship between lux and dust mass.

<p align="center">
  <img src="images/optical-chamber.jpg" width="320" alt="Actual optical chamber with the sensor, illumination LEDs and white dish holder">
</p>
<p align="center"><em>Actual optical chamber and sensor arrangement.</em></p>

Further reading: [Technical principles](docs/technical-principles.md) · [Sensor and illumination comparison](docs/test-comparison.md).

## Measurement and calibration

### 1. Ambient-light compensation

Each optical sample uses an OFF–ON–OFF sequence. Background illuminance is estimated by linear interpolation at the LED-ON measurement time:

$$
w_i = \operatorname{clamp}\!\left(\frac{t_{\mathrm{ON},i}-t_{\mathrm{OFF1},i}}{t_{\mathrm{OFF2},i}-t_{\mathrm{OFF1},i}},\,0,\,1\right)
$$

$$
A_i = (1-w_i)L_{\mathrm{OFF1},i}+w_i L_{\mathrm{OFF2},i}
$$

$$
S_i = L_{\mathrm{ON},i}-A_i
$$

Here, $L$ is illuminance in lux, $t$ is the measurement time, $A_i$ is estimated ambient illuminance and $S_i$ is the corrected optical signal for one sample. Invalid readings, saturation and excessive ambient variation are rejected. This compensates for slowly varying ambient light, but cannot remove all optical or power-related interference.

### 2. Repeated measurements

Three rounds of two valid samples produce the mean corrected signal before index mapping:

$$
S = \frac{1}{6}\sum_{i=1}^{6} S_i
$$

### 3. Relative index and final session baseline

Earlier firmware, including the [V7 source in the available repository snapshot](sketches/v7/v7.ino), used fixed endpoints of 59.250 and 60.600 lux:

$$
D_{\mathrm{fixed}}=\operatorname{clamp}\!\left(100\frac{S-59.250}{60.600-59.250},\,0,\,100\right)
$$

During later tests, absolute light readings shifted after uploading the sketch, restarting the device or operating it for a prolonged period. However, the observed difference between the clean and dusty reference dishes in several development versions was often approximately **1 lux**. This empirical difference informed the final calibration setting; it is a relative scale, not a certified measurement accuracy.

The final session-baseline approach uses the cleanest known reference dish at the start of every power-on session. Its first complete valid six-sample mean is stored as $B$. Subsequent samples are compared with this reference, using a nominal full-scale difference of $\Delta S_{\mathrm{ref}}=1.0\,\mathrm{lx}$:

$$
D=\operatorname{clamp}\!\left(100\frac{S-B}{\Delta S_{\mathrm{ref}}},\,0,\,100\right)
$$

For a 1.0 lux span, a corrected signal 0.5 lux above the baseline corresponds to an index of 50, and 1.0 lux above the baseline reaches 100. These are calculation examples, not experimental results. The baseline remains fixed during dish replacement and is reset only at restart. Each completed result is locked until the next detected dish change or requested remeasurement.

The first reference measurement is zero by definition. Any optional simulated startup value is a UI demonstration, not a sensor reading. The calibration reduces additive offsets present at startup but cannot eliminate drift occurring later in the session.

**Firmware configuration:** the 1.0 lux calibration described here requires `DUST_SIGNAL_RANGE = 1.0f` in the session-baseline sketch. Confirm this parameter before uploading. The archived V7 linked above is the earlier fixed-reference implementation, not the session-baseline version.

See [Technical principles](docs/technical-principles.md) and [V7 source](sketches/v7/v7.ino) for earlier implementation details. Historical notes may describe earlier reference values and glass samples; the final collection dish is transparent plastic.

## Hardware and electronics

<table width="100%">
  <thead>
    <tr>
      <th width="43%" align="left">Component</th>
      <th width="17%" align="right">Quantity</th>
      <th width="40%" align="left">Connection / function</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="left">Arduino Uno R3</td>
      <td align="right">1</td>
      <td align="left">Main controller</td>
    </tr>
    <tr>
      <td align="left">BH1750 light sensor</td>
      <td align="right">1</td>
      <td align="left">I²C, <code>0x23</code></td>
    </tr>
    <tr>
      <td align="left">Red illumination LED with 220 Ω resistor</td>
      <td align="right">2</td>
      <td align="left">D4, D5</td>
    </tr>
    <tr>
      <td align="left">SSD1306 OLED (128 × 64)</td>
      <td align="right">1</td>
      <td align="left">I²C, <code>0x3C</code></td>
    </tr>
    <tr>
      <td align="left">NeoPixel strip (8 pixels)</td>
      <td align="right">1</td>
      <td align="left">D6 through 330 Ω data resistor</td>
    </tr>
    <tr>
      <td align="left">Compatible buzzer</td>
      <td align="right">1</td>
      <td align="left">D7</td>
    </tr>
    <tr>
      <td align="left">3.7 V battery, MT3608 and switch</td>
      <td align="right">1 set</td>
      <td align="left">Portable 5 V supply</td>
    </tr>
    <tr>
      <td align="left">5 µF capacitor</td>
      <td align="right">1</td>
      <td align="left">Supply filtering, as drawn in schematic</td>
    </tr>
    <tr>
      <td align="left">Transparent plastic Petri dish</td>
      <td align="right">2 recommended</td>
      <td align="left">Reference and sample</td>
    </tr>
    <tr>
      <td align="left">Printed enclosure and mounts</td>
      <td align="right">1 set</td>
      <td align="left">Shielding and positioning</td>
    </tr>
  </tbody>
</table>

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

The enclosure is a functional part of the sensing system. The hinged shields limit external light, the dish deck locates the sample, the optical platform supports the LEDs and sensor, and the lower chassis contains the electronics. The front panel carries the OLED and NeoPixels. Selected printed parts are bonded with adhesive, while screws secure other structural components during assembly. The combined fastening method holds the layers and mounts in place while retaining access to the removable sample and hinged covers.

<table width="100%">
  <thead>
    <tr>
      <th width="50%" align="center">Front view</th>
      <th width="50%" align="center">Rear view and power switch</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="center"><img src="images/final/front-view.jpg" width="280" alt="Front view showing OLED and NeoPixels"></td>
      <td align="center"><img src="images/final/rear-view.jpg" width="245" alt="Rear view showing power switch"></td>
    </tr>
  </tbody>
</table>

The design progressed from SolidWorks to Autodesk Fusion, followed by FDM fabrication using PrusaSlicer.

### CAD and printing files

- [Final editable Fusion model (.f3d)](hardware/3d-design/final/ladybug-shell-final.f3d)
- [Earlier CAD iterations](hardware/3d-design/)
- [Seven PrusaSlicer manufacturing projects (.3mf)](hardware/3d-printing/)

### Saved printing configuration

All seven archived 3MF projects contain the following common slicer settings. These describe the **saved project profiles**, not independently verified settings of every physical print.

<table width="100%">
  <thead>
    <tr>
      <th width="40%" align="left">Parameter</th>
      <th width="60%" align="left">Saved configuration</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="left">Printer profile</td>
      <td align="left">Prusa CORE One</td>
    </tr>
    <tr>
      <td align="left">Nozzle</td>
      <td align="left">0.4 mm</td>
    </tr>
    <tr>
      <td align="left">Filament profile</td>
      <td align="left">Prusament PLA @COREONE</td>
    </tr>
    <tr>
      <td align="left">Layer height</td>
      <td align="left">0.20 mm</td>
    </tr>
    <tr>
      <td align="left">Infill</td>
      <td align="left">15%</td>
    </tr>
    <tr>
      <td align="left">Perimeters</td>
      <td align="left">2</td>
    </tr>
  </tbody>
</table>

<table width="100%">
  <thead>
    <tr>
      <th width="45%" align="left">Printable component</th>
      <th width="55%" align="left">3MF project</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="left">Curved enclosure</td>
      <td align="left"><a href="hardware/3d-printing/01-curved-enclosure.3mf">01-curved-enclosure.3mf</a></td>
    </tr>
    <tr>
      <td align="left">Dish deck</td>
      <td align="left"><a href="hardware/3d-printing/02-dish-deck.3mf">02-dish-deck.3mf</a></td>
    </tr>
    <tr>
      <td align="left">Top wing</td>
      <td align="left"><a href="hardware/3d-printing/03-top-wing.3mf">03-top-wing.3mf</a></td>
    </tr>
    <tr>
      <td align="left">Second layer</td>
      <td align="left"><a href="hardware/3d-printing/04-second-layer.3mf">04-second-layer.3mf</a></td>
    </tr>
    <tr>
      <td align="left">Shutter</td>
      <td align="left"><a href="hardware/3d-printing/05-shutter.3mf">05-shutter.3mf</a></td>
    </tr>
    <tr>
      <td align="left">LED tube</td>
      <td align="left"><a href="hardware/3d-printing/06-led-tube.3mf">06-led-tube.3mf</a></td>
    </tr>
    <tr>
      <td align="left">Base</td>
      <td align="left"><a href="hardware/3d-printing/07-base.3mf">07-base.3mf</a></td>
    </tr>
  </tbody>
</table>

See [3D printing settings](docs/3d-printing-settings.md) for fabrication guidance. Its suggested settings are starting points; the archived 3MF profiles above provide the saved configurations.

## Development process

<p align="center">
  <img src="images/concept-sketch.jpg" width="420" alt="Original hand-drawn concept exploration and feedback sketches">
</p>
<p align="center"><em>Early concept sketch exploring the form and emotional feedback.</em></p>

<table width="100%">
  <thead>
    <tr>
      <th width="17%" align="left">Stage</th>
      <th width="63%" align="left">Development</th>
      <th width="20%" align="left">Firmware</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="left">V1</td>
      <td align="left">LDR, LED and NeoPixel sensing loop</td>
      <td align="left"><a href="sketches/v1/v1.ino">Source</a></td>
    </tr>
    <tr>
      <td align="left">V2</td>
      <td align="left">Added BH1750 and OLED</td>
      <td align="left"><a href="sketches/v2/v2.ino">Source</a></td>
    </tr>
    <tr>
      <td align="left">V3</td>
      <td align="left">Removed inconsistent LDR channel</td>
      <td align="left"><a href="sketches/v3/v3.ino">Source</a></td>
    </tr>
    <tr>
      <td align="left">V4</td>
      <td align="left">Dish-change detection and repeated readings</td>
      <td align="left"><a href="sketches/v4/v4.ino">Source</a></td>
    </tr>
    <tr>
      <td align="left">V5</td>
      <td align="left">Dual LEDs, buzzer and portable power</td>
      <td align="left"><a href="sketches/v5/v5.ino">Source</a></td>
    </tr>
    <tr>
      <td align="left">V6</td>
      <td align="left">Reinsertion stability and refined expressions</td>
      <td align="left"><a href="sketches/v6/v6.ino">Source</a></td>
    </tr>
    <tr>
      <td align="left">V7 archive</td>
      <td align="left">Mean-based capture and richer emotional interaction</td>
      <td align="left"><a href="sketches/v7/v7.ino">Source</a></td>
    </tr>
  </tbody>
</table>

The final refinement adds power-on clean-reference calibration and a startup greeting, replacing fixed absolute endpoints with a relative session baseline. The stages describe the design milestones; experimental version names and comments may differ. See [Design and development process](docs/design-process.md).

## Reproduction

1. Open the [final Fusion model](hardware/3d-design/final/ladybug-shell-final.f3d) and [3MF projects](hardware/3d-printing/). Verify the profiles, orientations and part fit before printing.
2. Assemble the dish holder, optical platform, light shields and lower enclosure. Use adhesive and screws where required by the assembly, keeping the shutters and removable dish free to move. Maintain the LED–dish–sensor geometry.
3. Wire the components using the [electronics diagrams](hardware/electronics/).
4. Install Arduino IDE, Arduino AVR Boards, Adafruit GFX, Adafruit SSD1306 and Adafruit NeoPixel, including dependencies. The BH1750 uses `Wire` directly.
5. Select Arduino Uno and upload the intended sketch. The [archived V7](sketches/v7/v7.ino) uses fixed references; send `R` to restart capture or `1`, `2` or `3` to select its illumination mode and verify the reference endpoints. For the final session-baseline firmware, check `DUST_SIGNAL_RANGE = 1.0f` and start with a known clean dish. Set Serial Monitor to **115200 baud** for diagnostics.
6. Test clean and dusty samples repeatedly before standalone battery operation.

Individual component checks: [LDR](tests/ldr_test/ldr_test.ino) · [Light sensor](tests/light_sensor_test/light_sensor_test.ino) · [NeoPixel](tests/neopixel_test.ino/neopixel_test.ino) · [OLED](tests/oled_test/oled_test.ino).

## Evaluation and limitations

The final prototype still has several limitations. In development tests, the light-signal baseline could shift after uploading the Arduino sketch or restarting the device. A further offset was sometimes observed even after the device had been powered on for a long time. Session-based calibration reduces the initial offset but does not fully resolve drift during operation.

Repeatability, clean–dust discrimination, battery-powered stability and within-session drift still require quantitative validation. Possible influences include scratches on the plastic dish, electrostatic attraction, particle size and composition, inconsistent dish placement and interference from the feedback lights. These are suspected contributors rather than experimentally isolated causes. Particle deposition and resuspension also vary with indoor conditions (Thatcher and Layton, 1995).

The [tests folder](tests/) in the available repository snapshot contains component-test sketches rather than a complete quantitative dataset. Qualitative comparisons are described in [Sensor and illumination comparison](docs/test-comparison.md).

Future work will focus on improving reference stability, conducting controlled repeated measurements, developing richer facial expressions and adding location-labelled measurement history to compare dust accumulation over time.

## Repository guide

<table width="100%">
  <thead>
    <tr>
      <th width="28%" align="left">Directory</th>
      <th width="72%" align="left">Contents</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="left"><a href="docs/">docs/</a></td>
      <td align="left">Four technical and development documents</td>
    </tr>
    <tr>
      <td align="left"><a href="hardware/">hardware/</a></td>
      <td align="left">Electronics diagrams, CAD iterations and seven print projects</td>
    </tr>
    <tr>
      <td align="left"><a href="images/">images/</a></td>
      <td align="left">Prototype photographs, concept sketch and diagrams</td>
    </tr>
    <tr>
      <td align="left"><a href="sketches/">sketches/</a></td>
      <td align="left">Arduino firmware V1–V7</td>
    </tr>
    <tr>
      <td align="left"><a href="tests/">tests/</a></td>
      <td align="left">Four component-test sketches</td>
    </tr>
  </tbody>
</table>

**Documentation:** [Design process](docs/design-process.md) · [Technical principles](docs/technical-principles.md) · [Test comparison](docs/test-comparison.md) · [3D printing settings](docs/3d-printing-settings.md).

## References

### Scholarly references

- Lilienfeld, P. (1986). 'Optical detection of particle contamination on surfaces: A review'. *Aerosol Science and Technology*, 5(2), pp. 145–165. [https://doi.org/10.1080/02786828608959085](https://doi.org/10.1080/02786828608959085). — Optical scattering and surface-particle detection.
- Ishii, H. and Ullmer, B. (1997). 'Tangible bits: Towards seamless interfaces between people, bits and atoms'. *Proceedings of CHI '97*, pp. 234–241. [https://doi.org/10.1145/258549.258715](https://doi.org/10.1145/258549.258715). — Physical interfaces and ambient information feedback.
- Thatcher, T.L. and Layton, D.W. (1995). 'Deposition, resuspension, and penetration of particles within a residence'. *Atmospheric Environment*, 29(13), pp. 1487–1497. [https://doi.org/10.1016/1352-2310(95)00016-R](https://doi.org/10.1016/1352-2310(95)00016-R). — Indoor particle deposition and resuspension.

### Technical references

- ROHM Semiconductor (2010). *BH1750FVI: Digital 16-bit serial output type ambient light sensor IC*, datasheet. [Datasheet](https://www.mouser.com/datasheet/2/348/bh1750fvi-e-186247.pdf).
- Arduino (n.d.). *Arduino UNO Rev3*. [Board documentation](https://docs.arduino.cc/hardware/uno-rev3/).
- Adafruit (n.d.). *Adafruit GFX Library*, *Adafruit SSD1306* and *Adafruit NeoPixel*. [GFX](https://github.com/adafruit/Adafruit-GFX-Library) · [SSD1306](https://github.com/adafruit/Adafruit_SSD1306) · [NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel).
- Adafruit (n.d.). *Adafruit NeoPixel Überguide*. [Best practices](https://learn.adafruit.com/adafruit-neopixel-uberguide/best-practices).
- Prusa Research (n.d.). *PrusaSlicer documentation*. [Prusa Knowledge Base](https://help.prusa3d.com/category/prusaslicer_204).

## Acknowledgements

Generative AI was used to assist with code debugging, the documentation of testing and the creation of conceptual illustrations. Further details of AI use are declared in the appendix of the assessment report.

<p align="center"><strong>Making the dust we overlook a little harder to ignore.</strong></p>
