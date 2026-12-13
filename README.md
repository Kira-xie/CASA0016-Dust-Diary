<img width="626" height="413" alt="oled-neopixel-feedback-states" src="https://github.com/user-attachments/assets/390efe86-1177-4210-aaed-8b0003ace1ad" /># Dust Diary

**A little companion for the dust we usually overlook.**

Jiahan Xie · CASA0016 — Connected Sensor Systems  
MSc Connected Environments · University College London · 2026

<img width="4064" height="5418" alt="40e884b3c611740758d2f3291da4f28d" src="https://github.com/user-attachments/assets/00dff69f-4e2e-4497-99a6-6ef785a3ab97" />


## Project Overview

Dust Diary is a ladybird-inspired desktop companion that makes settled dust more noticeable through facial expressions, coloured lights and sound. I wanted to turn an environmental condition that is easily overlooked into a playful everyday interaction.

The device uses two red LEDs and a BH1750 light sensor to measure light redirected by a removable transparent plastic Petri dish. An Arduino Uno converts the corrected optical signal into a relative dust index (0–100), communicated through an OLED, eight NeoPixels and a buzzer.

**The index represents a relative optical response to settled dust, not dust mass, airborne PM2.5 or a health-risk measurement.**

## How to Use

1. Insert a known clean reference dish, close the cover and switch on the device. The first valid measurement establishes the baseline.
2. Leave a separate clean collection dish in a selected location for a recorded period.
3. Replace the reference dish with the collected sample and close the cover.
4. Wait for the six-step measurement to finish and read the result.
5. Clean, reuse or compare dishes collected under similar conditions.


## Dust Collection Dish

The sample holder accepts a removable, circular transparent plastic Petri dish, approximately **60 mm in diameter and 12 mm high**. The lightweight, replaceable dish provides a consistent sample geometry and allows dust to settle on its exposed surface. Keep a separate known clean dish for calibration, and use dishes of the same type and dimensions for comparisons. Record the location and exposure duration of each sample. The exact plastic resin and supplier/product number should be confirmed from the packaging.


## Emotional Feedback

![OLED and NeoPixel feedback states](images/diagrams/oled-neopixel-feedback-states.png)

| Dust index | Expression | NeoPixel |
| --- | --- | --- |
| 0–24 | Happy — So fresh! | Green |
| 25–49 | Confused — A little dusty... | Yellow |
| 50–74 | Uncomfortable — Achoo! | Orange |
| 75–100 | Miserable — Bath time? | Red |

The device also displays a startup greeting, a six-step measurement progress bar and a heart-eyed cleaning celebration. The number of lit pixels is `max(1, ceil(8 × D / 100))`, where `D` is the measured index (limited to eight pixels). During measurement, the blue NeoPixels cycle from one to eight lit pixels. A new result falling from at least 75 to at most 5 triggers the celebration.

<img width="626" height="413" alt="oled-neopixel-feedback-states" src="https://github.com/user-attachments/assets/d5095c58-bfe2-4d17-9335-934e3a2100b9" />

## Optical Sensing Principle

<img width="1774" height="887" alt="optical-reflection-principle" src="https://github.com/user-attachments/assets/c8dc7d56-6f59-410d-b7ac-f0cfd983fb7e" />

Early transmission tests showed limited contrast between clean and dusty samples, so the design moved towards active reflection and scattering. Two red LEDs illuminate the dish from below, and the central BH1750 measures redirected light. The black cover limits external light, while the fixed dish support maintains the optical geometry.

In this arrangement, a stronger corrected signal is treated as a higher dust index based on the observed response of the prototype. This relationship is specific to the geometry and reference samples, not a universal dust concentration model.

[System architecture](docs/system-architecture.md) · [Calibration notes](tests/calibration.md)

## Measurement and Calibration

The Arduino controls both illumination LEDs and processes the BH1750 readings in three stages.

**1. Ambient-light compensation.** Each sample uses an OFF–ON–OFF sequence. The ambient estimate `A` is interpolated between the two LED-OFF readings at the time of the LED-ON reading.

```text
w = (t_ON − t_OFF1) / (t_OFF2 − t_OFF1)
A = (1 − w) × L_OFF1 + w × L_OFF2
S_i = L_ON − A
```

Here `L` denotes illuminance in lux and `t` denotes the measurement timestamp. Invalid readings, saturation and excessive ambient drift are rejected.

**2. Stable mean.** Three rounds of two accepted samples produce a six-sample average:

```text
S = (S_1 + S_2 + S_3 + S_4 + S_5 + S_6) / 6
```

**3. Session-based calibration.** The first complete valid capture of a known clean dish establishes the baseline `B`. Each subsequent sample is mapped as follows:

```text
D = clamp(100 × (S − B) / 1.3, 0, 100)
```

| Firmware parameter | Current setting |
| --- | --- |
| `DUST_SIGNAL_RANGE` | 1.3 lux (provisional full-scale difference) |
| `MTREG` | 254, BH1750 high-resolution mode 2 |
| `SAMPLES_PER_ROUND` / `ROUND_COUNT` | 2 / 3 |
| `MAX_AMBIENT_DRIFT` | 0.35 lux |
| `BLUE_STEP_MS` | 150 ms |

The baseline remains in memory until restart. Results are locked until a dish change is detected through ambient-light changes; serial command `R` requests remeasurement without resetting the baseline. This compensates for additive offsets present at startup, not ongoing within-session drift. The initial measured index is zero by definition. The separately labelled `UI demo` variant displays a random 0–5 only on the initial OLED screen; it is not a measurement and does not affect calibration, logging of the measured index or subsequent results.

[Firmware explanation](docs/firmware-explanation.md) · [Calibration notes](tests/calibration.md) · [Arduino sketches](sketches/)

## Hardware and Electronics

| Component | Quantity | Connection / function |
| --- | ---: | --- |
| Arduino Uno R3 | 1 | Main controller |
| BH1750 | 1 | I²C, address `0x23` |
| Red LED + 220 Ω resistor | 2 | D4, D5; illumination |
| SSD1306 OLED, 128 × 64 | 1 | I²C, address `0x3C` |
| NeoPixel strip (8 pixels) | 1 | D6 via 330 Ω resistor |
| Compatible buzzer | 1 | D7; sound feedback |
| 3.7 V battery, MT3608 and switch | 1 set | Portable regulated 5 V supply |
| Transparent plastic Petri dish | 2 recommended | Approximately Ø60 × 12 mm |
| 3D-printed enclosure | 1 set | Shielding, positioning and housing |

I²C uses A4 (SDA) and A5 (SCL), with common ground. The battery and MT3608 provide a nominal 5 V supply; verify the actual output under load before connecting the electronics.

<img width="1282" height="1314" alt="overall-schematic" src="https://github.com/user-attachments/assets/03372fa3-3e5f-4d71-a0a4-dedaef6d187b" />

[Overall schematic](hardware/electronics/overall-schematic.jpg) · [Bill of materials](hardware/electronics/bill-of-materials.csv) · [Electronics folder](hardware/electronics/)

## Mechanical Design

<img width="728" height="427" alt="exploded-view" src="https://github.com/user-attachments/assets/3cbdda2c-d092-4516-a370-438e7ab78820" />

The enclosure is both a character and a functional optical chamber. Its split cover limits external light, the dish holder fixes sample placement, and the internal platform supports the sensor and LEDs. The lower chassis accommodates the Arduino and portable power system.

The initial parts were developed in SolidWorks, followed by assembly and refinement in Autodesk Fusion. The final model includes the curved shell, hinged light shields, dish deck, LED mounts and lower chassis.

| File format | Purpose |
| --- | --- |
| `.f3d` | Native editable Fusion assembly |
| `.step` | Exchange model for other CAD software |
| `.3mf` | Individual printable parts and saved slicer settings, where included |

[Final CAD files](hardware/3d-design/final/) · [CAD development](docs/3d-modeling.md) · [Assembly guide](docs/assembly-guide.md)

## 3D Printing and Fabrication

The enclosure was prepared in PrusaSlicer and fabricated using a Prusa FDM printer. The final 3MF files should be opened individually in PrusaSlicer to check the printer profile, orientation, dimensions, supports and part quantities.

| Parameter | Reproduction guidance |
| --- | --- |
| Printer | Prusa FDM; exact model and nozzle to be confirmed |
| Material | PLA (recommended; verify actual filament) |
| Layer height | 0.20 mm (suggested starting point) |
| Infill | 15–20% (suggested starting point) |
| Perimeters | 3 (suggested starting point) |
| Supports and temperatures | According to each saved project and filament profile |

These are recommended starting settings, not verified final print parameters. Check the saved 3MF projects before printing, remove support residue from the dish seat and test-fit the optical components before assembly.

[Final 3MF files](hardware/3d-printing/final/) · [Print settings](docs/print-settings.md) · [Assembly guide](docs/assembly-guide.md)

## Development Process

| Stage | Main development |
| --- | --- |
| V1 | Basic LDR, LED and NeoPixel sensing loop |
| V2 | BH1750 and OLED added |
| V3 | Removed the inconsistent LDR channel |
| V4 | Dish-change detection and repeated measurements |
| V5 | Dual illumination LEDs, buzzer and battery |
| V6 | Reinsertion stability and expressive feedback |
| Latest refinement | Power-on baseline calibration and startup greeting |

[Full design process](docs/design-process.md)

## Reproduction

1. Download the final CAD and 3MF files and print the parts.
2. Assemble the optical chamber and electronics using the wiring and assembly guides.
3. Install Arduino IDE, the Arduino AVR Boards package, Adafruit GFX, Adafruit SSD1306 and Adafruit NeoPixel (plus required dependencies).
4. Open `DustDiary_SessionBaseline_StartupFace.ino` (or the explicitly labelled `RandomUI` variant for interface demonstration) in [sketches/](sketches/), select Arduino Uno and upload. The BH1750 is accessed directly using `Wire`.
5. Open Serial Monitor at 115200 baud for diagnostics, or use the battery for standalone operation. Always start with a known clean dish.

Verify breakout voltage compatibility, battery protection, converter output and current capacity before applying power. Disconnect external 5 V power before USB programming. Use a suitable driver if the buzzer exceeds GPIO current limits.

## Evaluation and Limitations

Early transmission tests showed limited clean–dust contrast, motivating the reflection/scattering arrangement. Later tests revealed that corrected signals could drift over time while clean and dusty dishes often differed by approximately 1 lux. This led to the session-baseline approach.

Repeatability, clean–dust separation, battery stability and the remaining within-session drift require further quantitative validation. Particle properties, dish alignment, plastic surface scratches or static attraction, illumination and feedback-light interference can affect the reading. Comparisons should use the same dish type and matched exposure conditions. The device does not yet store location-labelled measurement history. Future work will focus on optical shielding, stable illumination, repeated-insertion tests and location-labelled records.
