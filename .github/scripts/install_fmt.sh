#!/usr/bin/env bash
# Builds the oldest {fmt} that QUILL_FMT_EXTERNAL supports as a library, and installs it in the directory $1.
# Uses only the commands of CMake 3.12, as test_cmake_package.sh does.
set -euo pipefail

version=12.0.0
start_dir="$PWD"
work_dir="$(mktemp -d)"
trap 'cd "$start_dir" && rm -rf "$work_dir"' EXIT
cd "$work_dir"

# GitHub at times answers with a 403, so try it again, in turn at the server that it redirects to
urls=("https://github.com/fmtlib/fmt/archive/refs/tags/$version.tar.gz"
  "https://codeload.github.com/fmtlib/fmt/tar.gz/refs/tags/$version")

for attempt in 0 1 2 3 4 5 6 7; do
  if curl -fsSL "${urls[attempt % 2]}" -o fmt.tar.gz; then
    break
  fi

  sleep $((attempt * 10))
done

checksum="$(cmake -E sha256sum fmt.tar.gz)"
if [[ "${checksum%% *}" != aa3e8fbb6a0066c03454434add1f1fc23299e85758ceec0d7d2d974431481e40 ]]; then
  echo "Unexpected checksum for fmt $version" >&2
  exit 1
fi

cmake -E tar xzf fmt.tar.gz
mkdir build && cd build
cmake "../fmt-$version" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$1" \
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DFMT_TEST=OFF -DFMT_DOC=OFF
cmake --build . --config Release --target install
