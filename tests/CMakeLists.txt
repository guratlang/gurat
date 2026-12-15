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

# Tests of the style check scripts. Each group runs only when its tool is
# installed.
find_program(GURAT_CLANG_FORMAT NAMES clang-format-23 clang-format)
if(GURAT_CLANG_FORMAT)
  set(_style "${CMAKE_CURRENT_SOURCE_DIR}/style")
  add_test(NAME check-format-unformatted-file
    COMMAND "${CMAKE_COMMAND}"
            "-DSCRIPT=${PROJECT_SOURCE_DIR}/scripts/check-format.sh"
            "-DSOURCE=${_style}/unformatted.cpp.txt"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/check-format-unformatted-file"
            -DEXPECTED_EXIT=1
            "-DEXPECTED_OUTPUT=main\\.cpp:2:"
            -P "${_style}/CheckStyleScript.cmake")
  add_test(NAME check-format-all-tracked-files
    COMMAND "${CMAKE_COMMAND}"
            "-DSCRIPT=${PROJECT_SOURCE_DIR}/scripts/check-format.sh"
            "-DSOURCE=${_style}/unformatted.cpp.txt"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/check-format-all-tracked-files"
            "-DREPOSITORY=${PROJECT_SOURCE_DIR}"
            -DEXPECTED_EXIT=1
            "-DEXPECTED_OUTPUT=src/main\\.cpp:2:"
            -P "${_style}/CheckStyleScript.cmake")
  add_test(NAME check-format-wrong-version
    COMMAND "${CMAKE_COMMAND}" -E env
            "CLANG_FORMAT=${_style}/clang-format-22.sh"
            "${CMAKE_COMMAND}"
            "-DSCRIPT=${PROJECT_SOURCE_DIR}/scripts/check-format.sh"
            "-DSOURCE=${_style}/unformatted.cpp.txt"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/check-format-wrong-version"
            -DEXPECTED_EXIT=2
            "-DEXPECTED_OUTPUT=needs clang-format 23.*22\\.1\\.0"
            -P "${_style}/CheckStyleScript.cmake")
else()
  message(STATUS "clang-format not found: the format script tests are off")
endif()

find_program(GURAT_CLANG_TIDY NAMES clang-tidy-23 clang-tidy)
if(GURAT_CLANG_TIDY)
  set(_style "${CMAKE_CURRENT_SOURCE_DIR}/style")
  add_test(NAME check-tidy-finding
    COMMAND "${CMAKE_COMMAND}"
            "-DSCRIPT=${PROJECT_SOURCE_DIR}/scripts/check-tidy.sh"
            "-DSOURCE=${_style}/tidy-finding.cpp.txt"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/check-tidy-finding"
            -DCOMPILE_DATABASE=ON
            -DEXPECTED_EXIT=1
            "-DEXPECTED_OUTPUT=main\\.cpp:4:.*modernize-use-nullptr"
            -P "${_style}/CheckStyleScript.cmake")
  add_test(NAME check-tidy-wrong-version
    COMMAND "${CMAKE_COMMAND}" -E env
            "CLANG_TIDY=${_style}/clang-tidy-22.sh"
            "${CMAKE_COMMAND}"
            "-DSCRIPT=${PROJECT_SOURCE_DIR}/scripts/check-tidy.sh"
            "-DSOURCE=${_style}/tidy-finding.cpp.txt"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/check-tidy-wrong-version"
            -DCOMPILE_DATABASE=ON
            -DEXPECTED_EXIT=2
            "-DEXPECTED_OUTPUT=needs clang-tidy 23.*22\\.1\\.0"
            -P "${_style}/CheckStyleScript.cmake")
else()
  message(STATUS "clang-tidy not found: the tidy script tests are off")
endif()
