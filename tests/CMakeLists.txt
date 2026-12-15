# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

# All golden tests for the native target.
add_test(NAME golden-native
  COMMAND golden-runner --gurat $<TARGET_FILE:gurat>
          "${CMAKE_CURRENT_SOURCE_DIR}/golden")

# Tests of the runner itself. They use the shell as the program under test,
# so that each test can make the output that it needs with a small script.
find_program(GURAT_SH sh REQUIRED)
add_test(NAME golden-runner-pass
  COMMAND golden-runner --gurat "${GURAT_SH}"
          "${CMAKE_CURRENT_SOURCE_DIR}/runner/pass")
add_test(NAME golden-runner-fail
  COMMAND "${CMAKE_COMMAND}"
          -DRUNNER=$<TARGET_FILE:golden-runner>
          "-DPROGRAM=${GURAT_SH}"
          "-DTESTS=${CMAKE_CURRENT_SOURCE_DIR}/runner/fail"
          "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/runner/fail/expected-output.txt"
          -P "${PROJECT_SOURCE_DIR}/cmake/CheckRunnerFailure.cmake")

# The C programs on the QEMU board mps2-an386. They check the Cortex-M
# libraries, the linker script and the QEMU command before the compiler can
# make programs for this target.
if(GURAT_CORTEX_M_LIBS)
  gurat_add_mps2_an386_test(c-hello-mps2-an386
    SOURCE "${PROJECT_SOURCE_DIR}/reference/hello.c"
    STDOUT "${PROJECT_SOURCE_DIR}/reference/hello.stdout.txt")
  gurat_add_mps2_an386_test(c-exit-code-mps2-an386
    SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/cortex-m/exit-code.c"
    EXIT 3)
  # The check must fail when the exit code or the output is wrong.
  gurat_add_mps2_an386_test(c-wrong-exit-mps2-an386
    SOURCE "${PROJECT_SOURCE_DIR}/reference/hello.c"
    STDOUT "${PROJECT_SOURCE_DIR}/reference/hello.stdout.txt"
    EXIT 1
    WILL_FAIL)
  gurat_add_mps2_an386_test(c-wrong-output-mps2-an386
    SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/cortex-m/exit-code.c"
    STDOUT "${PROJECT_SOURCE_DIR}/reference/hello.stdout.txt"
    EXIT 3
    WILL_FAIL)
endif()
