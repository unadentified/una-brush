#!/usr/bin/env bash
# Cross-builds the arm .uapp from this checkout. Needs $UNA_SDK pointed at the
# SDK root. The arm toolchain is off PATH on a plain machine and on PATH in CI,
# so it is added only when the compiler is not already there.
set -euo pipefail
cd "$(dirname "$0")/.." || exit 1

if [ -z "${UNA_SDK:-}" ]; then
  echo "UNA_SDK is not set; point it at the SDK root (e.g. UNA_SDK=/path/to/una-sdk)" >&2
  exit 2
fi

if ! command -v arm-none-eabi-g++ >/dev/null 2>&1; then
  for d in /opt/arm-gnu-toolchain-*/bin /opt/armtc/arm-gnu-toolchain-*/bin; do
    if [ -x "$d/arm-none-eabi-g++" ]; then
      PATH="$d:$PATH"
      export PATH
      break
    fi
  done
fi

if ! command -v arm-none-eabi-g++ >/dev/null 2>&1; then
  echo "arm-none-eabi-g++ not found, and no /opt/arm*-toolchain-*/bin has it" >&2
  exit 2
fi

# The post-link map file is written here; cmake will not create it.
mkdir -p app/Output

LOG=$(mktemp)
trap 'rm -f "$LOG"' EXIT

echo "== configure"
# The version is the tag, not a number typed into this script once: a build from v0.2.0
# that ships BrushLVGL_0.1.0.uapp is a build nobody can identify on a watch. With no tag
# on this commit, the manifest's appVersion is the answer.
VER=$(git describe --tags --abbrev=0 2>/dev/null | sed 's/^v//')
if [ -z "$VER" ]; then
  VER=$(python3 -c "import json;print(json.load(open('app/app-manifest.json'))['appVersion'])" 2>/dev/null)
fi
[ -n "$VER" ] || { echo "no tag and no manifest version" >&2; exit 1; }
echo "   version $VER"

if ! cmake -G "Unix Makefiles" \
      -S app/Software/Apps/BrushLVGL-CMake \
      -B build-arm \
      -DCMAKE_BUILD_TYPE=Release \
      -DBUILD_VERSION="$VER" >"$LOG" 2>&1; then
  tail -40 "$LOG" >&2
  exit 1
fi

echo "== build"
if ! cmake --build build-arm -j"$(nproc)" >>"$LOG" 2>&1; then
  tail -60 "$LOG" >&2
  exit 1
fi

# The .uapp is the proof the scaffold works: assert it, do not assume it.
shopt -s nullglob
APPS=(app/Output/*.uapp)
shopt -u nullglob
if [ "${#APPS[@]}" -eq 0 ]; then
  echo "build finished but produced no app/Output/*.uapp" >&2
  tail -40 "$LOG" >&2
  exit 1
fi

for f in "${APPS[@]}"; do
  printf '== %s (%s bytes)\n' "$(basename "$f")" "$(stat -c %s "$f")"
done
