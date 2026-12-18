# Design brief: Brush, a toothbrushing timer for UNA Watch

> **Status: the design brief.** Written before the redesign pass, kept as the record of what the
> screens had to satisfy. [`design.md`](design.md) is the direction that shipped and
> [`../README.md`](../README.md) describes the faces as built.

You are designing the visual language for a small, finished app. It is not a mock-up exercise:
whatever you specify will be built in LVGL on the watch and must survive a 240 px round screen.

## What exists

Four faces, moved between with the two left buttons (L1 = up, L2 = down):

1. **Timer** — idle shows `2:00` and `R1 start`; running shows remaining time, quadrant progress,
   `R1 pause`; paused shows the frozen time and `R1 resume`.
2. **Today** — the sessions brushed today, one row each, plus a state line.
3. **Week** — seven columns, a bar per day, the streak count.
4. **Summary** — last session: length, quadrants reached, when.

Four dots across the top mark which face is in view; a chevron each side says the left buttons
move between them. An idle Timer face carries a small `L2 menu` line.

Three of the four current screens are attached as images: idle, running, week.

## What it looks like now, and why you are being asked

Flat: a dark ring, white type at three sizes, one teal accent, a dim grey secondary. It reads as a
utility, not as something you look forward to using twice a day. The job is colour and structure,
not new information: every number and label that exists now must still be legible.

## Hardware, exactly

- 240 × 240 px round LCD. The visible circle is Ø216; **nothing may be drawn beyond radius 96 px
  from the centre** (120, 120), because a text-safe circle of r96 is the house rule and the ring
  the app draws occupies r97..r103.
- **64 colours only**: red, green and blue each quantised to one of `00, 40, 80, C0` (hex per
  channel, i.e. the 4 × 4 × 4 cube). These are the only colours that survive to the panel:
  BLACK 000000, GRAY_DARK 404040, GRAY 808080, WHITE C0C0C0, RED_DARK 400000, MAROON 800000,
  RED C00000, GREEN_DARK 004000, GREEN_MID 008000, GREEN 00C000, BLUE_DARK 000040, NAVY 000080,
  BLUE 0000C0, OLIVE_DARK 404000, MOSS 408000, CHARTREUSE 40C000, SIENNA_DARK 804000,
  OLIVE 808000, LIME 80C000, ORANGE_DARK C04000, YELLOW_DARK C08000, YELLOW C0C000,
  TEAL_DARK 004040, TEAL_BLUE 004080, AZURE 0040C0, VIRIDIAN 008040, TEAL 008080, SKY 0080C0,
  MINT 00C040, AQUA 00C080, CYAN_PURE 00C0C0, PURPLE_DARK 400040, INDIGO 400080,
  VIOLET_DARK 4000C0, PLUM 800040, PURPLE 800080, VIOLET 8000C0, CRIMSON C00040,
  PINK_DARK C00080, MAGENTA C000C0, STEEL_DARK 404080, SLATE 4040C0, SAGE_DARK 408040,
  STEEL 408080 — plus the remaining cube corners you consider useful. Do not name a colour
  outside the cube; it will band or shift.
- **Type**: Poppins, three sizes generated — 14 px, 18 px, 72 px. **ASCII 0x20..0x7E only**: no
  arrows, no degree sign, no em dash, no bullet, no check mark, no emoji. Any symbol must be a
  shape, not a glyph.
- No touch, no gesture. Four physical buttons: L1 and L2 on the left edge stacked (up/down),
  R1 and R2 on the right edge stacked.
- A vibration motor; it buzzes at each 30-second quadrant change and at the end. Colour can
  reinforce that, but the buzz is the primary signal.
- No network during a session. Nothing animates faster than about 4 fps in practice; assume
  animation is expensive and prefer state changes over motion.

## What to deliver

1. **A colour system**: 5-8 roles (background, surface, primary accent, quadrant/progress, text
   primary, text secondary, warning/paused, completion) each mapped to one exact cube colour, with
   the reasoning in one line each. Say what carries meaning and what is only decoration, and make
   sure a colour-blind wearer can still read state without the hue (geometry, position, brightness).
2. **Three SVG mockups**, each `viewBox="0 0 240 240"`, flat fills from the cube only, text in
   Poppins (fallback: any sans) at 14/18/72:
   - **A. Idle home** — ready to brush; the wearer has never seen the app.
   - **B. Running, 1:12 left, in quadrant 3 of 4** — the state the wearer sees most.
   - **C. Today** — the day's sessions and the streak.
   Put each SVG in its own fenced ```svg block, complete and self-contained, with a black
   background circle of r108 so it can be viewed alone.
3. **State table**: what changes between idle / running / paused / finished, in one line each.
4. **LVGL notes**: which parts are plain rectangles, arcs, lines and labels; anything you would
   need that LVGL cannot do at 4 fps on an M33; the exact arc angles if you use arcs.

## Rules

- Legibility before beauty: 14 px is the floor for anything a wearer must read at arm's length,
  and the biggest number must be readable in a glance from a tilted wrist.
- Do not invent features, metrics, or claims the app does not have: it times four 30-second
  quadrants; it does not sense the brush, and it cannot remind you (the platform gives apps no
  alarm).
- No preamble, no praise. Answer with the four deliverables in order.
