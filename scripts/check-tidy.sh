#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Run clang-tidy with the rules of .clang-tidy. CI runs this script, and
# contributors can run it before they push.
#
# Usage: sh scripts/check-tidy.sh <build folder> [file...]
#
# The build folder must have compile_commands.json (all presets make it).
# With no files, the script checks all files in compile_commands.json. A
# given file does not have to be in compile_commands.json: clang-tidy then
# uses the command of a similar file.
#
# The script needs clang-tidy 23, because each major version has different
# checks. Set CLANG_TIDY and RUN_CLANG_TIDY to use different program paths.
#
# Exit codes: 0 = no findings, 1 = one or more findings, 2 = a set-up
# problem (for example clang-tidy 23 was not found).

set -eu

root=$(cd "$(dirname "$0")/.." && pwd)

fail() {
  echo "error: $1" >&2
  echo "help: $2" >&2
  exit 2
}

if [ $# -eq 0 ]; then
  echo "error: the build folder is missing" >&2
  echo "usage: sh scripts/check-tidy.sh <build folder> [file...]" >&2
  exit 2
fi
build=$1
shift
if [ ! -f "$build/compile_commands.json" ]; then
  fail "there is no compile_commands.json in '$build'" \
    "configure the build with Clang first, for example: CC=clang CXX=clang++ cmake --preset debug"
fi

# Ubuntu adds the major version to the program names, Arch Linux does not.
find_program() {
  if command -v "$1-23" >/dev/null 2>&1; then
    echo "$1-23"
  else
    echo "$1"
  fi
}
CLANG_TIDY=${CLANG_TIDY:-$(find_program clang-tidy)}
RUN_CLANG_TIDY=${RUN_CLANG_TIDY:-$(find_program run-clang-tidy)}

version=$("$CLANG_TIDY" --version 2>/dev/null) || version="no program"
case "$version" in
*"LLVM version 23."*) ;;
*) fail "the tidy check needs clang-tidy 23, but found: $version" \
  "install clang-tidy 23, or set CLANG_TIDY to its path" ;;
esac

# The config is given by its path, so that the result does not depend on
# the folder of the checked file.
config="$root/.clang-tidy"

if [ $# -gt 0 ]; then
  # clang-tidy itself, not run-clang-tidy: run-clang-tidy uses the file
  # names as patterns for the files in compile_commands.json, so a file
  # that is not there gives no check and no error.
  "$CLANG_TIDY" --quiet -p "$build" --config-file="$config" "$@" || exit 1
  exit 0
fi

if ! command -v "$RUN_CLANG_TIDY" >/dev/null 2>&1; then
  fail "the tidy check needs run-clang-tidy, but '$RUN_CLANG_TIDY' was not found" \
    "install clang-tidy 23, or set RUN_CLANG_TIDY to its path"
fi
"$RUN_CLANG_TIDY" -quiet -clang-tidy-binary="$CLANG_TIDY" -p "$build" \
  -config-file="$config" || exit 1
