# Sensor and Illumination Comparison
﻿
This document records the qualitative component-selection experiments behind Dust Diary and defines how their outcomes can be evaluated quantitatively. It distinguishes observed development problems from engineering hypotheses.
﻿
## 1. LDR versus BH1750
﻿
An LDR changes resistance in response to light. In the initial circuit, it was connected above a fixed resistor in a voltage divider:
﻿
```text
Vout = Vcc × Rfixed / (RLDR + Rfixed)
```
﻿
The Arduino converts this voltage into an ADC reading. The relationship between illuminance and resistance is nonlinear and depends on the individual LDR, resistor choice and operating range. The BH1750 instead integrates a photodetector and digital conversion circuitry, reporting illuminance through I²C. Its measurement mode and integration-time setting provide a more structured way to configure sensitivity (ROHM, n.d.).
﻿
| Criterion | LDR | BH1750 |
| --- | --- | --- |
| Output | Analogue voltage / ADC counts | Digital illuminance estimate (lux) |
| External measurement circuit | Voltage divider required | Digital I²C breakout |
| Calibration | Resistor- and device-dependent | Defined digital conversion; application calibration still required |
| Small optical changes | Dependent on divider operating point and ADC resolution | Configurable measurement resolution and integration time |
| Project observation | Useful for basic light-response demonstration | Retained as the main measurement channel |
﻿
In V2, combining the LDR and BH1750 produced unstable readings and large differences. Their raw outputs were not directly comparable, and adding a second sensing channel did not establish a more reliable dust estimate. V3 therefore removed the LDR. The BH1750 was selected for its consistent digital interface, configurable measurement parameters and simpler processing pipeline, not because it is intrinsically immune to noise or ambient light.
﻿
## 2. Single LED versus dual LEDs
﻿
V1–V4 used a single active light source. V5 introduced a second LED to explore whether a wider illumination field could improve the optical response from settled dust. In reflection geometry, the detector receives light redirected by the sample; consequently, the position and angle of each LED matter as much as its brightness.
﻿
| Configuration | Potential advantages | Potential limitations |
| --- | --- | --- |
| LED 1 only (D4) | Simple optical path, lower current | Localised illumination; possible sensitivity to sample position |
| LED 2 only (D5) | Alternative illumination angle | Different baseline and optical coupling |
| Both LEDs | Potentially greater coverage and stronger usable signal | Higher current, direct leakage, saturation or reduced contrast if clean and dusty readings rise together |
﻿
The dual-LED hardware was retained in the later prototype. A brighter signal alone does not establish better dust discrimination. Each mode requires its own clean and dusty references; the selected operational mode must match the final firmware calibration.
﻿
See [optical measurement and firmware](firmware-explanation.md) and [references](references.md).
