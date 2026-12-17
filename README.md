# una-brush

A toothbrushing timer for UNA Watch: two minutes, four quadrants on the wrist, a buzz at
each turn, and a record of what was actually brushed. The phone stays out of the bathroom.

It times; it does not sense the brush. The watch gives apps no raw motion data and no alarm
scheduling, so technique detection and wake-up reminders are not features this app can
honestly offer — see the brief.

## Documents

- [`docs/BRIEF.md`](docs/BRIEF.md) — the research, the device's limits, the v1 scope and
  the definition of done

## Status

The app is complete for v1: the timer engine and its record, the four faces
(Timer with a four-quadrant ring, Today, Week, Export), the haptic at each
quadrant and the beep at the end, and the simulator runs that prove them. What
is left is the release card.

- `bash tools/test-all.sh` — the host suites (no SDK needed)
- `UNA_SDK=/path/to/una-sdk bash tools/build-all.sh` — the arm `.uapp`, written to
  `app/Output/`
- `bash tools/sim-test.sh` — builds the desktop simulator and runs the scripted
  sessions in `app/Tests/Sim/`; screenshots land in `docs/screens/`
