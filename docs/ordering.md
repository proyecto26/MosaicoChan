# Ordering the printed parts

You can print everything at home in PLA or PETG. If you do not have a printer, this is what an order at a print service looks like. The numbers are from a JLC3DP quote on 2026-12-04, for one piece of each part, before shipping and taxes. Prices change, so treat them as a reference.

## Files to upload

Upload the STL files one by one. Zip files and multi-body STEP assemblies are not accepted.

| Part | File | Size (mm) |
|---|---|---|
| Mosaico dock | `case/mosaico_dock.stl` | 58.6 x 13.7 x 54 |
| Shell | `case/third_party/stack-chan/shell_SCS0009.stl` | 54 x 42.5 x 54 |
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
- The service warns when a wall is under 1.2 mm. None of the five parts triggers the warning.

## Cost notes

- The price is close to linear in quantity. Two robots cost twice as much.
- Shipping is a large share of a small order. Ordering the parts for several robots, or together with other prints, spreads it out.
- Check the coupon page before paying. New accounts usually have a coupon for the first 3D printing order.
