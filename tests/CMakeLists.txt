# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

# All golden tests for the native target.
add_test(NAME golden-native
  COMMAND golden-runner --target native --gurat $<TARGET_FILE:gurat>
          "${CMAKE_CURRENT_SOURCE_DIR}/golden")

# All golden tests for the QEMU board mps2-an386.
if(GURAT_CORTEX_M_LIBS)
  add_test(NAME golden-mps2-an386
    COMMAND golden-runner --target mps2-an386 --gurat $<TARGET_FILE:gurat>
            "${CMAKE_CURRENT_SOURCE_DIR}/golden")
  set_tests_properties(golden-mps2-an386 PROPERTIES LABELS mps2-an386)
endif()

find_program(GURAT_SH sh REQUIRED)

# Programs that exit with 126 or 127. The golden runner cannot test them: the
# LLVM function that it uses reports these two codes as a program that did not
# start. So the shell compares the exit code.
foreach(Code 126 127)
  add_test(NAME run-exit-code-${Code}
    COMMAND "${GURAT_SH}" -c "\"$1\" run \"$2\"; test $? -eq ${Code}" sh
            $<TARGET_FILE:gurat>
            "${CMAKE_CURRENT_SOURCE_DIR}/run/exit-code-${Code}.gur")
endforeach()

# The program reads the input of gurat. 73 is the code of the letter I.
add_test(NAME run-reads-input
  COMMAND "${GURAT_SH}" -c "echo I | \"$1\" run \"$2\"; test $? -eq 73" sh
          $<TARGET_FILE:gurat>
          "${CMAKE_CURRENT_SOURCE_DIR}/run/read-input.gur")

# The program stops itself with SIGTERM. Then gurat stops with the same signal.
add_test(NAME run-raise
  COMMAND "${GURAT_SH}" -c "\"$1\" run \"$2\"; test $? -eq 143" sh
          $<TARGET_FILE:gurat> "${CMAKE_CURRENT_SOURCE_DIR}/run/raise.gur")

# Stop gurat with a signal while the program runs. The golden runner cannot
# send signals.
function(add_stop_signal_test Name Source Signal Receiver Exit)
  add_test(NAME run-stop-signal-${Name}
    COMMAND "${GURAT_SH}" "${CMAKE_CURRENT_SOURCE_DIR}/run/stop-signal.sh"
            $<TARGET_FILE:gurat> "${CMAKE_CURRENT_SOURCE_DIR}/run/${Source}"
            ${Signal} ${Receiver} ${Exit}
            "${CMAKE_CURRENT_BINARY_DIR}/run-stop-signal-${Name}")
  set_tests_properties(run-stop-signal-${Name} PROPERTIES TIMEOUT 120)
endfunction()

# The exit code of a program that a signal stops is 128 + the signal number.
add_stop_signal_test(hup stop-signal.gur HUP all 129)
add_stop_signal_test(int stop-signal.gur INT all 130)
add_stop_signal_test(quit stop-signal.gur QUIT all 131)
add_stop_signal_test(term stop-signal.gur TERM all 143)
add_stop_signal_test(int-only-gurat stop-signal.gur INT gurat 130)
add_stop_signal_test(term-only-gurat stop-signal.gur TERM gurat 143)
# A program can also continue after a signal. Then it gives the exit code.
add_stop_signal_test(handled stop-signal-handled.gur INT all 7)
add_stop_signal_test(then-abort stop-signal-then-abort.gur INT all 1)
set_tests_properties(run-stop-signal-then-abort PROPERTIES
  ENVIRONMENT "EXPECTED_ERROR=error: the program stopped: Aborted")
add_stop_signal_test(ignored stop-signal-ignored.gur HUP all 7)
set_tests_properties(run-stop-signal-ignored PROPERTIES
  ENVIRONMENT "IGNORED_SIGNAL=HUP")

# Write to a closed pipe.
function(add_closed_pipe_test Name Source Output)
  add_test(NAME run-closed-pipe-${Name}
    COMMAND "${GURAT_SH}" "${CMAKE_CURRENT_SOURCE_DIR}/run/closed-pipe.sh"
            $<TARGET_FILE:gurat> "${CMAKE_CURRENT_SOURCE_DIR}/run/${Source}"
            ${Output} "${CMAKE_CURRENT_BINARY_DIR}/run-closed-pipe-${Name}")
  set_tests_properties(run-closed-pipe-${Name} PROPERTIES TIMEOUT 120)
endfunction()

# The program writes to the pipe.
add_closed_pipe_test(program hello.gur stdout)
# The program stops with a signal, so gurat writes an error to the pipe.
add_closed_pipe_test(gurat abort.gur all)

# Call a C function that is not in the C library. The errors of LLD have the
# name of the temporary folder, so the golden runner cannot compare them.
add_test(NAME run-unknown-symbol
  COMMAND "${GURAT_SH}" -c
          "\"$1\" run unknown-symbol.gur 2>&1; echo \"exit code $?\"" sh
          $<TARGET_FILE:gurat>
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/run")
set_tests_properties(run-unknown-symbol PROPERTIES
  ENVIRONMENT "C_INCLUDE_PATH=."
  PASS_REGULAR_EXPRESSION
  "undefined symbol: not_in_the_c_library.*help: this version of Gurat can call only the functions of the C library.*exit code 2")

if(GURAT_CORTEX_M_LIBS)
  # QEMU exits with 0 after these signals, but gurat must stop with the signal.
  add_stop_signal_test(int-mps2-an386 stop-signal-mps2-an386.gur INT all 130)
  add_stop_signal_test(term-only-gurat-mps2-an386 stop-signal-mps2-an386.gur
    TERM gurat 143)
  # QEMU does not have a handler for this signal.
  add_stop_signal_test(quit-mps2-an386 stop-signal-mps2-an386.gur QUIT all 131)
  set_tests_properties(run-stop-signal-int-mps2-an386
    run-stop-signal-term-only-gurat-mps2-an386 run-stop-signal-quit-mps2-an386
    PROPERTIES LABELS mps2-an386 ENVIRONMENT "TARGET=mps2-an386")
  # QEMU has a handler also for a signal that gurat ignores, but the program
  # must continue until the next signal.
  add_stop_signal_test(ignored-mps2-an386 stop-signal-mps2-an386.gur TERM all
    143)
  set_tests_properties(run-stop-signal-ignored-mps2-an386 PROPERTIES
    LABELS mps2-an386 ENVIRONMENT "TARGET=mps2-an386;IGNORED_SIGNAL=HUP")

  # QEMU does not read the input of gurat, so the next command still gets it.
  add_test(NAME run-keeps-input-mps2-an386
    COMMAND "${GURAT_SH}" -c
            "echo input | { \"$1\" run \"$2\" --target mps2-an386; cat; }" sh
            $<TARGET_FILE:gurat> "${CMAKE_CURRENT_SOURCE_DIR}/run/hello.gur")
  set_tests_properties(run-keeps-input-mps2-an386 PROPERTIES
    LABELS mps2-an386
    PASS_REGULAR_EXPRESSION "^Hello\ninput\n$")

  # QEMU makes its stdout non-blocking. The next command must not get this
  # setting, because it would lose output when the reader is slow. The flag
  # O_NONBLOCK is 04000 in the last line. The first QEMU is not from gurat and
  # leaves the flag, the same as a QEMU that runs at the same time.
  add_test(NAME run-resets-non-blocking-output-mps2-an386
    COMMAND "${GURAT_SH}" -c
            "{ echo quit | qemu-system-arm -M none -display none -monitor stdio; grep flags /proc/self/fdinfo/1; \"$1\" run \"$2\" --target mps2-an386; grep flags /proc/self/fdinfo/1; } | cat"
            sh $<TARGET_FILE:gurat> "${CMAKE_CURRENT_SOURCE_DIR}/run/hello.gur")
  set_tests_properties(run-resets-non-blocking-output-mps2-an386 PROPERTIES
    LABELS mps2-an386
    PASS_REGULAR_EXPRESSION "flags:\t04001\nHello\nflags:\t01\n$")

  # The C library of the board declares functions that need an operating system,
  # but the program cannot link them.
  add_test(NAME run-needs-operating-system-mps2-an386
    COMMAND "${GURAT_SH}" -c
            "\"$1\" run needs-operating-system.gur --target mps2-an386 2>&1; echo \"exit code $?\""
            sh $<TARGET_FILE:gurat>
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/run")
  set_tests_properties(run-needs-operating-system-mps2-an386 PROPERTIES
    LABELS mps2-an386
    PASS_REGULAR_EXPRESSION
    "undefined symbol: fork.*help: .* a function that needs an operating system does not work on 'mps2-an386'. if a file is missing, .*build-cortex-m-libs.sh.*exit code 2")
else()
  # This gurat does not know where the Cortex-M libraries are.
  add_test(NAME build-no-cortex-m-libs
    COMMAND "${GURAT_SH}" -c
            "\"$1\" build hello.gur --target mps2-an386 2>&1; echo \"exit code $?\""
            sh $<TARGET_FILE:gurat>
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/run")
  set_tests_properties(build-no-cortex-m-libs PROPERTIES
    PASS_REGULAR_EXPRESSION
    "^error: cannot find the Cortex-M libraries.*help: run 'sh scripts/build-cortex-m-libs.sh.*-DGURAT_CORTEX_M_LIBS=.*exit code 2")
endif()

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
  gurat_add_style_test(check-format-tracked-c-files check-format.sh
    unformatted.cpp.txt 1 "src/main\\.c:2:" ENV ${_env}
    OPTIONS -DLAYOUT=GIT -DFILES=OFF -DNAME=main.c)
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

# The C programs on the QEMU board mps2-an386. They check the Cortex-M
# libraries, the linker script and the QEMU command without the compiler.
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
