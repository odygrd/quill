.. title:: Installing Quill with CMake or a Package Manager

.. meta::
   :description: Install Quill for C++ with vcpkg, Conan, Homebrew, Conda, Meson, Bazel, CMake, a Linux distribution package, or directly from source.

Installing
==========

For a new CMake project, :ref:`fetch Quill at configure time <quick_start:build with cmake>` or install it with
a package manager. You can also build from source or vendor Quill in your project. The optional C++20 module
requires a source build.

Package Managers
----------------

===========================  ================================================
Package Manager              Installation Command
===========================  ================================================
vcpkg                        ``vcpkg install quill``
Conan 2                      ``conan install --requires=quill/x.y.z``
Homebrew                     ``brew install quill``
Meson WrapDB                 ``meson wrap install quill``
Conda                        ``conda install -c conda-forge quill``
pixi                         ``pixi add quill``
Bzlmod                       ``bazel_dep(name = "quill", version = "x.y.z")``
xmake                        ``xrepo install quill``
nix                          ``nix-shell -p quill-log``
build2                       ``libquill``
Arch Linux                   ``pacman -S quill``
Debian 14+, Ubuntu 26.10+    ``apt install quill-dev``
Fedora 43+                   ``dnf install quill-devel``
Alpine 3.25+                 ``apk add quill-dev``
FreeBSD                      ``pkg install quill-logging-library``
===========================  ================================================

Replace ``x.y.z`` with a version available from your package manager. The packages of Linux distributions and
FreeBSD can be older than the latest release.

Some targets need ``libatomic``. CMake and Meson link it when a test program needs it. Bazel cannot test the
toolchain: build for such a target with ``--@quill//:link_libatomic``.

CMake-Integration
-----------------

Building and Installing from Source
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Install from source to make Quill available to ``find_package()``.

.. code:: bash

   git clone https://github.com/odygrd/quill.git
   cd quill
   mkdir cmake_build
   cd cmake_build
   cmake ..
   cmake --build . --target install

Set ``-DCMAKE_INSTALL_PREFIX=/quill/install-dir/`` for a custom install directory. Then use
``find_package(quill REQUIRED)`` in the consuming project.

Embedded Project Directory Structure
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

::

   my_project/
   ├── CMakeLists.txt
   ├── main.cpp

Embedded Project CMakeLists.txt
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

.. code:: cmake

   cmake_minimum_required(VERSION 3.12)
   project(example CXX)

   # Set only if needed - quill was installed under a custom non-standard directory
   set(CMAKE_PREFIX_PATH /test_quill/usr/local/)

   find_package(quill REQUIRED)

   # Linking your project against quill
   add_executable(example main.cpp)
   target_link_libraries(example PRIVATE quill::quill)

Embedding in Your Project
~~~~~~~~~~~~~~~~~~~~~~~~~

For a vendored copy, add the source directory with ``add_subdirectory()``.

Directory Structure
^^^^^^^^^^^^^^^^^^^

::

   my_project/
   ├── quill/            (source folder)
   ├── CMakeLists.txt
   ├── main.cpp

CMakeLists.txt
^^^^^^^^^^^^^^

.. code:: cmake

   cmake_minimum_required(VERSION 3.12)
   project(my_project CXX)

   add_subdirectory(quill)
   add_executable(my_project main.cpp)
   target_link_libraries(my_project PRIVATE quill::quill)

Using the Bundled Formatter
---------------------------

A formatting-only target can use the bundled formatter without inheriting Quill's logging compile options,
definitions or link dependencies.

.. md-tab-set::
   :class: quill-tabs

   .. md-tab-item:: CMake

      Link ``quill::fmtquill`` after ``find_package(quill REQUIRED)`` or ``add_subdirectory(quill)``.

      .. code:: cmake

         find_package(quill REQUIRED)
         target_link_libraries(my_project PRIVATE quill::fmtquill)

   .. md-tab-item:: Meson

      Use the ``fmtquill`` dependency of a Quill that Meson installed, or fall back to a Quill subproject.

      .. code:: meson

         fmtquill_dep = dependency('fmtquill', fallback : ['quill', 'fmtquill_dep'])
         executable('my_project', 'main.cpp', dependencies : [fmtquill_dep])

   .. md-tab-item:: Bazel

      Add ``@quill//:fmtquill`` to the target's ``deps``.

Include ``quill/bundled/fmt/format.h`` for ``fmtquill::format`` and ``fmtquill::formatter`` specializations.
By default this target is header-only and uses Quill's patched {fmt} in namespace ``fmtquill``, whose version follows
the Quill release.

Using Your Own fmt Library
--------------------------

Quill can use your {fmt} instead of the bundled one, for example to log your types with the ``fmt::formatter`` that
they already have. **We recommend the bundled {fmt}.** Every release is tested with it on all supported compilers, and
it has Quill's own changes: no compiler warnings and shorter compile times than the header-only {fmt}. Its namespace is
``fmtquill``, so your application can use any version of {fmt} next to it.

Each Quill release supports one major version of your {fmt}. This release needs {fmt} 12, and any other version stops
the build with an error. Use the bundled {fmt} in that case.

Define the macro ``QUILL_FMT_EXTERNAL`` for the whole program, including every library that uses Quill. Your {fmt} can
be a static or shared library, or header-only when you define ``FMT_HEADER_ONLY`` too.

.. md-tab-set::
   :class: quill-tabs

   .. md-tab-item:: CMake

      .. code:: cmake

         find_package(fmt 12 CONFIG REQUIRED) # or add_subdirectory(fmt)
         set(QUILL_FMT_EXTERNAL ON CACHE BOOL "") # or QUILL_FMT_EXTERNAL_HO for the header-only {fmt}
         add_subdirectory(quill)

         add_executable(my_project main.cpp)
         target_link_libraries(my_project PRIVATE quill::quill)

      Both options are off by default. They define the macros, and link ``fmt::fmt`` or ``fmt::fmt-header-only``.

      If your Quill comes from a package manager, define the macro and link your {fmt} in your project:

      .. code:: cmake

         find_package(fmt 12 CONFIG REQUIRED)
         find_package(quill REQUIRED)

         add_executable(my_project main.cpp)
         target_compile_definitions(my_project PRIVATE QUILL_FMT_EXTERNAL)
         target_link_libraries(my_project PRIVATE quill::quill fmt::fmt)

      If you install Quill yourself, configure it with ``-DQUILL_FMT_EXTERNAL=ON``: ``find_package(quill)`` then does
      both. A project that adds both libraries with ``add_subdirectory()`` and installs Quill also sets
      ``FMT_INSTALL=ON``.

   .. md-tab-item:: Meson

      .. code:: meson

         add_project_arguments('-DQUILL_FMT_EXTERNAL', language : 'cpp')
         executable('my_project', 'main.cpp', dependencies : [dependency('quill'), dependency('fmt')])

      For the header-only {fmt}, also add ``-DFMT_HEADER_ONLY``.

   .. md-tab-item:: Bazel

      Add {fmt} to your ``MODULE.bazel`` and name its target in ``.bazelrc``:

      .. code:: text

         build --@quill//:fmt_external=@fmt

      For a header-only {fmt}, name a ``cc_library`` that defines ``FMT_HEADER_ONLY``.

   .. md-tab-item:: Other

      .. code:: bash

         g++ -std=c++17 -DQUILL_FMT_EXTERNAL main.cpp -lfmt -pthread              # compiled
         g++ -std=c++17 -DQUILL_FMT_EXTERNAL -DFMT_HEADER_ONLY main.cpp -pthread  # header-only

Your includes and log statements stay the same: the headers in ``quill/bundled/fmt`` include yours, and ``fmtquill``
is another name for ``fmt``. A type with an ``fmt::formatter`` needs only a ``quill::Codec``:

.. literalinclude:: snippets/quill_docs_external_fmt.cpp
   :language: cpp
   :linenos:

Define each formatter only once, for ``fmt`` or for ``fmtquill``. Text can differ in details: {fmt} writes ``5µs`` where
the bundled copy writes ``5us``. MSVC can report unreachable code and constant conditions in the {fmt} headers at
``/W4``: with ``/WX``, add ``/wd4702 /wd4127``.

Using the C++20 Module
----------------------

The experimental, opt-in named module lives in ``src/quill.cc``. Ordinary header-only use requires only C++17.

.. md-tab-set::
   :class: quill-tabs

   .. md-tab-item:: CMake

      Use CMake 3.28+ with a C++20 module-capable compiler and generator. Set ``CMAKE_CXX_STANDARD=20`` and
      ``QUILL_BUILD_MODULE=ON`` with ``add_subdirectory`` or ``FetchContent``, then link ``quill::quill_module``:

      .. code:: cmake

         target_link_libraries(my_project PRIVATE quill::quill_module)

      - The module target comes only from a source build, not from an installed ``find_package(quill)`` package.
      - With CMake 4.5+, ``QUILL_IMPORT_STD=ON`` enables experimental ``import std`` (default OFF).

   .. md-tab-item:: Bazel

      Use Bazel 9+, the declared ``rules_cc`` 0.2.22 and Clang. With GCC this ``rules_cc`` cannot build modules. Add
      ``@quill//:quill_module`` to ``deps`` and enable C++20 for the whole build with
      ``--cxxopt=-std=c++20 --experimental_cpp_modules``:

      .. code:: python

         cc_binary(
             name = "my_project",
             srcs = ["main.cpp"],
             features = ["cpp_modules", "prefer_pic_for_opt_binaries"],
             deps = ["@quill//:quill_module"],
         )

      - ``prefer_pic_for_opt_binaries`` keeps module producers and consumers in PIC mode, avoiding
        conflicting module metadata outputs in optimized builds with ``rules_cc`` 0.2.22.
      - **import std:** point ``--@quill//:std_module`` at your toolchain's standard library module target,
        e.g. ``build --@quill//:std_module=@std_module`` in ``.bazelrc``. Quill then defines ``QUILL_IMPORT_STD``
        and adds the dependency. The default empty target falls back to standard library headers.
      - **Clang:** the toolchain needs a matching ``clang-scan-deps`` beside the compiler. On Ubuntu 26.04,
        install ``clang-21`` and ``clang-tools-21`` and set ``CC=/usr/lib/llvm-21/bin/clang`` and
        ``CXX=/usr/lib/llvm-21/bin/clang++``.
      - The module target is excluded from wildcard builds. Older Bazel versions can still use
        ``@quill//:quill`` and ``@quill//:fmtquill`` without enabling modules.

CMake and Bazel module targets define ``QUILL_USE_MODULE`` for consumers. Modules cannot export macros.
To use logging macros, include ``quill/LogMacros.h`` after the import. The guard below also handles custom builds.
With ``QUILL_FMT_EXTERNAL``, include the {fmt} headers that you use before the import, and ``<fmt/format.h>`` for a
formatter of your own. The module does not support the header-only {fmt} or ``import fmt;``.

.. literalinclude:: snippets/quill_docs_module.cpp
   :language: cpp

Mixing Module Imports and Headers
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Use either module imports or declaration headers consistently across the application and its libraries.
Mixing them is unsupported and can produce distinct Quill types, logger registries and backend state.

The module target depends on the header target for build requirements. That dependency is safe. With
``QUILL_USE_MODULE`` defined, you may include ``quill/LogMacros.h`` and ``quill/HelperMacros.h`` after import.

Next Steps
----------

.. rst-class:: quill-link-list

- :doc:`Quick Start <quick_start>` for a minimal working example.
- :doc:`Guides <guides>` for sinks, formatters, and advanced configuration.
- :doc:`Recipes <recipes>` for common tasks and code examples.
