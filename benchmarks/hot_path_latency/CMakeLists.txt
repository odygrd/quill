# The same harness, scenarios and payloads as the call site latency benchmarks of
# https://github.com/odygrd/logger_benchmarks, see hot_path_bench_config.h for the scenarios.
#
# Every benchmark is built once per payload and scenario, as
# BENCHMARK_quill_hot_path_<variant>_<payload>_<scenario>, and the disabled level benchmarks as
# BENCHMARK_quill_hot_path_<variant>_disabled and BENCHMARK_quill_hot_path_<variant>_disabled_argument.
# Each benchmark writes its log to <target>.log in the working directory.

include(many_sites.cmake)

set(QUILL_HOT_PATH_ALL_PAYLOADS int_int_double int_int_largestr vector_largestr multi_str many_sites)
set(QUILL_HOT_PATH_ALL_SCENARIOS burst single cold)

# The backend, sink and logger are created in a separate setup file, built with the same
# definitions, so that the logging file holds only what an application's logging code includes.
# Compilers such as GCC apply their inlining limits to the whole file: backend code in the same file
# would change how the timed calls compile and make the results move with unrelated backend changes.
#
# add_hot_path_latency_target(<target> <sources> <definitions...>)
function(add_hot_path_latency_target TARGET_NAME SOURCES)
    add_executable(${TARGET_NAME} hot_path_bench_config.h hot_path_bench.h quill_hot_path_frontend_options.h ${SOURCES})
    set_common_compile_options(${TARGET_NAME})
    target_compile_definitions(${TARGET_NAME} PRIVATE QUILL_BENCH_DIVISOR=${QUILL_BENCHMARK_DIVISOR_HOT_PATH} ${ARGN}
            BENCH_LOG_FILENAME="${TARGET_NAME}.log")
    target_link_libraries(${TARGET_NAME} quill)
endfunction()

# add_hot_path_latency_benchmark(<variant> SOURCE <file> [SETUP <file>]
#                                [PAYLOADS <payloads...>] [SCENARIOS <scenarios...>]
#                                [DEFINITIONS <definitions...>] [DISABLED])
function(add_hot_path_latency_benchmark VARIANT)
    cmake_parse_arguments(ARG "DISABLED" "SOURCE;SETUP" "PAYLOADS;SCENARIOS;DEFINITIONS" ${ARGN})

    set(SOURCES ${ARG_SOURCE} ${ARG_SETUP})

    if (NOT ARG_PAYLOADS)
        set(ARG_PAYLOADS ${QUILL_HOT_PATH_ALL_PAYLOADS})
    endif ()
    if (NOT ARG_SCENARIOS)
        set(ARG_SCENARIOS ${QUILL_HOT_PATH_ALL_SCENARIOS})
    endif ()

    foreach (PAYLOAD ${ARG_PAYLOADS})
        string(TOUPPER "BENCH_${PAYLOAD}" PAYLOAD_DEFINITION)
        foreach (SCENARIO ${ARG_SCENARIOS})
            if (PAYLOAD STREQUAL "many_sites" AND SCENARIO STREQUAL "cold")
                continue()
            endif ()
            # burst is the default scenario
            set(SCENARIO_DEFINITION)
            if (NOT SCENARIO STREQUAL "burst")
                string(TOUPPER "BENCH_SCENARIO_${SCENARIO}" SCENARIO_DEFINITION)
            endif ()
            set(TARGET_NAME BENCHMARK_quill_hot_path_${VARIANT}_${PAYLOAD}_${SCENARIO})
            add_hot_path_latency_target(${TARGET_NAME} "${SOURCES}"
                    ${PAYLOAD_DEFINITION} ${SCENARIO_DEFINITION} ${ARG_DEFINITIONS})
            if (PAYLOAD STREQUAL "many_sites")
                target_include_directories(${TARGET_NAME} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
            endif ()
        endforeach ()
    endforeach ()

    if (ARG_DISABLED)
        add_hot_path_latency_target(BENCHMARK_quill_hot_path_${VARIANT}_disabled "${SOURCES}"
                BENCH_INT_INT_DOUBLE BENCH_SCENARIO_DISABLED ${ARG_DEFINITIONS})

        # The same statement with an argument that is expensive to compute
        add_hot_path_latency_target(BENCHMARK_quill_hot_path_${VARIANT}_disabled_argument "${SOURCES}"
                BENCH_INT_INT_DOUBLE BENCH_SCENARIO_DISABLED BENCH_DISABLED_EXPENSIVE_ARG ${ARG_DEFINITIONS})
    endif ()
endfunction()

# The LOG_ macros with the default unbounded queue and TSC timestamps
add_hot_path_latency_benchmark(rdtsc_clock DISABLED SOURCE quill_hot_path_latency.cpp
        SETUP quill_hot_path_latency_setup.cpp)

# The macro-free functions with the default unbounded queue and TSC timestamps
add_hot_path_latency_benchmark(macro_free_rdtsc_clock DISABLED SOURCE quill_hot_path_latency_macro_free.cpp
        SETUP quill_hot_path_latency_setup.cpp)

# The LOG_ macros with a bounded dropping queue of 512 KiB per thread
add_hot_path_latency_benchmark(bounded_rdtsc_clock SOURCE quill_hot_path_latency.cpp
        SETUP quill_hot_path_latency_setup.cpp DEFINITIONS QUILL_USE_BOUNDED_DROPPING_QUEUE)

# The LOG_ macros with system clock timestamps instead of the TSC. The clock does not depend on
# the payload, so only int_int_double is built.
add_hot_path_latency_benchmark(system_clock SOURCE quill_hot_path_latency.cpp
        SETUP quill_hot_path_latency_setup.cpp PAYLOADS int_int_double DEFINITIONS BENCH_QUILL_SYSTEM_CLOCK)

# The measurement floor: the harness with a call that logs nothing
add_hot_path_latency_benchmark(timer_only DISABLED SOURCE timer_only_hot_path_latency.cpp)
