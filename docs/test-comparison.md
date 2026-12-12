# Sensor and Illumination Comparison

This document records the qualitative component-selection experiments behind Dust Diary and defines how their outcomes can be evaluated quantitatively. It distinguishes observed development problems from engineering hypotheses.

## 1. LDR vs BH1750

The initial prototype used an LDR to measure light intensity through a voltage divider. In V2, a BH1750 digital light sensor was introduced to explore a more reliable sensing approach.

| Criterion | LDR | BH1750 |
| --- | --- | --- |
| Output | Analogue voltage | Digital illuminance (lux) |
| Interface | Analogue input | I²C |
| Response | Nonlinear | Defined digital conversion |
| Sensitivity | Resistor-dependent | Configurable integration time |
| Circuit | Voltage divider | Digital sensor module |
| Processing | Additional conversion | Direct digital readings |

During V2, combining both sensors resulted in unstable readings and inconsistent measurement scales, without demonstrating improved detection reliability.

**Design decision:** The LDR was removed in V3. The BH1750 was retained for its configurable sensitivity, simpler circuitry and digital measurement interface. Ambient light compensation and optical calibration remain necessary.

## 2. Single LED vs Dual LEDs

V1–V4 used a single LED. V5 introduced a second LED to improve illumination coverage and explore different reflection angles.

| Configuration | Advantages | Limitations |
| --- | --- | --- |
| Single LED (D4) | Simple optical path, lower power consumption | Limited illumination coverage |
| Single LED (D5) | Alternative illumination angle | Different optical baseline |
| Dual LEDs | Potentially wider coverage and stronger optical response | Higher power consumption and possible optical interference |

The effectiveness of each configuration depends on the optical contrast between clean and dusty samples:

$$
\Delta S = |S_{dust}-S_{clean}|
$$

A larger contrast relative to measurement variability may improve dust discrimination. Higher brightness alone does not guarantee better sensitivity.

**Design decision:** The dual-LED configuration was retained to provide greater illumination flexibility. Each configuration requires independent calibration.

## 3. Conclusion

The transition from LDR to BH1750 simplified signal processing, while the introduction of dual LEDs expanded the possibilities for reflection-based sensing.

These decisions were informed by prototype observations and engineering considerations. Quantitative improvements require further experimental validation.

## Related Documentation

- [Design Process](design-process.md)
- [Firmware Explanation](firmware-explanation.md)
- [References](references.md)
