#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Run clang-tidy with the rules of .clang-tidy. CI runs this script, and
# contributors can run it before they push.
#
# Usage: sh scripts/check-tidy.sh <build folder> [file...]
#
# The build folder must have compile_commands.json (all presets make it).
# With no files, the script checks all files in compile_commands.json.
#
# The script needs clang-tidy 23, because each major version has different
# checks. Set CLANG_TIDY and RUN_CLANG_TIDY to use different program paths.
#
# Exit codes: 0 = no findings, 1 = one or more findings, 2 = clang-tidy 23
# was not found.

set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
build=$1
shift

# Use the first program name that is installed. Ubuntu adds the major
# version to the names, Arch Linux does not.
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
*)
  echo "error: the tidy check needs clang-tidy 23, but found: $version" >&2
  echo "help: install clang-tidy 23, or set CLANG_TIDY to its path" >&2
  exit 2
  ;;
esac

# The config is given by its path, so that the result does not depend on
# the folder of the checked file.
if ! "$RUN_CLANG_TIDY" -quiet -clang-tidy-binary="$CLANG_TIDY" -p "$build" \
  -config-file="$root/.clang-tidy" "$@"; then
  exit 1
fi
