add_executable(quill-cat quill_cat.cpp)

set_common_compile_options(quill-cat)
target_link_libraries(quill-cat PRIVATE quill)
set_property(TARGET quill-cat PROPERTY CXX_STANDARD_REQUIRED ON)
set_target_properties(quill-cat PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/build/tools)

if (QUILL_BUILD_TOOLS AND (QUILL_MASTER_PROJECT OR QUILL_ENABLE_INSTALL))
    include(GNUInstallDirs)
    install(TARGETS quill-cat RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif ()
