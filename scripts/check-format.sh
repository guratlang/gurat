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
# Exit codes: 0 = all files have the correct format, 1 = one or more files
# do not have the correct format.

set -eu

root=$(cd "$(dirname "$0")/.." && pwd)

if [ $# -eq 0 ]; then
  cd "$root"
  # Tracked file names in this repository have no spaces, so the shell can
  # split the list.
  set -- $(git ls-files -- '*.cpp' '*.h')
fi

# The config is given by its path, so that the result does not depend on
# the folder of the checked file.
if ! clang-format --style="file:$root/.clang-format" --dry-run --Werror \
  -- "$@"; then
  exit 1
fi
