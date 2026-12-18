# Security policy

Brush is a two-minute toothbrushing timer: four 30-second quadrants, a buzz at each
boundary, and a record of finished sessions. The repository is public; this policy covers
the code, the build and release, and what GitHub enforces.

## Security model

**Run time.** `Service` owns the timer and the session store; The GUI process draws and holds no
durable state. The app opens no socket, includes no network client, asks for no radio and
declares `requiredHardware: []`. Its manifest says it does not sense the brush, and nothing
in the code reads a sensor. Its inputs are the wearer's button presses and its own
`sessions.jsonl`, parsed by a bounded reader that skips malformed lines.

**What it writes.** One file leaves the app: the session CSV at `../SharedData/sessions.csv`,
written when the wearer opens the Menu face and presses SELECT. Its header is
`date,started_at,seconds,quadrants,ended_early`: the local calendar date, the UTC epoch
second the session started, the elapsed seconds, the quadrants done (0 to 4) and a 0 or 1
early-end flag. The export truncates and rewrites the file; a failed write removes the partial
file, so a half-written CSV never looks finished. The record the app keeps for itself is
`sessions.jsonl` in its own directory: one JSON line per session with `startedAt`,
`elapsedSec`, `quadrantsDone` and `endedEarly`, at most 400 records. Neither file holds a
name, location, account, serial number or app id. The CSV is still personal: its dates and
times describe a routine, and `../SharedData` is exposed over USB mass storage, so anyone who
plugs the watch into a computer can read it.

**Physical access.** Developer mode on the watch is full control: apps, injected presses,
logs, and both files above. Turn it off after flashing, use a trusted cable and host, delete
the exported CSV after copying, and treat a lost watch as disclosure of the history; the app
has no lock of its own.

**Build time.** There is no fetched programme and no untrusted data feed. CI checks out the
UNA SDK at `15b0306e50d19e1fd97de60fb482c53af685c1cd`, LVGL at the revision that SDK commit
records, and the shared workflow at `781351a028817c01a1eb8a9a2b509b86bacca55d`; those, the
app's sources and the committed font C files are what compile. The Arm GNU toolchain 14.3.rel1
and apt packages are build tools, not data in the binary, but the toolchain has no checksum.

**Dependencies.** The product is C++ against the SDK and LVGL, with the C++ standard library;
no package manager, interpreter or downloaded library runs with it. The host suites need
CMake and a compiler, the simulator needs SDL2, and `.github/dependabot.yml` asks for weekly
updates to the pinned Actions.

**Releases.** `.github/workflows/release.yml` triggers on a `v*` tag, builds the tagged
commit (run 50248870997 built `604ed3b`, the commit `v0.3.4` names) and stores no long-lived
secret: the default permission is `contents: read`, with `contents: write` only in the
`release` and `latest` jobs for the job's `GITHUB_TOKEN`. The pinned build runs
`tools/test-all.sh` (five host suites) and `tools/sim-test.sh` (all six
`app/Tests/Sim/*.txt` scripts) before the release job downloads the artefact. The release
attaches the `.uapp` that gate built and records its size and SHA-256.

## Supported versions

The latest release only, currently v0.3.4, on kernel 1.4.0 or later (`minKernelVersion`).
Earlier releases are not patched; there is no supported branch or backport policy.

## Signed tags and commits

Both public keys are in the repository, so verification does not depend on GitHub's badge:

```bash
gpg --import .github/keys/hermes-signing.asc
gpg --import .github/keys/unadentified-signing.asc
git verify-commit HEAD
git verify-tag <tag>
```

The machine key `hermes <hermes@unadentified.art>` has fingerprint
`77A2 6124 857D C82F 3155 43B0 42B5 20C3 6B0A 35A0`. The owner's key
`unadentified <unadentified@users.noreply.github.com>` has fingerprint
`B378 883A 69E5 1AAD 9CA4 2259 CC34 1A1E 949F EBB6`. Both are registered on the account.

Commits made on this machine are signed with the hermes key from `45a810a` on; tags from the
first release after this policy are annotated and signed with it. Releases before v0.3.4
predate signed tags, and v0.3.4 itself was cut before the key was in use, so every tag up to
and including it verifies as `no signature found`. A signature says which key made a commit
or tag, and that a tag names that commit; it does not say anyone reviewed the change.

## What the repository enforces

- A ruleset on `main`: no deletion, no force push, linear history, every commit signed.
- A ruleset on `v*` tags: no deletion or update, so a published release tag cannot move.
- Secret scanning with push protection; Dependabot alerts and security updates, with
  `dependabot.yml` keeping the pinned actions current.
- Private vulnerability reporting through the advisory form below.
- Read-only workflow permissions by default; `contents: write` only in `release` and
  `latest`, with no personal access token or stored secret.
- Every action pinned by commit SHA, including `actions/download-artifact@634f93c` and the
  shared workflow at `...app.yml@781351a`; the SDK is at `15b0306e`.
- The release gate: host suites and the six simulator scripts run before the arm build, and
  the release job needs that build, so a failing test produces no release.

## Reporting a vulnerability

Report it privately through [GitHub Security Advisories][advisory] on this repository; do
not open a public issue for a suspected vulnerability.

[advisory]: https://github.com/unadentified/una-brush/security/advisories/new

Include the version or commit, the affected face, file or workflow, and the steps to
reproduce. Expect a best-effort response; there is no fixed response time and no bounty.
