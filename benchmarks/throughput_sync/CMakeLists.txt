foreach (PRODUCERS 1 4)
    set(TARGET_NAME BENCHMARK_quill_throughput_sync_${PRODUCERS}_producers)
    add_executable(${TARGET_NAME} quill_throughput_sync.cpp)
    set_common_compile_options(${TARGET_NAME})
    target_compile_definitions(${TARGET_NAME} PRIVATE QUILL_BENCH_PRODUCERS=${PRODUCERS}
            QUILL_BENCH_DIVISOR=${QUILL_BENCHMARK_DIVISOR_BACKEND_THROUGHPUT})
    target_link_libraries(${TARGET_NAME} quill)
endforeach ()
