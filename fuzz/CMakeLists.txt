# ThreadSanitizer finds data races, and cannot be combined with AddressSanitizer
if (QUILL_SANITIZE_THREAD)
    set(FUZZER_SANITIZERS fuzzer,thread)
else ()
    set(FUZZER_SANITIZERS fuzzer,address,undefined)
endif ()

function(quill_add_fuzzer FUZZER_NAME SOURCES)
    # Create fuzzer executable
    add_executable(${FUZZER_NAME} "")
    set_common_compile_options(${FUZZER_NAME})
    target_sources(${FUZZER_NAME} PRIVATE ${SOURCES})
    target_link_libraries(${FUZZER_NAME} quill)
    target_compile_options(${FUZZER_NAME} PRIVATE
            -fsanitize=${FUZZER_SANITIZERS}
            -fno-sanitize-recover=undefined
            -fno-omit-frame-pointer
            -g
    )
    target_link_options(${FUZZER_NAME} PRIVATE
            -fsanitize=${FUZZER_SANITIZERS}
    )
    set_property(TARGET ${FUZZER_NAME} PROPERTY CXX_STANDARD_REQUIRED ON)
    set_target_properties(${FUZZER_NAME} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/build/test)
endfunction()

quill_add_fuzzer(FUZZ_BacktraceStateMachine BacktraceStateMachineFuzzer.cpp)
quill_add_fuzzer(FUZZ_BasicTypes BasicTypesFuzzer.cpp)
quill_add_fuzzer(FUZZ_BinaryData BinaryDataFuzzer.cpp)
quill_add_fuzzer(FUZZ_DynamicLogLevel DynamicLogLevelFuzzer.cpp)
quill_add_fuzzer(FUZZ_JsonStructuredLogging JsonStructuredLoggingFuzzer.cpp)
quill_add_fuzzer(FUZZ_LoggerLifecycle LoggerLifecycleFuzzer.cpp)
quill_add_fuzzer(FUZZ_MdcState MdcStateFuzzer.cpp)
quill_add_fuzzer(FUZZ_MegaEventCodec MegaEventCodecFuzzer.cpp)
quill_add_fuzzer(FUZZ_MultiSinkFilter MultiSinkFilterFuzzer.cpp)
quill_add_fuzzer(FUZZ_Multithread MultithreadFuzzer.cpp)
quill_add_fuzzer(FUZZ_QueueConfiguration QueueConfigurationFuzzer.cpp)
quill_add_fuzzer(FUZZ_QueueStress QueueStressFuzzer.cpp)
quill_add_fuzzer(FUZZ_RotatingSink RotatingSinkFuzzer.cpp)
quill_add_fuzzer(FUZZ_StlContainers StlContainersFuzzer.cpp)
quill_add_fuzzer(FUZZ_UserDefinedDeferredFormat UserDefinedDeferredFormatFuzzer.cpp)
quill_add_fuzzer(FUZZ_UserDefinedDirectFormat UserDefinedDirectFormatFuzzer.cpp)

# These need exceptions
if (NOT QUILL_NO_EXCEPTIONS)
    quill_add_fuzzer(FUZZ_CompactLogReader CompactLogReaderFuzzer.cpp)
    quill_add_fuzzer(FUZZ_SynchronousBackend SynchronousBackendFuzzer.cpp)
endif ()
