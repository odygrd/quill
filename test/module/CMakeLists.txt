# Tests of the C++20 module. They import it, so they are added after the quill_module target
function(quill_add_module_test TEST_NAME SOURCE OUTPUT)
    add_executable(${TEST_NAME} ${SOURCE})
    set_common_compile_options(${TEST_NAME})
    target_link_libraries(${TEST_NAME} PRIVATE quill::quill_module)
    set_target_properties(${TEST_NAME} PROPERTIES CXX_SCAN_FOR_MODULES ON)

    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})
    set_tests_properties(${TEST_NAME} PROPERTIES PASS_REGULAR_EXPRESSION "${OUTPUT}")
endfunction()

quill_add_module_test(quill_module_file_sinks_test FileSinksTest.cpp "Rotated files through the Quill module")
quill_add_module_test(quill_module_flush_log_test FlushLogTest.cpp "Flushed through the Quill module: 42")

if (QUILL_FMT_EXTERNAL)
    quill_add_module_test(quill_module_external_fmt_test ExternalFmtTest.cpp
            "Connected through the Quill module to   localhost:8080")
endif ()
