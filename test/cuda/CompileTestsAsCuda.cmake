# Compiles the tests as CUDA sources with nvcc, as a .cu file of a user would include Quill. The tests
# contain no device code, so they build and run without a GPU. Used by the CUDA workflow:
#   cmake -DQUILL_BUILD_TESTS=ON -DCMAKE_PROJECT_INCLUDE=<quill>/test/cuda/CompileTestsAsCuda.cmake ...
enable_language(CUDA)

function(quill_cuda_collect_directories directory result)
  set(directories ${directory})
  get_property(subdirectories DIRECTORY ${directory} PROPERTY SUBDIRECTORIES)
  foreach (subdirectory IN LISTS subdirectories)
    quill_cuda_collect_directories(${subdirectory} subdirectory_result)
    list(APPEND directories ${subdirectory_result})
  endforeach ()
  set(${result} ${directories} PARENT_SCOPE)
endfunction()

function(quill_cuda_compile_tests)
  quill_cuda_collect_directories(${CMAKE_SOURCE_DIR} directories)
  set(cuda_sources 0)

  foreach (directory IN LISTS directories)
    get_property(targets DIRECTORY ${directory} PROPERTY BUILDSYSTEM_TARGETS)
    foreach (target IN LISTS targets)
      get_target_property(type ${target} TYPE)
      get_target_property(source_dir ${target} SOURCE_DIR)
      string(FIND "${source_dir}/" "${CMAKE_SOURCE_DIR}/test/" test_dir_position)
      if (type STREQUAL "UTILITY" OR type STREQUAL "INTERFACE_LIBRARY" OR NOT test_dir_position EQUAL 0)
        continue()
      endif ()

      get_target_property(sources ${target} SOURCES)
      foreach (source IN LISTS sources)
        if (source MATCHES "\\.cpp$")
          get_filename_component(source ${source} ABSOLUTE BASE_DIR ${source_dir})
          set_source_files_properties(${source} TARGET_DIRECTORY ${target} PROPERTIES LANGUAGE CUDA)
          math(EXPR cuda_sources "${cuda_sources} + 1")
        endif ()
      endforeach ()

      set_target_properties(${target} PROPERTIES CUDA_STANDARD ${CMAKE_CXX_STANDARD} CUDA_STANDARD_REQUIRED ON)

      # Quill's warning options are spelled for the host compiler, which nvcc does not accept
      foreach (property COMPILE_OPTIONS INTERFACE_COMPILE_OPTIONS)
        get_target_property(options ${target} ${property})
        if (options)
          set_property(TARGET ${target} PROPERTY ${property} "$<$<COMPILE_LANGUAGE:CXX>:${options}>")
        endif ()
      endforeach ()

      # Every warning nvcc or the host compiler prints for Quill's headers would show in each .cu file of a
      # user, so they fail the build. Two warnings are left out, as the tests do these on purpose: 177, a
      # function never referenced, on which nvcc ignores [[maybe_unused]], and 997, a function that hides a
      # virtual function of its base class
      target_compile_options(${target} PRIVATE
                             $<$<COMPILE_LANGUAGE:CUDA>:--Werror=all-warnings>
                             $<$<COMPILE_LANGUAGE:CUDA>:--diag-suppress=177,997>
                             $<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=-Wall,-Wextra,-Werror>)
    endforeach ()
  endforeach ()

  message(STATUS "Quill: ${cuda_sources} test sources compiled as CUDA")
endfunction()

cmake_language(DEFER DIRECTORY ${CMAKE_SOURCE_DIR} CALL quill_cuda_compile_tests)
