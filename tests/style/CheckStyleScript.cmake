# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Run a style check script on one source file in a new work folder, and check
# the exit code and the output of the script.
#
# Usage: cmake -DSCRIPT=<script> -DSOURCE=<file> -DWORK=<folder>
#              -DEXPECTED_EXIT=<code> -DEXPECTED_OUTPUT=<regex>
#              [-DLAYOUT=FILE|GIT|NO_GIT] [-DREPOSITORY=<root>]
#              [-DDATABASE=NONE|THIS_FILE|OTHER_FILE|MISSING]
#              [-DFILES=ON|OFF] [-DNAME=<file name>] -P CheckStyleScript.cmake
#
# The source files have the extension .txt, so that the style checks of the
# repository do not check them.
#
# LAYOUT:
#   FILE (default): the work folder has the source file as main.cpp, and
#     configs that turn off all checks. The check scripts must use the
#     configs of the repository, not the configs that are nearest to the
#     checked file.
#   GIT: the work folder becomes a new git repository with a copy of the
#     check script and the style configs of REPOSITORY, and the source file
#     is src/main.cpp.
#   NO_GIT: the same as GIT, but the work folder is not a git repository.
#
# DATABASE (the work folder is the build folder, the first argument):
#   NONE (default): the script gets no build folder.
#   THIS_FILE: compile_commands.json has a command for main.cpp.
#   OTHER_FILE: compile_commands.json has a command only for other.cpp.
#   MISSING: the build folder has no compile_commands.json.
#
# FILES: ON (default) gives the source file to the script. OFF gives no
# files, so that the script must find the files itself.
#
# NAME: the name of the copied source file (default: main.cpp).

if(NOT LAYOUT)
  set(LAYOUT FILE)
endif()
if(NOT DATABASE)
  set(DATABASE NONE)
endif()
if(NOT DEFINED FILES)
  set(FILES ON)
endif()
if(NOT NAME)
  set(NAME main.cpp)
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

if(LAYOUT STREQUAL "FILE")
  set(checked "${WORK}/${NAME}")
  file(WRITE "${WORK}/.clang-format" "DisableFormat: true\n")
  file(WRITE "${WORK}/.clang-tidy" "Checks: '-*'\n")
else()
  set(checked "${WORK}/src/${NAME}")
  get_filename_component(script_name "${SCRIPT}" NAME)
  file(MAKE_DIRECTORY "${WORK}/scripts" "${WORK}/src")
  file(COPY_FILE "${SCRIPT}" "${WORK}/scripts/${script_name}")
  file(COPY_FILE "${REPOSITORY}/.clang-format" "${WORK}/.clang-format")
  file(COPY_FILE "${REPOSITORY}/.clang-tidy" "${WORK}/.clang-tidy")
  set(SCRIPT "${WORK}/scripts/${script_name}")
endif()
file(COPY_FILE "${SOURCE}" "${checked}")
if(LAYOUT STREQUAL "GIT")
  foreach(git_args IN ITEMS "init;--quiet" "add;--all")
    execute_process(COMMAND git ${git_args}
      WORKING_DIRECTORY "${WORK}" COMMAND_ERROR_IS_FATAL ANY)
  endforeach()
endif()

set(args)
if(NOT DATABASE STREQUAL "NONE")
  if(DATABASE STREQUAL "THIS_FILE")
    set(database_file "main.cpp")
  elseif(DATABASE STREQUAL "OTHER_FILE")
    set(database_file "other.cpp")
  endif()
  if(database_file)
    file(WRITE "${WORK}/compile_commands.json" "[
  {
    \"directory\": \"${WORK}\",
    \"file\": \"${WORK}/${database_file}\",
    \"arguments\": [\"clang++\", \"-std=c++23\", \"-c\", \"${database_file}\"]
  }
]
")
  endif()
  list(APPEND args "${WORK}")
endif()
if(FILES)
  list(APPEND args "${checked}")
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
