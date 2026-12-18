#!/usr/bin/env bash
# Packs the store zip inside the project container: a thin wrapper over docker-run.sh, so
# "package this" has one obvious command and one image, not a second docker invocation.
#
#   ./tools/package-app-docker.sh [build-output-dir] [dist-dir]
#
# Both arguments are paths INSIDE the repository: the container sees the repo at /w, not the
# host filesystem. Defaults: app/Output and dist.
set -euo pipefail
cd "$(dirname "$0")/.." || exit 1

exec ./tools/docker-run.sh bash tools/package-app.sh "${1:-app/Output}" "${2:-dist}"
