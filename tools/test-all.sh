#!/usr/bin/env bash
# Everything that can run without a watch: every host suite as its own
# executable. The suites are SDK-free, so $UNA_SDK is not required (it may be
# set; nothing here reads it).
set -euo pipefail
cd "$(dirname "$0")/.." || exit 1

echo "== configure"
cmake -S app/Tests/Host -B app/Tests/Host/build -DCMAKE_BUILD_TYPE=Release >/dev/null

echo "== build"
cmake --build app/Tests/Host/build -j"$(nproc)" >/dev/null

shopt -s nullglob
TESTS=(app/Tests/Host/build/*_test)
shopt -u nullglob
if [ "${#TESTS[@]}" -eq 0 ]; then
  echo "no host suites were built" >&2
  exit 1
fi

fail=0
for t in "${TESTS[@]}"; do
  echo "-- $(basename "$t")"
  "$t" || fail=1
done
exit $fail
