# Design and Development Process
The following V1–V6 milestones describe the project's main development stages. Experimental Arduino sketches may use additional version numbers; these are not necessarily equivalent to the milestone numbering.
﻿
## V1 — Basic version
﻿
The initial prototype combined an LDR, an active LED light source, an Arduino Uno and eight NeoPixels. The LDR formed a voltage divider connected to an analogue input. Changes in light were mapped to visual feedback on the LED strip. This established the basic input–processing–output chain and demonstrated that optical measurements could drive a tangible interface. The remaining challenge was detecting relatively small differences between clean and dusty glass consistently.
﻿
## V2 — Dual-sensor exploration and character feedback
﻿
A BH1750 digital light sensor was introduced alongside the LDR to investigate whether two sensing channels could improve detection. An OLED was added to display pet-like facial expressions, changing the prototype from a numerical indicator into an expressive companion. However, the combined LDR and BH1750 arrangement produced inconsistent readings and substantial variation. The two channels used different response characteristics and measurement scales, making a combined interpretation difficult without independent calibration.
﻿
## V3 — Simplifying the optical system
﻿
The LDR was removed and the BH1750 retained as the sole measurement sensor. This eliminated the analogue voltage-divider channel and provided a consistent digital illuminance signal through I²C. The sensing geometry and shielding became more important than increasing the number of sensors. See [component comparisons](test-comparison.md).
﻿
## V4 — Dish replacement and measurement workflow
﻿
The OLED gained dish-change and confirmation messages. Alternating blue NeoPixel lights indicated that a new dish was being measured rather than presenting the previous result as current. At this stage, the firmware explored repeated measurements and maximum-value selection across three measurements as a stabilisation strategy, with results produced in three-measurement rounds to improve responsiveness. Maximum selection can suppress unusually low readings but also introduces an upward bias; it is therefore a development experiment rather than proof of measurement accuracy.
﻿
## V5 — Portable hardware and multimodal feedback
﻿
A second illumination LED was added to investigate coverage and sensitivity. A buzzer extended the interface with audible feedback. A 3.7 V battery, power control and boost converter were introduced to support portable operation. These changes required attention to optical alignment, power stability, wiring and enclosure access.
﻿
## V6 — Repeatability and interaction refinement
﻿
The final development milestone concentrated on reducing variation after repeated dish replacement and refining the OLED expressions. The priority shifted from adding components to maintaining consistent optical conditions, accepting reliable samples, and presenting a stable result.
﻿
The enclosure developed in parallel, moving from an initial SolidWorks model to component assembly in Fusion and fabrication using PrusaSlicer. See [3D modelling and fabrication](3d-modeling.md).
