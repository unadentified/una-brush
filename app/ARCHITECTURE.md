# Brush — architecture

## Processes

Two, like every app here, both started by the kernel:

- **`Service`** — owns the running timer and the session record. It drives the
  state machine from an SDK timer, decides when a session is over, and writes
  the one JSON line that records it.
- **`BrushLVGL` (GUI)** — draws and nothing else. It holds no durable state; it
  asks the service for a snapshot and renders it.

```
kernel ─┬─ Service      (timer state machine, session file) ── sessions.jsonl
        └─ BrushLVGL    (LVGL 9) ── four faces ── the SDK's Draw helpers
```

## Why the split matters here

Everything the wearer came for is a function of elapsed time, and everything the
app keeps is a function of one integer per session. That arithmetic lives in
`Software/Libs`, **deliberately SDK-free**, so it is unit-tested on the host in
milliseconds instead of being eyeballed on a simulator. The GUI's only job is to
render the service's snapshot: if a quadrant boundary or a streak count is
wrong, a host test says so before a watch ever draws it.

The seam is enforced by the headers themselves: `BrushTimer.hpp`, `Session.hpp`,
`Streak.hpp` and `Csv.hpp` include only the C++ standard library. Only
`SessionFileDevice` (the storage adapter) and `Service` (the process) include
`SDK/...`. `app/Tests/Host` compiles the engine sources on their own, with no
SDK and no toolchain, which is what keeps that true.

## State

| Fact | Where | Why |
|---|---|---|
| The running timer (state, elapsed ms, quadrant) | service, in memory | a session that is interrupted is not a session; nothing to persist mid-brush |
| Session start time | service, in memory until the session ends | the clock's origin for the record |
| One record per finished session | `sessions.jsonl`, service | the only thing that survives a reboot |
| Everything on screen | nowhere | derived from the service's snapshot on every draw |

`sessions.jsonl` is one JSON object per line, oldest first, capped at 400 lines
(`kSessionWindow`). Appending reads the file, adds the line and, when the file
would exceed 400, rewrites it keeping the newest 400. The store never reorders:
"newest" is file order, so a line cut short by a power loss is simply skipped on
the next read and the surviving lines still count.

## Layout

```
app/Software/Libs/Header/{BrushTimer,Session,Streak,Csv,Faces,Messages,Service}.hpp
app/Software/Libs/Header/SessionFileDevice.hpp      the SDK-side storage adapter
app/Software/Libs/Header/CsvFileDevice.hpp          the SDK-side CSV sink
app/Software/Libs/Sources/*.cpp                     the same, implemented
app/Software/Apps/LVGL-GUI/                         the GUI process: the four faces
app/Software/Apps/LVGL-GUI/assets/                  the generated font faces (committed .c)
app/Software/Apps/BrushLVGL-CMake/                  the .uapp build
app/Software/simulator/                             the same processes on the SDK's mock kernel
app/Tests/Host/                                     the SDK-free host suites
app/Tests/Sim/                                      the simulator scripts and their fixture
docs/screens/                                       the four faces, as the simulator drew them
tools/                                              test-all.sh, build-all.sh, sim-test.sh
```

## The faces

The GUI holds four of them and draws one at a time: `Timer` (quadrant name,
`M:SS` countdown, a four-quadrant ring at radius 100, one state legend),
`Today` (morning and evening ticks, streak, last session), `Week` (14 days, two
ticks each, weekday initials only) and `Export` (one line of CSV state). L1/L2
walk them; the timer keeps running while another face is on the glass, because
it lives in the service.

Every text block is placed by the circle's own arithmetic: at a band `y` from
the centre its width must be at most `2*sqrt(108^2 - y^2)`, and no glyph may
reach the ring, so `2*sqrt(96^2 - y^2)` binds first. `MainScreen.cpp` states the
band, both bounds and the measured width of the widest string beside each block;
`app/Tests/Sim/check-circles.py` re-measures the rendered PNGs and reports every
band's ink against the same two bounds.

Only Montserrat 14 is compiled into LVGL, so the app generates its own faces
(72 px digits for the countdown, 18 px and 14 px text) with the SDK's asset
generator - `assets/assets.json` is the input, the `.c` files it emits are
committed, and `lvgl-gui.cmake` globs them into the GUI target.

## The simulator

`app/Software/simulator` builds the real service and GUI against the SDK's mock
kernel and SDL2; `tools/sim-test.sh` builds it, runs every `app/Tests/Sim/*.txt`
against a fresh mock file system, and fails on a missing expected log line, a
missing screenshot or a non-zero exit - CI runs it and believes the exit code.
The clock is pinned through `app/Tests/Sim/time_pin.c` (an `LD_PRELOAD` of
`time(2)`): `MonotonicTime` takes its UTC origin from `time()` and its elapsed
count from the kernel's steady clock, so a run sees a fixed date and real
durations, and a suite that runs at 23:58 does not fail at midnight.

## Placeholders, and what remains

- **`app/Resources/icon_60x60.png` and `icon_30x30.png`** are still flat
  placeholders: a dark disc with one light band, no text, no product claim. The
  packer requires both to exist. They are the one thing the faces card did not
  replace; `docs/screens/` holds what the app actually draws.
- **`app-manifest.json` has no `previews` key.** The store schema has no such
  property (`Docs/app-config-json.md`), and an unknown key is an additional
  property that fails validation, so the screenshots live in `docs/screens/`
  rather than in the manifest.

## Decisions the faces card had to settle

- **The legend names one action, not three.** `R1 pause / R1 resume / hold R2
  end` on one line needs ~230 px; the foot of the glass offers ~150 px at the
  band that clears the ring. The face shows the one press that applies now
  (`R1 start`, `R1 pause`, `R1 resume`, then the summary's own hint).
- **The Export face folds the row count into its one line** (`CSV written - 4
  rows`): the card asks for one line of state, and the count is the useful half
  of "what was written".
- **The quadrant names are duplicated in the GUI.** The arm GUI target links the
  SDK and the GUI's own sources but no Libs objects, so calling
  `brush::BrushTimer::quadrantName()` from a screen would fail the arm link while
  passing on the host, where the simulator links Libs into the same binary.
  `BrushTimer.hpp` stays the source of truth for the wording.
- **The Today face always draws both ticks and the streak**; the empty state is
  the state line (`Not yet today`), not a replacement for the face, because an
  unlit tick and a streak of 0 are facts.
- **`weekdayToday` was added to the snapshot** (0 = Monday): the GUI has no
  clock, and the Week face's initials are a calendar fact the service owns.
- **The streak keeps its literal meaning** (`computeStreak`: a day with no
  session yet makes the streak 0). The friendlier convention - a streak survives
  until a whole day is missed - is NOT implemented; it would change the Today
  face's copy and is a product decision, not a bug fix.

## Decisions this card had to settle

The implementer brief pins the engine's API and semantics. Where it left a
detail open, this is what was chosen and why:

- **`endEarly()` from `Idle` or `Done` is a no-op.** "End early" is an action on
  a live session; making an idle timer `Done` would manufacture a zero-second
  record, and re-ending a finished session must not flip its flag.
- **`remainingMs()` is 0 whenever the state is `Done`**, as the brief's comment
  says literally. After an early end the truth is in `elapsedMs()` (105 s), not
  in a remaining count.
- **`quadrantIndex()` is computed from elapsed time alone** (`>= 30 s` → 1,
  `>= 60 s` → 2, `>= 90 s` → 3, else 0). A full session is `Done` at 120 s and
  therefore reports 3, which is what "and when Done" pins; an early end reports
  the quadrant actually reached rather than jumping to the last one.
- **`computeStreak()` gains a trailing optional `offsetMinutes` parameter**
  (`computeStreak(r, n, todayDay, days = 14, offsetMinutes = 0)`). The brief's
  signature has no way to turn a record's UTC `startedAt` into a local day, and
  the brief's own preamble says local dates come from an injected offset. The
  trailing position keeps every call form the brief specifies compiling and
  meaning the same thing.
- **`elapsedSec` is not range-checked when parsing**; only `quadrantsDone`
  outside 0..4 makes a line invalid, because that is the one rule the brief
  states. A line that does not parse is skipped, never fatal.
- **`formatCsv` sorts at most `kSessionWindow` records**, since the store never
  holds more; the writer's window is the product's window.
- **`SessionFileDevice` creates the directory part of `kSessionsPath` when there
  is one.** The pinned path `sessions.jsonl` has no directory, so on the device
  this is a no-op today; it is there so a later move into a subdirectory cannot
  silently fail to write.
