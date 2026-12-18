#!/usr/bin/env bash
# Runs a command inside the project's build image, so nothing but docker is needed on the host.
#
#   ./tools/docker-run.sh bash tools/test-all.sh
#   ./tools/docker-run.sh bash tools/build-all.sh
#   ./tools/docker-run.sh bash tools/package-app.sh app/Output dist
#
# The image is built from tools/docker/Dockerfile the first time and tagged with the file's
# hash, so editing the Dockerfile rebuilds it and an unchanged one is reused. The repo is
# mounted at /w and $UNA_SDK read-only at /sdk; the container runs as the calling user, which
# is what keeps build output from turning up root-owned (a real defect this repository hit).
#
# Use the host directly only for things a container genuinely cannot do (a USB install onto a
# watch). Everything else - build, tests, packaging - runs here.
set -euo pipefail
cd "$(dirname "$0")/.." || exit 1

command -v docker >/dev/null 2>&1 || {
    echo "docker-run: docker is not installed" >&2
    exit 2
}

TAG="una-brush-build:$(sha256sum tools/docker/Dockerfile | cut -c1-12)"
if ! docker image inspect "$TAG" >/dev/null 2>&1; then
    echo "docker-run: building $TAG (first run only)" >&2
    docker build -q -t "$TAG" -f tools/docker/Dockerfile tools/docker >/dev/null
fi

MOUNTS=(-v "$PWD:/w")
ENVS=(-e HOME=/tmp)
if [ -n "${UNA_SDK:-}" ]; then
    MOUNTS+=(-v "$UNA_SDK:/sdk:ro")
    ENVS+=(-e UNA_SDK=/sdk)
fi

exec docker run --rm \
    -u "$(id -u):$(id -g)" \
    "${ENVS[@]}" \
    "${MOUNTS[@]}" \
    -w /w \
    "$TAG" "$@"
