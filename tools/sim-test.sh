#!/usr/bin/env bash
# Headless simulator tests for Brush.
#
#   bash tools/sim-test.sh
#
# Builds app/Software/simulator (the app's real service and GUI on the SDK's mock
# kernel), then runs every script in app/Tests/Sim/*.txt against a fresh mock
# file system root, and checks three things per script:
#
#   1. the run exits 0 (see the hints below for 1/2/3/4/124),
#   2. it wrote at least one non-empty PNG,
#   3. every "# expect: TEXT" line in the script appears literally in the run's
#      sim.log.
#
# It also prints a pixel hash per frame. Every frame is the same byte size (the
# PNG writer is fixed-size), so a file size proves nothing; hashing the decoded
# pixels is what shows whether the screen actually changed between steps.
#
# Screenshots named timer, today, week or export are also copied to
# docs/screens/ for the documentation.
#
# Exit code: 0 all scripts passed, 1 something failed (CI runs this and believes
# its exit code). A failure does not stop the remaining scripts.
#
# A script can opt out of the session fixture with a "# seed: none" line in its
# header; otherwise app/Tests/Sim/seed-sessions.sh fills the run's file system
# root with brushing history relative to now.
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

# UNA_SDK: this host keeps the SDK in the home directory. TZ=UTC: the app derives
# local day boundaries from the kernel clock and the fixture is seeded in UTC.
export UNA_SDK=${UNA_SDK:-/home/hermes/una-sdk}
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy TZ=UTC

# The run's pinned clock. "Today" is a function of the wall clock, so an
# assertion like "today now has one tick" is false for any run that crosses
# local midnight - which is exactly what happened the first night this suite
# ran: the session started at 23:58:07 and the face, correctly, called it
# yesterday. Pinning time(2) makes every day-dependent assertion reproducible.
# MonotonicTime takes its UTC origin from time(2) and its elapsed count from the
# kernel's steady clock, so the shim moves the date and leaves durations alone.
# 2026-06-15 20:30:00 UTC: a Monday evening, mid-month, no DST edge in UTC.
export UNA_SIM_NOW_EPOCH=${UNA_SIM_NOW_EPOCH:-1781555400}
export SEED_NOW_EPOCH=$UNA_SIM_NOW_EPOCH

OUT=${SIM_OUT:-$ROOT/.sim-out}
rm -rf "$OUT"
mkdir -p "$OUT"

# --- The clock shim ----------------------------------------------------------
PIN_SO=$OUT/time_pin.so
if command -v gcc >/dev/null 2>&1; then
    if ! gcc -shared -fPIC -O2 -o "$PIN_SO" "$ROOT/app/Tests/Sim/time_pin.c" \
            >"$OUT/time_pin-build.log" 2>&1; then
        echo "SIM CLOCK SHIM FAILED (log: $OUT/time_pin-build.log)"
        tail -20 "$OUT/time_pin-build.log"
        exit 1
    fi
    # Appended, never replacing: a caller may pin something of its own.
    export LD_PRELOAD="${LD_PRELOAD:+$LD_PRELOAD:}$PIN_SO"
else
    # Without it the day-dependent assertions hold only while the run does not
    # cross midnight. Say so rather than passing silently in a weaker mode.
    echo "warning: no gcc, so the clock is NOT pinned; a run that crosses midnight can fail"
fi

SIM_DIR=$ROOT/app/Software/simulator
BUILD_DIR=$SIM_DIR/build
BIN=$BUILD_DIR/bin/BrushSimulator
BUILD_LOG=$OUT/build.log

GEN="Unix Makefiles"
command -v ninja >/dev/null 2>&1 && GEN=Ninja
JOBS=$(nproc 2>/dev/null || echo 4)

# --- Build -------------------------------------------------------------------
# The binary is removed first so a failed build can never leave a stale one for
# the runs below to pass against.
echo "== building $SIM_DIR"
rm -f "$BIN"
if ! { cmake -S "$SIM_DIR" -B "$BUILD_DIR" -G "$GEN" -DCMAKE_BUILD_TYPE=Debug \
        && cmake --build "$BUILD_DIR" -j"$JOBS"; } >"$BUILD_LOG" 2>&1; then
    echo "SIM BUILD FAILED (full log: $BUILD_LOG)"
    tail -40 "$BUILD_LOG"
    exit 1
fi
if [ ! -x "$BIN" ]; then
    echo "SIM BUILD FAILED: no executable at $BIN (full log: $BUILD_LOG)"
    tail -40 "$BUILD_LOG"
    exit 1
fi

# --- The pixel hash ----------------------------------------------------------
# Standard library only: no PIL on the CI runner. A PNG is a signature, then
# chunks of [length][type][data][crc]; the pixels live in the IDAT chunks, zlib
# compressed, so the md5 of the decompressed stream identifies the frame.
cat >"$OUT/png-pixels.py" <<'PY'
import hashlib
import os
import struct
import sys
import zlib

PNG_SIG = b"\x89PNG\r\n\x1a\n"


def pixels(path):
    with open(path, "rb") as fh:
        data = fh.read()
    if not data.startswith(PNG_SIG):
        raise SystemExit("not a PNG: %s" % path)
    pos = len(PNG_SIG)
    idat = []
    while pos + 8 <= len(data):
        (length,) = struct.unpack(">I", data[pos:pos + 4])
        ctype = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if ctype == b"IDAT":
            idat.append(body)
        elif ctype == b"IEND":
            break
    if not idat:
        raise SystemExit("no IDAT in %s" % path)
    return zlib.decompress(b"".join(idat))


groups = {}
order = []
for path in sys.argv[1:]:
    digest = hashlib.md5(pixels(path)).hexdigest()
    if digest not in groups:
        groups[digest] = []
        order.append(digest)
    groups[digest].append(os.path.basename(path))

for digest in order:
    print("%s -> [%s]" % (digest, ", ".join(sorted(groups[digest]))))
print("distinct frames: %d" % len(order))
PY

# --- Helpers -----------------------------------------------------------------
fail=0
scripts=0
total_assertions=0
total_screenshots=0

# Plain-language meaning of each of the simulator's exit codes.
explain_code() {
    case "$1" in
        0)   echo "ok" ;;
        1)   echo "a script step failed: a screenshot could not be written, a replay file was missing, or a button event was lost" ;;
        2)   echo "bad script or bad options: check the step syntax and that --script/--out/--fs-root exist" ;;
        3)   echo "the simulator did not shut down within 15 s of the stop: the app hung" ;;
        4)   echo "the app ran out of LVGL memory (the LV_MEM_SIZE pool)" ;;
        124) echo "the harness timed out at 200 s: the run never reached 'exit' (watch time is wall clock here - a 120 s session really costs 120 s)" ;;
        *)   echo "unexpected exit code" ;;
    esac
}

has_first_run() {
    # "# first-run: yes" in the header block means: leave the tutorial marker
    # absent, so the pages come up. Every other script is a returning wearer -
    # whether or not it uses the session fixture.
    head -n 15 "$1" | grep -Eq '^# *first-run: *yes'
}

has_seed_none() {
    # # seed: none in the header block (the first 15 lines) means: no fixture.
    head -n 15 "$1" | grep -Eq '^# *seed: *none'
}

screenshot_steps() {
    # Every "screenshot NAME" step, in order, skipping comments.
    awk '$1 !~ /^#/ { for (i = 1; i < NF; i++) if ($i == "screenshot") { print $(i + 1); break } }' "$1"
}

expect_lines() {
    sed -n 's/^# *expect: *//p' "$1"
}

expect_files() {
    # "# expect-file: PATH" asserts a file the run left in its own fs root. The
    # first-run marker is the case this exists for: a tutorial that reappears on
    # every launch is a dialog, so the file it writes has to be checked, not
    # assumed.
    sed -n 's/^# *expect-file: *//p' "$1"
}

shopt -s nullglob
export LC_ALL=C
SCRIPT_LIST=("$ROOT"/app/Tests/Sim/*.txt)
mkdir -p "$ROOT/docs/screens"

if [ ${#SCRIPT_LIST[@]} -eq 0 ]; then
    echo "no simulator scripts in app/Tests/Sim/*.txt"
    exit 1
fi

for script in "${SCRIPT_LIST[@]}"; do
    name=$(basename "$script" .txt)
    odir=$OUT/$name
    fsroot=$odir/fs
    mkdir -p "$odir" "$fsroot"

    scripts=$((scripts + 1))
    asserts=0
    reasons=()

    # --- Fixture -------------------------------------------------------------
    # The tutorial marker is not part of the session fixture: a run that asserts
    # a first start asks for it, every other run is a returning wearer.
    if has_first_run "$script"; then
        rm -f "$fsroot/tutorial.seen"
    else
        printf '1\n' >"$fsroot/tutorial.seen"
    fi

    if has_seed_none "$script"; then
        echo "-- $name: no fixture (seed: none)"
    else
        if ! bash "$ROOT/app/Tests/Sim/seed-sessions.sh" "$fsroot" >"$odir/seed.log" 2>&1; then
            reasons+=("seeding failed: $(tail -1 "$odir/seed.log" 2>/dev/null)")
            echo "FAIL $name: ${reasons[-1]}"
            fail=1
            continue
        fi
    fi

    # --- Run -----------------------------------------------------------------
    set +e
    timeout 200 "$BIN" --headless --script "$script" --out "$odir" --fs-root "$fsroot" \
        >"$odir/console.log" 2>&1
    code=$?
    set -e

    asserts=$((asserts + 1))
    if [ "$code" -ne 0 ]; then
        reasons+=("exit $code ($(explain_code "$code"))")
    fi

    # --- At least one real screenshot ---------------------------------------
    asserts=$((asserts + 1))
    shots=$(find "$odir" -name '*.png' -type f -size +0c | wc -l)
    if [ "$shots" -eq 0 ]; then
        reasons+=("no non-empty PNG in $odir")
    fi

    # --- Every "# expect: TEXT" is in sim.log -------------------------------
    while IFS= read -r want; do
        [ -n "$want" ] || continue
        asserts=$((asserts + 1))
        if ! grep -qF -- "$want" "$odir/sim.log" 2>/dev/null; then
            reasons+=("sim.log lacks: $want")
        fi
    done < <(expect_lines "$script")

    # --- Every "# expect-file: PATH" is in the run's fs root -----------------
    while IFS= read -r want; do
        [ -n "$want" ] || continue
        asserts=$((asserts + 1))
        if [ ! -s "$fsroot/$want" ]; then
            reasons+=("expected file $want in the run's fs root, it is missing")
        fi
    done < <(expect_files "$script")

    # --- Screenshots for the docs -------------------------------------------
    while IFS= read -r step; do
        case "$step" in
            timer|today|week|menu|tutorial|hold)
                png=$odir/$step.png
                if [ -s "$png" ]; then
                    cp -f "$png" "$ROOT/docs/screens/$step.png"
                    echo "docs: docs/screens/$step.png refreshed (from $name)"
                else
                    reasons+=("docs screenshot $step.png was not written by $name")
                fi
                ;;
        esac
    done < <(screenshot_steps "$script")

    # --- Frames, by decoded pixels -----------------------------------------
    mapfile -t pngs < <(find "$odir" -name '*.png' -type f -size +0c | sort)
    frame_report=""
    distinct=0
    if [ ${#pngs[@]} -gt 0 ]; then
        if frame_report=$(python3 "$OUT/png-pixels.py" "${pngs[@]}" 2>&1); then
            distinct=$(printf '%s\n' "$frame_report" | sed -n 's/^distinct frames: //p')
        else
            reasons+=("pixel hashing failed: $(printf '%s' "$frame_report" | tail -1)")
            frame_report=""
        fi
    fi

    # --- Verdict -------------------------------------------------------------
    total_assertions=$((total_assertions + asserts))
    if [ ${#reasons[@]} -ne 0 ]; then
        for reason in "${reasons[@]}"; do
            echo "FAIL $name: $reason"
        done
        [ -f "$odir/sim.log" ] && { echo "-- last lines of $name sim.log:"; tail -15 "$odir/sim.log"; }
        fail=1
        continue
    fi

    total_screenshots=$((total_screenshots + shots))
    if [ -n "$frame_report" ]; then
        printf '%s\n' "$frame_report"
    fi
    echo "SIM OK $name ($asserts assertions, $shots screenshots) | $distinct distinct frames"
done

if [ "$fail" -ne 0 ]; then
    echo "SIM TESTS FAILED ($scripts scripts, $total_assertions assertions)"
    exit 1
fi

echo "SIM TESTS OK ($scripts scripts, $total_assertions assertions)"
exit 0
