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

# Tests of the pull request title script.
add_test(NAME pr-title
  COMMAND "${GURAT_SH}" "${CMAKE_CURRENT_SOURCE_DIR}/pr-title/run.sh"
          "${PROJECT_SOURCE_DIR}/scripts/check-pr-title.sh")
