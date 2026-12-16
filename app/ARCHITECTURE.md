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
        └─ BrushLVGL    (LVGL 9) ── one stub screen ── the SDK's Draw helpers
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
app/Software/Libs/Header/{BrushTimer,Session,Streak,Csv,Messages,Service}.hpp
app/Software/Libs/Header/SessionFileDevice.hpp      the SDK-side storage adapter
app/Software/Libs/Sources/*.cpp                     the same, implemented
app/Software/Apps/LVGL-GUI/                         the GUI process (one stub screen)
app/Software/Apps/BrushLVGL-CMake/                  the .uapp build
app/Tests/Host/                                     the SDK-free host suites
```

## Placeholders, and what replaces them

- **`app/Resources/icon_60x60.png` and `icon_30x30.png`** are flat placeholders:
  a dark disc with one light band, no text, no product claim. The packer requires
  both to exist. The faces card replaces them.
- **The GUI screen** is a single centred label. The four faces, the ring, the
  haptic and the buzzer are the faces card; this card's job is that the process
  links and the service has somewhere to push a snapshot.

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
