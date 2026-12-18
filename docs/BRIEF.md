# Brief — Brush, a toothbrushing timer for UNA Watch

Written after the research pass, before any code. It states what the app is, what the
evidence supports, what the device forbids, and how the result will be judged.

> **Status: the design record.** This is the brief the app was built against, kept because the
> reasoning is still the reason for the shape of it. Where it and the code disagree, the code
> wins and [`../README.md`](../README.md) and [`../app/ARCHITECTURE.md`](../app/ARCHITECTURE.md)
> are the description; the fourth face, the export and the get-ready count all moved after this
> was written.

## Goal

A brushing timer that lives on the wrist: two minutes, four quadrants, a buzz when it is
time to move on, and a record that survives the session. The phone stays out of the
bathroom.

## What the evidence says

1. *Two minutes, twice a day* is the established target, and the app pattern that carries
   it is four 30-second quadrants. The clinical literature and every mainstream timer app
   use the same 4 × 30 s split ([VisualTimer][vt], [NCT07441148][ct]).
2. *Guidance beats a bare countdown.* Real-time feedback on where to brush raises effect
   size; connected-brush data showed a 25–30 % improvement when guidance was present versus
   a timer alone ([PMC11640869][p1]).
3. *Remote review by a clinician works* but it is out of scope: it needs a professional on
   the other end ([PMC11851029][p2]).
4. *Gamification decays.* Interest in points and rewards declines as the novelty fades, and
   none of the studies measured quality beyond six months ([PMC13703795][p3]). So the
   streak is a nudge, not the product: the timer and the honest record are the product.
5. *Apps match or beat face-to-face motivational interviewing in children* ([PMC13457799][p4]),
   and music-led brushing (Brush DJ) is the best-known example — but the watch has no audio
   playback, only a buzzer, so the music idea does not port.

## What the device decides

- Panel 240 × 240 circle, Ø216 visible, 64 colours, ASCII 0x20–0x7E, four buttons, no touch.
- **No app-level alarm API.** The app cannot wake itself, so "remind me at 22:00" is not a
  v1 feature; it needs kernel or phone support. Documented as a non-goal rather than
  promised.
- **No raw IMU to apps** — only activity recognition and heart rate. The app cannot sense
  the brush, the strokes or the quadrant. It times; it does not measure. The copy must not
  imply otherwise.

## Version 1

1. *Timer.* 120 s, four 30 s quadrants, named (upper left, upper right, lower left, lower
   right), a ring that fills per quadrant, a haptic pulse at each transition, a buzzer and
   a summary at the end.
2. *Control.* One press starts. One press pauses and resumes. A long press ends early and
   the summary says so. Paused time is not counted.
3. *Record.* Start time, elapsed seconds, quadrants completed, ended-early flag. One JSON
   line per session in `sessions.jsonl`, rolling window of 400 sessions.
4. *Streak.* Consecutive days with at least one session; a day with two is a full day.
   A 14-day grid, two ticks per day, so gaps are visible without a chart.
5. *Faces.* Timer, Today (streak + last session), Week (grid), Export (CSV/JSONL over USB).
6. *Export.* CSV with one row per session, written on demand; the bridge can grow later.

## Non-goals

Technique or coverage detection; wake-up reminders; music; a phone app; social sharing;
a children's mode. Each is either impossible on this device or valuable only with a second
piece of software that does not exist.

## Screens and geometry

Everything is drawn inside the Ø216 circle. A line of text at the widest band must fit
`2 × sqrt(r² − y²)` — at y = 60 px from centre that is 2 × sqrt(108² − 60²) ≈ 180 px.

- *Timer face:* quadrant name (upper half), remaining time as `M:SS` in the largest type
  that fits the circle centre, ring arc around the rim split into four 90° quadrants, and a
  one-line legend at the bottom (`R1 pause`). Text never overlaps the arc.
- *Today face:* the day's two ticks (morning, evening), the streak number, and the last
  session's time.
- *Week face:* 14 days as two columns of seven ticks — no labels beyond weekday initials.
- *Export face:* one line of state ("CSV written") and what was written.

## Definition of done

Automated, checked by the pipeline:

- Host tests: quadrant advance at 30/60/90/120 s; pause excludes time; early end marks the
  record; streak arithmetic across a month boundary and a missed day; session round-trip;
  CSV shape.
- Simulator: four scripted runs — a full 120 s session reaching the summary, a pause and
  resume, an early end, and a face walk — all asserting the rendered state, not the exit
  code alone.
- Arm build green in CI, `.uapp` published as a prerelease of `main`, with the artifact's
  digest in the release notes.

Manual, on hardware (inform, do not gate): a session at the sink where the buzz can be felt
through a sleeve; the ring legible without glasses; the streak surviving a reboot.

## Execution path

Hermes owns coordination, review and verification. Implementation runs through OpenCode on
the approved route, one card at a time, in this order: scaffold and engine → faces and
simulator → integration and verification.

[vt]: https://visualtimer.com/timers/teeth-brushing-timer
[ct]: https://clinicaltrials.gov/study/NCT07441148
[p1]: https://pmc.ncbi.nlm.nih.gov/articles/PMC11640869
[p2]: https://pmc.ncbi.nlm.nih.gov/articles/PMC11851029
[p3]: https://pmc.ncbi.nlm.nih.gov/articles/PMC13703795
[p4]: https://pmc.ncbi.nlm.nih.gov/articles/PMC13457799
