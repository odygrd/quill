# Both targets are defined in this directory, so they are built in the same one, from which the
# executable loads the DLL on Windows
add_library(quill_shared_lib SHARED
        quill_shared_lib/quill_shared.h
        quill_shared_lib/quill_shared.cpp)

# Add include directories for this library
target_include_directories(quill_shared_lib
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/quill_shared_lib>)

set_common_compile_options(quill_shared_lib)

# Required - Define QUILL_DLL_EXPORT when building the library on Windows, and QUILL_DLL_IMPORT in
# the code that uses it
if (WIN32)
    target_compile_definitions(quill_shared_lib PRIVATE QUILL_DLL_EXPORT INTERFACE QUILL_DLL_IMPORT)
endif ()

# Link quill dependency
target_link_libraries(quill_shared_lib PUBLIC quill::quill)

add_executable(quill_example_shared_lib example_shared.cpp)
set_common_compile_options(quill_example_shared_lib)
target_link_libraries(quill_example_shared_lib quill_shared_lib)

# Optional - apply visibility flag except for clang-cl
if ((CMAKE_CXX_COMPILER_ID STREQUAL "GNU") OR
(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND NOT CMAKE_CXX_COMPILER MATCHES "clang-cl"))
    target_compile_options(quill_shared_lib PRIVATE -fvisibility=hidden)
    target_compile_options(quill_example_shared_lib PRIVATE -fvisibility=hidden)
endif ()
