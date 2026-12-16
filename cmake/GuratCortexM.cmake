# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# The settings of the QEMU board mps2-an386 (Cortex-M4 with FPU), and a
# function that builds C programs for it and runs them in QEMU as tests.
# GURAT_CORTEX_M_LIBS is the install folder of scripts/build-cortex-m-libs.sh.
#
# gurat makes its programs in the same way as this file makes the C programs,
# so that the two can be compared. Change them together: the triple and the CPU
# are in src/gurat/target/Target.h, and the link line is in
# src/gurat/link/Link.cpp. The benchmark harness also has the link line, in
# tools/benchmark-harness/BenchmarkHarness.cpp.

set(GURAT_MPS2_AN386_TRIPLE thumbv7em-none-eabihf)
# Keep these flags the same as TARGET_FLAGS in build-cortex-m-libs.sh, so
# that the programs and the libraries use the same ABI.
set(GURAT_MPS2_AN386_FLAGS -mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
set(GURAT_MPS2_AN386_LINKER_SCRIPT
  "${PROJECT_SOURCE_DIR}/targets/mps2-an386/mps2-an386.ld")

set(_gurat_cortex_m_libs "${GURAT_CORTEX_M_LIBS}/lib")
set(_gurat_cortex_m_link_inputs)
foreach(file crt0-semihost.o libc.a libsemihost.a libclang_rt.builtins.a
             picolibc.ld)
  list(APPEND _gurat_cortex_m_link_inputs "${_gurat_cortex_m_libs}/${file}")
  if(NOT EXISTS "${_gurat_cortex_m_libs}/${file}")
    message(FATAL_ERROR
      "GURAT_CORTEX_M_LIBS is '${GURAT_CORTEX_M_LIBS}', but "
      "'${_gurat_cortex_m_libs}/${file}' does not exist.\n"
      "Build the Cortex-M libraries first:\n"
      "  sh scripts/build-cortex-m-libs.sh ${GURAT_CORTEX_M_LIBS}")
  endif()
endforeach()

# Clang and LLD must be the LLVM 23 that the build found.
find_program(GURAT_CLANG clang HINTS "${LLVM_TOOLS_BINARY_DIR}"
  NO_DEFAULT_PATH REQUIRED)
find_program(GURAT_LLD ld.lld HINTS "${LLVM_TOOLS_BINARY_DIR}"
  NO_DEFAULT_PATH REQUIRED)
find_program(GURAT_QEMU_ARM qemu-system-arm)
if(NOT GURAT_QEMU_ARM)
  message(FATAL_ERROR
    "qemu-system-arm was not found. Install it:\n"
    "  Arch Linux:   sudo pacman -S qemu-system-arm\n"
    "  Ubuntu 24.04: sudo apt install qemu-system-arm")
endif()

# Build the C program <source> for mps2-an386, run it in QEMU, and check
# its stdout and its exit code. The link line is our own: the start-up file,
# the C library, the semihosting library, the builtins and the linker
# script. It does not use the library layout that the Clang driver expects.
#
#   gurat_add_mps2_an386_test(<name> SOURCE <file>
#                             [STDOUT <file>] [EXIT <code>] [WILL_FAIL])
#
# WILL_FAIL makes a test that passes only when the check fails. It proves
# that the check can find a wrong output or a wrong exit code.
function(gurat_add_mps2_an386_test name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "WILL_FAIL" "SOURCE;STDOUT;EXIT" "")
  set(object "${CMAKE_CURRENT_BINARY_DIR}/${name}.o")
  set(elf "${CMAKE_CURRENT_BINARY_DIR}/${name}.elf")
  set(libs "${_gurat_cortex_m_libs}")

  add_custom_command(OUTPUT "${object}"
    COMMAND "${GURAT_CLANG}" --target=${GURAT_MPS2_AN386_TRIPLE}
            ${GURAT_MPS2_AN386_FLAGS}
            -nostdlibinc -isystem "${GURAT_CORTEX_M_LIBS}/include"
            -std=c17 -O2 -Wall -Wextra -Wpedantic -Werror
            -MD -MF "${object}.d"
            -c "${arg_SOURCE}" -o "${object}"
    DEPENDS "${arg_SOURCE}"
    DEPFILE "${object}.d"
    COMMENT "Building C object ${name}.o for mps2-an386"
    VERBATIM)
  add_custom_command(OUTPUT "${elf}"
    COMMAND "${GURAT_LLD}" "${libs}/crt0-semihost.o" "${object}"
            --start-group "${libs}/libc.a" "${libs}/libsemihost.a" --end-group
            "${libs}/libclang_rt.builtins.a"
            -L "${libs}" -T "${GURAT_MPS2_AN386_LINKER_SCRIPT}"
            -o "${elf}"
    # A new build of the libraries must link the program again.
    DEPENDS "${object}" "${GURAT_MPS2_AN386_LINKER_SCRIPT}"
            ${_gurat_cortex_m_link_inputs}
    COMMENT "Linking ${name}.elf for mps2-an386"
    VERBATIM)
  add_custom_target(${name} ALL DEPENDS "${elf}")

  set(check_args -DQEMU=${GURAT_QEMU_ARM} -DELF=${elf})
  if(DEFINED arg_STDOUT)
    list(APPEND check_args -DEXPECTED_STDOUT=${arg_STDOUT})
  endif()
  if(DEFINED arg_EXIT)
    list(APPEND check_args -DEXPECTED_EXIT=${arg_EXIT})
  endif()
  add_test(NAME ${name}
    COMMAND "${CMAKE_COMMAND}" ${check_args}
            -P "${PROJECT_SOURCE_DIR}/cmake/CheckQemuRun.cmake")
  set_tests_properties(${name} PROPERTIES
    LABELS mps2-an386
    WILL_FAIL ${arg_WILL_FAIL})
endfunction()
