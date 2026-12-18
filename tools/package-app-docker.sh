#!/usr/bin/env bash
# Packs the store zip inside a container, so packaging needs nothing on the host but docker.
#
#   ./tools/package-app-docker.sh [build-output-dir] [dist-dir]
#
# Why a container: `tools/package-app.sh` needs a Python 3 with zipfile and a shell, and the
# machines this runs on are not all blessed with one of a known version. The image is pinned
# to a digest-free but exact tag (3.12-slim) and the script itself is the same file CI runs,
# so there is one implementation of the package layout, not two.
#
# CI does not call this: the shared build workflow already runs package-app.sh inside the ST
# build container. This wrapper is for a workstation and for backfilling a release by hand.

set -euo pipefail
cd "$(dirname "$0")/.." || exit 1

OUT_DIR="${1:-app/Output}"
DIST_DIR="${2:-dist}"
IMAGE="${PACKAGE_IMAGE:-python:3.12-slim}"

command -v docker >/dev/null 2>&1 || {
    echo "package-app-docker: docker is not installed; run tools/package-app.sh directly" >&2
    exit 2
}

mkdir -p "$DIST_DIR"

docker run --rm \
    -v "$PWD:/w" \
    -w /w \
    -e HOST_UID="$(id -u)" \
    -e HOST_GID="$(id -g)" \
    "$IMAGE" \
    bash -c 'bash tools/package-app.sh "$1" "$2" && chown -R "$HOST_UID:$HOST_GID" "$2"' \
    _ "$OUT_DIR" "$DIST_DIR"
