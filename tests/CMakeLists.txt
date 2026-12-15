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

# Tests of the style check scripts. Each group runs only when version 23 of
# its tool is installed, because the scripts accept no other version.
set(_style "${CMAKE_CURRENT_SOURCE_DIR}/style")

# Find a tool and keep it only when it has the major version 23.
function(gurat_find_tool_23 var)
  find_program(${var} NAMES ${ARGN})
  if(${var})
    execute_process(COMMAND "${${var}}" --version
      OUTPUT_VARIABLE _version ERROR_QUIET)
    if(NOT _version MATCHES "version 23\\.")
      message(STATUS "${${var}} is not version 23: its tests are off")
      set(${var} "" PARENT_SCOPE)
    endif()
  endif()
endfunction()

# gurat_add_style_test(<name> <script> <source> <exit> <output regex>
#                      [ENV <var=value>...] [OPTIONS <-Dvar=value>...])
function(gurat_add_style_test name script source exit output)
  cmake_parse_arguments(PARSE_ARGV 5 _arg "" "" "ENV;OPTIONS")
  add_test(NAME ${name}
    COMMAND "${CMAKE_COMMAND}" -E env ${_arg_ENV}
            "${CMAKE_COMMAND}"
            "-DSCRIPT=${PROJECT_SOURCE_DIR}/scripts/${script}"
            "-DSOURCE=${_style}/${source}"
            "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/${name}"
            "-DREPOSITORY=${PROJECT_SOURCE_DIR}"
            "-DEXPECTED_EXIT=${exit}"
            "-DEXPECTED_OUTPUT=${output}"
            ${_arg_OPTIONS}
            -P "${_style}/CheckStyleScript.cmake")
endfunction()

gurat_find_tool_23(GURAT_CLANG_FORMAT clang-format-23 clang-format)
if(GURAT_CLANG_FORMAT)
  set(_env "CLANG_FORMAT=${GURAT_CLANG_FORMAT}")
  gurat_add_style_test(check-format-unformatted-file check-format.sh
    unformatted.cpp.txt 1 "main\\.cpp:2:" ENV ${_env})
  gurat_add_style_test(check-format-formatted-file check-format.sh
    formatted.cpp.txt 0 "^$" ENV ${_env})
  gurat_add_style_test(check-format-all-tracked-files check-format.sh
    unformatted.cpp.txt 1 "src/main\\.cpp:2:" ENV ${_env}
    OPTIONS -DLAYOUT=GIT -DFILES=OFF)
  gurat_add_style_test(check-format-no-git-repository check-format.sh
    unformatted.cpp.txt 2 "cannot list the files"
    ENV ${_env} "GIT_DIR=${CMAKE_CURRENT_BINARY_DIR}/no-git-repository"
    OPTIONS -DLAYOUT=NO_GIT -DFILES=OFF)
  gurat_add_style_test(check-format-wrong-version check-format.sh
    unformatted.cpp.txt 2 "needs clang-format 23.*22\\.1\\.0"
    ENV "CLANG_FORMAT=${_style}/clang-format-22.sh")
else()
  message(STATUS "clang-format 23 not found: the format script tests are off")
endif()

gurat_find_tool_23(GURAT_CLANG_TIDY clang-tidy-23 clang-tidy)
find_program(GURAT_RUN_CLANG_TIDY NAMES run-clang-tidy-23 run-clang-tidy)
if(GURAT_CLANG_TIDY AND GURAT_RUN_CLANG_TIDY)
  set(_env "CLANG_TIDY=${GURAT_CLANG_TIDY}"
           "RUN_CLANG_TIDY=${GURAT_RUN_CLANG_TIDY}")
  gurat_add_style_test(check-tidy-finding check-tidy.sh
    tidy-finding.cpp.txt 1 "main\\.cpp:4:.*modernize-use-nullptr"
    ENV ${_env} OPTIONS -DDATABASE=THIS_FILE)
  gurat_add_style_test(check-tidy-clean-file check-tidy.sh
    tidy-clean.cpp.txt 0 "" ENV ${_env} OPTIONS -DDATABASE=THIS_FILE)
  gurat_add_style_test(check-tidy-file-not-in-database check-tidy.sh
    tidy-finding.cpp.txt 1 "main\\.cpp:4:.*modernize-use-nullptr"
    ENV ${_env} OPTIONS -DDATABASE=OTHER_FILE)
  gurat_add_style_test(check-tidy-all-database-files check-tidy.sh
    tidy-finding.cpp.txt 1 "main\\.cpp:4:.*modernize-use-nullptr"
    ENV ${_env} OPTIONS -DDATABASE=THIS_FILE -DFILES=OFF)
  gurat_add_style_test(check-tidy-missing-database check-tidy.sh
    tidy-finding.cpp.txt 2 "no compile_commands\\.json"
    ENV ${_env} OPTIONS -DDATABASE=MISSING)
  gurat_add_style_test(check-tidy-no-build-folder check-tidy.sh
    tidy-finding.cpp.txt 2 "usage:" ENV ${_env} OPTIONS -DFILES=OFF)
  gurat_add_style_test(check-tidy-no-run-clang-tidy check-tidy.sh
    tidy-finding.cpp.txt 2 "run-clang-tidy"
    ENV "CLANG_TIDY=${GURAT_CLANG_TIDY}" "RUN_CLANG_TIDY=/nonexistent"
    OPTIONS -DDATABASE=THIS_FILE -DFILES=OFF)
  gurat_add_style_test(check-tidy-wrong-version check-tidy.sh
    tidy-finding.cpp.txt 2 "needs clang-tidy 23.*22\\.1\\.0"
    ENV "CLANG_TIDY=${_style}/clang-tidy-22.sh"
    OPTIONS -DDATABASE=THIS_FILE)
else()
  message(STATUS "clang-tidy 23 not found: the tidy script tests are off")
endif()
