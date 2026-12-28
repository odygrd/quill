project('quill', 'cpp',
        version : '15.0.0',
        meson_version : '>=0.60.0',
        default_options : ['warning_level=3', 'cpp_std=c++20'])

inc_dirs = include_directories('include')

cpp = meson.get_compiler('cpp')

interface_compile_args = cpp.get_supported_arguments('-Wno-gnu-zero-variadic-macro-arguments')

threads_dep = dependency('threads')

# std::atomic<uint64_t> needs libatomic on some 32-bit targets, e.g. ARMv5 (Debian armel). Link it
# only when it is what a program was missing, as the CMake build does
atomic_test = '''
#include <atomic>
#include <cstdint>
std::atomic<uint64_t> counter;
int main() { return counter.fetch_add(1) != 0; }
'''

atomic_deps = []
if not cpp.links(atomic_test, name : 'std::atomic<uint64_t> without libatomic')
  atomic_dep = cpp.find_library('atomic', required : false)
  if atomic_dep.found() and cpp.links(atomic_test, dependencies : atomic_dep,
                                      name : 'std::atomic<uint64_t> with libatomic')
    atomic_deps += atomic_dep
  endif
endif

quill_dep = declare_dependency(include_directories : inc_dirs,
                               dependencies : [threads_dep] + atomic_deps,
                               compile_args : interface_compile_args)

meson.override_dependency('quill', quill_dep)

fmtquill_dep = declare_dependency(include_directories : inc_dirs)
meson.override_dependency('fmtquill', fmtquill_dep)

install_subdir('include/quill', install_dir : get_option('includedir'), install_tag : 'devel')

# The source of quill-cat, for users to compile
install_data('tools/quill_cat.cpp', install_dir : get_option('datadir') / 'quill', install_tag : 'devel')

pkg_mod = import('pkgconfig')
pkg_mod.generate(
    name : 'quill',
    filebase : 'quill',
    description : 'Asynchronous Low Latency C++ Logging Library',
    libraries : [threads_dep] + atomic_deps
)

pkg_mod.generate(
    name : 'fmtquill',
    filebase : 'fmtquill',
    description : 'Quill bundled header-only formatter',
    subdirs : '.'
)
