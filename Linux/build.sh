#!/bin/sh
# Builds Hachi Studio and its tests for Linux into build-linux/, then runs the tests on a
# virtual display (they need no sound card). Run from the repository root, normally inside
# the container described in Linux/Dockerfile.
set -eu

BUILD_DIR=${BUILD_DIR:-build-linux}
cmake -S . -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=${BUILD_TYPE:-Release}
cmake --build "$BUILD_DIR" --parallel "${JOBS:-$(nproc)}"

if [ "${RUN_TESTS:-1}" = 1 ]; then
    xvfb-run -a "$BUILD_DIR/HachiStudioTests_artefacts/${BUILD_TYPE:-Release}/HachiStudioTests"
fi
