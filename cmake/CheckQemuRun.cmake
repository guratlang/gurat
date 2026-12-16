# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Run a program for the QEMU board mps2-an386, and check its output and its
# exit code.
#
# The semihosting console and the serial port go to stdout through one
# stdio character device. Without the device, QEMU writes the semihosting
# output to stderr. QEMU's own messages stay on stderr. When the program
# stops, QEMU exits with the exit code of the program.
#
# `gurat run` has the same QEMU command in src/gurat/driver/Driver.cpp. Change
# them together.
#
# Usage: cmake -DQEMU=<qemu-system-arm> -DELF=<program>
#              [-DEXPECTED_STDOUT=<file>] [-DEXPECTED_EXIT=<code>]
#              -P CheckQemuRun.cmake
#
# No EXPECTED_STDOUT means "no output". No EXPECTED_EXIT means 0.

if(NOT DEFINED EXPECTED_EXIT)
  set(EXPECTED_EXIT 0)
endif()
set(expected_stdout "")
if(DEFINED EXPECTED_STDOUT)
  file(READ "${EXPECTED_STDOUT}" expected_stdout)
endif()

# A program that does not stop (for example after a hard fault) must not
# stop the test run, so the run has a time limit.
execute_process(
  COMMAND "${QEMU}" -M mps2-an386 -display none -monitor none
          -chardev stdio,id=out,mux=on -serial chardev:out
          -semihosting-config enable=on,target=native,chardev=out
          -kernel "${ELF}"
  INPUT_FILE /dev/null
  TIMEOUT 30
  RESULT_VARIABLE exit_code
  OUTPUT_VARIABLE stdout
  ERROR_VARIABLE stderr)

# The cortex-m test preset shows the output of passing tests too, so the CI
# log shows what the program wrote.
message("QEMU stdout:\n${stdout}QEMU exit code: ${exit_code}")

if(NOT exit_code STREQUAL EXPECTED_EXIT)
  message(FATAL_ERROR
    "The exit code is '${exit_code}', but it must be '${EXPECTED_EXIT}'.\n"
    "stdout:\n${stdout}\nstderr:\n${stderr}")
endif()
if(NOT stdout STREQUAL expected_stdout)
  message(FATAL_ERROR
    "The output is not the expected output.\n"
    "Expected:\n${expected_stdout}\nActual:\n${stdout}\nstderr:\n${stderr}")
endif()
