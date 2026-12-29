# Define a variable with all example targets
set(EXAMPLE_TARGETS
        quill_docs_binary_file_writer
        quill_docs_compact_log_json
        quill_docs_compact_log_reader
        quill_docs_compact_logging
        quill_docs_custom_clock
        quill_docs_custom_codec_private_members
        quill_docs_custom_tsc_clock
        quill_docs_custom_wall_clock
        quill_docs_deferred_format_codec
        quill_docs_direct_format_codec
        quill_docs_example_backend_options
        quill_docs_example_backtrace_logging_1
        quill_docs_example_backtrace_logging_2
        quill_docs_example_basic
        quill_docs_example_console
        quill_docs_example_csv_writer
        quill_docs_example_custom_format
        quill_docs_example_file
        quill_docs_example_filter
        quill_docs_example_json_logging
        quill_docs_example_loggers_remove
        quill_docs_example_mdc
        quill_docs_example_metric_publishing
        quill_docs_example_multiple_sinks
        quill_docs_example_multiple_sinks_tags
        quill_docs_example_tags_with_custom_sink
        quill_docs_example_unbuffered_stream
        quill_docs_home
        quill_docs_hot_cold_threads
        quill_docs_immediate_flush
        quill_docs_json_sink_config
        quill_docs_log_functions
        quill_docs_logfmt_logging
        quill_docs_logging_tools
        quill_docs_other_libraries
        quill_docs_quick_start
        quill_docs_simulation_time
        quill_docs_small_footprint
        quill_docs_spdlog_migration
        quill_docs_static_objects
        quill_docs_switchable_sink
        quill_docs_synchronous_logging
        quill_docs_synchronous_simple_logger
        quill_docs_timestamp_types
        quill_docs_trivially_copyable_codec
        quill_docs_unit_test_logs
)

# Snippets that need a platform API
if (WIN32)
    list(APPEND EXAMPLE_TARGETS quill_docs_custom_signal_handler_windows quill_docs_wide_strings
            quill_docs_windows_sinks)
else ()
    list(APPEND EXAMPLE_TARGETS quill_docs_custom_signal_handler_linux quill_docs_fork quill_docs_syslog_sink)
endif ()

if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND EXAMPLE_TARGETS quill_docs_systemd_sink)
endif ()

if (QUILL_FMT_EXTERNAL OR QUILL_FMT_EXTERNAL_HO)
    list(APPEND EXAMPLE_TARGETS quill_docs_external_fmt)
endif ()

# std::format needs C++20 and a standard library that has it
include(CheckCXXSourceCompiles)
check_cxx_source_compiles("#include <format>
int main() { return std::format(\"{}\", 1).empty(); }" QUILL_HAS_STD_FORMAT)
if (QUILL_HAS_STD_FORMAT)
    list(APPEND EXAMPLE_TARGETS quill_docs_std_formatter)
endif ()

# Contracts need C++26 and -fcontracts, from GCC 16
if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 16 AND
    CMAKE_CXX_STANDARD GREATER_EQUAL 26)
    list(APPEND EXAMPLE_TARGETS quill_docs_contracts)
    set_source_files_properties(quill_docs_contracts.cpp PROPERTIES COMPILE_OPTIONS -fcontracts)
endif ()

# Add example executables
foreach (example_target ${EXAMPLE_TARGETS})
    # Determine the source file from the target name
    set(source_file "${example_target}.cpp")

    add_executable(${example_target} ${source_file})
    set_common_compile_options(${example_target})
    target_link_libraries(${example_target} quill)
endforeach ()

if (TARGET quill_module)
    add_executable(quill_docs_module quill_docs_module.cpp)
    set_common_compile_options(quill_docs_module)
    target_link_libraries(quill_docs_module PRIVATE quill::quill_module)
    set_target_properties(quill_docs_module PROPERTIES CXX_SCAN_FOR_MODULES ON)
    list(APPEND EXAMPLE_TARGETS quill_docs_module)

    if (QUILL_BUILD_TESTS)
        set(quill_module_logging_test_output "Logging through the Quill module: 42")
        if (QUILL_USE_SEQUENTIAL_THREAD_ID)
            # With sequential thread IDs, the thread that logs has a small ID
            set(quill_module_logging_test_output "\\[[1-9]\\] .*${quill_module_logging_test_output}")
        endif ()

        add_test(NAME quill_module_logging_test COMMAND quill_docs_module)
        set_tests_properties(quill_module_logging_test PROPERTIES
                PASS_REGULAR_EXPRESSION "${quill_module_logging_test_output}")
    endif ()
endif ()

install(TARGETS ${EXAMPLE_TARGETS}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
