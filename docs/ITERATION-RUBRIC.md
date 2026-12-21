# Brush design-iteration rubric

The loop that turns Brush from "usable" into "really likable and well designed".
Modelled on the openGym UX iterations: an implementer changes a few things, a
separate-model judge scores the rendered screens against this rubric, and a gate
decides whether to accept, iterate again, or stop for a human.

## Loop

1. The `unawatch` worker gets an iteration card: read the previous judge receipt,
   pick **at most 3 changes**, implement them, run the simulator and tests, write
   `docs/iterations/NN-intent.md` (what changed and why), commit, complete.
2. The gate runs **on the host** (`tools/iterate.py judge --iteration NN`): it
   measures every frame under `.sim-out/` and sends the frames + intent to the
   judge model. It writes `docs/iterations/NN-judge.json` and commits it.
3. `accept` ends the loop. `reject`/`unsure` promotes the next iteration card
   (if any). At iteration 4 or after two flat iterations the gate stops and
   flags a human.

The implementer and the judge are different model families by design
(implementer: `unawatch` / deepseek; judge: `gemini-3-flash-preview` via the
respan gateway).

## Criteria (1–5 each, 5 = excellent, 4 = shippable with no known issue)

| criterion | weight | what a 4 means |
|---|---|---|
| legibility | 0.20 | every label, number and glyph is inside the r=96 content circle and fits its slot; timer digits dominate; text contrast >= 4.5:1 target |
| states | 0.20 | each face states its real state honestly; no placeholder shown as data; a 0-second session is not a brush; a running session is visible wherever it matters; README/docs match behaviour |
| flow | 0.20 | every task reachable in a few presses; the screen says what the buttons do; SELECT on a face does only what that face shows; no dead end or unreachable state |
| consistency | 0.15 | one design language across faces: palette roles, 4-level depth, type scale, pager, ring semantics, spacing, corners |
| likability | 0.25 | the app a wearer keeps: calm, warm, encouraging without being cute; empty, first-run, done and error states feel good and point to the next step; balanced, rewarding progress and streak feedback, personality in copy, no clutter or stale detail |

## Gates (machine copy in `tools/iterate.py` — change both together)

- accept: every criterion >= 4, weighted >= 4.2, confidence >= 0.8, judge not `reject`, hard checks pass
- reject: judge says reject, or any criterion <= 3
- unsure: between reject and accept
- stop_max: iteration >= 4
- stop_plateau: no weighted gain >= 0.20 for two iterations in a row
- hard check (measurement, fails -> automatic reject): frames are 240x240; colours
  only the 4 hardware levels per channel; no ink beyond the visible glass Ø216
  (r=108); contrast floor as in `tools/designcheck.py`

## Brush geometry contract

- visible round glass: Ø216, radius 108 — anything beyond is under the bezel
- content circle: radius 96 — every label, digit and glyph must sit inside it
- ring band: radius 97–104, Brush's own chrome; it is the only thing allowed
  between r=96 and r=108
- 240x240 panel, 4 levels per channel, four physical buttons (L1 L2 R1 R2),
  short press and hold, no touch
- objective pixel checks: `tools/designcheck.py`; the reference ring layout is
  `app/Tests/Sim/check-circles.py`

## Artifacts per iteration

- `docs/iterations/NN-intent.md` — implementer's statement of change + why, plus
  the state each screenshot shows (so the judge knows what it is looking at)
- `docs/iterations/NN-judge.json` — receipt: decision, scores, weights, weighted,
  confidence, top_issues (<= 3), hard problems, per-frame measurements, usage
- receipts are committed by the gate; never edited by the implementer

## Rules for the implementer

- At most 3 changes per iteration; if the previous receipt lists top_issues they
  win over a longer wishlist from `docs/DESIGN-REVIEW.md`
- Re-render the simulator before finishing (`tools/docker-run.sh bash tools/sim-test.sh`)
  and run the host suites (`tools/docker-run.sh bash tools/test-all.sh`);
  never leave the tree red
- Screens that only exist via a test flag still need a frame if the intent names them
- Update `docs/design.md` / README when behaviour or copy changes; never leave a
  stale claim next to new behaviour
- Keep the tree clean, commit small, push only when asked
