# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

# All golden tests for the native target.
add_test(NAME golden-native
  COMMAND golden-runner --target native --gurat $<TARGET_FILE:gurat>
          "${CMAKE_CURRENT_SOURCE_DIR}/golden")

# Tests of the runner itself. They use the shell as the program under test,
# so that each test can make the output that it needs with a small script.
# Each test runs the runner on a folder of example tests and checks the exit
# code and the report of the runner.
#
# add_runner_test(<name> TESTS <folder> EXPECTED <report file> EXIT <code>
#                 [OPTIONS <runner option>...]
#                 [BLESSED <folder> EXPECTED_AFTER <report file>])
#
# With BLESSED, the test runs the runner on a copy of the tests, checks the
# expected files against BLESSED, and runs the runner again (see
# CheckRunner.cmake).
find_program(GURAT_SH sh REQUIRED)
function(add_runner_test Name)
  cmake_parse_arguments(PARSE_ARGV 1 Arg ""
    "TESTS;EXPECTED;EXIT;BLESSED;EXPECTED_AFTER" "OPTIONS")
  list(JOIN Arg_OPTIONS " " Options)
  set(BlessArgs "")
  if(Arg_BLESSED)
    set(BlessArgs
      "-DBLESSED=${CMAKE_CURRENT_SOURCE_DIR}/runner/${Arg_BLESSED}"
      "-DEXPECTED_AFTER=${CMAKE_CURRENT_SOURCE_DIR}/runner/${Arg_EXPECTED_AFTER}"
      "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/runner-${Name}")
  endif()
  add_test(NAME golden-runner-${Name}
    COMMAND "${CMAKE_COMMAND}"
            -DRUNNER=$<TARGET_FILE:golden-runner>
            "-DPROGRAM=${GURAT_SH}"
            "-DRUNNER_DATA=${CMAKE_CURRENT_SOURCE_DIR}/runner"
            "-DTESTS=${CMAKE_CURRENT_SOURCE_DIR}/runner/${Arg_TESTS}"
            "-DOPTIONS=${Options}"
            "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/runner/${Arg_EXPECTED}"
            -DEXIT=${Arg_EXIT}
            ${BlessArgs}
            -P "${PROJECT_SOURCE_DIR}/cmake/CheckRunner.cmake")
endfunction()

add_runner_test(pass TESTS pass EXPECTED pass.txt EXIT 0)
# The example test 'env' removes one of these variables and keeps the other.
set_tests_properties(golden-runner-pass PROPERTIES
  ENVIRONMENT "GURAT_TEST_CLEAR=present;GURAT_TEST_KEEP=kept")
add_runner_test(fail TESTS fail EXPECTED fail.txt EXIT 1)
add_runner_test(filter TESTS pass EXPECTED filter.txt EXIT 0
  OPTIONS --filter work)
add_runner_test(bless TESTS bless EXPECTED bless.txt EXIT 0
  OPTIONS --bless BLESSED blessed EXPECTED_AFTER bless-after.txt)
add_runner_test(usage-filter TESTS pass EXPECTED usage-filter.txt EXIT 2
  OPTIONS --filter)
add_runner_test(usage-target TESTS pass EXPECTED usage-target.txt EXIT 2
  OPTIONS --target)
# A test that still fails after --bless keeps its expected files. The check
# that the test folder does not change proves it.
add_runner_test(bless-fail TESTS bless-fail EXPECTED bless-fail.txt EXIT 1
  OPTIONS --bless)
add_runner_test(usage-target-unknown TESTS pass
  EXPECTED usage-target-unknown.txt EXIT 2 OPTIONS --target Native)
# The last --gurat option wins, so this one replaces the shell.
add_runner_test(usage-program TESTS pass EXPECTED usage-program.txt EXIT 2
  OPTIONS --gurat /no/such/gurat)
add_runner_test(usage-program-cannot-start TESTS pass
  EXPECTED usage-program-cannot-start.txt EXIT 2
  OPTIONS --gurat "${CMAKE_CURRENT_SOURCE_DIR}/runner/cannot-start.sh")
add_runner_test(usage-no-tests-filter TESTS pass
  EXPECTED usage-no-tests-filter.txt EXIT 2 OPTIONS --filter no-such-test)
add_runner_test(usage-no-tests-target TESTS pass
  EXPECTED usage-no-tests-target.txt EXIT 2 OPTIONS --target mps2-an386)
add_runner_test(target-native TESTS target EXPECTED target-native.txt EXIT 0)
add_runner_test(target-mps2-an386 TESTS target EXPECTED target-mps2-an386.txt
  EXIT 0 OPTIONS --target mps2-an386)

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

# Tests of the pull request title script.
add_test(NAME pr-title
  COMMAND "${GURAT_SH}" "${CMAKE_CURRENT_SOURCE_DIR}/pr-title/run.sh"
          "${PROJECT_SOURCE_DIR}/scripts/check-pr-title.sh")
