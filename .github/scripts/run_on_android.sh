#!/usr/bin/env bash
# Runs a program of the build on the connected Android device or emulator, for
# CMAKE_CROSSCOMPILING_EMULATOR: ctest then runs the tests there
set -euo pipefail

program=$1
shift

name=$(basename "$program")
library=$(dirname "$program")/lib$name.so
directory=/data/local/tmp/quill/$name

# The build lists the test cases of each program once it is linked, before ctest runs them
if [[ " $* " == *" --list-test-cases "* ]]; then
  files=("$program")
  if [[ -f $library ]]; then
    files+=("$library")
  fi

  adb shell "mkdir -p $directory" < /dev/null
  adb push "${files[@]}" "$directory/" > /dev/null
fi

adb shell "cd $directory && LD_LIBRARY_PATH=. ./$name $(printf '%q ' "$@")" < /dev/null
