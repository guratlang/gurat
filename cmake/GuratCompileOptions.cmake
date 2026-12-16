# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Compile options for all Gurat code: no exceptions, no RTTI (the same as
# LLVM), a strict warning set, and warnings are errors.

option(GURAT_SANITIZE
  "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_library(gurat_compile_options INTERFACE)

if(MSVC)
  # CMake turns exceptions on in its default flags, and the compiler warns
  # about two options that do not agree.
  string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
  # The official LLVM archive uses the static release runtime in all its
  # libraries, and one program can have only one runtime.
  set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
  # MSVC gives warnings 4244 (a conversion that can lose data) and 4702 (code
  # that cannot run) also for templates in the LLVM headers, which are SYSTEM
  # headers. On Linux, -Wconversion finds these conversions in Gurat code.
  target_compile_options(gurat_compile_options INTERFACE
    /W4
    /WX
    /wd4244
    /wd4702
    /permissive-
    /Zc:preprocessor
    /EHs-c-
    /GR-
    /utf-8)
  target_compile_definitions(gurat_compile_options INTERFACE
    _HAS_EXCEPTIONS=0)
else()
  target_compile_options(gurat_compile_options INTERFACE
    -fno-exceptions
    -fno-rtti
    -Werror
    -Wall
    -Wextra
    -Wpedantic
    -Wconversion
    -Wsign-conversion
    -Wshadow
    -Wold-style-cast
    -Wnon-virtual-dtor
    -Woverloaded-virtual
    -Wcast-align
    -Wcast-qual
    -Wnull-dereference
    -Wdouble-promotion
    -Wformat=2
    -Wimplicit-fallthrough
    -Wmissing-declarations
    -Wundef)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  target_compile_options(gurat_compile_options INTERFACE
    -Wduplicated-cond
    -Wduplicated-branches
    -Wlogical-op
    -Wuseless-cast)
endif()

if(GURAT_SANITIZE)
  # The vptr check needs RTTI, so it is off. A sanitizer error stops the
  # program, so that a test cannot pass after an error.
  #
  # The LLVM packages have no sanitizer code, but they share LLVM templates
  # with gurat. LLVM marks some free memory as poisoned in only one of the two
  # parts, and then LLD gives a false error. So the asan test preset sets
  # ASAN_OPTIONS=allow_user_poisoning=0. Set it also to run gurat yourself.
  set(_gurat_sanitize_flags
    -fsanitize=address,undefined
    -fno-sanitize=vptr
    -fno-sanitize-recover=all
    -fno-omit-frame-pointer)
  target_compile_options(gurat_compile_options INTERFACE
    ${_gurat_sanitize_flags})
  target_link_options(gurat_compile_options INTERFACE
    ${_gurat_sanitize_flags})
endif()
