#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Check that C and C++ files have the format of .clang-format. CI runs this script,
# and contributors can run it before they push.
#
# Usage: sh scripts/check-format.sh [file...]
#
# With no files, the script checks all C and C++ files that git tracks.
#
# The script needs clang-format 23, because each major version formats some
# code differently. Set CLANG_FORMAT to use a different program path.
#
# Exit codes: 0 = all files have the correct format, 1 = one or more files
# do not have the correct format, 2 = a set-up problem (for example
# clang-format 23 was not found).

set -eu

root=$(cd "$(dirname "$0")/.." && pwd)

fail() {
  echo "error: $1" >&2
  echo "help: $2" >&2
  exit 2
}

# Ubuntu adds the major version to the program name, Arch Linux does not.
if [ -z "${CLANG_FORMAT:-}" ]; then
  CLANG_FORMAT=clang-format
  if command -v clang-format-23 >/dev/null 2>&1; then
    CLANG_FORMAT=clang-format-23
  fi
fi
version=$("$CLANG_FORMAT" --version 2>/dev/null) || version="no program"
case "$version" in
*"clang-format version 23."*) ;;
*) fail "the format check needs clang-format 23, but found: $version" \
  "install clang-format 23, or set CLANG_FORMAT to its path" ;;
esac

if [ $# -eq 0 ]; then
  cd "$root"
  # A failure of git must stop the check. Without this test, the file list
  # is empty and the check passes with no files checked.
  files=$(git ls-files -- '*.cpp' '*.h' '*.h.in' '*.c') ||
    fail "cannot list the files that git tracks" \
      "run the script in a git clone, or give the files"
  if [ -z "$files" ]; then
    fail "git tracks no C or C++ files" "give the files to check"
  fi
  # Tracked file names in this repository have no spaces, so the shell can
  # split the list.
  # shellcheck disable=SC2086
  set -- $files
fi

# The config is given by its path, so that the result does not depend on
# the folder of the checked file.
if ! "$CLANG_FORMAT" --style="file:$root/.clang-format" --dry-run --Werror \
  -- "$@"; then
  exit 1
fi
