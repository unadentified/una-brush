# The toolchain UNA apps need, so nothing has to be installed on the host to build, test or
# package this repository. Mirrors what una-app-workflows/app.yml installs on CI:
# ubuntu-24.04, cmake/ninja/gcc/g++, and the Arm GNU toolchain 14.3.rel1 under /opt.
#
# Runtime mounts (see tools/docker-run.sh): the repo at /w, $UNA_SDK read-only at /sdk.
FROM ubuntu:24.04

ARG ARM_TOOLCHAIN=14.3.rel1
ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      build-essential cmake ninja-build gcc g++ \
      python3 python3-venv python3-pip \
      libsdl2-dev \
      git curl xz-utils ca-certificates \
 && rm -rf /var/lib/apt/lists/*

# The same URL CI uses; the image keeps it on PATH, which the vendor container does not.
RUN curl -fsSL -o /tmp/tc.tar.xz \
      "https://developer.arm.com/-/media/Files/downloads/gnu/${ARM_TOOLCHAIN}/binrel/arm-gnu-toolchain-${ARM_TOOLCHAIN}-x86_64-arm-none-eabi.tar.xz" \
 && tar xf /tmp/tc.tar.xz -C /opt \
 && rm -f /tmp/tc.tar.xz \
 && ln -s "/opt/arm-gnu-toolchain-${ARM_TOOLCHAIN}-x86_64-arm-none-eabi" /opt/arm-toolchain
ENV PATH="/opt/arm-toolchain/bin:${PATH}"

# Run as the host user (docker-run.sh passes --user), so build output is never root-owned.
WORKDIR /w
