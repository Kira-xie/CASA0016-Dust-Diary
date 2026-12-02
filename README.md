# Dust Diary

### Sense Dust. Reveal the Invisible. Rethink Everyday Spaces.

**An interactive dust-monitoring companion combining optical sensing, environmental awareness and emotional feedback**

**Module:** CASA0016 – Making, Designing and Building Connected Sensor Systems  
**Institution:** University College London (UCL)  
**Student:** Jiahan Xie

---

## Project Overview

Dust Diary is an interactive desktop companion designed to explore the accumulation of settled dust in everyday indoor environments. By combining optical sensing with expressive visual feedback, the project aims to make an often-overlooked environmental condition more visible and engaging.

The device uses a removable transparent collection dish, an LED light source and an optical sensor to investigate changes in light scattering caused by deposited dust. An OLED display and NeoPixel LEDs communicate the measurement results through facial expressions and colours.

The final enclosure is inspired by a hermit crab, with the removable dust collection dish forming part of its shell.

## Project Objectives

- Explore low-cost optical sensing for detecting settled household dust.
- Investigate the sensitivity and limitations of different light sensors.
- Develop an engaging and intuitive visual feedback system.
- Design a modular enclosure using SolidWorks and 3D printing.
- Enable relative dust comparisons between different indoor locations.

## Hardware Components

| Component | Function |
|---|---|
| Arduino UNO | Main microcontroller |
| LDR | Initial optical sensing experiments |
| BH1750 | Digital light sensing |
| White LED | Active illumination |
| OLED SSD1306 | Facial expressions and visual feedback |
| NeoPixel LED Strip | Colour and level indication |
| Transparent Petri Dish | Dust collection surface |
| 3D-Printed Enclosure | Optical isolation and structural support |

## Development Progress

| Version | Description | Status |
|---|---|---|
| V1 | LDR-based optical sensing and NeoPixel feedback | Completed |
| V2 | OLED facial expressions and continuous display | Completed |
| V3 | LDR and BH1750 sensor comparison | Completed |
| Light Sensor Test | Independent BH1750 sensitivity testing | In progress |
| Hardware Prototype | Optical chamber and enclosure development | In progress |
| Final Prototype | Hermit crab enclosure and system integration | Planned |

## Current Challenges

Initial experiments demonstrated that different materials produce distinguishable optical responses. However, detecting small amounts of naturally settled dust remains challenging due to ambient light interference, background reflections and measurement instability.

Further development focuses on improving optical isolation, sensor positioning, signal stability and the interpretation of measurement data.

The current optical index is an experimental relative indicator rather than a validated measurement of dust mass or surface coverage.

## Development Tools

- Arduino IDE
- SolidWorks
- PrusaSlicer
- 3D Printing
- GitHub

## Repository

This repository documents the design process, hardware development, firmware iterations, experimental results and critical reflection throughout the project.

*Project currently under development.*
