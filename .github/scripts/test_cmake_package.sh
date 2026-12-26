#!/usr/bin/env bash
# Installs Quill, then builds and runs test/cmake_package against the installed package with
# find_package(quill), and against the source tree with add_subdirectory(), as FetchContent adds it.
# Then the same with an external {fmt}, compiled and header-only.
# Uses only the commands of CMake 3.12, the oldest that CMakeLists.txt accepts: no -S, -B or --install.
set -euo pipefail

# CMake takes the paths of Windows with forward slashes
source_dir="${GITHUB_WORKSPACE//\\//}"
work_dir="${RUNNER_TEMP//\\//}/cmake-package"

# test_package <directory> <options>...: builds and installs in <directory>
test_package()
{
  local dir="$work_dir/$1"
  local options=("-DCMAKE_BUILD_TYPE=Release" "-DCMAKE_PREFIX_PATH=$dir/install;$work_dir/fmt" "${@:2}")
  mkdir -p "$dir/quill-build" "$dir/find-package" "$dir/add-subdirectory"

  # The library is header-only, so configuring it generates everything that is installed
  cd "$dir/quill-build"
  cmake "$source_dir" -DCMAKE_INSTALL_PREFIX="$dir/install" "${options[@]}"
  cmake -P cmake_install.cmake

  cd "$dir/find-package"
  cmake "$source_dir/test/cmake_package" "${options[@]}"
  cmake --build . --config Release
  ctest -C Release --output-on-failure

  cd "$dir/add-subdirectory"
  cmake "$source_dir/test/cmake_package" -DQUILL_SOURCE_DIR="$source_dir" "${options[@]}"
  cmake --build . --config Release
  ctest -C Release --output-on-failure
}

test_package bundled-fmt

bash "$source_dir/.github/scripts/install_fmt.sh" "$work_dir/fmt"
test_package external-fmt -DQUILL_FMT_EXTERNAL=ON
test_package external-fmt-header-only -DQUILL_FMT_EXTERNAL_HO=ON
