# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Run the golden runner on example tests, and check its exit code and its
# report. The check also makes sure that the runner did not change the
# example tests.
#
# Usage: cmake -DRUNNER=<runner> -DPROGRAM=<program> -DTESTS=<folder>
#              -DRUNNER_DATA=<folder of all self-tests>
#              [-DOPTIONS=<runner options>] -DEXPECTED=<file>
#              -DEXIT=<exit code> -P CheckRunner.cmake
#
# To check --bless, also give -DBLESSED=<folder> -DEXPECTED_AFTER=<file>
# -DWORK=<folder>. Then the script copies the tests to WORK and runs the
# runner on the copy with OPTIONS. The expected files (stdout.txt,
# stderr.txt, exit.txt) in the copy must then be the same as in BLESSED.
# Then the script runs the runner on the copy again with no options: it
# must pass, with the report in EXPECTED_AFTER.

# Make one text with the name and the SHA-256 hash of each file and folder
# below Folder.
function(snapshot_folder Folder OutVar)
  file(GLOB_RECURSE Entries LIST_DIRECTORIES true RELATIVE "${Folder}"
       "${Folder}/*")
  list(SORT Entries)
  set(Text "")
  foreach(Entry IN LISTS Entries)
    if(IS_DIRECTORY "${Folder}/${Entry}")
      string(APPEND Text "${Entry}/\n")
    else()
      file(SHA256 "${Folder}/${Entry}" Hash)
      string(APPEND Text "${Entry} ${Hash}\n")
    endif()
  endforeach()
  set(${OutVar} "${Text}" PARENT_SCOPE)
endfunction()

# Make one text with the name and the content of each expected file below
# Folder. The content is in hexadecimal, because file(READ) as text drops
# the CR of a CRLF line end.
function(expected_files Folder OutVar)
  file(GLOB_RECURSE Files RELATIVE "${Folder}" "${Folder}/*/stdout.txt"
       "${Folder}/*/stderr.txt" "${Folder}/*/exit.txt")
  list(SORT Files)
  set(Text "")
  foreach(File IN LISTS Files)
    file(READ "${Folder}/${File}" Content HEX)
    string(APPEND Text "=== ${File}\n${Content}\n")
  endforeach()
  set(${OutVar} "${Text}" PARENT_SCOPE)
endfunction()

# Run the runner and check its exit code and its report. A run with
# CheckFolder also checks that the test folder did not change.
function(check_run OptionText ExpectedFile ExpectedExit CheckFolder)
  separate_arguments(Options UNIX_COMMAND "${OptionText}")
  snapshot_folder("${TESTS}" Before)
  execute_process(
    COMMAND "${RUNNER}" --gurat "${PROGRAM}" "${TESTS}" ${Options}
    RESULT_VARIABLE ExitCode
    OUTPUT_VARIABLE Output
    ERROR_VARIABLE Output)
  snapshot_folder("${TESTS}" After)
  # A report can name a file of the self-tests by its absolute path.
  string(REPLACE "${RUNNER_DATA}" "$RUNNER" Output "${Output}")
  file(READ "${ExpectedFile}" Expected)

  if(NOT ExitCode STREQUAL ExpectedExit)
    message(FATAL_ERROR
      "The runner exit code is '${ExitCode}', but it must be "
      "${ExpectedExit}. The runner wrote:\n${Output}")
  endif()
  if(NOT Output STREQUAL Expected)
    message(FATAL_ERROR
      "The runner report is not the expected report.\n"
      "Expected:\n${Expected}\nActual:\n${Output}")
  endif()
  if(CheckFolder AND NOT After STREQUAL Before)
    message(FATAL_ERROR
      "The runner changed the test folder '${TESTS}'.\n"
      "Before:\n${Before}\nAfter:\n${After}")
  endif()
endfunction()

if(NOT DEFINED BLESSED)
  check_run("${OPTIONS}" "${EXPECTED}" "${EXIT}" ON)
  return()
endif()

# --bless writes into the test folder, so run it on a copy.
file(REMOVE_RECURSE "${WORK}")
file(COPY "${TESTS}/" DESTINATION "${WORK}")
set(TESTS "${WORK}")
check_run("${OPTIONS}" "${EXPECTED}" "${EXIT}" OFF)

expected_files("${WORK}" Actual)
expected_files("${BLESSED}" Expected)
if(NOT Actual STREQUAL Expected)
  message(FATAL_ERROR
    "The expected files after --bless are not correct.\n"
    "Expected:\n${Expected}\nActual:\n${Actual}")
endif()

check_run("" "${EXPECTED_AFTER}" 0 ON)
