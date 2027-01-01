# The tests and examples of the C API. They are a project of their own, as the other tests need no C
# compiler. The workflow c_api.yml runs them
cmake_minimum_required(VERSION 3.12...4.0)
project(quill_c_api_test LANGUAGES C CXX)

if (NOT CMAKE_C_STANDARD)
    set(CMAKE_C_STANDARD 11)
endif ()
set(CMAKE_C_EXTENSIONS OFF)

# The warnings for the C files, as those of set_common_compile_options() are for C++
if (MSVC)
    string(APPEND CMAKE_C_FLAGS " /W4 /WX")
else ()
    string(APPEND CMAKE_C_FLAGS " -Wall -Wextra -pedantic -Werror -Wconversion -Wshadow")
endif ()

enable_testing()

add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../.." quill)

set(EXAMPLES_DIR "${CMAKE_CURRENT_LIST_DIR}/../../examples/c_api")

# A test that runs a command and looks for a text in its output. Ctest ignores the exit code then, so the
# text is the last one that the command prints
function(add_output_test name text)
    add_test(NAME ${name} COMMAND ${ARGN})
    set_tests_properties(${name} PROPERTIES PASS_REGULAR_EXPRESSION "${text}")
endfunction()

# A C++ program with a C file
add_library(log_from_c STATIC LogFromC.c)
target_link_libraries(log_from_c PRIVATE quill::quill)

add_executable(c_api_test
        CApiTest.cpp
        ../misc/DocTestExtensions.cpp
        ../misc/TestMain.cpp
        ../misc/TestUtilities.cpp)
target_include_directories(c_api_test PRIVATE .. ../bundled ../misc)
target_link_libraries(c_api_test PRIVATE log_from_c quill::quill)
set_common_compile_options(c_api_test)
if (QUILL_NO_EXCEPTIONS)
    target_compile_definitions(c_api_test PRIVATE DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS)
endif ()
add_test(NAME c_api_test COMMAND c_api_test)

# C programs with one C++ file
add_executable(c_api_simple_logger ${EXAMPLES_DIR}/simple_logger.c ${EXAMPLES_DIR}/quill_c_api.cpp)
target_link_libraries(c_api_simple_logger PRIVATE quill::quill)
add_output_test(c_api_simple_logger "Request 42 took 12.50 ms" c_api_simple_logger)

add_executable(c_api_custom_logger ${EXAMPLES_DIR}/custom_logger.c ${EXAMPLES_DIR}/init_logging.cpp)
target_link_libraries(c_api_custom_logger PRIVATE quill::quill)
add_output_test(c_api_custom_logger "User alice logged in from 10.0.0.5" c_api_custom_logger)

# A shared library with a C++ file. It exports its functions, although its symbols are hidden by default
function(add_shared_library name file)
    add_library(${name} SHARED ${EXAMPLES_DIR}/${file})
    target_link_libraries(${name} PUBLIC quill::quill)
    target_compile_definitions(${name} PRIVATE QUILL_DLL_EXPORT)
    set_target_properties(${name} PROPERTIES CXX_VISIBILITY_PRESET hidden)
    set_common_compile_options(${name})
endfunction()

# A library that logs, and a C program that logs through the logger of the library
add_shared_library(mylib mylib.cpp)
add_executable(c_api_use_mylib ${EXAMPLES_DIR}/use_mylib.c)
target_link_libraries(c_api_use_mylib PRIVATE mylib)
add_output_test(c_api_use_mylib "Starting 2 jobs.*Running job 1.*Running job 2" c_api_use_mylib)

# A library with only the C API, for a C program and for a language that loads it at run time
add_shared_library(quill_c_api quill_c_api.cpp)
add_executable(c_api_shared_library ${EXAMPLES_DIR}/simple_logger.c)
target_link_libraries(c_api_shared_library PRIVATE quill_c_api)
add_output_test(c_api_shared_library "Request 42 took 12.50 ms" c_api_shared_library)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_output_test(c_api_python "Request 42 took 12.50 ms"
        Python3::Interpreter ${EXAMPLES_DIR}/log_from_python.py $<TARGET_FILE:quill_c_api>)
set_tests_properties(c_api_python PROPERTIES FAIL_REGULAR_EXPRESSION "Traceback")
