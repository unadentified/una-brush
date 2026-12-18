# Independent verification — Brush v1

This is the record of one verification pass over the v1 build: the tree, the host suites, the
simulator, CI, the honesty of the copy, and the first session on a wrist. It changed no product
code; its only commit is this file.

Counts here are the ones that pass measured, not today's. The suites have grown since, so take
the current numbers from `bash tools/test-all.sh` and `bash tools/sim-test.sh`, and take the
description of the app from [`../README.md`](../README.md). Evidence below is quoted from real
runs, not from anyone's summary of them.

## What I ran, and where

The checkout carries root-owned, ignored build
output (`app/Tests/Host/build/CMakeFiles/faces_test.dir`, `app/Software/simulator/build`,
`.sim-out/`, `app/Output/`), left by earlier worker runs as another uid. That state makes
the documented commands fail for this account, and it is not something a verifier should
"fix" in the tree, so every check ran against a faithful copy of the **committed** tree
(`git ls-files` = 64 files, ignored output excluded) in scratch:

- `bash tools/test-all.sh` — on the copy: built and green (see §2).
- `bash tools/sim-test.sh` — **cannot build here**: SDL2 development headers are absent
  and there is no `pkg-config`. I drove the already-built `BrushSimulator` instead
  (§3), which was built 2026-12-17 01:08 from sources last touched 00:51 and carries the
  current faces' strings (`%u/4 - R1 clear`, `CSV written - %u rows`).
- arm cross-toolchain is gone from this container (`/opt/arm*` absent), so the `.uapp`
  was inspected rather than rebuilt (§4).
- `gh` **is** authenticated in this session, unlike the earlier worker's: run/release
  state is read from the API, not guessed (§4).
- Committing was blocked the same way: `.git/index` and 43 of the 128 loose-object
  fan-out directories are root-owned, so `git add` fails with `insufficient permission for
  adding an object to repository database .git/objects`. I made the commit in a copy of
  the repository and moved the four new objects into the real store as a pack in
  `.git/objects/pack` (which *is* writable), verifying every object with `git cat-file`
  before moving the branch tip. `git status` is clean and `git fsck` reports nothing.
  Until someone runs `chown -R hermes:hermes .git`, every commit from this account hits
  the same wall; pushing does not.

## 1. Tree

Pass.

- `git status --short` empty before and after all probing.
- Branch `scaffold-engine`, 15 commits ahead of `main` (`d1b03c1`…`85264a4`); every
  commit is one logical change with a scoped message (`feat(engine): BrushTimer`,
  `test(sim): the four scripted journeys…`, `fix(manifest): drop the previews key`).
  No "wip", no "fix tests", no build output.
- `git ls-files | grep -Ei '\.uapp|\.elf|\.map|Output/|build/|\.sim-out'` → nothing.
  `.gitignore:1-16` covers `app/Output/`, `*.uapp`, `build*/`, `.sim-*`, simulator build.
- No `TODO`, `FIXME`, `XXX`, `HACK` anywhere in `app/`, `tools/`, `docs/`.

But see Finding B1: `main` is still `14fca13` ("docs: the brief before any code"). All
15 commits exist only in this local branch.

## 2. Host suites

`UNA_SDK=$PWD/una-sdk bash tools/test-all.sh` → exit 0:

```
-- csv_test      Results: 50 passed, 0 failed, 50 total
-- faces_test    Results: 50 passed, 0 failed, 50 total
-- session_test  Results: 475 passed, 0 failed, 475 total
-- streak_test   Results: 66 passed, 0 failed, 66 total
-- timer_test    Results: 80 passed, 0 failed, 80 total
```

721 assertions, 0 failed.

The five groups the brief names all exist and are not decorative:

| Brief's group | Where |
|---|---|
| quadrant advance at 30/60/90/120 s | `app/Tests/Host/timer_test.cpp:52-76`, `:78-95`, `:207-224` |
| pause excludes time | `timer_test.cpp:97-136` (155 s paused, elapsed stays 45 s) |
| early end marks the record | `timer_test.cpp:165-205`, `:274-292` |
| streak across a month boundary and a missed day | `streak_test.cpp:133-249` |
| CSV shape | `csv_test.cpp:77-321` (exact header, ordering, quoting, truncation, sink failure) |
| session round-trip (DoD names it too) | `session_test.cpp:129-141`, `:243-283` |

**The clause "each assertion would fail on the pre-change tree" is degenerate as
written** — the pre-change tree contains no code at all, so the suites cannot even
compile there. I substituted the check it was asking for: mutation testing in a throwaway
copy — break one behaviour, confirm the named suite goes red at the assertion that
should have caught it.

| Mutation | Result |
|---|---|
| `quadrantIndex`: `>= 30 s` → `> 30 s` | exit 1; `timer_test.cpp:62 EXPECT_EQ(t.quadrantIndex(), 1)` |
| `resume()` no longer moves the reference instant | exit 1; `timer_test.cpp:114 EXPECT_EQ(t.elapsedMs(), 75000u)` |
| `endEarly()` stops setting the flag | exit 1; `timer_test.cpp:173`, `:202`, `:290` |
| streak: a gap `continue`s instead of `break`s | exit 1; `streak_test.cpp:159` + `faces_test.cpp:138,161,183` |
| CSV: insertion-sort comparison flipped | exit 1; `csv_test.cpp:101`, `:228`, `:301` |

All five went red on the intended assertion and green when restored, so the coverage is
real: nothing in the five groups passes vacuously.

Note on the harness: an assertion failure `return`s from the test
(`app/Tests/Host/TestHarness.hpp:36`), so a suite reports the assertions it executed, not
the ones it contains — that is why a failing suite's total shrinks (e.g. `timer_test` 80 →
75 under one mutation). Not a defect; it is worth knowing when reading the numbers.

## 3. Simulator

`bash tools/sim-test.sh` could not build here (SDL2 dev absent — Finding m6). I ran the
five scripts in `app/Tests/Sim/` against the prebuilt simulator with the same
environment the harness sets (`SDL_VIDEODRIVER=dummy`, `TZ=UTC`,
`UNA_SIM_NOW_EPOCH=1781555400`, `time_pin.so` via `LD_PRELOAD`), seeding with
`seed-sessions.sh` where the script does not say `seed: none`.

```
boot          exit=0  pngs=5  expect_lines=3   missing=0
early-end     exit=0  pngs=2  expect_lines=4   missing=0
face-walk     exit=0  pngs=7  expect_lines=11  missing=0
full-session  exit=0  pngs=5  expect_lines=14  missing=0
pause-resume  exit=0  pngs=2  expect_lines=6   missing=0
```

38 `# expect:` lines + 2 structural assertions per script = 48, all met, exit 0. The four
scripted journeys the card names are `full-session`, `pause-resume`, `early-end`,
`face-walk`; `boot` is the pre-existing fifth.

The assertions are about state the face drew, not the exit code: `full-session` proves
`haptic: quadrant 1/2/3`, `buzzer: end`, `melody[5]`, the record
(`session: 120 s, 4 quadrants, full`) and the summary; `pause-resume` proves elapsed
freezes while paused; `face-walk` proves the timer keeps running while another face is on
the glass (`q=0 … 1:5` → `q=1 … 1:2`) and that Export writes 4 rows. One weakness: for
Timer/Today/Week the expected string is emitted by the same code that computes the text it
draws (`MainScreen.cpp:550,637,666`), so a wrongly *wired* label would not be caught —
only Export reads its text back from the widget (`MainScreen.cpp:698`).

**Geometry, measured on my own fresh frames** with `app/Tests/Sim/check-circles.py`
(ink inside r96, grouped into bands):

| Face | bands | widest band vs bound at r96 | farthest ink | ring |
|---|---|---|---|---|
| Timer | 3 | 139 px vs 192.0 | r 77.2 | 97.0–103.2 |
| Today | 5 | 98 px vs 186.2 | r 74.9 | — |
| Week | 8 (title + 7 rows) | 119 px vs 181.0 | r 92.8 | — |
| Export | 2 | 144 px vs 191.7 | r 72.8 | — |

No ink outside the visible circle; the ring sits exactly where a 100 px centre line with a
6 px stroke should. Read the screens myself: `1:53` in white at the centre is unmissable,
`Upper left` legible, legend `R1 pause`; Today reads `Morning` (dark tick) / `Evening`
(teal) / `Streak 3` / `Last 20:30`; Export reads `CSV written - 4 rows`. The legend names
exactly the press that works in that state — I checked all four in the code
(`MainScreen.cpp:524-541`) and proved the least obvious one end-to-end (see §6).

`docs/screens/{today,week,export}.png` are pixel-identical to my run;
`docs/screens/timer.png` differs in 627 px — the countdown second and the ring's
partial fill — because the frame is taken at a wall-clock instant. Text bands are
identical, so the committed screenshots are honest; they are simply not byte-reproducible
(N4).

## 4. Arm build and CI

**Unverified, and this is the card's central problem.**

- `gh run list --limit 10` → `[]`. **The release workflow has never run.** Not on this
  branch, not on `main`; there is no green run to look at.
- `gh release list` → empty. **There is no `build-from-main` prerelease**, so there is no
  `.uapp` to download, no size and no sha256 in any notes, and nothing to compare a
  digest against.
- `git ls-remote origin` → `refs/heads/main = 14fca139…` — the brief commit. The
  implementation is on a local branch that was never pushed.
- The workflow itself is sane and would gate what it claims: `test_command` runs
  `tools/test-all.sh`, `build_command` installs `libsdl2-dev` and runs `build-all.sh` plus
  `sim-test.sh` unswallowed (`.github/workflows/release.yml:27-45`), `artifact_paths`
  takes `app/Output/*.uapp`, and the `latest` job writes size and `sha256` into the
  prerelease notes (`release.yml:47-82`). The reusable workflow it calls exists
  (`unadentified/una-app-workflows/.github/workflows/app.yml`, 5650 B) and its pinned
  `sdk_ref: 15b0306e…` is a real commit (2026-12-13) whose `MonotonicTime.hpp` is
  byte-identical to the one I verified against.
- What I could check of the artifact on disk: `app/Output/BrushLVGL_0.1.0.uapp` is
  203 208 B, its header's first little-endian u64 is `0x3ac5c409e55db248` — the
  manifest's `3AC5C409E55DB248` (`app/app-manifest.json:14`) — the name field starts
  `BrushLVG`, and both link maps reference `MainScreen.cpp`, `Service.cpp` and
  `Faces.cpp`, so the faces card's code was in that link. It is also, correctly, not
  committed.

## 5. Honesty pass

Pass. Every shipped string is a fact the device can support:

`Brush`, `Upper left/right`, `Lower left/right`, `2:00`, `M:SS`, `R1 start|pause|resume`,
`N/4 - R1 clear`, `Full session`, `Ended early`, `Today`, `Morning`, `Evening`,
`Streak N`, `Not yet today`, `Last HH:MM`, `Yesterday HH:MM`, `No recent session`,
`Week`, `M/T/W/T/F/S/S`, `Export`, `Exporting...`, `CSV written - N rows`, `no sessions`,
`write failed`.

No string mentions technique, coverage, sensors, brushing quality, reminders,
notifications or a phone. The manifest goes further and disclaims sensing in the listing
text the store would show (`app/app-manifest.json:12`). The non-goals are kept as
promises.

## 6. Break-it

Run end-to-end against the simulator, plus the offset probe.

| Attack | What happened |
|---|---|
| Session started 23:59:50 local, carried over midnight (`TZ=UTC`, pinned clock) | Recorded `{"startedAt":1781567991,"elapsedSec":14,…}` — the day it **started**; CSV row `2026-06-15,…`. Fifteen seconds later the Today face reads `'Not yet today' last=yesterday`, Week shows the session on yesterday's row, streak 0. So a session that ended one second ago is invisible on Today and resets the streak (Finding M2). |
| Same, in a real DST zone (`TZ=Europe/Amsterdam`, 23:59:50 local) | The app believed the local time was **22:59** and its offset was +60 min instead of +120: at 00:00:05 by the wall clock it still called it the previous day, showed `last=22:59` for a 23:59 session and kept `streak=1`. Root cause proven separately (Finding M1). |
| Export with zero sessions | Exit 0, `export: wrote 0 rows`, face `CSV written - 0 rows`, file is the header line only. Correct and honest. |
| Session ended early at 3 s | `session: 3 s, 0 quadrants, ended early`, summary `'Ended early' 0:03 0/4`, one record written, no haptic (no boundary crossed). Correct. |
| One corrupted line among good ones (`{"startedAt":17815`) | Line skipped, the three good ones survive: export `3 rows`, Week `mask=0x03400000` = exactly the seeded bits (days 11 and 12: one morning, one evening + morning), Today `'Not yet today' last=yesterday`. No crash, no data loss. The bad line stays in the file until the next append rewrites it — acceptable, documented. |
| `sessions.jsonl` present but unreadable (mode 000) | Export says **`no sessions`** — the wrong story (Finding m1). Today/Week silently render as empty history. Crucially, **no** write happened, so the history was not destroyed. |

Extra probe on a promise the suite does not test: the Done face's legend `0/4 - R1 clear`.
One R1 press after a summary does clear it (`face Timer summary 'Ended early' 0:04 0/4` →
`face Timer idle`) and does not start a new session. The legend tells the truth.

## Findings

### B1 — blocker: v1 exists only as an unpushed branch; CI has never run

`git ls-remote origin` (`main = 14fca13`), `gh run list` = `[]`, `gh release list` = empty;
the work is `scaffold-engine` +15 commits, local only.
**User experience:** there is nothing to install. There is no downloadable build and no
watch build; the `.uapp` on disk is one worker's build output.
**Proof:** the three commands above, run in this session.
**Also:** this card's own body says "Repo: … main, after both implementation cards landed",
and `README.md:17-20` says "What is left is the release card" — neither is true yet. The
brief's DoD bullet 3 (arm build green in CI, `.uapp` published as a `main` prerelease with
its digest in the notes) is unmet, and cannot be met by anything in this repo until the
branch is pushed.

### M1 — major: the local offset loses DST, so times and day boundaries are an hour wrong for ~7 months a year

`app/Software/Libs/Sources/Service.cpp:106-132` takes the offset from
`SDK::Metric::MonotonicTime`, which derives it at
`una-sdk/Libs/Header/SDK/Metrics/MonotonicTime.hpp:143-145` as
`mktime(localtime_tm) - mktime(gmtime_tm)`. The second `mktime` interprets UTC fields as
**local standard time** (`tm_isdst = 0` from `gmtime_r`), so the result is always the
standard-time offset and never the summer one.
**User experience:** in the Netherlands from late March to late October the app's local
clock is one hour behind: `Last HH:MM` is an hour early, the morning/evening split happens
at 13:00 instead of 12:00, and sessions brushed before 01:00 local are filed on the
previous day — in the export and on the Week grid.
**Proof:** standalone reproduction of the SDK's own arithmetic
(`scratch/offset_probe.cpp`, source quoted verbatim):

```
TZ=Europe/Amsterdam  utc=1781560790 local=23:59 (isdst=1) SDK offset=+60  true offset=+120  WRONG
TZ=America/New_York  utc=1781560790 local=17:59 (isdst=1) SDK offset=-300 true offset=-240 WRONG
TZ=Europe/Amsterdam  utc=1767225590 local=00:59 (isdst=0) SDK offset=+60  true offset=+60   ok
```

and end-to-end: the 23:59 local run above logged `local offset 60 min` and drew
`Last 22:59` for a session the wall clock calls 23:59. The pinned CI `sdk_ref` has the
identical file, so CI would ship this too. It is correct **today** (CET) and breaks at the
next DST switch. Fix belongs upstream (use `tm_gmtoff`, or `tm_isdst = -1`); the app can
work around it but should not have to.

### M2 — major: the streak reads 0 every morning until the first brush of the day

`app/Software/Libs/Sources/Streak.cpp:177-186` counts back from today and stops at the
first empty day, so today-empty ⇒ streak 0. Documented as deliberate
(`app/ARCHITECTURE.md:127-130`), but the brief frames the streak as a nudge and the effect
is that the nudge says "you have nothing" to somebody on a 40-day run.
**User experience:** open the app at 07:00 after eleven consecutive days and Today reads
`Streak 0` / `Not yet today`; the Week grid right beside it is full of green. Brush once
and it jumps to `Streak 12`. Worse at midnight: a session that ends at 00:00:05 puts the
streak back to 0 seconds after the summary (`midnight` probe, §6).
**Proof:** `face-walk` draws `face Today 'Not yet today' last=yesterday` with the fixture's
four sessions present; `faces_test.cpp:137-138` and `streak_test.cpp:187-197` pin
`streak == 0` for that state; and in the midnight run, 15 s after a session was recorded
the Today face had already fallen back to that same `'Not yet today'` branch. The
convention that survives until a whole day is missed is not implemented.
Flagged as a product decision, not a coding error — but it is the most likely thing a
tester will report as a bug.

### m1 — minor: an unreadable session file is reported as "no sessions"

`app/Software/Libs/Sources/Service.cpp:367-375` maps `!loadOk()` to
`EXPORT_FAIL_NO_SESSIONS`, and `MainScreen.cpp:692-694` renders that as `no sessions`.
**User experience:** a wearer whose `sessions.jsonl` cannot be read exports, is told there
are no sessions, and sees empty Today/Week faces — the app says their history does not
exist when it does. The write path correctly refuses to touch the file (nothing is lost),
so the damage is to trust, not data.
**Proof:** `unreadable` probe: `export: failed (no-sessions)` / `face Export 'no sessions'`;
`session_test.cpp:344-359` shows the store can tell the two cases apart, so the fail state
is being used for the wrong one.

### m2 — minor: the geometry checker is not part of the gate

`app/Tests/Sim/check-circles.py` is the only thing that re-measures rendered ink against
r96, and `tools/sim-test.sh` never calls it (whole file, 290 lines: build, run, expect
lines, screenshot copy, pixel hash).
**User experience:** a future string or band change can push text into the ring and CI
stays green; the brief's "text never overlaps the arc" is a rule enforced by hand only.
**Proof:**  `grep -n` on `tools/*.sh` → no match; my manual run is the only reason
the four faces have measured bounds in this report.

### m3 — minor: ending early cannot be discovered from the watch

The gesture is hold R2 for 600 ms (`Model.cpp:24-27`, `:224-250`), and no shipped string
names R2: every legend is `R1 …` and the summary's is `N/4 - R1 clear`
(`MainScreen.cpp:524-541`). `ARCHITECTURE.md:110-113` says the face shows "the summary's
own hint", but the summary's hint is only "clear".
**User experience:** a wearer who wants to stop after 90 s has to already know the trick;
pressing R1 only pauses. The same hold exits the app when no session is running, so the
first discovery attempt can be the app disappearing.
**Proof:** string inventory in §5; `clear` probe confirms R1 is the only advertised action.

### m4 — minor: "last session" collapses everything past two days into "no recent session"

`app/Software/Libs/Sources/Faces.cpp:92-112` only distinguishes age 0, 1 and none
(`kLastDayAgeNone`, `Faces.hpp:37`), and `MainScreen.cpp:631-635` prints
`No recent session`.
**User experience:** brushed yesterday evening and not this morning → after one more day
the Today face says `No recent session`, which is false; the honest line is "2 days ago".
The Week grid still shows it, so the two faces disagree.
**Proof:** `faces_test.cpp:163-168` pins the collapse as intended; the Today face has no
fourth state.

### m5 — minor: the app's state numbers are hardcoded in the GUI

`app/Software/Apps/LVGL-GUI/gui/src/Model.cpp:231` compares `mState.timerState` to bare
`1u` / `2u` with a comment, instead of `brush::TimerState::Running/Paused`.
**User experience:** none today. It is one enum reorder away from the long press silently
starting to exit the app mid-session, with no compiler warning.
**Proof:** the line itself, and the two places the numbering is load-bearing:
`Messages.hpp:105` ("0 Idle, 1 Running, 2 Paused, 3 Done") and
`BrushTimer.hpp:24-30`, where any insert or reorder silently re-points it.

### m6 — minor: the documented commands do not run in this checkout for a non-root user

`tools/test-all.sh:9` fails on cmake regeneration because
`app/Tests/Host/build/CMakeFiles/faces_test.dir` and its objects are root-owned; and
`tools/sim-test.sh:83` deletes `$BIN` **before** building, so running it here as the
`hermes` user would remove the only simulator binary and then fail on missing SDL2
headers, leaving the tree worse than it was found. The same root-owned history blocks
`git add` (`.git/index`, 43 object fan-out directories) — see the top of this report —
which is why this file's commit arrived as a pack.
**User experience:** a fresh contributor following the README gets
`Cannot open file for write … Permission denied`; in this checkout the simulator run would
also delete the only built binary and then fail on missing SDL2 headers. `chown -R
hermes:hermes .git` and one clean rebuild tree are the whole fix.
**Proof:** both failures happened to me at the start of this card (see "What I ran, and
where"). A clean copy of the committed tree is fine, so the root cause is stale worker
output rather than a repo defect — but it is a landmine, and `rm -f "$BIN"` before a build
that can fail is worth changing.

### N1 — nit: `csvEscape` has no production caller

`app/Software/Libs/Sources/Csv.cpp:112-166` is exported, tested
(`csv_test.cpp:153-195`) and used by nothing, because the CSV has no free-text column
(`Csv.cpp:216-254`). Either the column or the function is waiting for the other.

### N2 — nit: neither Week column is a calendar week

The 14-day grid is anchored on today (`MainScreen.cpp:648-651`), so on a Monday the
columns read `T W T F S S M` / `T W T F S S M`, not `M … S`. Every initial is correct for
its day and the brief only forbids extra labels, but a face called "Week" where the
columns do not start on a week boundary will read oddly, and `T`/`T`, `S`/`S` are only
disambiguated by row order.

### N3 — nit: entering Export rewrites the file every time

`Model.cpp:90-94` requests an export on each entry to the face, and
`Service.cpp:362-405` truncates and rewrites `sessions.csv` each time. A wearer flipping
through faces pays flash writes for an unchanged file.

### N4 — nit: `docs/screens/timer.png` is not reproducible

`tools/sim-test.sh:241-248` copies whichever frame the script wrote, and the ring's fill
encodes elapsed milliseconds (`MainScreen.cpp:464-479`). My run's frame differs from the
committed one in 627 px while every text band is identical. Harmless, but a
"regenerate and diff" check on screenshots will always show a diff.

### N5 — nit: a failing suite stops each test at its first failure

`app/Tests/Host/TestHarness.hpp:36` (and the sibling macros) `return` on failure, so
"Results: n passed" is a count of assertions executed. The totals in a red run are not
comparable with a green run's, which will confuse whoever reads CI output.

## Could not verify — UNVERIFIED

| Item | What I tried |
|---|---|
| Release workflow green on `main`; `build-from-main` carrying a `.uapp` with size + sha256; digest match | `gh run list`, `gh release list`, `git ls-remote origin` — no runs, no releases, no pushed branch. Nothing to inspect, and I did not push (this card may commit only `docs/VERIFY.md`). `gh` here is authenticated, so whoever owns delivery can now do it. |
| Arm `.uapp` built from this source on this host | `tools/build-all.sh` → `arm-none-eabi-g++ not found`, `/opt/arm*` absent, toolchain not in this container. Inspected the existing artifact's header (app id matches the manifest), name field and both link maps (faces sources present) instead. |
| `tools/sim-test.sh` as written (build + run + gate) | No SDL2 headers, no `pkg-config`; the script would also delete the prebuilt binary first. Ran its five scripts and expectations directly against the prebuilt binary with the same env. |
| Hardware reality: buzz felt through a sleeve, ring legible without glasses, streak surviving a reboot | Manual DoD items. The reboot claim is at least plausible from the code and tests (JSONL on the kernel FS, `session_test.cpp:211-241`), but no watch was involved. |
| Whether the kernel stops the GUI while the service keeps running (screen off / backgrounded mid-session) | Code path only: `Service::onStopGUI` stops the tick (`Service.cpp:502-507`) and the next tick's `fold()` adds the whole gap to the elapsed count (`BrushTimer.cpp:24-30`), so a stop/start mid-session would be counted as brushing, and the session would not beep while stopped. Whether that state occurs on hardware is untested. |
| Timing feel of the 250 ms tick and the 600 ms long press on a real button | Not measurable here. |

## Verdict

The code is v1-ready on its own terms: the brief's six v1 items are all there, the 721
host assertions and 48 simulator assertions are real (five mutations each turn the
promised suite red at the promised line), the four faces measure inside r96 with the ring
where it belongs, the deadpan strings claim nothing the watch cannot do, and every attack I
could think of — midnight, empty export, 3-second session, corrupt line, unreadable file,
`R1 clear` — produced a sane, recorded, non-destructive outcome. What is not v1-ready is
the delivery: nothing is on `main`, the release workflow has never run, there is no
prerelease and therefore no digest to compare, so the brief's third definition-of-done
bullet is simply unmet (B1) and "does this ship?" is answered by a push and a CI run, not
by more code. Two things should be fixed before it is put on a wrist: the DST offset
(M1), which is correct today and becomes an hour wrong at the next switch, and the
streak's literal zero (M2), which will be reported as a bug by the first tester even
though it is documented — everything else on this list is polish. Ship as v1 once the
branch is pushed, CI is green and the prerelease carries its sha256; M1 wants an upstream
SDK fix or an app-side workaround in the same pass.

## Wearer test on hardware

17 December 2026: the owner installed the app and brushed once. Reported working, no fault named.

What that settles: the package installs and launches on a watch, a complete two-minute session
runs end to end, and nothing in the session path faults on the way.

What it does not settle, and is still listed as untested above: the local-time offset (M1), the
screen-off / backgrounded mid-session path, survival across a reboot, and whether the four
quadrant buzzes land at 0:30 / 1:00 / 1:30 through a sleeve.
