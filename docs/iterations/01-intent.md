# Iteration 1 — intent

Three changes from `docs/DESIGN-REVIEW.md`, no redesign beyond them.

## R1 — SELECT acts only where the face shows an action

**Problem.** On Today and Week, `SELECT` silently sent `TAP`, which started a
session in the service with no on-glass affordance on either face saying it
would.

**Change.** `Model::onShortPress` now routes `SELECT` only from the Timer face
(`TAP`) and the Menu face (`EXPORT_CSV`). Today and Week have no `SELECT`
action: a press there does nothing. Four-button navigation is unchanged
(`L1`/`L2` walk faces, `BACK` still ends a running session from any face, the
600 ms `BACK` hold still exits), and the tutorial page 2 now says
`SELECT starts on Timer` and is titled `Buttons`.

## R2 — a zero-second session is not a brush

**Problem.** A session ended inside its first second recorded `elapsedSec: 0`
yet still ticked today's half-day, set a week bit and extended the streak.

**Change.** `Service::recordSession` computes `elapsedSec = elapsedMs() / 1000`
and records nothing (logs `session: nothing brushed; not recorded`) when it is
0, covering the get-ready count and the first second. `Faces.cpp` and
`Streak.cpp` also skip zero-second records already in the store, so a line
written by an older build changes no figure: no day tick, no week bit, no
streak, and it is not the "last brush". Two host tests cover this:
`faces.a_zero_second_session_is_not_a_brush` and
`streak.a_zero_second_session_does_not_count_as_a_brushed_day`.

## R3 — the action arc means "SELECT acts now"

**Problem.** During the three-second `Ready` count `SELECT` is inert, but the
amber action arc was lit, and the dim check on the Prep frame failed on that
arc (`#005555` measured 2.43:1 against the background, below the 3:1 floor).

**Change.** `MainScreen::redraw` hides `mActionArc` while `prep` is true (and
the ring track/fill are hidden for the count as well, since no brush time has
been measured yet). The arc returns once the timer reaches `Running`, which is
the first state where `SELECT` pauses. The Prep frame is drawn as `Ready` +
`3` with the dial graduations and no ring or arc.

## How it was verified

- Host suites: **766 assertions**, 0 failed (103 timer, 475 session, 71 streak,
  50 csv, 67 faces) — up 15 from 751 for the two R2 tests.
- Simulator: **8 scripts, 77 assertions**, all green; `streak-week` now walks
  Week → Menu → Timer, starts with `SELECT` there, returns to Week while the
  session runs, ends it early with `BACK`, and re-reads Today/Week/summary.
- Objective pixel check: `tools/iterate.py check` → `hard_ok: true`,
  `hard_problems: []` over all 24 distinct frames under `.sim-out` (no ink
  outside the Ø216 visible glass, hardware colour levels only, contrast floors
  met).

## Frames under `.sim-out` and the state each shows

The check measures every distinct 240×240 frame (byte-identical duplicates are
counted once):

| Frame | State shown |
|---|---|
| `boot/boot.png` | Timer, Idle, fresh store: `Brush`, `2:00`, empty ring, amber action arc on the `SELECT` bearing, pager |
| `boot/r2.png` | Timer Idle with `BACK` held: hold-to-exit ring filling clockwise over the track |
| `early-end/prep.png` | Timer **Prep** (`Ready` / `3`), no ring and no amber action arc (R3) |
| `early-end/running.png` | Timer Running, `Upper left` quadrant, ~`1:57`, ring tracking progress and amber action arc |
| `early-end/summary.png` | Timer summary, `Ended early`, `0:07`, `0/4`, no check mark |
| `face-walk/menu.png` | Menu before export: `Export sessions`, `sessions.csv -> USB`, `SELECT exports` |
| `face-walk/menu_after.png` | Menu after export: `4 sessions -> USB` |
| `face-walk/summary.png` | Timer summary, `Ended early`, `0:35`, `1/4` |
| `face-walk/timer.png` | Timer Running, `Upper left`, ~`1:55`, amber action arc (Timer face advertises `SELECT`) |
| `face-walk/timer_back.png` | Timer Running, `Upper right` quadrant with the 1.5 s zone banner after returning from Menu |
| `face-walk/today.png` | Today with fixture history: Morning open ring, Evening check, `3-day streak`, `Last brush 20:30`; no amber arc or hint (R1) |
| `face-walk/week.png` | Week after the session: weekend full dots, Monday PM filled, Monday AM dash (mask `0x0bc00000`) |
| `face-walk/week_before.png` | Week before the session: weekend dots, weekdays rings, Monday AM dash / PM ring (mask `0x03c00000`); no amber arc or hint (R1) |
| `first-run/tutorial.png` | Tutorial page 0: `Brush` / `Two minutes` / `Four zones` / `A buzz at each change` / `SELECT: next` |
| `first-run/tut_page1.png` | Tutorial page 1: `Buttons` / `SELECT starts on Timer` / `BACK ends, hold exits` / `Left keys: change face` / `SELECT: done` |
| `full-session/summary.png` | Timer summary, `Done`, `2:00`, `4/4` full check after a complete two-minute session |
| `full-session/today_after.png` | Today after the full session: Morning open ring, Evening check, `1-day streak`, `Last brush 20:30` |
| `full-session/today_empty.png` | Today with an empty store: two open rings, `0-day streak`, `No brushes yet` |
| `leave/hold.png` | Timer Idle with `BACK` held: exit-hold ring almost full (~500 ms of 600 ms) |
| `pause-resume/paused.png` | Timer Paused, `Upper left` quadrant at `1:56`, ring stopped, name kept, action arc still shown on Timer |
| `pause-resume/summary.png` | Timer summary after pause/resume/early end: `Ended early`, `0:08`, `0/4` |
| `streak-week/summary.png` | Timer summary after the 2 s session: `Ended early`, `0:02`, `0/4` |
| `streak-week/today_before.png` | Today before any session: today unbrushed, `Not yet today`, last brush yesterday, streak 3; no amber arc or hint (R1) |
| `streak-week/week_before.png` | Week before: mask `0x03c00000` — weekend filled, Monday AM dash / PM ring; no amber arc or hint (R1) |

Byte-identical duplicates (same pixels, measured once through their first
occurrence): `streak-week/week_after.png` equals `face-walk/week.png` (Week
after a 2 s session, Monday PM now a dot); `streak-week/today_after.png`
equals `face-walk/today.png` (Today after the session, Morning ring, Evening
check, 3-day streak); `full-session/prep.png` equals `early-end/prep.png`
(Prep with no ring/arc); the `boot.png` in the other seven script folders and
the `boot/l1|l2|r1.png` shots are the same idle Timer frame as `boot/boot.png`.

## Left for later iterations

- Other findings in `docs/DESIGN-REVIEW.md` were not touched: e.g. further
  likability/state-flow refinements, copy polish on summaries, and any
  additional tutorial or face-discovery work.
- The version/manifest/release steps are untouched; this is an iteration pass,
  not a release.
