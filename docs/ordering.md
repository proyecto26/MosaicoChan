# Ordering the printed parts

You can print everything at home in PLA or PETG. If you do not have a printer, this is what an order at a print service looks like. The numbers are from a JLC3DP quote on 2026-12-04, for one piece of each part, before shipping and taxes. Prices change, so treat them as a reference.

## Files to upload

Upload the STL files one by one. Zip files and multi-body STEP assemblies are not accepted.

| Part | File | Size (mm) |
|---|---|---|
| Mosaico dock | `case/mosaico_dock.stl` | 58.6 x 13.7 x 54 |
| Shell | `case/shell_mosaicochan.stl` | 54 x 42.5 x 54 |
| Feet | `case/third_party/stack-chan/feet_SCS0009.stl` | 48 x 37 x 8.2 |
| Bracket, front | `case/third_party/stack-chan/bracket_SCS0009_f.stl` | 41.2 x 19.6 x 39.8 |
| Bracket, back | `case/third_party/stack-chan/bracket_SCS0009_b.stl` | 25.5 x 10.6 x 39.8 |

## Material

| Option | Dock | Shell | Feet | Bracket f | Bracket b | Total |
|---|---|---|---|---|---|---|
| MJF PA12-HP nylon, dyed black | $5.87 | $5.69 | $5.06 | $1.47 | $1.47 | $19.56 |
| SLA Imagine Black resin | not quoted | $2.67 | $2.37 | $1.41 | $1.41 | |

Nylon is the safer choice. The brackets clip onto the servos and the shell and dock take screws, and nylon bends where resin cracks. It also gives every part the same matte finish. Resin costs about half and looks smoother, and is fine for the feet.

The dock price is for v0.1. The v0.2 dock has almost the same volume (15.47 cm3 against 15.56).

## Settings

- Surface finish: dyed black for nylon, general sanding for resin.
- Product description: "Plastic Enclosure" for the dock and shell, "Plastic Base" for the feet, "Plastic Bracket" for the brackets. The field is required and is used for the customs declaration.
- At quote time the service flags walls it considers thin. The dock has no wall under 1.2 mm and is not flagged.
- After the order is placed, the file review can raise a "< 0.8mm wall thickness detected" error and ask whether you accept the risk. It did for the Stack-chan shell. The thin spots are the 0.5 mm deep side engraving and a few small edge details that the stock Stack-chan shell already has; the walls themselves are 1.95 mm thick. Accepting it risks soft or partly filled lettering, not the structure. `case/shell_mosaicochan` differs from the stock shell only inside the engraving (checked with a boolean difference of the two STEP files).

## Battery module parts are a separate order

The ESP-Mosaico battery modules are not part of the robot. Two different designs exist, and their files must not be mixed:

| Battery design | Files | Goes with |
|---|---|---|
| Community back battery ([mosaico.ai](https://mosaico.ai/en/hardware/A4C5Q2GQRuwQ)) | `shell`, `top_cover`, `slide_button` (STEP from the project zip) | The community PCB from oshwhub, a 902540 cell, 8 x 4 x 4 magnets, ST1.5 x 5 screws |
| Official battery base ([MakerWorld 3716860](https://makerworld.com/en/models/3716860-esp-mosaico-battery-base-module)) | `esp-mosaico_battery_base.stl` (the service splits it into a base and a lid) | The official power-bank PCB, an 803232 cell, 4 x 4 x 10 magnets, M2 x 6 screws |

The official base was designed for home FDM printing: a wall-thickness check of its STL finds about 834 mm² of walls between 0.45 and 0.8 mm, so a print service will flag it.

What the JLC3DP file review reported on 2026-12-04 (SLA, Imagine Black resin):

| File | Size (cm) | Volume | Review result |
|---|---|---|---|
| `slide_button.step` (community) | 1 x 0.45 x 0.31 | 0.07 cm³ | < 0.8 mm wall thickness |
| `shell.step` (community) | 4.5 x 4.5 x 1.16 | 4.95 cm³ | < 0.8 mm wall thickness |
| `top_cover.step` (community) | 4.29 x 4.29 x 0.11 | 1.84 cm³ | < 0.8 mm wall thickness |
| `part_0.stl` (official base) | 4.49 x 4.49 x 1.11 | 5.51 cm³ | bad edges, near bad edges, planar holes, multiple shells, possible noise shells, < 0.8 mm wall thickness |
| `part_1.stl` (official lid) | 4.27 x 4.27 x 0.75 | 1.81 cm³ | < 0.8 mm wall thickness |

For the robot parts in MJF nylon, only the shell was flagged (< 0.8 mm, see above). The dock, feet and both brackets passed.

Imagine Black resin softens at about 46 °C and is brittle in thin sections. The community top cover is a 1.1 mm plate next to a charging LiPo, so a tougher material, or printing it at home in PETG as its author did, is the safer choice.

## Cost notes

- The price is close to linear in quantity. Two robots cost twice as much.
- Shipping is a large share of a small order. Ordering the parts for several robots, or together with other prints, spreads it out.
- Check the coupon page before paying. New accounts usually have a coupon for the first 3D printing order.
