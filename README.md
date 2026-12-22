# Brush

[![Licence: MIT][licence-badge]](LICENSE)
[![Latest release][release-badge]](https://github.com/unadentified/una-brush/releases)
[![Release app workflow][workflow-badge]](https://github.com/unadentified/una-brush/actions/workflows/release.yml)

Brush is a two-minute toothbrushing timer for the UNA Watch. It counts four 30-second
quadrants, buzzes the wrist at each change, and keeps one line per session on the watch.
The phone stays out of the bathroom. It times the brush; it does not sense it, so it makes
no claim to detect technique or coverage.

| | |
|---|---|
| Session | 2 minutes: four quadrants of 30 seconds |
| Faces | four: Timer, Today, Week, Menu |
| Record | one JSON line per session, the newest 400 kept; CSV on demand |
| Manifest | version 0.3.7, app id `30D5235602AC2DAF`, kernel 1.4.0 or newer |
| Counts checked | 2026-12-21: 766 host assertions, 77 simulator assertions |

<details>
<summary>Contents</summary>

- [What it does](#what-it-does)
- [Screens](#screens)
- [Install](#install)
- [Requirements](#requirements)
- [Build from source](#build-from-source)
- [Tests](#tests)
- [How it works](#how-it-works)
- [Data sources](#data-sources)
- [Privacy](#privacy)
- [Repository layout](#repository-layout)
- [Verifying this document](#verifying-this-document)
- [Licence](#licence)
- [Contributing](#contributing)

</details>

## What it does

- **The two minutes, split four ways.** The timer names the quadrant being brushed and
  pulses the wrist when the next one starts. A three-second `Ready` count runs before the
  clock, so the press that starts a session is not also the instant brushing starts. The
  ring and the amber action arc stay hidden through that count: nothing is being measured
  yet, and `SELECT` does nothing until the clock starts.
- **Pause and resume.** On the Timer face, a press on `SELECT` pauses; the paused stretch
  is not counted, and the next press resumes.
- **An early end that stays honest.** A short press on `BACK` ends a session before the two
  minutes are up and the summary says `Ended early`, with no check mark.
- **A hold to leave that shows its count.** Holding `BACK` for 600 ms exits the app, and the
  ring fills clockwise as the hold runs: the arc is how much of the hold is done, the dim
  track how much is left. Let go early and the ring disappears without leaving.
- **A done summary.** The Timer face shows the elapsed time, the streak in the same words
  the Today face uses, and a green check only for a full two minutes.
- **Today and Week.** Today gives the morning and evening of the current day, the streak
  and the time of the last brush. Week gives the last seven days, two marks a day.
- **An export the wearer asks for.** On the Menu face, `SELECT` writes a CSV of the session
  list to the watch's shared data area, which is visible over USB.
- **No connection.** The app has no network code, no account and no companion app.

## Screens

| | |
|---|---|
| ![Timer face during a session: Upper left, the digits 1:55, the top-left ring segment partly filled, and the amber arc at two o'clock](docs/screens/timer.png) | ![Today face: a hollow ring beside Morning, a check beside Evening, 3-day streak, and Last brush 20:30](docs/screens/today.png) |
| **Timer**: the quadrant, the countdown and a four-segment ring; the amber action arc sits outside the ring, centred on the `SELECT` bearing. The pager is hidden while a session runs | **Today**: the two half-days as shapes, the streak, and the last brush on the watch's 24-hour clock |
| ![Week face: AM and PM columns over seven rows from Tuesday to Monday; Saturday and Sunday carry two filled dots, Monday a dash for the morning and a dot for the evening](docs/screens/week.png) | ![Menu face: Menu, Export sessions, sessions.csv -> USB, and SELECT exports](docs/screens/menu.png) |
| **Week**: the last seven days, today last; a filled dot is brushed, a ring missed, a dash still to come | **Menu**: export is an action on `SELECT`; after a write the destination line becomes `N sessions -> USB` |
| ![Timer face mid-hold on BACK: the amber exit arc over a dim track fills the ring from twelve o'clock clockwise, with 2:00 still in the dial](docs/screens/hold.png) | |
| **Exit hold**: while `BACK` is held, the ring fills from top clockwise; release before 600 ms clears it, completing the hold exits | |

### Buttons and hints

The case has four buttons and no touch: `L1` and `L2` on the left, `SELECT` and `BACK` on
the right. `L1` and `L2` walk the faces, wrapping from Menu back to Timer. The four dots
across the top say which face is in view, and the chevrons beside them say that the
left-hand buttons move between faces. The pager is hidden while the timer is counting down,
running or paused.

`SELECT` is `R1`. On the Timer face it starts, pauses, resumes and clears a finished
session. On Today and Week it does nothing: those faces show no action to press, and a
stray press on history must not start a session. On Menu it runs the export. `BACK` is
`R2`: a short press ends a session while it
is in the get-ready count or running or paused, and does nothing when there is no session.
A press held for 600 ms or more exits the app, with the ring filling for the length of the
hold so the wearer can see it complete.

### First start

The first time the app runs it opens on two pages instead of the timer: what the two
minutes are, and what the buttons do - `SELECT` starts a session on the Timer face, `BACK`
ends a session, a hold on `BACK` leaves the app, `L1`/`L2` change the face. `SELECT` walks
the pages and `BACK` skips them; neither
starts a session. The pages are written to `tutorial.seen` in the app's own folder the
moment they are finished, so they appear once and never again. They exist because the
gesture that leaves the app is a hold, and a hold is the one thing a stranger cannot guess.

![The first page of the tutorial: Brush, two minutes, four zones, a buzz at each change, and SELECT: next](docs/screens/tutorial.png)

The case is the label: it moulds `SELECT` and `BACK`, so the faces print no button words of
their own. The Timer face marks `SELECT` with the amber arc instead of naming it - the arc is
centred on the bearing the case moulds the word at, measured off the simulator's housing skin
at 59 degrees clockwise of twelve - and says what the session is doing in the dial: `Ready`,
`PAUSED`, `Done` or `Ended early`. The arc means "`SELECT` acts now", so it is hidden during
the `Ready` count, when `SELECT` is inert, and appears once the clock starts. Menu is the one
exception to the no-words rule, printing `SELECT exports`, because export has no other
affordance. Today and Week print no hint and carry no action arc; they are history faces,
`SELECT` does nothing there, and their pager is the whole instruction.

## Install

### From a release

Each [release](https://github.com/unadentified/una-brush/releases) attaches
`Brush_<version>.uapp`. The release notes give the file's size and SHA-256, so a
download can be checked before it is installed. The same release also carries
`Brush_<version>.zip`, the three-file archive the app portal takes (the `.uapp`, the
manifest and the icon), for anyone installing through the store rather than by hand.

Install the `.uapp` with the SDK's install tool, which needs Python 3.8 or newer and
pyserial:

```bash
pip install pyserial
python3 Utilities/Scripts/una_watch/una_watch.py install Brush_<version>.uapp
```

Run that from the root of an [SDK checkout](https://github.com/UNAWatch/una-sdk).
`Utilities/Scripts/una_watch/una_watch.py` is a script in the SDK, not a package to
install. It copies the app to the watch's USB drive, reads the copy back, and restarts the
watch so it finds the app.

The watch needs **Developer** switched on first, under Settings → Device. With Developer
on, anything plugged into the USB port can press buttons and read the screen, so switch it
off when the install is done and keep devices you do not trust off the port. With
Developer off the watch refuses the command and the tool exits with code 5. The SDK's
[watch automation guide](https://github.com/UNAWatch/una-sdk/blob/main/Docs/watch-automation.md)
documents the whole tool.

### Without the tool

The watch mounts as a USB drive and has an `Apps/` directory. Create a folder in it named
`Brush`, copy the `.uapp` in, eject the drive and power-cycle the watch. This route needs
no Python and no Developer mode.

### From this repository

Build the watch package as below, then install the `.uapp` left in `app/Output/` the same
way. A tag build takes its version from `git describe --tags`; a build with no tag falls
back to `appVersion` in [`app/app-manifest.json`](app/app-manifest.json).

## Requirements

- **git**, to clone this repository and the SDK.
- **CMake 3.21 or newer** for the simulator and the watch package:
  `app/Software/simulator/CMakeLists.txt` and
  `app/Software/Apps/Brush-CMake/CMakeLists.txt` both call
  `cmake_minimum_required(VERSION 3.21)`. The host suite asks for 3.10.
- **A C++17 compiler** (`g++` or `clang++`): the host suite and the simulator set
  `CMAKE_CXX_STANDARD 17` and `CMAKE_CXX_STANDARD_REQUIRED ON`.
- **SDL2** (`libsdl2-dev` or the equivalent) for the simulator's display. The `una-sim`
  container used by `tools/sim-test.sh` already carries it.
- **`arm-none-eabi-g++`** for the watch package. `tools/build-all.sh` takes it from
  `PATH`, or from an `/opt/arm-gnu-toolchain-*/bin` directory when it is not on `PATH`.
- **Python 3.8 or newer** for the install tool only; building and testing need no Python
  beyond the standard library of the scripts in `tools/`.

## Build from source

The app builds against the [UNA SDK](https://github.com/UNAWatch/una-sdk). The simulator
and the watch build stop with a fatal error when `UNA_SDK` is unset, so clone the SDK
beside this repository and initialise its LVGL submodule:

```bash
git clone --depth 1 https://github.com/UNAWatch/una-sdk.git
git -C una-sdk submodule update --init --depth 1 ThirdParty/lvgl
export UNA_SDK="$PWD/una-sdk"
```

### Host suite

The portable core, with no cross toolchain and no simulator:

```bash
cmake -S app/Tests/Host -B app/Tests/Host/build
cmake --build app/Tests/Host/build -j"$(nproc)"
for t in app/Tests/Host/build/*_test; do echo "== $t"; ./"$t"; done
```

`tools/test-all.sh` runs the same three steps and is what CI calls.

### Simulator

The real service and GUI, rendered against the SDK's mock kernel at 240 × 240 in an SDL2
window. `tools/sim-test.sh` builds it in `app/Software/simulator/build`, runs every script
in `app/Tests/Sim/*.txt` against a fresh mock file system, and refreshes the four
screenshots in [`docs/screens/`](docs/screens/):

```bash
bash tools/sim-test.sh
```

The build needs SDL2 development headers. Where they are absent, run the same script in
the `una-sim` container with this repository and the SDK mounted at the same paths.

### The watch package

```bash
UNA_SDK=/path/to/una-sdk bash tools/build-all.sh
```

The script configures `app/Software/Apps/Brush-CMake` in `build-arm`, builds the
service and GUI ELF files, and leaves the merged package in `app/Output/` with the two map
files beside it. It fails when the compiler or the `.uapp` is missing rather than reporting
a successful build without an artifact.

## Tests

Five host suites and eight simulator scripts. The host suites need no SDK; the simulator
needs SDL2 or the `una-sim` container.

```bash
# 1. the portable core: timer, sessions, days and streaks, CSV, faces
UNA_SDK=/path/to/una-sdk bash tools/test-all.sh

# 2. the same app on the SDK's mock kernel, driven by scripted sessions
bash tools/sim-test.sh

# 3. the geometry check over the rendered screenshots
python3 app/Tests/Sim/check-circles.py docs/screens/timer.png docs/screens/today.png \
    docs/screens/week.png docs/screens/menu.png
```

The host suites print one `Results:` line each:

| Suite | Assertions | What it covers |
|---|---|---|
| `timer_test` | 103 | the state machine, the quadrant boundaries, pause and early end |
| `session_test` | 475 | the JSONL parse, append and the 400-record window |
| `streak_test` | 71 | civil days, the 14-day grid, the streak and zero-second records |
| `csv_test` | 50 | the header, row order, quoting and a failed sink |
| `faces_test` | 67 | the Today and Week figures from one session list, zero-second records included |
| **total** | **766** | |

`tools/sim-test.sh` runs eight scripts: `boot`, `early-end`, `face-walk`, `first-run`,
`full-session`, `leave`, `pause-resume` and `streak-week`. It checks three things per
script: the run exits 0, it wrote at least one non-empty PNG, and every `# expect:` line
appears in `sim.log`. That is two harness checks plus the script's expect lines, 77
assertions in all. The clock is pinned to 2026-06-15 20:30 UTC so a run that crosses local
midnight cannot fail a day-dependent assertion.

## How it works

### Two processes, one snapshot

```text
Service  (Libs/Sources)          the timer, the session list, the CSV export
      ▲                    │
      │  Messages.hpp      │  fixed-size structs, ids 0x01..0x04 and 0x10
      ▼                    ▲
Brush     (Apps/Brush)            the four faces, one screen object, four buttons
```

The split is the SDK's: an app ships a service process and one or more GUI processes, and
they exchange `SDK::MessageBase` structs. The service owns the clock, the running timer and
the session file. The GUI has no clock and no file handle; it draws the last `State`
snapshot it was sent. `app/ARCHITECTURE.md` is the map of the layers and the message
protocol.

### The two minutes

`BrushTimer` is a pure state machine with no clock of its own. `Idle` goes to `Prep` on
`start`, `Prep` reaches `Running` after three seconds, `SELECT` moves between `Running` and
`Paused`, and the timer reaches `Done` at 120 seconds or on an early end. The service
drives it from the kernel's monotonic millisecond clock and sends a snapshot four times a
second while a session is running or paused.

The service also owns what the wrist feels and the glass shows: one short vibration at each
quadrant change, a three-note beep and a longer vibration at the end, and the backlight
held at 60 per cent while the timer runs.

### The record and the export

A finished session is one JSON object per line in `sessions.jsonl`, oldest first:

```json
{"startedAt":1781555400,"elapsedSec":120,"quadrantsDone":4,"endedEarly":false}
```

The store keeps the newest 400 lines. A line cut short by a power loss is skipped on the
next read and the surviving lines still count. A session ended during the get-ready count,
or ended inside its first second with 0 seconds elapsed, records nothing, because a
mis-press must not tick a day or extend a streak. The faces and the streak also ignore any
zero-second record an older build may have written, so such a line changes no figure even
if it is already in the store.

The Menu face's export writes the same list as CSV to
`../SharedData/sessions.csv`, with the header
`date,started_at,seconds,quadrants,ended_early`, one row per session, newest first. The
file is replaced on each successful export and removed if a write fails, so a half-written
file never looks complete.

### The faces

The Today and Week figures come from one pass over the session list, in `buildFacesView`.
The week mask is 28 bits over 14 days, two bits a day, morning and evening. Today reads the
last day of the same mask, which is what stops the two faces disagreeing about one instant.
Morning is a local hour below 12, evening the rest.

The Week face draws the last seven of those 14 days, today last. A day still to come has a
dash rather than a ring: today's unbrushed half-day has not been missed yet. The streak is
literal: a day with no session yet makes it 0, rather than carrying yesterday's run forward.

## Data sources

The app has no external data source. Everything it shows comes from the sessions the wearer
has brushed on that watch.

| Data | Where it lives | What it holds |
|---|---|---|
| Session list | `sessions.jsonl` in the app's own storage | up to 400 records: start time, elapsed seconds, quadrants done, early flag |
| Export | `../SharedData/sessions.csv` | the same records, local date and CSV columns, visible over USB |
| Streak and week grid | derived on the watch | a dense 14-day window ending today, and the consecutive-day count |

Local dates come from the kernel clock and its captured UTC offset, not from a timezone
database. The offset is clamped to ±14 hours; a clock that cannot be read falls back to
UTC.

## Privacy

The app has no network code and makes no request at run time. It has no account, no
analytics, no crash reporting and no identifiers. Its only writes are the session record:
`sessions.jsonl` as sessions finish, and `sessions.csv` when the wearer asks for an export.
Nothing is uploaded, and nothing about the wearer is recorded beyond the session's start
time, its length and how much of it was completed.

## Repository layout

| Path | What |
|---|---|
| `app/Software/Libs/` | the portable core: timer, sessions, days, CSV, faces, messages, service |
| `app/Software/Apps/Brush/` | the GUI process: one screen object and its four faces |
| `app/Software/Apps/Brush-CMake/` | the arm build and `.uapp` packaging |
| `app/Software/simulator/` | the same processes on the SDK's mock kernel, with SDL2 |
| `app/Tests/Host/` | the five SDK-free host suites |
| `app/Tests/Sim/` | the eight simulator scripts, the fixture and the clock shim |
| `app/Resources/` | the app icon, in SVG and two PNG sizes |
| `docs/screens/` | the four faces, the tutorial and the exit-hold frame as the simulator drew them |
| `docs/BRIEF.md` | the research and the v1 scope |
| `docs/design.md` | the look: palette, ring and the states it carries |
| `DEVICE.md` | the screen and input the UI is designed against |
| `app/ARCHITECTURE.md` | how the two processes and the message protocol fit together |
| `CONTRIBUTING.md` | build, test and review rules |

## Verifying this document

The counts above come from the repository, not from this file. These commands print what
to compare:

```bash
# 1. the five host suites and their total
UNA_SDK=/path/to/una-sdk bash tools/test-all.sh | awk '/^Results:/{s+=$2} END{print s " assertions"}'

# 2. the simulator scripts and their assertions
bash tools/sim-test.sh | tail -1

# 3. the four screenshots
file docs/screens/*.png

# 4. the five message ids
grep -n 'constexpr SDK::MessageType::Type' app/Software/Libs/Header/Messages.hpp

# 5. the four faces
grep -n 'enum class Face' -A 7 app/Software/Apps/Brush/gui/include/gui/Model.hpp
```

Command 1 prints `766 assertions`; the individual `Results:` lines are 103, 475, 71, 50
and 67. Command 2 prints `SIM TESTS OK (8 scripts, 77 assertions)`. Command 3 prints four
lines, each `PNG image data, 240 x 240`. Command 4 prints `REQUEST_STATE` at `0x00000001`,
`TAP` at `0x00000002`, `LONG_PRESS` at `0x00000003`, `EXPORT_CSV` at `0x00000004` and
`STATE` at `0x00000010`. Command 5 prints `Timer`, `Today`, `Week`, `Menu` and `Count`.

## Licence

MIT, see [`LICENSE`](LICENSE). That covers this repository's code; it grants no rights to
the UNA name or logos, which are trademarks of UNA Watch Ltd. The three generated faces are
rasterised from Poppins Medium, Copyright 2014-2017 Indian Type Foundry, under the SIL Open
Font License 1.1; the licence and the generation command are in
[`assets/fonts_src/README.md`](app/Software/Apps/Brush/assets/fonts_src/README.md).

## Contributing

Issues and pull requests are welcome. [`CONTRIBUTING.md`](CONTRIBUTING.md) has the build,
test and review rules; [`DEVICE.md`](DEVICE.md) has the measurements a screen change has to
respect. The faces are generated from `assets/assets.json` and the screenshots from the
simulator, so neither is edited by hand.

[licence-badge]: https://img.shields.io/badge/licence-MIT-green.svg
[release-badge]: https://img.shields.io/github/v/release/unadentified/una-brush.svg
[workflow-badge]: https://img.shields.io/github/actions/workflow/status/unadentified/una-brush/release.yml
