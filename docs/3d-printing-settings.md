# 3D Printing Settings

The enclosure was developed in SolidWorks and prepared for FDM printing using PrusaSlicer. The final manufacturing files are stored in [hardware/3d-printing/final](../hardware/3d-printing/final/). Editable CAD iterations are retained separately in [hardware/3d-design](../hardware/3d-design/).

## Slicer configuration

Open each `.3mf` using **File → Open Project** in PrusaSlicer. A complete PrusaSlicer project can contain model placement, printer, material and slicing settings. A geometry-only 3MF will require a suitable printer profile to be selected separately.

The following values are recommended starting settings from the prototyping workflow, not a verified record of every final print. Confirm the actual settings in each saved project before manufacturing or reporting them.

| Parameter | Starting setting / verification |
| --- | --- |
| Printer | Prusa FDM printer; confirm exact model and nozzle |
| Material | PLA; confirm filament used for each part |
| Layer height | 0.20 mm |
| Infill | 15% |
| Perimeters | 3 |
| Nozzle and bed temperatures | Use the actual filament profile |
| Supports and brim | Inspect each part; enable only where needed |
| Print orientation | Use saved orientation if available; check overhangs and mating features |

## Part preparation

The final print set includes a curved enclosure, dish deck, wing and shutter elements, an LED tube, a lower chassis and an additional numbered component. Use the actual model geometry and final CAD assembly to identify each part and its required quantity.

Keep the dish seat, snap sockets and locating holes clear of support residue. Dry-fit the printed parts before inserting electronics. Avoid forcing snap connections or modifying optical surfaces without checking their effect on sensor alignment.

## Reproduction checks

Confirm scale in millimetres, review the sliced preview, check for unsupported geometry and verify the dish fit. Preserve the actual per-part print settings in the 3MF projects, and update the table if they differ from the suggested starting values.

**Reference:** [Prusa — Saving projects as 3MF](https://help.prusa3d.com/article/saving-projects-as-3mf_1773).
