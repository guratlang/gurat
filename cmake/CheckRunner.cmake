# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Run the golden runner on example tests, and check its exit code and its
# report. The check also makes sure that the runner did not change the
# example tests.
#
# Usage: cmake -DRUNNER=<runner> -DPROGRAM=<program> -DTESTS=<folder>
#              [-DOPTIONS=<runner options>] -DEXPECTED=<file>
#              -DEXIT=<exit code> -P CheckRunner.cmake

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

separate_arguments(Options UNIX_COMMAND "${OPTIONS}")
snapshot_folder("${TESTS}" Before)
execute_process(
  COMMAND "${RUNNER}" ${Options} --gurat "${PROGRAM}" "${TESTS}"
  RESULT_VARIABLE ExitCode
  OUTPUT_VARIABLE Output
  ERROR_VARIABLE Output)
snapshot_folder("${TESTS}" After)
file(READ "${EXPECTED}" Expected)

if(NOT ExitCode STREQUAL EXIT)
  message(FATAL_ERROR
    "The runner exit code is '${ExitCode}', but it must be ${EXIT}. "
    "The runner wrote:\n${Output}")
endif()
if(NOT Output STREQUAL Expected)
  message(FATAL_ERROR
    "The runner report is not the expected report.\n"
    "Expected:\n${Expected}\nActual:\n${Output}")
endif()
if(NOT After STREQUAL Before)
  message(FATAL_ERROR
    "The runner changed the test folder '${TESTS}'.\n"
    "Before:\n${Before}\nAfter:\n${After}")
endif()
