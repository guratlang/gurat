# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

# In this version, gurat makes programs only on Linux. On other systems, run
# only the golden tests that import no C header and link no program.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_test(NAME golden-frontend
    COMMAND golden-runner --gurat $<TARGET_FILE:gurat>
            "${CMAKE_CURRENT_SOURCE_DIR}/golden/frontend")
  # The source file is correct, so the error comes after the front end.
  foreach(Command build run)
    add_test(NAME ${Command}-not-on-linux
      COMMAND gurat ${Command}
              "${CMAKE_CURRENT_SOURCE_DIR}/run/exit-code-126.gur")
    set_tests_properties(${Command}-not-on-linux PROPERTIES
      PASS_REGULAR_EXPRESSION
      "^error: this version of Gurat can make programs only on Linux\r?\nhelp: ")
  endforeach()
  return()
endif()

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

# Tests of the benchmark gate: `benchmark-harness check` compares made-up
# results with a made-up baseline.
function(add_benchmark_check_test Name Results Output)
  add_test(NAME benchmark-check-${Name}
    COMMAND "${GURAT_SH}" -c
            "\"$1\" check baseline.json \"$2\" 2>&1; echo \"exit code $?\""
            sh $<TARGET_FILE:benchmark-harness> ${Results}
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/benchmark")
  set_tests_properties(benchmark-check-${Name} PROPERTIES
    PASS_REGULAR_EXPRESSION "${Output}")
endfunction()

add_benchmark_check_test(size-11-percent-worse size-11-percent-worse.json
  "WORSE hello native size-bytes: 1887, baseline 1700 \\(\\+11\\.0%\\)\n.*exit code 1\n$")
add_benchmark_check_test(instructions-11-percent-worse
  instructions-11-percent-worse.json
  "WORSE hello native instructions: 111000, baseline 100000 \\(\\+11\\.0%\\)\n.*exit code 1\n$")
# The limit itself is not worse, and a smaller number is better.
add_benchmark_check_test(size-10-percent-worse size-10-percent-worse.json
  "^OK hello native size-bytes: 1870, baseline 1700 \\(\\+10\\.0%\\)\nOK hello native instructions: 100000, baseline 100000 \\(\\+0\\.0%\\)\nOK hello mps2-an386 size-bytes: 900, baseline 1100 \\(-18\\.2%\\)\nexit code 0\n$")
# A number that goes away must not pass the gate.
add_benchmark_check_test(missing-number missing-number.json
  "MISSING hello native instructions: no result, baseline 100000\n.*exit code 1\n$")
# A new benchmark needs a baseline, because the gate cannot check it without
# one.
add_benchmark_check_test(new-pair new-pair.json
  "NEW new-pair mps2-an386 size-bytes: 1100, no baseline\n.*exit code 1\n$")
add_benchmark_check_test(no-result-file no-such-file.json
  "^error: cannot read 'no-such-file.json': .*exit code 2\n$")
add_benchmark_check_test(zero zero.json
  "^error: cannot read 'zero.json': .*above 0.*exit code 2\n$")
# Two pairs with the same file name have the same numbers. The gate must not
# examine only the first pair.
add_benchmark_check_test(duplicate duplicate.json
  "^error: cannot read 'duplicate.json': hello native size-bytes occurs two times\nexit code 2\n$")
add_benchmark_check_test(no-json ../run/hello.gur
  "^error: cannot read '../run/hello.gur': .*exit code 2\n$")

add_test(NAME benchmark-usage
  COMMAND "${GURAT_SH}" -c
          "for Words in '' compare check 'check a.json'; do \"$1\" $Words 2>&1; echo \"exit code $?\"; done"
          sh $<TARGET_FILE:benchmark-harness>)
set_tests_properties(benchmark-usage PROPERTIES
  PASS_REGULAR_EXPRESSION
  "^error: the command is missing\nusage: [^\n]*\n[^\n]*\n[^\n]*\nexit code 2\nerror: unknown command 'compare'\nusage: [^\n]*\n[^\n]*\n[^\n]*\nexit code 2\nerror: check needs a baseline file and a result file\nusage: [^\n]*\n[^\n]*\n[^\n]*\nexit code 2\nerror: check needs [^\n]*\nusage: [^\n]*\n[^\n]*\n[^\n]*\nexit code 2\n$")

# add_benchmark_measure_test(<name> <arguments> <output regex>)
function(add_benchmark_measure_test Name Arguments Output)
  add_test(NAME benchmark-measure-${Name}
    COMMAND "${GURAT_SH}" -c
            "\"$1\" measure --gurat \"$2\" ${Arguments} 2>&1; echo \"exit code $?\""
            sh $<TARGET_FILE:benchmark-harness> $<TARGET_FILE:gurat>
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/benchmark")
  set_tests_properties(benchmark-measure-${Name} PROPERTIES
    PASS_REGULAR_EXPRESSION "${Output}")
endfunction()

# Valgrind counts the instructions of native programs.
find_program(GURAT_VALGRIND valgrind)
if(GURAT_VALGRIND)
  # The size is text and data, without bss. The instruction count starts at
  # main, so it does not have the dynamic loader.
  add_benchmark_measure_test(native known-numbers.gur
    "\\| known-numbers \\| native \\| size-bytes \\| 4[0-9][0-9][0-9] \\| 5[0-9][0-9][0-9] \\| 0\\.[78][0-9] \\|\n\\| known-numbers \\| native \\| instructions \\| [0-9][0-9][0-9][0-9] \\| 2 \\| [0-9]+\\.[0-9][0-9] \\|\nexit code 0\n$")
  # The environment of the user does not change the count. Valgrind would count
  # nothing with this variable.
  set_tests_properties(benchmark-measure-native PROPERTIES
    ENVIRONMENT "VALGRIND_OPTS=--instr-atstart=no")
  # The harness writes the same numbers into the JSON file. `check` reads them.
  add_benchmark_measure_test(json
    "--json \"${CMAKE_CURRENT_BINARY_DIR}/benchmark-measure.json\" known-numbers.gur \"${PROJECT_SOURCE_DIR}/reference/hello.gur\" && cat \"${CMAKE_CURRENT_BINARY_DIR}/benchmark-measure.json\" && \"$1\" check known-numbers.json \"${CMAKE_CURRENT_BINARY_DIR}/benchmark-measure.json\""
    "\"benchmark\":\"known-numbers\",\"c\":2,\"gurat\":[0-9]+,\"number\":\"instructions\",\"target\":\"native\"},\n.*OK known-numbers native size-bytes: 4[0-9]+, baseline 4[0-9]+ .*OK known-numbers native instructions: .*OK hello native size-bytes: 1[0-9]+, .*OK hello native instructions: .*exit code 0\n$")
  # A program that fails can do less work, so its numbers have no meaning.
  add_benchmark_measure_test(exit-code exit-code.gur
    "^error: '.*' failed: the exit code is 7\nexit code 2\n$")
  # Valgrind writes a core file of a program that crashes into the current
  # folder, when the system permits core files.
  add_test(NAME benchmark-measure-crash
    COMMAND "${GURAT_SH}" -c
            "rm -rf \"$4\" && mkdir \"$4\" && cd \"$4\" && ulimit -S -c \"$(ulimit -H -c)\"; \"$1\" measure --gurat \"$2\" \"$3\" 2>&1; echo \"exit code $?\"; ls -A"
            sh $<TARGET_FILE:benchmark-harness> $<TARGET_FILE:gurat>
            "${CMAKE_CURRENT_SOURCE_DIR}/benchmark/crash.gur"
            "${CMAKE_CURRENT_BINARY_DIR}/benchmark-crash")
  set_tests_properties(benchmark-measure-crash PROPERTIES
    PASS_REGULAR_EXPRESSION "Illegal opcode.*error: '.*' failed: .*\nexit code 2\n$")
else()
  message(STATUS "valgrind not found: the native benchmark tests are off")
endif()

if(GURAT_VALGRIND AND GURAT_CORTEX_M_LIBS)
  # The C program has the same size as the program from GuratCortexM.cmake. The
  # two must use the same build commands.
  add_test(NAME benchmark-measure-mps2-an386
    COMMAND "${GURAT_SH}" -c
            "set -- \"$1\" \"$2\" $(\"$3\" \"$4\" | tail -n 1) && echo \"expected $(($3 + $4))\" && \"$1\" measure --gurat \"$2\" --target native --target mps2-an386 \"${PROJECT_SOURCE_DIR}/reference/hello.gur\" | tee benchmark-mps2-an386.txt && grep \"| hello | mps2-an386 | size-bytes | [0-9]* | $(($3 + $4)) |\" benchmark-mps2-an386.txt && grep \"| hello | native | instructions |\" benchmark-mps2-an386.txt"
            sh $<TARGET_FILE:benchmark-harness> $<TARGET_FILE:gurat>
            "${LLVM_TOOLS_BINARY_DIR}/llvm-size"
            "${CMAKE_CURRENT_BINARY_DIR}/c-hello-mps2-an386.elf")
  set_tests_properties(benchmark-measure-mps2-an386 PROPERTIES
    LABELS mps2-an386)
endif()

# The error of the compiler is in front of the error of the harness.
add_benchmark_measure_test(gurat-error ../run/unknown-symbol.gur
  "unknown-symbol.h.*error: '.*' failed: the exit code is 1\nexit code 2\n$")
add_benchmark_measure_test(no-c-reference no-c-reference.gur
  "no-c-reference\\.c.*error: '.*' failed: the exit code is 1\nexit code 2\n$")

# The harness removes its temporary folder also after an error.
add_test(NAME benchmark-measure-temporary-folder
  COMMAND "${GURAT_SH}" -c
          "rm -rf \"$3\" && mkdir \"$3\" && TMPDIR=$3 \"$1\" measure --gurat \"$2\" no-c-reference.gur 2>&1; ls -A \"$3\" | wc -l"
          sh $<TARGET_FILE:benchmark-harness> $<TARGET_FILE:gurat>
          "${CMAKE_CURRENT_BINARY_DIR}/benchmark-temporary-folder"
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/benchmark")
set_tests_properties(benchmark-measure-temporary-folder PROPERTIES
  PASS_REGULAR_EXPRESSION
  "/benchmark-temporary-folder/.*exit code is 1\n0\n$")

add_test(NAME benchmark-time-json-error
  COMMAND "${GURAT_SH}" -c
          "\"$1\" time --gurat \"$2\" --runs 1 --json /nonexistent/a.json wait.gur 2>&1; echo \"exit code $?\""
          sh $<TARGET_FILE:benchmark-harness> $<TARGET_FILE:gurat>
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/benchmark")
set_tests_properties(benchmark-time-json-error PROPERTIES
  PASS_REGULAR_EXPRESSION
  "error: cannot write '/nonexistent/a.json': .*exit code 2\n$")

add_test(NAME benchmark-measure-no-valgrind
  COMMAND "${GURAT_SH}" -c
          "PATH=/nonexistent; \"$1\" measure --gurat \"$2\" exit-code.gur 2>&1; echo \"exit code $?\""
          sh $<TARGET_FILE:benchmark-harness> $<TARGET_FILE:gurat>
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/benchmark")
set_tests_properties(benchmark-measure-no-valgrind PROPERTIES
  PASS_REGULAR_EXPRESSION
  "^error: cannot find valgrind\nhelp: install valgrind .*\nexit code 2\n$")

add_test(NAME benchmark-measure-usage
  COMMAND "${GURAT_SH}" -c
          "for Words in '' '--gurat' '--gurat gurat' '--gurat gurat --target Native a.gur' '--gurat gurat --json' '--gurat gurat --jsn a.gur'; do \"$1\" measure $Words 2>&1 | head -n 1; done"
          sh $<TARGET_FILE:benchmark-harness>)
set_tests_properties(benchmark-measure-usage PROPERTIES
  PASS_REGULAR_EXPRESSION
  "^error: --gurat is missing\nerror: --gurat needs a program path\nerror: no Gurat file\nerror: unknown target 'Native'\nerror: --json needs a file path\nerror: unknown option '--jsn'\n$")

# An empty value is usually a shell variable that is not set. The table goes to
# stdout, so "-" has no use.
add_test(NAME benchmark-measure-no-value
  COMMAND "${GURAT_SH}" -c
          "\"$1\" measure --gurat gurat --json '' a.gur 2>&1 | head -n 1; \"$1\" measure --gurat gurat --json - a.gur 2>&1 | head -n 1; \"$1\" time --gurat gurat --runs '' a.gur 2>&1 | head -n 1"
          sh $<TARGET_FILE:benchmark-harness>)
set_tests_properties(benchmark-measure-no-value PROPERTIES
  PASS_REGULAR_EXPRESSION
  "^error: --json needs a file path\nerror: --json needs a file path\nerror: --runs needs a number\n$")

# The median run time of the C program is a known number, 20 ms, and the Gurat
# program is faster. The baselines are high, because CI can be slow.
add_test(NAME benchmark-time
  COMMAND "${GURAT_SH}" -c
          "\"$1\" time --gurat \"$2\" --runs 3 --json \"$3\" wait.gur 2>&1 && \"$1\" check wait.json \"$3\"; echo \"exit code $?\""
          sh $<TARGET_FILE:benchmark-harness> $<TARGET_FILE:gurat>
          "${CMAKE_CURRENT_BINARY_DIR}/benchmark-time.json"
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/benchmark")
set_tests_properties(benchmark-time PROPERTIES
  PASS_REGULAR_EXPRESSION
  "\\| --- \\|[^\n]*\n\\| wait \\| native \\| compile-time-us \\| [0-9]+ \\| [0-9]+ \\| [0-9.]+ \\|\n\\| wait \\| native \\| run-time-us \\| [0-9]+ \\| [2-9][0-9][0-9][0-9][0-9] \\| 0\\.[0-9]+ \\|\nOK wait native compile-time-us: .*\nOK wait native run-time-us: .*\nexit code 0\n$")
add_test(NAME benchmark-time-usage
  COMMAND "${GURAT_SH}" -c
          "for Words in '--runs 0 a.gur' '--runs x a.gur' '--target native a.gur'; do \"$1\" time --gurat gurat $Words 2>&1 | head -n 1; done; \"$1\" measure --gurat gurat --runs 3 a.gur 2>&1 | head -n 1"
          sh $<TARGET_FILE:benchmark-harness>)
set_tests_properties(benchmark-time-usage PROPERTIES
  PASS_REGULAR_EXPRESSION
  "^error: --runs needs a number above 0, not '0'\nerror: --runs needs a number above 0, not 'x'\nerror: unknown option '--target'\nerror: unknown option '--runs'\n$")
