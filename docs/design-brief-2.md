# Second brief: Brush needs a direction, not a tidy-up

> **Status: the design brief.** The second pass asked for a direction rather than a tidy-up;
> [`design.md`](design.md) is the direction it produced, and that is what the app ships.

A first design pass came back clean, legible and **plain**: white type on black, a lilac pill, a
strip of four thin dashes, everything at the same flat depth. It reads as a wireframe. The wearer
looks at this screen for two minutes twice a day, and the owner wants a face that feels designed,
not administered. Your job is the direction.

## Fixed ground truth (do not re-litigate)

- 240 × 240 round panel, visible Ø216; **all ink inside radius 96** from (120, 120). A ring band
  at r97..r103 already exists in the build and is available to you (6 px stroke, centred r100).
- **64 colours only**, each channel quantised to `00 / 40 / 80 / C0`. Nothing outside that cube
  survives to the panel. Saturated peaks available: RED C00000, ORANGE_DARK C04000, YELLOW_DARK
  C08000, YELLOW C0C000, LIME 80C000, GREEN 00C000, MINT 00C040, AQUA 00C080, CYAN_PURE 00C0C0,
  SKY 0080C0, AZURE 0040C0, BLUE 0000C0, VIOLET 8000C0, MAGENTA C000C0, PINK_DARK C00080,
  CRIMSON C00040, plus the half and quarter steps (00/40/80) of each.
- Type: Poppins at 14 px, 18 px and 72 px only. **ASCII 0x20..0x7E only** — every other mark
  (ticks, arcs, ticks-in-ring, bars, dots) must be a drawn shape.
- Four buttons, no touch: L1/L2 stacked left (face up/down), R1/R2 stacked right (R1 = the primary
  action: start / pause / resume; R2 = nothing on the timer face).
- The app: 2:00 countdown, four 30-second quadrants with a buzz at each boundary, pause, a record
  of sessions, a daily streak. It has no network, no brush sensing, no alarm.
- LVGL 9: labels, rectangles (rounded), borders, circles, lines, **arcs with rounded caps**, and
  linear/radial gradients are all available. 4 fps budget: state changes are fine, continuous
  motion is not. Antialiasing is on, but colour still quantises to the cube.

## What was wrong with pass one, specifically

- Lilac `C080C0` pill + green progress read as two unrelated palettes.
- Four thin dashes carry "progress" in ~70 px of the screen while the ring — the one element that
  can hold a two-minute arc — sat idle as a static outline.
- Every element had the same flat weight: no sense of depth, no focal hierarchy beyond size.

## What to produce

Three **distinct directions**, not three states. For each: a name, one line of intent, a palette
of 5-7 exact cube colours with roles, and **one SVG at 240 × 240** showing the *running* state
(`1:47` left, quadrant 2 of 4, i.e. 13 seconds into quadrant 2). The running state is the one that
must be beautiful; idle and history follow from it.

Give the ring a real job in at least one direction: a countdown arc that consumes itself over the
2:00, segmented by quadrant, is the obvious use of the largest geometric element on the device.
Others may reject the ring deliberately - say why.

Rules:

- Flat fills and gradients in cube colours only. Check every hex: each channel must be one of
  00/40/80/C0 or you are specifying a colour the panel cannot show.
- The countdown digits stay the largest thing and readable at a glance on a tilted wrist.
- No invented data, metrics or claims. Quadrant names are `Upper left`, `Upper right`,
  `Lower left`, `Lower right`; the running face shows the current one.
- Colour never carries state alone: brightness, shape or position must too (colour-blind wearer,
  and a screen seen through a sleeve at an angle).
- Answer with: three directions, each `### Name` + one-line intent + palette table + one ```svg
  block. No preamble, no scoring, no summary at the end. Prose budget: 120 words per direction.
