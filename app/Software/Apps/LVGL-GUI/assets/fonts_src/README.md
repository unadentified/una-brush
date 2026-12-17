# Font sources

`Poppins-Medium.ttf` is vendored here unchanged from the SDK's own copy
(`$UNA_SDK/Examples/Apps/Running/Software/Apps/TouchGFX-GUI/assets/fonts/Poppins-Medium.ttf`).
It is the SDK's own UI font, so the Brush faces match the rest of the watch.

## Licence

Poppins is Copyright 2014-2017 Indian Type Foundry (info@indiantypefoundry.com),
released under the SIL Open Font License, Version 1.1. The font, and any
derivative of it made here (the generated bitmap faces in `../fonts/`), may be
used, studied, modified and redistributed freely as long as it is not sold on
its own; the Reserved Font Name "Poppins" must not be used for a modified
version. The full licence text is at
<https://scripts.sil.org/OFL> and ships with the SDK's third-party notices
(`$UNA_SDK/THIRD-PARTY-LICENSES.md`).

Nothing here is modified source: `assets.json` only rasterises the TTF at three
sizes into LVGL font descriptors, which the OFL treats as a permitted use.

## How the faces are made

`../assets.json` lists the three faces; the SDK generator runs `lv_font_conv`
through `npx` and writes `../fonts/*.c`, which are committed so a build needs
no Node.js:

    python3 $UNA_SDK/Utilities/Scripts/lvgl_assets/lvgl_assets.py \
        app/Software/Apps/LVGL-GUI/assets/assets.json

| face            | size | range     | used for                                |
|-----------------|------|-----------|-----------------------------------------|
| `brush_time_72` | 72   | `0x30-0x3A` | the countdown: digits and ':' only     |
| `brush_18`      | 18   | `0x20-0x7E` | headings, quadrant name, legends        |
| `brush_14`      | 14   | `0x20-0x7E` | detail lines, the Week grid             |

The countdown face carries eleven glyphs because that is all it ever prints;
0x20-0x7E at 72 px would be several times the flash for no benefit.
