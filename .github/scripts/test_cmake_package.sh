#!/usr/bin/env bash
# Installs Quill, then builds and runs test/cmake_package against the installed package with
# find_package(quill), and against the source tree with add_subdirectory(), as FetchContent adds it.
# Uses only the commands of CMake 3.12, the oldest that CMakeLists.txt accepts: no -S, -B or --install.
set -euo pipefail

# CMake takes the paths of Windows with forward slashes
source_dir="${GITHUB_WORKSPACE//\\//}"
work_dir="${RUNNER_TEMP//\\//}/cmake-package"

mkdir -p "$work_dir/quill-build" "$work_dir/find-package" "$work_dir/add-subdirectory"

# The library is header-only, so configuring it generates everything that is installed
cd "$work_dir/quill-build"
cmake "$source_dir" -DCMAKE_INSTALL_PREFIX="$work_dir/install"
cmake -P cmake_install.cmake

cd "$work_dir/find-package"
cmake "$source_dir/test/cmake_package" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$work_dir/install"
cmake --build . --config Release
ctest -C Release --output-on-failure

cd "$work_dir/add-subdirectory"
cmake "$source_dir/test/cmake_package" -DCMAKE_BUILD_TYPE=Release -DQUILL_SOURCE_DIR="$source_dir"
cmake --build . --config Release
ctest -C Release --output-on-failure
