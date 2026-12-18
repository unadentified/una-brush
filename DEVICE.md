# Device: UNA Watch

The constraints the UI is designed against, kept in the repository so that a design review
is grounded in measurements rather than in generic advice. The numbers below come from the
constants in
[`app/Software/Apps/Brush/gui/src/MainScreen.cpp`](app/Software/Apps/Brush/gui/src/MainScreen.cpp)
and from the geometry check in
[`app/Tests/Sim/check-circles.py`](app/Tests/Sim/check-circles.py), not from memory.

## Display

| Property | Value | Consequence for design |
|---|---|---|
| Size | 240 × 240 px | Every layout decision is in pixels, not points |
| Panel | round AMOLED | The screen is a circle; black is the background and the only field behind the faces |
| Glass | **r 108 about (120, 120)**, 216 px across | The app's own visible circle; ink beyond it is not part of the face |
| Text-safe circle | **r 96 about the same centre** | No glyph may cross it; it is the bound every text block is measured against |
| Ring | centre line **r 100**, stroke **6 px**, inner edge **r 97** | The ring occupies 97 to 103; text stops at 96 so it can never touch the ring |
| Action arc | centre line **r 105**, stroke **3 px**, 103.5 to 106.5 | It sits outside the ring and inside the glass, so the amber never covers progress |
| Colour | **ABGR2222, 2 bits per channel** | 4 levels per channel, 64 colours in all; levels are `00`, `40`, `80`, `C0` |
| Depth | one step of navy, never a gradient | A gradient bands into stripes at 64 colours and reads as a rendering fault |
| Widget budget | every widget built once | A face change shows and hides objects; it does not create or destroy them |

### Working out what fits in the circle

At vertical offset `dy` from the centre, a circle of radius `r` spans
`2 * sqrt(r² - dy²)` px. Two radii matter: the glass at 108, and the text-safe circle at
96. The second is the one a text block is held to, because the ring's inner edge is at 97.

| `dy` | glass width (r 108) | text width (r 96) |
|---|---|---|
| 0 | 216.0 | 192.0 |
| 30 | 207.5 | 182.4 |
| 50 | 191.5 | 163.9 |
| 60 | 179.6 | 149.9 |
| 75 | 155.4 | 119.8 |
| 80 | 145.1 | 106.1 |
| 90 | 119.4 | 66.8 |

A full-width element belongs near the middle. Anything near the top or bottom has to be
inset hard: at `dy` 80 the text-safe circle is only 106 px wide, and at 90 it is 67 px.

The check is not a table lookup. `check-circles.py` decodes each rendered PNG, groups the
ink inside r 96 into horizontal bands, and reports every band's measured width against both
bounds and its farthest pixel from the centre. It also reports the ring's radii, which are
97 to 103 for the 6 px stroke, and fails any ink beyond 108.

## Input

Four buttons and no touch: `L1` and `L2` stacked on the left, `R1` and `R2` stacked on the
right. The case moulds the words `SELECT` beside `R1` and `BACK` beside `R2`, which is why
the faces name those words and not the SDK's `L1` and `R1`.

| Button | In the app |
|---|---|
| `L1` | previous face |
| `L2` | next face |
| `R1` (`SELECT`) | start, pause, resume, clear a finished session; export on the Menu face |
| `R2` (`BACK`) | short: end a session in `Prep`, `Running` or `Paused`; hold 600 ms or more: exit the app |

The kernel delivers press, click and release for one physical press. The screen acts on
the release when it has seen the press, and ignores the click while the press is down, so
one physical press cannot start and immediately pause a session. A long press is not a code
of its own: `Model.cpp` measures it between press and release, with 600 ms as the
threshold.

A simultaneous `L1` and `R2` chord exists in the SDK. This app does not bind it, and the
simulator's `LvglHost` cannot emit it (`SDK/Simulator/LVGL/LvglHost.hpp`), so a chord would
be unverifiable as well as unused.

## Type

Three faces, all rasterised from Poppins Medium at 2 bits per pixel. Only `Montserrat 14`
is compiled into LVGL, so the app carries its own.

| Face | Size | Range | Used for |
|---|---|---|---|
| `brush_time_72` | 72 px | `0x30` to `0x3A` | the countdown: digits and `:` only |
| `brush_18` | 18 px | `0x20` to `0x7E` | headings, the quadrant name, the streak, the Menu row |
| `brush_14` | 14 px | `0x20` to `0x7E` | secondary text, hints, the state line, the Week grid |

The countdown face carries eleven glyphs because that is all the screen prints. At 72 px,
`2:00` measures 146.8 px of ink, which leaves 19 px between it and the ring's inner edge.
There is no 20 px face: the brief's 20 px minimum for secondary text is met by 18 px where
the band allows it and by 14 px where it does not.

The ranges are ASCII only. The check mark, the chevron, the ring and the dash are drawn
shapes, not characters, because a glyph outside a face's range has nothing to render.

## Colour

The palette is seven local constants and two borrowed from the SDK. Every value is a step
of the 4 × 4 × 4 cube; nothing else reaches the panel.

| Constant | Value | Role |
|---|---|---|
| `kDialNavy` | `0x000040` | the plate behind the dial |
| `kDialEdge` | `0x004040` | the spent ring, the plate's rim, the map's plate |
| `kInk` | `0x00C0C0` | finished zones, filled dots, checks, face titles, the active pager dot |
| `kMist` | `0x80C0C0` | the quadrant name, hints, the destination line, secondary labels |
| `kOpen` | `0x808080` | an unfinished mark and an inactive pager dot; the chevrons use `Col::GRAY`, the same value |
| `kAmber` | `0xC08000` | the action arc, and nothing else |
| `kDone` | `0x00C000` | the check on a full session and the streak beside it |
| `Col::WHITE` | `0xC0C0C0` | the countdown and row labels |
| `Col::BLACK` | `0x000000` | the background and the inverted zone banner's text |

Amber means "press", not "good" or "live": it sits over `SELECT`, and only over `SELECT`.
The live accent is cyan. Status is carried by shape first: a check for brushed, a hollow
ring for missed, a dash for a half-day still to come. A wearer who cannot separate cyan
from amber still sees which row is which.

## What the constraints force

- **Text is measured, not estimated.** Each block in `MainScreen.cpp` names its band, both
  bounds and the measured width of its widest string. The countdown, the zone name, the
  state line and the Week grid each have a comment saying what binds them.
- **The case is the label.** The words `SELECT` and `BACK` are moulded into the housing, so
  the faces do not print them again. The Timer face marks the button with position instead of
  text: the amber arc is centred on the bearing the case moulds `SELECT` at.
- **The arc carries no word.** It sits outside the ring at radius 105, so marking a button
  never costs a degree of the countdown, and what the session is doing stays in the dial's
  own words - `Ready`, `PAUSED`, `Done`, `Ended early`.
- **The pager is hidden during a session.** While the timer is counting down, running or
  paused, the only things that matter are the zone and the time; four dots and two
  chevrons are clutter at arm's length with a wet hand.
- **The ring is segmented, not a single countdown arc.** Four 90-degree segments at r 100
  give one segment per 30-second quadrant, which is the unit the timer actually has.
- **There are twelve graduations.** One every 30 degrees, in the 5 px between the dial face
  at r 86 and the plate's edge at r 91. They are decoration and never carry state.
- **No gradients and no decorative hue.** A blend between two cube colours becomes a band.
  Amber is reserved for the action and green for the completed check; a second colour used
  for decoration is what made earlier screens disagree with each other.

## Open

- The simulator renders the panel as 8-bit RGB expanded from ABGR2222. A colour outside the
  cube can look plausible on a desktop and still be wrong on the watch; the palette above is
  the authority.
- The simulator cannot send the `L1` + `R2` chord, so any interaction reachable only by
  chord is untestable here.
- The simulator runs the display headless with SDL's dummy video driver in the test suite;
  durations are real wall-clock durations, which is why a full two-minute script takes two
  minutes.

## See also

- [README.md](README.md): the app and the screens drawn against this device
- [app/ARCHITECTURE.md](app/ARCHITECTURE.md): the layers that turn these limits into layout
- [docs/design.md](docs/design.md): the palette and the states the ring carries
