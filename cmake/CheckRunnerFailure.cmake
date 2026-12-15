# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Run the golden runner on tests that must fail, and check that the runner
# exits with 1 and writes the expected report.
#
# Usage: cmake -DRUNNER=<runner> -DPROGRAM=<program> -DTESTS=<folder>
#              -DEXPECTED=<file> -P CheckRunnerFailure.cmake

execute_process(
  COMMAND "${RUNNER}" --gurat "${PROGRAM}" "${TESTS}"
  RESULT_VARIABLE exit_code
  OUTPUT_VARIABLE output
  ERROR_VARIABLE output)
file(READ "${EXPECTED}" expected)

if(NOT exit_code EQUAL 1)
  message(FATAL_ERROR
    "The runner exit code is '${exit_code}', but it must be 1. "
    "The runner wrote:\n${output}")
endif()
if(NOT output STREQUAL expected)
  message(FATAL_ERROR
    "The runner report is not the expected report.\n"
    "Expected:\n${expected}\nActual:\n${output}")
endif()
