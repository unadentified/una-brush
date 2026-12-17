# The look: Arcade Bloom

Three directions were drawn against the device's real limits (`design-brief-2.md`); the wearer
picked Arcade Bloom for its type and its keys. This is that direction, built — with the changes
the panel and the information forced, listed at the end.

Kept in `docs/design/` for the record:

- **01 — Deep Current**, a recessed instrument dial whose ring was the countdown. Coherent and
  cool, shipped for one version; the verdict was that it read as a tool, not as something to
  look forward to twice a day.
- **02 — Sunbreak**, a warm luminous slab. The countdown reads beautifully in black on yellow, but
  the warm field is the whole screen at 64 colours: one banding step and it looks like a fault.

## The palette, in the cube the panel can show

Every channel is one of `00 / 40 / 80 / C0`. Nothing else survives to the display.

- **Cabinet `400040`** — the marquee head, the deck slot, the numerals' back face.
- **Violet `8000C0`** — the stepped marquee lines, an empty key's outline, the numerals' middle
  face.
- **Pink `C080C0`** — the quadrant name, the rivets, a completed key's tick.
- **Hot pink `C00080`** — the key under the brush.
- **Mulberry `800040`** — a key already brushed.
- **Ink `C0C0C0`** — the countdown, the action word, the caret. `C0C0C0` is the panel's top step:
  there is no pure white, and a design that asks for one ships as a clipped highlight.

## The face, as built

- **Cabinet head**: a plum plate (54, 42, 132 × 40, r18) with two five-point stepped corner lines
  in violet and two rivets. LVGL has rectangles, circles and lines, so the mockup's curved profile
  becomes a plate plus two drawn corners, not a path.
- **Name line**: `Upper right 2/4` in pink at 18 px. The mockup put the index on its own line; it
  is merged here because the four-dot face pager already occupies the top strip, and two counters
  20 px apart is a paragraph, not a dial.
- **Countdown**: three faces of the same string — `C0C0C0` at 0, `8000C0` at +3/+5, `400040` at
  +4/+8. The extrusion is repetition with an offset; the panel has no gradients, and a blur would
  cost frames the M33 does not have.
- **Deck**: a slot (146 × 34, r12) with a black well inside and four keys on a 33 px pitch. A
  completed key is mulberry with a pink tick; the live key stands 6 px proud in hot pink with a
  white caret; a key still to come is an empty well with a violet outline and a dead lamp. Three
  shapes carry the state, so the deck reads without its colours.
- **Action line**: two pink bars and the word — `START`, `PAUSE`, `RESUME`, `CLEAR`. The hardware
  is never named on the glass; `R1 start` made a wearer ask what R1 was.
- **Ring**: gone. The deck is the progress display, and a ring plus a deck would be two answers to
  one question.

## Where the build leaves the mockup, and why

- **The four keys are the quadrants, not four actions.** The mockup drew four keycaps as a control
  surface; the information the face has to carry is which quarter is being brushed. A deck that
  shows progress is honest; four keys that do nothing would not be.
- **No `R1 pause` caption.** The action word alone, for the reason above.
- **The pager stays.** Four dots and two chevrons at the top say how many faces there are and that
  L1 and L2 both move between them. It is the one piece of chrome the mockup did not have and the
  one it cannot do without: without it, nothing on the glass says the other faces exist.
- **The cabinet is a plate, not a silhouette.** A Bezier profile is not affordable at 4 fps; the
  stepped corners carry the character instead.

## Layout notes that are load-bearing

- Everything stays inside r96; `app/Tests/Sim/check-circles.py` is the authority, not the eye.
- The pager is created **after** the Timer face: LVGL stacks in creation order, and a background
  plate created later would cover it.
- Every widget on the face is in `showTimer()`'s hide list. A widget that is created but never
  hidden appears on every face.
- The dead lamp on an empty key is a box with its own position: `lv_obj_set_y(…, 0)` teleports it
  to the top of the glass, so a mark that never rises takes no offset at all.

## State table

- **Idle** — `Brush`, `2:00`, four empty wells, `START`.
- **Running** — `Upper left 1/4` in pink, countdown running, completed keys mulberry with ticks,
  the live key proud in hot pink with a caret, `PAUSE`.
- **Paused** — the same deck, the live key violet rather than hot pink; `RESUME`.
- **Finished** — `Full session` (or `Ended early` in hot pink), elapsed time in the countdown's
  place, all four keys mulberry with ticks, `CLEAR`.
