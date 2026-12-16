# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Compile options for all Gurat code: no exceptions, no RTTI (the same as
# LLVM), a strict warning set, and warnings are errors.

option(GURAT_SANITIZE
  "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_library(gurat_compile_options INTERFACE)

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
