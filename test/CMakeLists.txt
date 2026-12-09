# Some tests replace the global operator new and delete. MinGW links libstdc++ as a DLL, which keeps
# its own, so memory that one side allocates and the other frees corrupts the heap
if (MINGW)
    set(QUILL_TESTS_REPLACE_OPERATOR_NEW OFF)
else ()
    set(QUILL_TESTS_REPLACE_OPERATOR_NEW ON)
endif ()

add_subdirectory(misc)
add_subdirectory(unit_tests)
add_subdirectory(integration_tests)
