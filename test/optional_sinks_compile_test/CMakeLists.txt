cmake_minimum_required(VERSION 3.12...4.0)
project(quill_optional_sinks_compile_test LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../.." quill)

find_package(prometheus-cpp REQUIRED CONFIG)
find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(quill_syslog_sink_compile_test SyslogSinkCompileTest.cpp)
target_link_libraries(quill_syslog_sink_compile_test PRIVATE quill::quill)
set_common_compile_options(quill_syslog_sink_compile_test)

add_executable(quill_prometheus_sink_compile_test PrometheusSinkCompileTest.cpp)
target_link_libraries(quill_prometheus_sink_compile_test
        PRIVATE quill::quill prometheus-cpp::core prometheus-cpp::pull)
set_common_compile_options(quill_prometheus_sink_compile_test)

add_executable(quill_qt_sink_compile_test QtSinkCompileTest.cpp)
target_link_libraries(quill_qt_sink_compile_test PRIVATE quill::quill Qt6::Widgets)
set_common_compile_options(quill_qt_sink_compile_test)

add_executable(quill_docs_qt_sink ../../docs/snippets/quill_docs_qt_sink.cpp)
target_link_libraries(quill_docs_qt_sink PRIVATE quill::quill Qt6::Widgets)
set_common_compile_options(quill_docs_qt_sink)

# The Coverage workflow runs the programs through ctest
add_test(NAME syslog_sink_program COMMAND quill_syslog_sink_compile_test)
add_test(NAME prometheus_sink_program COMMAND quill_prometheus_sink_compile_test)
add_test(NAME qt_sink_program COMMAND quill_qt_sink_compile_test)
