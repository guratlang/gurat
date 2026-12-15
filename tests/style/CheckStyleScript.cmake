# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Run a style check script on one source file in a new work folder, and check
# the exit code and the output of the script.
#
# Usage: cmake -DSCRIPT=<script> -DSOURCE=<file> -DWORK=<folder>
#              -DEXPECTED_EXIT=<code> -DEXPECTED_OUTPUT=<regex>
#              [-DCOMPILE_DATABASE=ON] [-DREPOSITORY=<root>]
#              -P CheckStyleScript.cmake
#
# The source files have the extension .txt, so that the style checks of the
# repository do not check them. This script copies the file as main.cpp.
# With COMPILE_DATABASE, the script makes compile_commands.json in the work
# folder and gives the work folder to the check script as its first argument.
#
# With REPOSITORY, the work folder becomes a new git repository with a copy
# of the check script and the style configs of <root>, and the source file is
# src/main.cpp. Then the check script gets no file arguments, so that it
# must find the files itself.

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

if(REPOSITORY)
  get_filename_component(script_name "${SCRIPT}" NAME)
  file(MAKE_DIRECTORY "${WORK}/scripts" "${WORK}/src")
  file(COPY_FILE "${SCRIPT}" "${WORK}/scripts/${script_name}")
  file(COPY_FILE "${REPOSITORY}/.clang-format" "${WORK}/.clang-format")
  file(COPY_FILE "${SOURCE}" "${WORK}/src/main.cpp")
  set(SCRIPT "${WORK}/scripts/${script_name}")
  foreach(git_args IN ITEMS "init;--quiet" "add;--all")
    execute_process(COMMAND git ${git_args}
      WORKING_DIRECTORY "${WORK}" COMMAND_ERROR_IS_FATAL ANY)
  endforeach()
else()
  file(COPY_FILE "${SOURCE}" "${WORK}/main.cpp")
  # Configs next to the file that turn off all checks. The check scripts
  # must use the configs of the repository, not the configs that are
  # nearest to the checked file.
  file(WRITE "${WORK}/.clang-format" "DisableFormat: true\n")
  file(WRITE "${WORK}/.clang-tidy" "Checks: '-*'\n")
endif()

set(args)
if(COMPILE_DATABASE)
  file(WRITE "${WORK}/compile_commands.json" "[
  {
    \"directory\": \"${WORK}\",
    \"file\": \"${WORK}/main.cpp\",
    \"arguments\": [\"clang++\", \"-std=c++23\", \"-c\", \"main.cpp\"]
  }
]
")
  list(APPEND args "${WORK}")
endif()
if(NOT REPOSITORY)
  list(APPEND args "${WORK}/main.cpp")
endif()

execute_process(
  COMMAND sh "${SCRIPT}" ${args}
  WORKING_DIRECTORY "${WORK}"
  INPUT_FILE /dev/null
  RESULT_VARIABLE exit_code
  OUTPUT_VARIABLE output
  ERROR_VARIABLE output)

if(NOT exit_code STREQUAL EXPECTED_EXIT)
  message(FATAL_ERROR
    "The exit code is '${exit_code}', but it must be ${EXPECTED_EXIT}. "
    "The script wrote:\n${output}")
endif()
if(NOT output MATCHES "${EXPECTED_OUTPUT}")
  message(FATAL_ERROR
    "The output does not match '${EXPECTED_OUTPUT}'. "
    "The script wrote:\n${output}")
endif()
