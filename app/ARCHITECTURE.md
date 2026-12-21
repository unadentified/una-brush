# How this app is put together

Two processes and a fixed set of messages between them. The service owns the timer, the
session list and the export; the GUI owns the four faces; neither can reach into the other.
This note is the map. The behaviour the wearer sees is in [`../README.md`](../README.md)
and the screen it has to fit on is in [`../DEVICE.md`](../DEVICE.md).

## The two processes

```text
Service  (Libs/Sources)          the timer, the session list, the CSV export
      ▲                    │
      │  Messages.hpp      │  fixed-size structs, ids 0x01..0x04 and 0x10
      ▼                    ▲
Brush     (Apps/Brush)            the four faces, one screen object, four buttons
```

The split is the SDK's, not ours: an app ships a service process and one or more GUI
processes, and they exchange `SDK::MessageBase` structs through the SDK's message core.
Every field is a fixed-width integer or a fixed array, because the transport copies bytes,
not objects: no pointers, no `std::string`, no `std::vector` in a message. The structs are
packed to 4 bytes and each one is asserted at 216 bytes or less, the size the kernel's
message pool allows.

Message ids live in `Libs/Header/Messages.hpp`:

| Id | Name | Direction | Meaning |
|---|---|---|---|
| `0x00000001` | `REQUEST_STATE` | GUI to service | send the current snapshot |
| `0x00000002` | `TAP` | GUI to service | start, pause, resume, or clear a finished session; sent only from the Timer face |
| `0x00000003` | `LONG_PRESS` | GUI to service | end the session early |
| `0x00000004` | `EXPORT_CSV` | GUI to service | write `sessions.csv` and report back |
| `0x00000010` | `STATE` | service to GUI | the snapshot every face draws |

The ids are unique and append-only. Two messages that share an id make one press do two
things depending on which handler reads it first.

**The GUI has no clock.** `State` carries every figure a face prints: elapsed and remaining
milliseconds, the quadrant, the streak, the week mask, the last session's local hour and
minute, the export result, the weekday of today, and the get-ready count still to run. The
screen never asks the time and never subtracts, so a slow or corrected watch clock cannot
make two figures on the same face disagree.

## The layers

`Libs/` is the portable core: no LVGL, no SDK GUI, no screen. It builds and runs on the
host, which is what makes the engine testable: 766 assertions without a watch.

| File | What it owns |
|---|---|
| `BrushTimer.hpp` / `.cpp` | the 120-second state machine, the four 30-second quadrants, pause and early end |
| `Session.hpp` / `.cpp` | one session record, the JSONL format, the 400-record rolling store |
| `Streak.hpp` / `.cpp` | local civil days from an injected offset, the dense 14-day grid, the streak |
| `Faces.hpp` / `.cpp` | the Today and Week figures, built in one pass over the session list |
| `Csv.hpp` / `.cpp` | the CSV header, row order and quoting, and the streaming writer |
| `Messages.hpp` | the message ids and the `State` struct |
| `Service.hpp` / `.cpp` | the loop: message in, work, snapshot out; storage, clock and haptics |
| `SessionFileDevice.hpp` / `.cpp` | the store's seam over `SDK::Interface::IFileSystem` |
| `CsvFileDevice.hpp` / `.cpp` | the export's sink over the same file system |

`Apps/Brush/gui/` is the shell. `MainScreen` holds every widget for all four faces and
shows the one the model names; nothing is created or destroyed on a face change.
`Model` holds the last snapshot, the face in view and the button map. The generated font
faces live in `assets/fonts/`. `GuiApp.cpp` is the LVGL entry point and constructs both
objects in static storage.

The first-run pages are a third state of the screen, not a fifth face: `Model` keeps the
page number (0, 1, or "off") and `MainScreen::redraw()` draws the pages *instead of* every
face when the snapshot carries `FLAG_SHOW_TUTORIAL`. The flag exists while the service
cannot find `tutorial.seen` in its own folder; `SELECT` walks the pages, the last one sends
`TUTORIAL_DONE`, and the service writes the marker so the flag never comes back. Keeping
the pages out of the face ring is what stops the pager offering faces a stranger has not
been told about yet.

`Apps/Brush-CMake/` is the arm build: the service links `Libs` and the SDK; the GUI
links its own sources and the SDK but no `Libs` objects. That is why the four quadrant names
are duplicated in `MainScreen.cpp`: calling `brush::BrushTimer::quadrantName()` from the GUI
would fail the arm link while passing in the simulator, which links `Libs` into the same
binary. `BrushTimer.hpp` stays the source of truth for the wording.

## The two minutes

`BrushTimer` takes `nowMs` on every call and never reads a time source, so the host tests
inject every instant and no test sleeps.

| State | Value | Entered by | Left by |
|---|---|---|---|
| `Idle` | 0 | `reset()`, or the first snapshot | `start()` goes to `Prep` |
| `Running` | 1 | `tick()` once the get-ready count has elapsed | `pause()` or the end of the two minutes |
| `Paused` | 2 | `pause()` from `Running` or `Prep` | `resume()` goes to `Running` |
| `Done` | 3 | 120 seconds of brushing, or `endEarly()` | `reset()` from the next press |
| `Prep` | 4 | `start()` | `tick()` goes to `Running` |

`Prep` is 4 rather than a value inserted after `Idle` so `Running`, `Paused` and `Done` keep
the numbers the message contract and the simulator scripts already use. The constants are
30,000 ms a quadrant, 120,000 ms a session and 3,000 ms of get-ready count.

Pausing during the count goes straight to `Paused` and abandons the rest of the count: the
wearer has already stopped, and replaying three seconds on resume would be a wait they did
not ask for. `endEarly()` from `Idle` or `Done` is a no-op. `remainingMs()` is 0 whenever the
state is `Done`; after an early end the truth is in `elapsedMs()`. `quadrantIndex()` is
computed from elapsed time alone, and `quadrantsDone()` is `min(4, elapsed / 30000)`.

The service drives the machine from a monotonic millisecond clock and ticks it every
250 ms. It pushes a snapshot while the timer is `Running` or `Paused`, and once on every
other transition, so an idle or finished face stays quiet. It also owns the outputs:

- one short vibration when the quadrant index changes, never twice for the same quadrant;
- a three-note end beep and a longer `ALERT_750MS_100` vibration, once per session;
- the backlight held at 60 per cent while a session runs, handed back to the kernel's
  five-second idle timeout when it pauses or ends.

A session ended during the get-ready count has 0 ms elapsed, and a session ended inside its
first second has 0 seconds elapsed: neither is written, because with nothing brushed the row
would still tick today's half-day and extend the streak. `Faces` and `Streak` also skip any
zero-second record already in the store, so an older build's line changes no figure.

## The record and the export

A finished session is one JSON object per line in `sessions.jsonl`, oldest first:

```json
{"startedAt":1781555400,"elapsedSec":120,"quadrantsDone":4,"endedEarly":false}
```

`SessionStore::append` reads the file, parses the lines it can, appends the new record,
keeps the newest 400 and rewrites the file. A line cut short by a power loss is skipped on
the next read and the surviving lines still count. A read that fails is not treated as an
empty file: the append refuses rather than drop the history.

The Menu face's export is separate from the store. `writeCsv` streams the header and one
row per session, newest first, to `CsvFileDevice`, which writes
`../SharedData/sessions.csv`. The header is
`date,started_at,seconds,quadrants,ended_early`; the date is the local day, the start is
UTC epoch seconds, and the early flag is `1` or `0`. `SharedData` is the one writable path
outside the app's root and it is visible over USB, which is what the face's `-> USB`
promises. A failed export is discarded rather than left half written, and the result is
latched in `State` until the next export.

## The faces

The GUI has four: `Timer`, `Today`, `Week` and `Menu`, in that order, with `Count` as the
wrap modulus. `L1` and `L2` walk them and the session keeps running while another face is on
the glass, because the timer lives in the service. `SELECT` reaches the service as `TAP` only
from Timer and as `EXPORT_CSV` only from Menu; Today and Week have no `SELECT` action of
their own, though a running session can still be ended with `BACK` from any face.

- **Timer** draws the quadrant name, the `M:SS` countdown in the 72 px face, a ring of four
  90-degree segments at radius 100, the amber action arc at radius 105 centred on the
  `SELECT` bearing, and the zone banner for 1.5 s after a change. The action arc is hidden
  during `Prep`, when `SELECT` is inert, and the ring is hidden too because no brush time
  has been measured yet. It prints no button words: the case is already labelled, and the
  dial says what the session is doing instead.
- **Today** draws Morning and Evening with a check or a hollow ring, the streak, and one
  state line: `Last brush HH:MM`, `Yesterday HH:MM` or `No brushes yet`.
- **Week** draws the last seven days, today last, two marks a day. A filled dot is brushed,
  a ring missed, a dash still to come.
- **Menu** draws the export row, its destination or the last export's row count, and the
  `SELECT exports` hint. Entering the face writes nothing; `SELECT` is the action.

Every text block is placed by the circle's arithmetic. At a band `y` from the centre its
width must be at most `2*sqrt(108^2 - y^2)`, and no glyph may reach the ring, so
`2*sqrt(96^2 - y^2)` binds first. `MainScreen.cpp` states the band, both bounds and the
measured width of the widest string beside each block; `app/Tests/Sim/check-circles.py`
re-measures the rendered PNGs against the same two bounds.

Status is never colour alone: a check, a ring and a dash are three shapes, so the faces
survive a 64-colour panel, a sleeve and a colour-blind wearer. The pager is hidden while a
session is in `Prep`, `Running` or `Paused`.

## Tests

| Layer | Command | What it proves |
|---|---|---|
| Portable core | `bash tools/test-all.sh` | timer, sessions, days, CSV and faces: 766 assertions |
| Simulator | `bash tools/sim-test.sh` | eight scripted sessions, 77 assertions, screenshots refreshed |
| Geometry | `python3 app/Tests/Sim/check-circles.py docs/screens/*.png` | every text band inside radius 96, no ink beyond 108 |
| Watch package | `UNA_SDK=... bash tools/build-all.sh` | the arm service and GUI link, and a `.uapp` is produced |

The host suite is five executables, one per area, each linking only the sources it needs.
The simulator builds the real service and GUI against the SDK's mock kernel and checks the
run's exit code, at least one non-empty PNG, and every `# expect:` line in `sim.log`. CI
runs the host suite, the arm build and the simulator from
[`../.github/workflows/release.yml`](../.github/workflows/release.yml).

## Adding a face

1. Add the value to `Model::Face` before `Count`, so the wrap arithmetic includes it.
2. Add its widgets to `MainScreen`, build them once in the constructor and hide or show
   them in a `show<Face>` method.
3. Draw it in `redraw()` from the model's snapshot. If it needs a figure the snapshot does
   not carry, add a field to `State` and fill it in `Service::pushState`.
4. Give the face a `# expect:` line in a simulator script, and take its screenshot with
   `screenshot <name>` so `tools/sim-test.sh` refreshes `docs/screens/<name>.png`.

A face that writes a file or reads storage does not belong in the GUI: the service owns
both, and the GUI's only input is the snapshot.

## What is deliberately not here

No network code, no brush sensing, no alarm or wake-up scheduling, no touch, no settings
for anything the user cannot change, and no dynamic allocation on the face path. It times
the brush; it does not measure it. Each of those was considered and left out, not
forgotten.

## See also

- [README.md](../README.md): what the app is, its screens and how it is built
- [DEVICE.md](../DEVICE.md): the screen and input the UI is designed against
- [CONTRIBUTING.md](../CONTRIBUTING.md): build, test and review rules
- [docs/design.md](../docs/design.md): the palette and the states the ring carries
