# Design review — Brush

**Reviewed:** `main` at `c3331ea` ("Show exit hold progress in the ring"), the one commit after the
released **v0.3.6** (signed tag on `03f8501`). 2026-12-21. One evaluator, simulator frames and source
reading; **no people**.
**Question:** is the app perfectly designed as released, or are there defects — and what is left to
optimise?

## Verdict

**Not perfectly designed.** The Timer family is the finished half: legible in one glance, honest about
its state, within the round glass by measurement, and the new exit-hold ring works. But one **major**
defect from the previous review survives into v0.3.6 — **SELECT silently starts a brushing session on
Today and Week**, where the glass shows no action at all — and it is joined by four minor defects (the
amber action arc is lit during the 3 s `Ready` count when SELECT does nothing; a running session is
invisible on every face but Timer; Week's three marks have no legend; a session ended in its first
second is recorded as a 0-second brush that ticks the day and extends the streak), three cosmetic
layout/copy defects, and a set of stale documentation claims. Nothing here is catastrophic or
release-breaking; the app is usable and its sensing claim stays honest throughout.

## What was reviewed, and how

| Step | What ran | Result |
|---|---|---|
| Tree | `git status -sb` at `c3331ea` | clean, on `main` (1 ahead of origin) |
| Host suites | `UNA_SDK=/home/hermes/una-sdk bash tools/docker-run.sh bash tools/test-all.sh` (container `una-brush-build:855b5d456fd3`, SDK `052cff8`) | **751 / 751** passed — `csv_test` 50, `faces_test` 57, `session_test` 475, `streak_test` 66, `timer_test` 103 (every binary's own `Results:` line read) |
| Simulator | `bash tools/docker-run.sh bash tools/sim-test.sh` | **SIM TESTS OK (8 scripts, 77 assertions)** — boot 5, early-end 11, face-walk 14, first-run 6, full-session 22, leave 4, pause-resume 7, streak-week 8 |
| Geometry | `python3 app/Tests/Sim/check-circles.py .sim-out/*/*.png` | **37 / 37 frames OK**: no `OVER`, no `OUTSIDE`, ring draw 97.0–104.0 px |
| Text radii | bright-text radius census on Timer frames (Appendix A) | text max **81.8 px**; outermost ink is a pager chevron at **95.2 px** (r96 bound) |
| Palette / contrast | colour census of six faces (Appendix A) | 6–15 distinct RGBs per frame incl. anti-aliasing; every text colour ≥ 9:1 on black |
| Frames | `vision_analyze` on every face and state (Timer idle/prep/running/paused/summary, early-end, Today empty/before/after, Week before/after, Menu before/after, tutorial page 0 and 1, hold, boot) | claims cross-checked against `MainScreen.cpp` / `Model.cpp` / `Service.cpp` |
| Probes | three extra headless scripts run through the same binary and clock shim (Appendix B) | `today_select`, `running_off_timer`, `hold_steps` |

The simulator binary was newer than the last source edit (`BrushSimulator` 23:28:07, `MainScreen.cpp`
08:55:02) and no source changed during the review, so the frames are of this tree. `tools/sim-test.sh`
rewrote `docs/screens/hold.png` and `docs/screens/timer.png` during the run (finding F9); both were
restored to `HEAD` before this report was written.

## What this method cannot see

- **No participants and no SUS score.** Every claim about preference is a judgement, marked as such.
- **The simulator is not the glass.** It draws a square 240×240 image with no bezel mask; visibility
  at the edge is arithmetic (`sqrt(108² − (y−120)²)`), not observed, and the 2-bit panel palette is
  reproduced as RGB888 codes (00/55/AA/FF), not measured on hardware.
- **Haptics, buzzer and backlight timing** are checked only as the service's log decisions.
- **No DST end-to-end probe this pass.** The DST claim below rests on reading the pinned SDK header
  (`MonotonicTime.hpp::init()`) and the unchanged app code; the simulator runs pinned `TZ=UTC`.
- **`check-circles.py` cannot check per-band text widths on Timer frames.** The dial plate is
  non-black ink inside r96 and merges every row into one band (rows 25..214). The checker still proves
  nothing exceeds r96, and the bright-text radius census above covers the text itself; per-block
  width bounds on the Timer face remain the measured comments in `MainScreen.cpp:120-136`.

## Findings

Nielsen severity 0–4 (0 not a problem, 1 cosmetic, 2 minor, 3 major, 4 catastrophic). Evidence is a
code path plus a frame; probe frames are committed under `docs/review/`.

| # | Severity | Finding |
|---|---|---|
| F1 | **3 major** | SELECT on Today or Week starts a brushing session; neither face says so |
| F2 | 2 minor | A session ended in its first second is recorded as 0 s, ticks today's half-day and extends the streak |
| F3 | 2 minor | The amber action arc is lit during the 3 s `Ready` count, when SELECT does nothing |
| F4 | 2 minor | A running session is invisible on Today, Week and Menu |
| F5 | 2 minor | Week's dot / ring / dash marks have no legend on the watch |
| F6 | 1 cosmetic | Week's title sits 2 px below the pager row |
| F7 | 1 cosmetic | Menu's export result is sticky and can carry a stale count |
| F8 | 1 cosmetic | An empty Today reads `0-day streak` |
| F9 | 1 cosmetic | `docs/screens/hold.png` (and `timer.png`) are not reproducible; the suite rewrites them every run |

### F1 — major: SELECT on Today or Week starts a session, unadvertised

**Where.** `Model.cpp:255-266`: `Key::R1` calls `tap()` on every face except Menu. `Service.cpp:386-404`:
`onTap()` on `Idle` calls `mTimer.start(now)` and `holdBacklight(true, 60)`. `MainScreen.cpp:921-1017`:
`drawToday()` / `drawWeek()` draw no hint and no action mark.

**Evidence.** `.sim-out/face-walk/today.png` shows two navy rounded row plates, a streak and a last-brush
line — nothing a press acts on. Probe `today_select.txt` (Appendix B): L2 to Today, R1 pressed at
2.7 s → `sim.log` `backlight: held on at 60`, then `face Timer prep 3`, then `q=0 'Upper left' 2:00`;
`docs/review/select-on-today.png` is Today 1.9 s into that session. The README enumerates SELECT's
roles as Timer and Menu only (`README.md:78-80`) and says in as many words: *"Today and Week print no
hint; their pager is the whole instruction"* (`README.md:100-101`) — the pager teaches L1/L2, not
SELECT. **This is finding 1 of `docs/UX-REVIEW.md` (v0.3.4), still open in v0.3.6.** The commits between
the two reviews fixed the *printed* verb (finding 2) but left the routing.

**Cost.** One stray press while reading history starts the get-ready count and holds the backlight at
60 % for up to two minutes, and if the wearer does not notice it ends as a recorded session — which,
with F2, can tick the day for a session that lasted 0:00. The affordance is also inverted: the two
things on Today that *look* pressable (the navy rounded plates) do nothing, while the face's one live
action has no mark. **Fix:** route `R1` to `tap()` only on Timer (or give Today/Week a face-local
SELECT); if starting from anywhere is wanted, draw the same amber action arc (or a hint) on those
faces so the press is advertised.

### F2 — minor: a session ended in its first second counts as a brush

**Where.** `Service.cpp:456-461` skips recording only when `mTimer.elapsedMs() == 0u`. A session that
ends any time after the timer clock has started is appended with `elapsedSec = 0`
(`Service.cpp:463-482`). `Faces.cpp:63-85` sets the week-mask bit and `todayTicks` for *any* record
whose local day is today, and `Streak.cpp:175-197` counts a day with `count >= 1`.

**Evidence.** Probe `today_select.txt` appended
`{"startedAt":1781555403,"elapsedSec":0,"quadrantsDone":0,"endedEarly":true}` to `sessions.jsonl`; the
summary then read `Ended early`, `0:00`, `3-day streak` (`docs/review/zero-second-summary.png`) where
Today had read `2-day streak` before the press. The summary correctly shows no check mark
(`MainScreen.cpp:875-881`), yet Today will show a check for that half-day and the streak has gained a
day. `README.md:285` and `ARCHITECTURE.md:113-115` promise "a mis-press must not tick a day or extend a
streak" — true for BACK during the `Ready` count, false for BACK in the first second after it.
**Fix:** test `elapsedSec == 0` (or `elapsedMs < 1000`) in `recordSession()`.

### F3 — minor: the amber action arc is lit while `Ready` counts, and SELECT is inert

**Where.** `mActionArc` is created in `buildTimer()` (`MainScreen.cpp:445-446`) and no Timer state
hides it: `showTimer()` hides it only when the face is not Timer (`MainScreen.cpp:610`), and
`drawTimer()` (750-919) never toggles it. `Service.cpp:390-429` `onTap()` has no `Prep` case — it falls
to `default: break`.

**Evidence.** `.sim-out/full-session/prep.png` shows `Ready` over a large `3` **and** the amber arc at
37–81° on the outer rim. Amber pixel census in the ring band: 47 px, bins 35–80°, identical in
`prep.png`, `boot.png` (idle), `running.png`, `paused.png` and both summary frames. The arc is the
app's only "SELECT acts now" indicator (`README.md:95-99`), so for three seconds it advertises a press
that does nothing. **Fix:** hide the arc while `Prep`, or let SELECT skip the count (which also saves a
three-second wait per session).

### F4 — minor: a running session is invisible on Today, Week and Menu

**Where.** `MainScreen.cpp:711-726`: `busy` is true in `Prep`, `Running` and `Paused`, so the pager and
both chevrons are hidden on every face; no substitute mark is drawn on Today, Week or Menu.

**Evidence.** Probe `running_off_timer.txt`: with the log showing `face Timer q=0 'Upper left' 1:58`
and `backlight: held on at 60`, `today_running.png` / `week_running.png` / `menu_running.png` have no
ink in the pager row (check-circles bands start at rows 56, 40 and 69; none spans 30..37), and
`docs/review/today-while-running.png` is indistinguishable from an idle Today. **This is finding 3 of
`docs/UX-REVIEW.md`, still open.** **Cost:** a wearer who wanders to another face has no cue that the
clock is running and no reminder that L1 takes them back. **Fix:** keep a running mark in the pager
row (or replace the pager with one) while a session is live on non-Timer faces.

### F5 — minor: Week's marks have no legend

**Where.** `MainScreen.cpp:524-526`: filled dot r 3 px cyan = brushed, hollow ring r 4 px, 2 px stroke
grey = missed, vertical dash 2 × 7 px grey = still to come; `drawWeek()` 978-1010. Nothing on the
watch explains the shapes; the tutorial pages (`MainScreen.cpp:576-589`) mention only the timer, the
keys and leaving.

**Evidence.** `.sim-out/streak-week/week_before.png`: T/W/T/F show hollow rings, S/S show pairs of
filled dots, today's `M` shows two grey dashes. At the two-thirds glance size the 2 px dash is about
1.3 px wide. **Finding 4 of `docs/UX-REVIEW.md`, still open.** **Fix:** a line on the tutorial or a
one-time hint on the first visit to Week.

### F6 — cosmetic: Week's title is 2 px below the pager

**Where.** `kWeekTitleY = 36` (`MainScreen.cpp:168`) against the pager at `kPagerY = 34` with chevrons
spanning rows 30..37 (`MainScreen.cpp:114-118, 280-291`).

**Evidence.** `check-circles.py` on `.sim-out/streak-week/week_before.png`: pager ink rows 30..37,
`Week` ink rows 40..52 → **2 px gap**; for comparison Today leaves 18 px (56..73) and Menu 31 px
(69..80). The cause is Week's seven rows ending at band 189..198, which pushes its title up. Moving
`kWeekTitleY` to 38 gives a 4 px gap above and 8 px to the AM/PM header (band 63..72) with no other
change; re-run `check-circles.py` after.

### F7 — cosmetic: Menu keeps the last export's result

**Where.** `Service.cpp:79` initialises `mExportState` once; `onExportCsv()` sets it at 497/517/525; it
is never cleared, and nothing resets it when the face is left or a new session is recorded.
`MainScreen.cpp:1024-1044` renders it in live ink.

**Evidence.** `.sim-out/face-walk/menu.png` (`sessions.csv -> USB`, mist) → `menu_after.png`
(`4 sessions -> USB`, cyan). Leave Menu and come back later in the same app run and the confirmation is
still on the glass; if another session has been recorded since, the number is the previous export's row
count. **Finding 8 of `docs/UX-REVIEW.md` (rated 1), still open.** **Fix:** clear the result on leaving
the face or after a few seconds, or show the live session count instead.

### F8 — cosmetic: an empty Today says `0-day streak`

**Where.** `MainScreen.cpp:497` and `:938` always print `%u-day streak`; `:500-501` prints
`No brushes yet` in grey.

**Evidence.** `.sim-out/full-session/today_empty.png`: `0-day streak` in cyan is the largest coloured
line on a face with no sessions. Sewing "0" into a streak line reads as a score rather than as an
invitation; consider hiding the line at 0 or wording the empty state as a state (`Not started`).

### F9 — cosmetic: `docs/screens/hold.png` is not reproducible, and the suite dirties two tracked files

**Where.** `c3331ea` committed `docs/screens/hold.png`; `tools/sim-test.sh:271-283` copies any frame
named `hold` or `timer` over `docs/screens/` on every run; `app/Tests/Sim/leave.txt:23` takes the hold
frame at script t = 2500 ms (0.5 s into a 600 ms hold) while `Model::onFrame()` moves the arc at 10 Hz.

**Evidence.** A clean `bash tools/sim-test.sh` on `c3331ea` printed `docs: docs/screens/hold.png
refreshed` and `docs/screens/timer.png refreshed`, leaving `git status` with two modified files. Amber
pixels in the ring band: committed `hold.png` 1969 (arc ending ≈ 190°, ~50 %), clean run 2509 (≈ 240°,
~67 %), probe `hold_steps.txt` frames 891 / 2326 / 2960 / 3586 at script 2400 / 2500 / 2600 / 2700 ms
(`docs/review/hold-2400ms.png`, `hold-2600ms.png`) — the ring advances ~60° per 100 ms frame, and the
frame the capture lands on varies by a frame or more. `timer.png` differs by 21 px at the running
ring's leading edge (same cause, smaller). **Fix:** take the hold shot at 2800 ms (arc at 360°, before
release at 2900) or drive the arc from a frame count, so the committed frame is a fixed instant.

## What the app gets right

- **Geometry is measured, not asserted.** 37 / 37 frames pass `check-circles.py`; every text block is
  inside r96 (bright-text max radius 81.8 px), the pager chevron reaches 95.2 px (0.8 px inside the
  bound), and the ring occupies 97–104 px inside the 108 px glass. Timer, Today, Week, Menu, tutorial
  and the hold ring all stay in the circle.
- **The Timer face is the finished half.** A 72 px white countdown on a black face sunk in a navy
  plate (r95 → r86), a four-segment r100 ring that tracks the four 30-second quadrants (finished =
  cyan, current fills, upcoming dim), and a second-ink zone name above (`timer.png`,
  `full-session/prep.png`, `pause-resume/paused.png`, `full-session/summary.png`). State is carried by
  words and shapes: `Ready 3`, `PAUSED`, `Done` + green check, `Ended early` with no check
  (`early-end/summary.png`). The zone banner is inverted cyan/black for 1.5 s and is the one signal
  asserted in the log rather than photographed.
- **The exit hold now shows its count.** On BACK-down the dim track fills the r97–103 band and the
  amber span grows clockwise to full at 600 ms, above every face and the tutorial (created last,
  `MainScreen.cpp:341-343, 546-559`); release before 600 ms clears it, completion exits on the
  release (`Model.cpp:193-221, 299-308`). Probe frames measure the growth (Appendix A).
- **Contrast at the panel's palette is comfortable.** Text roles render at 9.0:1 (grey) to 21.0:1
  (white) on black; amber 11.0:1; the check 15.3:1. The only low-contrast elements are decoration —
  the ring's spent track (2.4:1) and the navy plate edge (1.1:1) — and neither carries information on
  its own (information lives in the filled span and the marks, in high-contrast ink).
- **Colour is not the only carrier.** Check / hollow ring / dash (Today, Week), filled span and
  position (ring), word + check (summary), length (hold arc), brightness (pager dot, 9.0:1 vs 16.8:1).
- **No gradients, no fringes.** Depth is one navy step and a sunk black face; the three-label
  extrusion on the digits was removed because its fringes read as a fault
  (`MainScreen.cpp:431-435`) — a right call at 64 colours.
- **The look is a single direction.** One accent (teal), one plate (navy), one action (amber), one
  success (green check). The alternatives refused in `docs/design/` (Sunbreak, Arcade Bloom) are kept
  with their reasons.
- **Honest about sensing.** No string claims technique, coverage or detection; the tutorial says
  `Two minutes / Four zones / A buzz at each change`; the manifest disclaims sensing.
- **The case is the label.** Faces print no button words; Timer marks SELECT with the amber arc on
  the modelled SELECT bearing (59°, arc 37–81°); Menu is allowed its one hint; the tutorial pages are
  the place that teaches the keys, including `Hold BACK to leave`.
- **The watched session stays lit.** Backlight held at 60 % from start/resume, released on pause, end
  and early end (`Service.cpp:306-328, 403, 409, 414, 424, 437, 618`), matching the skill's recipe.
- **Today and Week agree** because both read the same last slot of the one week mask
  (`MainScreen.cpp:925-930` vs `:1000`, `Faces.cpp:63-85`); `face-walk` captures the pair from one
  instant after the session ends.

## Optimization potential (ranked)

1. **Fix F1 — one face owns "start", or advertise it on all.** Routing `R1` to `tap()` only on Timer
   (or giving Today/Week a visible action mark) is one `if` in `Model.cpp:255-266` and closes the
   accidental-start path; it also removes the only route by which a mis-press reaches F2 without
   touching the Timer face.
2. **Fix F2 — 0 s is not a brush.** Guard `elapsedSec == 0` in `Service.cpp:456`. Three lines; restores
   the promise `README.md:285` makes and removes the only case where the summary says `0:00` while
   Today gives a check.
3. **Fix F3 — the arc must not lie during `Ready`.** Hide it in `Prep` (or let SELECT skip the count:
   same fix, and it saves 3 s of press cost on every start).
4. **Fix F4 — put the running mark back on the other faces.** Reuse the pager rows that `busy` hides:
   a live mark there while `Running`/`Paused` tells the wearer the clock is still counting and that L1
   returns to it. The pager already owns the top band and the chevrons' semantic.
5. **Fix F5 — teach the three Week marks.** The tutorial has two pages; a line on the second page
   (`Dot brushed - ring missed - dash to come`) or a one-time Week hint fits without a new face.
6. **Fix F9 — make the committed screenshots reproducible.** Capture the hold at 2800 ms so the ring
   is full and the frame does not depend on which 10 Hz frame the capture lands on; otherwise the
   docs frame is a different picture after every suite run and `docs/screens/` stays dirty.
7. **Fix F7 / F8 — Menu status and the zero streak.** Make the export result transient (clear on
   leaving, or show the live count); hide or reword `0-day streak` when the day has no brush.
8. **Fix F6 — the 2 px Week title move**, then re-run `check-circles.py` and re-read the frame.
9. **Documentation truth pass (D1–D4 below)** in one commit: README version and counts, the streak
   sentence (README and `Faces.cpp:87`), design.md's paused/gold/bevel notes, and `UX-REVIEW.md`
   finding statuses.
10. **Judgement, not a defect:** the amber action arc is 3 px wide at r 103.5–106.5, 1.5 px from the
    glass; at a glance it reads as a rim highlight more than as a key. It is the approved idiom
    (position-marked button, no printed words) and does point at the right bearing; if a stronger
    affordance is wanted, a slightly wider arc or a rounded cap would do it without printing a verb.
    Worth a mockup before a change.

## The two open items from `docs/VERIFY.md`

**M1 — DST offset: still present in v0.3.6, not fixed here, not visible in the simulator's pinned-UTC
runs.** `Service::localOffsetMinutes()` (`Service.cpp:139-191`) still derives the offset from
`MonotonicTime`: `init()` in the pinned SDK (`Libs/Header/SDK/Metrics/MonotonicTime.hpp`) computes
`mktime(localtime_r(t)) − mktime(gmtime_r(t))`, and the `gmtime_r` struct carries `tm_isdst = 0`, so
the second `mktime` reads UTC fields as local *standard* time and the result is the winter offset all
year (VERIFY.md:227-252, reproduced there standalone and end-to-end at `TZ=Europe/Amsterdam`). Not
re-probed end-to-end in this pass; the code path and the header are unchanged from the review that
did. **Cost to the wearer:** from late March to late October in the Netherlands the app's local clock
is one hour behind — `Last brush HH:MM` an hour early, CSV `date`/time an hour early, the
morning/evening split at 13:00 instead of 12:00, sessions brushed between 00:00 and 01:00 local filed
on the previous day and shown on yesterday's Week row (whose weekday comes from the same offset,
`Service.cpp:264-265`). The fix belongs upstream (`tm_gmtoff`, or `tm_isdst = -1`); an app-side
workaround should not be shipped.

**M2 — streak reads zero on an unbrushed morning: fixed, and in v0.3.6.** Commit `27fc683` ("streak: an
unbrushed today no longer reads zero") is an ancestor of tag `v0.3.6`. `Streak.cpp:182-186` now steps
back over an empty today, so the run ends only at the first *whole* day missed. Verified in
`.sim-out/streak-week/today_before.png`: today's two marks are hollow rings and the face reads
`2-day streak`, `Yesterday 21:40`; `streak_test` (66 assertions) passes. **Cost now:** none — except
the stale prose in D2 that still describes the old rule.

## Documentation drift (not app defects, same file paths)

- **D1 — stale counts and version.** `README.md:17` says manifest `0.3.4`; `app/app-manifest.json:9`
  says `0.3.6`. `README.md:18` says "66 simulator assertions" and `README.md:368` says command 2 prints
  `SIM TESTS OK (6 scripts, 66 assertions)` and command 3 prints "four lines"; the measured run is
  **8 scripts, 77 assertions** and `docs/screens/` now holds six PNGs. The host table
  (103/475/66/50/57 = 751) is exact.
- **D2 — the streak sentence is stale.** `README.md:300-302` ("The streak is literal: a day with no
  session yet makes it 0") and the comment at `Faces.cpp:87` ("The literal rule, unchanged") were
  written before `27fc683` and contradict the shipped behaviour.
- **D3 — design.md describes a build that no longer exists.** `docs/design.md:34-35` keeps a `Paused`
  `#C0C000` for "the current quadrant's arc only"; no such colour exists in the code (the paused arc
  stays cyan and the word `PAUSED` is the signal, `MainScreen.cpp:829-834`). `:42` says paused shows an
  `R1 resume` legend — the face prints only `PAUSED`. `:41` says the active pager dot differs in "size
  and brightness" — it differs in colour only (`MainScreen.cpp:378-379`, same `kPagerDotR`).
  `:54-56` says the countdown is drawn twice with a 4 px rim-colour bevel; it is one flat label now
  (`MainScreen.cpp:431-435`). `:63` agrees with `:34`. The doc's own status note (lines 3-6) covers
  only the state table, not the palette and layout notes.
- **D4 — the README documents F1's gap.** `README.md:78-80` gives SELECT a role on Timer and Menu and
  none on Today/Week, and `README.md:100-101` says those faces print no hint beyond the pager — true
  as drawn, and the exact reason F1 is invisible.

## Appendix A — measurements

**Geometry (check-circles.py, 37 frames).** All `OK`. Ring band 97.0–104.0 px (centre line 100, stroke
6 → 97..103, rounded caps/AA to 104). Text max radius 81.8 px (zone name / countdown block);
outermost ink 95.2 px (pager chevron at rows 31–37). Notes printed by the checker on Today and Week
are band spacing inside a face (Today 4/6 px between plate/heading/rows; Week 2 px pager-title and
7 px row pitch), not overlap.

**Hold ring progression (probe `hold_steps.txt`, amber px in the r95–104.5 band; idle baseline 47 px
is the timer face's own SELECT arc).**

| Script time (press R2 at 2000 ms) | amber px in band |
|---|---|
| 2200 ms | 47 (frame before the press arrived) |
| 2400 ms | 891 |
| 2500 ms | 2326 |
| 2600 ms | 2960 |
| 2700 ms | 3586 |

**Palette and contrast (colour census; the simulator renders the 2-bit codes of `00/40/80/C0` as
`00/55/AA/FF`).**

| Role | Source | Rendered RGB | Contrast on black |
|---|---|---|---|
| Countdown, row labels, tutorial headings | `Color::WHITE` `0xC0C0C0` | 255,255,255 | 21.00 |
| Secondary ink: zone name, hints, tutorial body | `kMist` `0x80C0C0` | 170,255,255 | 18.46 |
| Live ink: titles, finished ring, marks | `kInk` `0x00C0C0` | 0,255,255 | 16.75 |
| Done check, full-session streak | `kDone` `0x00C000` | 0,255,0 | 15.30 |
| Action arc, hold fill, tutorial action hint | `kAmber` `0xC08000` | 255,170,0 | 11.00 |
| Today state line, chevrons, hollow rings | `Color::GRAY` / `kOpen` `0x808080` | 170,170,170 | 9.04 |
| Ring track, ticks, dial rim (decoration) | `kDialEdge` `0x004040` | 0,85,85 | 2.43 |
| Dial plate (decoration) | `kDialNavy` `0x000040` | 0,0,85 | 1.13 |

Distinct RGBs per face frame: 6 (Menu) to 15 (Timer), the rest being anti-aliasing blends between
those roles. No gradients.

## Appendix B — probe scripts

Run inside the same environment as `tools/sim-test.sh` (`SDL_VIDEODRIVER=dummy TZ=UTC
UNA_SIM_NOW_EPOCH=1781555400 LD_PRELOAD=$PWD/.sim-out/time_pin.so`, seeded with
`app/Tests/Sim/seed-sessions.sh`, `tutorial.seen` written), against the binary `tools/sim-test.sh`
built. Frames kept for the report are in `docs/review/`.

`today_select.txt` — SELECT pressed on Today, idle:

```text
1000 screenshot boot
1500 click L2
2500 screenshot today_idle
2700 press R1
2800 release R1
3300 screenshot today_after_select
4700 screenshot today_after_select2
5100 click L1
5700 screenshot timer_running
6100 press R2
6200 release R2
6800 screenshot summary
7200 exit
```

Key log lines (`sim.log`): `face Today 'Not yet today' last=yesterday`, `backlight: held on at 60`,
`face Timer prep 3`, `face Timer q=0 'Upper left' 2:00`, `session: 0 s, 0 quadrants, ended early`,
`face Timer summary 'Ended early' 0:00 0/4`.

`running_off_timer.txt` — a running session seen from the other faces:

```text
1000 screenshot boot
1200 press R1
1300 release R1
7000 screenshot timer_running
7100 click L2
8100 screenshot today_running
8600 click L2
9600 screenshot week_running
10100 click L2
11100 screenshot menu_running
11600 press R2
11700 release R2
12300 screenshot summary
12600 exit
```

Key log lines: `face Timer q=0 'Upper left' 1:58`, then `face Today 'Not yet today' last=yesterday`,
`face Week mask=0x03c00000 wd=M`, `face Menu 'sessions.csv -> USB'` with no pager ink in any of the
three frames.

`hold_steps.txt` — the hold ring at five instants:

```text
1000 screenshot boot
2000 press R2
2200 screenshot h2200
2400 screenshot h2400
2500 screenshot h2500
2600 screenshot h2600
2700 screenshot h2700
2900 release R2
4000 exit
```
