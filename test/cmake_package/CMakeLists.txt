# Uses Quill as an application does: the installed package with find_package(quill), or the source
# tree with add_subdirectory(), as FetchContent adds it, when QUILL_SOURCE_DIR is set. It sets no C++
# standard: the quill targets require C++17. .github/scripts/test_cmake_package.sh builds and runs it
# both ways.
cmake_minimum_required(VERSION 3.12)
project(quill_cmake_package_test LANGUAGES CXX)

if (QUILL_SOURCE_DIR)
    add_subdirectory("${QUILL_SOURCE_DIR}" quill)
else ()
    find_package(quill REQUIRED)
endif ()

enable_testing()

# The programs that the Bazel and Meson builds test as well
add_executable(logging_test ../bazel/logging_test.cpp)
target_link_libraries(logging_test PRIVATE quill::quill)
add_test(NAME logging_test COMMAND logging_test)

add_executable(fmtquill_test ../bazel/fmtquill_test.cpp)
target_link_libraries(fmtquill_test PRIVATE quill::fmtquill)
add_test(NAME fmtquill_test COMMAND fmtquill_test)
