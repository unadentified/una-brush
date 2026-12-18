# UX review, December 2026

What this is: an inspection of the app as it ships (v0.3.4) against the practice used to
evaluate smartwatch interfaces, run by one evaluator over the simulator's real frames. It is
honest about what that method can and cannot see.

## Method

- **Heuristics.** The 11-item set validated for smartwatches by combining Nielsen's ten with
  Motti and Caine's wearable heuristics ([Future Internet 16(6):204, 2024](https://www.mdpi.com/1999-5903/16/6/204)):
  self-descriptiveness, consistency and standards, aesthetic and minimalist design, reduce
  short-term memory load, match between system and real world, error tolerance, privacy, ease of
  use, flexibility and efficiency, features, overall satisfaction. Severity is Nielsen's 0 to 4
  (0 not a problem, 1 cosmetic, 2 minor, 3 major, 4 catastrophic).
- **Cognitive walkthrough** of the five things a wearer actually does: start, pause and resume,
  end early, read the day, export. Each step was walked against the code that owns it and the
  frame that shows it, counting presses and asking the two walkthrough questions: does the
  wearer know what to do, and will they see that it worked.
- **Glance test.** Smartwatch interactions are overwhelmingly under five seconds
  ([Glanceable Visualization, InfoVis 2018](https://www.microsoft.com/en-us/research/wp-content/uploads/2018/08/GlanceableVis-InfoVis2018.pdf))
  and the platform's own guidance is one or two tasks, finished in seconds
  ([Wear principles](https://developer.android.com/design/ui/wear/guides/get-started/design-for-wearables/principles)).
  Each state was rendered at 1:1 and at two thirds, roughly the angular size it has at 30 cm and
  at 45 cm, and read for what it says before anything else.
- **Not done: a usability test with people.** SUS needs around 20 participants to mean anything
  and there were none here, so this document contains no SUS score, and any claim about
  preference is marked as a judgement, not a measurement.

Evidence used: every frame in `.sim-out/` from `tools/sim-test.sh`, the geometry check
`app/Tests/Sim/check-circles.py`, and the code paths named in each finding.

## What the app gets right

- The Timer family is legible in one glance. On every state the eye lands on the countdown, and
  the state arrives with it: `Ready 3`, `PAUSE` while running, `PAUSED` and `RESUME`, `Done` and
  a green check, `Ended early` without one.
- The action word carries the verb of the moment, in the amber arc, next to the button that
  does it. Nothing else on the glass is amber.
- Status never depends on colour alone: the check, the hollow ring and the dash are three
  shapes, so a miss, a brush and a session still to come are separable in monochrome.
- The numbers that matter survive the small size: at two thirds, `1:55`, `Upper left` and
  `PAUSE` are still readable. Only the Week marks collapse (finding 4).

## Findings

| # | Severity | Finding | Evidence |
|---|---|---|---|
| 1 | 3 major | **SELECT on Today or Week starts a brushing session.** Neither face shows any action, so the press looks inert; it is not. The timer starts with the three-second count, holds the backlight, and if the wearer walks away it ends as a recorded session. | `Model.cpp:204-220` routes R1 to `tap()` on every face but Menu; `Service.cpp:345` starts on `Idle`. No hint is drawn on those faces. |
| 2 | 3 major | **The get-ready count advertises `START`, and START does nothing.** *(Addressed after this review: the Timer face prints no action verb at all, so nothing can advertise an inert press; `Prep` says `Ready` and counts.)* For three seconds the face shows an amber verb that is inert, and the only thing that responds is BACK, which cancels with the end-of-session buzz. | `MainScreen.cpp:745` picks the verb without a Prep case; `Service.cpp:343-378` has no `Prep` branch; `Model.cpp:225-237` maps BACK to "end early" in Prep too. |
| 3 | 2 minor | **A running session is invisible on any face but Timer.** Wander to Week mid-brush and nothing says the clock is counting; the pager is hidden, but no substitute appears. | `MainScreen.cpp` hides the pager while running and draws no running mark on Today, Week or Menu. |
| 4 | 2 minor | **Week's marks have no legend, and the dash reads as a separator.** Filled dot = brushed, hollow ring = missed, dash = still to come; the watch says none of it, and at two thirds the dash is a hairline. | `MainScreen.cpp:918-927`; README is the only place the legend exists. |
| 5 | 2 minor | **Back acts differently by face, and ending early has no undo.** *(Addressed after this review: the first-run pages now print `BACK ends a session` and `Hold BACK to leave`, and the simulator asserts the pages, the marker and the page-to-timer walk.)* On Timer a short BACK ends the session and records it as ended early; on Today, Week and Menu it does nothing; leaving the app is a 600 ms hold that no screen mentions. | `Model.cpp:222-263`; `kLongPressMs` 600 in `Model.cpp:29`. |
| 6 | 2 minor | **Pausing releases the backlight.** The glass dims five seconds after a pause, so the wearer at the sink reads a dark screen; whether the next press wakes without resuming is platform behaviour and was not verified. | `Service.cpp:362` and `377` call `holdBacklight(false)`. |
| 7 | 1 cosmetic | **`CLEAR` reads as "delete".** *(Addressed after this review: the word is gone with the rest of the action verb - the amber arc marks `SELECT` by position and the dial says `Done`.)* The session is already written; the word asks for a destructive act when it means "clear the summary and go back to 2:00". | `MainScreen.cpp:745`; `Service.cpp:372` resets only. |
| 8 | 1 cosmetic | **The Menu's `4 sessions -> USB` is a stale count, not a confirmation.** It is the row count of the last export, it survives new sessions, and it never says whether the file on the USB is current. | `Service.cpp` keeps `mExportState`/`mExportRows` after the write; `MainScreen.cpp` draws them. |
| 9 | 1 cosmetic | **The streak line on Today is styled like a control.** Cyan, the same weight as tappable things, above a face where SELECT does something surprising (finding 1). | `MainScreen.cpp` Today block. |
| 10 | 1 cosmetic | **The zone banner cannot be photographed by the harness, only logged.** It lives 1.5 s and the simulator's screenshots read a frame several seconds behind the script clock, so no run has ever captured it. This review added the banner to the Timer log line; the suite now asserts it, and the run that closed this document logged the banner on six consecutive frames at the quadrant change. | `# expect: face Timer q=1 'Upper right' 1:30 banner` in `full-session.txt`; six `banner` lines in `.sim-out/full-session/sim.log`. |

## Cost of each task, in presses

| Task | Presses | Notes |
|---|---|---|
| Start | 1 | plus a three-second count the wearer cannot skip |
| Pause / resume | 1 | |
| End early | 1 | no confirmation |
| Clear the summary | 1 | |
| Today | 1 | |
| Week | 2 | |
| Menu, then export | 3 + 1 | the file is written on SELECT |

## What to fix first

1. Findings 1 and 2 together: the faces should not lie about what a press does. Only Timer
   starts a session, and the count should either offer a skip or show no verb.
2. Finding 3: one running mark on the other faces, in the pager row that is already hidden.
3. Finding 4: a legend the watch itself carries, not one only the README knows.

Findings 5 to 9 are small and independent; finding 10 is closed by the assertion this review
added, and by a screenshot the harness cannot yet take.
