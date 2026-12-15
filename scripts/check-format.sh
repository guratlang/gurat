#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Check that C++ files have the format of .clang-format. CI runs this script,
# and contributors can run it before they push.
#
# Usage: sh scripts/check-format.sh [file...]
#
# With no files, the script checks all C++ files that git tracks.
#
# The script needs clang-format 23, because each major version formats some
# code differently. Set CLANG_FORMAT to use a different program path.
#
# Exit codes: 0 = all files have the correct format, 1 = one or more files
# do not have the correct format, 2 = clang-format 23 was not found.

set -eu

root=$(cd "$(dirname "$0")/.." && pwd)

if [ -z "${CLANG_FORMAT:-}" ]; then
  if command -v clang-format-23 >/dev/null 2>&1; then
    CLANG_FORMAT=clang-format-23
  else
    CLANG_FORMAT=clang-format
  fi
fi
version=$("$CLANG_FORMAT" --version 2>/dev/null) || version="no program"
case "$version" in
*"clang-format version 23."*) ;;
*)
  echo "error: the format check needs clang-format 23, but found: $version" >&2
  echo "help: install clang-format 23, or set CLANG_FORMAT to its path" >&2
  exit 2
  ;;
esac

if [ $# -eq 0 ]; then
  cd "$root"
  # Tracked file names in this repository have no spaces, so the shell can
  # split the list.
  set -- $(git ls-files -- '*.cpp' '*.h')
fi

# The config is given by its path, so that the result does not depend on
# the folder of the checked file.
if ! "$CLANG_FORMAT" --style="file:$root/.clang-format" --dry-run --Werror \
  -- "$@"; then
  exit 1
fi
