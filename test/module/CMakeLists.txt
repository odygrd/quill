# Tests of the C++20 module. They import it, so they are added after the quill_module target
add_executable(quill_module_flush_log_test FlushLogTest.cpp)
set_common_compile_options(quill_module_flush_log_test)
target_link_libraries(quill_module_flush_log_test PRIVATE quill::quill_module)
set_target_properties(quill_module_flush_log_test PROPERTIES CXX_SCAN_FOR_MODULES ON)

add_test(NAME quill_module_flush_log_test COMMAND quill_module_flush_log_test)
set_tests_properties(quill_module_flush_log_test PROPERTIES
        PASS_REGULAR_EXPRESSION "Flushed through the Quill module: 42")
