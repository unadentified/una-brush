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

The engine is built and tested on the host: the timer state machine, the session
record and its JSONL store, the streak arithmetic and the CSV writer. The four
faces, the simulator runs and the release are the cards after this one.

- `bash tools/test-all.sh` — the four host suites (no SDK needed)
- `UNA_SDK=/path/to/una-sdk bash tools/build-all.sh` — the arm `.uapp`, written to
  `app/Output/`
