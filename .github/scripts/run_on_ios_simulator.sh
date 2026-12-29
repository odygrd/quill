#!/usr/bin/env bash
# Runs a program of the build in the booted iOS simulator, for CMAKE_CROSSCOMPILING_EMULATOR: ctest then runs
# the tests there. simctl gives the variables that start with SIMCTL_CHILD_ to the program without that prefix.
set -euo pipefail

export SIMCTL_CHILD_QUILL_TEST_DIRECTORY="$PWD"
exec xcrun simctl spawn booted "$@"
