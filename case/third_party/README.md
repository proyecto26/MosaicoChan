# Third-party models

These files are **not** covered by the MIT license of this repository. They are included so the whole robot can be downloaded from one place. Each folder keeps the license of its original author.

## `stack-chan/`

Case v0 for the SCS0009 serial servo, from [stack-chan/stack-chan](https://github.com/stack-chan/stack-chan) by Shinya Ishikawa and contributors.

- Source: [`case/case_SCS0009`](https://github.com/stack-chan/stack-chan/tree/3834f06d8430e006380d530852ccc43b9c986671/case/case_SCS0009) at commit `3834f06`
- License: Apache-2.0, see [`stack-chan/LICENSE`](stack-chan/LICENSE)
- Changes: none to the files in this folder. `case/shell_mosaicochan.step` and `.stl` are a modified copy of `shell_SCS0009.step`: the engraved "stack-chan" on the right side was filled and "mosaico-chan" engraved in its place, 0.5 mm deep. The STL also has a [mesh precision adjustment](../../docs/validation.md#shell-stl-in-solvespace) for SolveSpace. The feet, brackets and shell in `case/fdm/` are also modified copies, changed to print on filament printers (listed in [`fdm/README.md`](../fdm/README.md)). All these modified files stay under Apache-2.0 like their source.

| File | Part |
|---|---|
| `shell_SCS0009.stl`, `.step` | Shell |
| `feet_SCS0009.stl`, `.step` | Feet |
| `bracket_SCS0009_f.stl`, `bracket_SCS0009_b.stl`, `bracket_SCS0009.step` | Bracket, front and back |

## `esp-mosaico/`

Official ESP-Mosaico enclosure models, published by the ESP-Mosaico team on [MakerWorld](https://makerworld.com/zh/@ESP_MOSAICO).

- Copyright: ESP-Mosaico / Espressif
- License: MakerWorld Exclusive License, as shown on the model page. These files are reference models for this project and keep that license.
- Changes: files renamed, contents untouched

| File | Original | Source |
|---|---|---|
| `esp-mosaico_enclosure.stl` | `ESP-MOSAICO.stl` | MakerWorld model 3323223 (id read from the file header) |
| `esp-mosaico_battery_base.stl` | `power_Topx4_V5_PTEST.stl` | [ESP-Mosaico Battery Base Module](https://makerworld.com/en/models/3716860-esp-mosaico-battery-base-module) |

The enclosure is the measurement reference for the dock. The battery base is for the official 803232 battery and its PCB, and is one of the sources for the place of the magnets.

If you are the owner of any of these files and want them removed or relicensed, please open an issue.
