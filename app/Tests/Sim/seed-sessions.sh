#!/usr/bin/env bash
# Seed a fresh mock file system with brushing history, for the simulator tests.
#
#   bash app/Tests/Sim/seed-sessions.sh <fs-root>
#
# Writes <fs-root>/sessions.jsonl - the file brush::kSessionsPath names, a bare
# filename at the file system's root - with two sessions on each of the two days
# before today, at 07:10:00 and 21:40:00 UTC, and nothing for today. The days are
# counted back from NOW at the moment of seeding, so the fixture never goes
# stale the way a checked-in date would.
#
# One JSON object per line, oldest first, exactly the shape
# brush::SessionStore::formatLine writes:
#   {"startedAt":1700000000,"elapsedSec":120,"quadrantsDone":4,"endedEarly":false}
#
# UTC matters: the app derives its local day boundaries from the kernel clock, so
# tools/sim-test.sh runs with TZ=UTC and this script seeds in UTC too.
#
# python3, stdlib only: this must run on the CI runner with nothing installed.
# Prints nothing on success; a failure prints why to stderr and exits non-zero.
set -euo pipefail

if [ "$#" -ne 1 ] || [ -z "$1" ]; then
    echo "usage: $0 <fs-root>" >&2
    exit 2
fi

FS_ROOT=$1

exec python3 - "$FS_ROOT" <<'PY'
import datetime
import json
import os
import sys

root = sys.argv[1]

if not root:
    sys.stderr.write("seed-sessions: empty fs root\n")
    sys.exit(1)

try:
    os.makedirs(root, exist_ok=True)
except OSError as exc:
    sys.stderr.write("seed-sessions: cannot create %s: %s\n" % (root, exc))
    sys.exit(1)

now = datetime.datetime.now(datetime.timezone.utc)

# The suite pins the clock (UNA_SIM_NOW_EPOCH, see tools/sim-test.sh) so that
# "today" is a fixed instant: the fixture must be built around the same instant
# the app will call today, or the seeded days land on the wrong dates.
pinned = os.environ.get("SEED_NOW_EPOCH", "")
if pinned:
    try:
        now = datetime.datetime.fromtimestamp(int(pinned), datetime.timezone.utc)
    except (ValueError, OverflowError, OSError) as exc:
        sys.stderr.write("seed-sessions: bad SEED_NOW_EPOCH %r: %s\n" % (pinned, exc))
        sys.exit(1)

lines = []
# Two days before today first: oldest first, as the app appends.
for days_back in (2, 1):
    day = (now - datetime.timedelta(days=days_back)).replace(
        hour=0, minute=0, second=0, microsecond=0
    )
    for hour, minute in ((7, 10), (21, 40)):
        started = day + datetime.timedelta(hours=hour, minutes=minute)
        lines.append(
            json.dumps(
                {
                    "startedAt": int(started.timestamp()),
                    "elapsedSec": 120,
                    "quadrantsDone": 4,
                    "endedEarly": False,
                },
                separators=(",", ":"),
            )
        )

path = os.path.join(root, "sessions.jsonl")
try:
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(lines) + "\n")
except OSError as exc:
    sys.stderr.write("seed-sessions: cannot write %s: %s\n" % (path, exc))
    sys.exit(1)
PY
