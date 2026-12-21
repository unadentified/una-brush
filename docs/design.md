# The look: Deep Current

> **Status: the design direction.** The palette, the recessed dial and the ring's job are what
> the app ships. The state table further down is the screen as it was specified, before the build;
> where it and the code differ, [`../README.md`](../README.md) describes the faces as built (the
> hints name `SELECT` and `BACK`, the paused ring does not turn gold, and the fourth face is Menu).

The app had no direction, only a palette: white type on black, one teal accent, a static ring.
Three directions were drawn against the device's real limits (`design-brief-2.md`); the one
below won because it gives the ring a job, and the ring is the largest geometric element on a
Ø216 mm-of-glass circle.

The alternatives are kept in `docs/design/` and are not shipped:

- **02 — Sunbreak**, a warm luminous slab. Distinctive, and the countdown reads beautifully in
  black on yellow, but it abandons the ring and the warm field is the whole screen at 64
  colours: one banding step and it looks like a fault, not a design.
- **03 — Arcade Bloom**, four dimensional keys. Playful, and the three-layer numerals cost
  contrast exactly where the wearer needs it most, at arm's length on a moving wrist.

## The palette, in the cube the panel can show

Every channel is one of `00 / 40 / 80 / C0`. Nothing else survives to the display.

- **Plate `#000040`** — a recessed navy dial behind everything. Depth from one step of blue, not
  a gradient: a gradient would band into stripes at 64 colours and read as a rendering fault.
- **Rim and spent ring `#004040`** — the plate's edge, the twelve graduations' neighbours, the
  ring's unbrushed track, and the bevel under the countdown.
- **Live ink `#00C0C0`** — finished quadrants, lit ticks, face titles. This is "done / alive".
- **Secondary ink `#80C0C0`** — the quadrant name, the action legend, the streak. Half the
  brightness of the live ink, so hierarchy survives even on a monochrome read.
- **Primary text `#C0C0C0`** — the countdown, row labels. Never pure white: the panel's top step
  is C0, and pretending otherwise is how a design ships as a clipped highlight.
- **Paused `#C0C000`** — the current quadrant's arc only. The arc stops growing when the timer
  pauses; gold is the second signal, not the only one.

## What carries meaning without colour

- The countdown digits (size), the quadrant name (position), the ring's filled span (length and
  position, not hue), the tick beside each row (filled vs hollow-brightness), the pager's active
  dot (size and brightness), and the hold-to-exit arc (length and position on the ring).
- Paused is `R1 resume` in the legend and a ring that has stopped; the gold is reinforcement.
- Exiting is `BACK` still down and an amber arc sweeping the ring over a dim track: the arc is
  how much of the 600 ms hold is done, the track how much is left. It clears on release unless
  the hold completed, and the release is what leaves the app.

## Layout notes that are load-bearing

- The dial plate is r95, its face r86, the graduations sit at r86..r91, and the ring runs at
  r97..r103. All text stays inside r96 — `app/Tests/Sim/check-circles.py` is the authority.
- The pager is created **after** the Timer face, because LVGL stacks in creation order and the
  dial is a 190 px plate that would otherwise cover it. The exit hold ring is created **last**
  so it paints above every face, including the tutorial and the pager.
- The countdown is drawn twice: the same string 4 px lower in the rim colour, then in primary
  text. A hard bevel, four pixels of it, reads as depth; a blur would cost a frame budget the
  M33 does not have.

## State table

- **Idle** — `Brush`, `2:00`, empty ring, the amber action arc on the `SELECT` bearing, and the pager.
- **Running** — quadrant name in secondary ink, countdown counting down, finished quadrants live
  cyan, current quadrant filling in primary text, action arc on the `SELECT` bearing.
- **Paused** — the current quadrant's arc turns gold and stops; the name stays; action arc stays.
- **Finished** — four live-cyan quadrants, `Full session` (or `Ended early` in gold), elapsed
  time in the countdown's place, action arc on the `SELECT` bearing to clear it.

As built, the action arc means "`SELECT` acts on this face now": it is drawn only on the Timer
face and hidden during the three-second `Ready` count, when `SELECT` is inert and the ring is
hidden too. Today and Week are history faces: they carry no action arc, no hint, and `SELECT`
does nothing there; Menu prints `SELECT exports` because export has no other mark.
