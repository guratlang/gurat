# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Run `gurat run` with a closed pipe, for example the same as
# `gurat run main.gur | head -1`. Then gurat must stop with SIGPIPE and no
# error, and the temporary folder must not stay.
#
# Usage: sh closed-pipe.sh <gurat> <source> <output> <work>
#   <output>  "stdout": only stdout goes to the pipe. "all": stderr too.
#   <work>    a folder for the files of this test

set -eu
gurat=$1
source=$2
output=$3
work=$4

rm -rf "$work"
mkdir -p "$work/tmp"
ulimit -c 0

# The pipe is closed when the file "closed" exists. The CI can ignore SIGPIPE,
# so env sets the signal back.
{
  until [ -e "$work/closed" ]; do sleep 0.1; done
  code=0
  if [ "$output" = stdout ]; then exec 2>"$work/stderr.txt"; else exec 2>&1; fi
  TMPDIR="$work/tmp" env --default-signal=PIPE "$gurat" run "$source" ||
    code=$?
  echo "$code" >"$work/code.txt"
} | {
  exec <&-
  touch "$work/closed"
}

status=0
# The exit code of a program that a signal stops is 128 + the signal number.
if [ "$(cat "$work/code.txt")" -ne 141 ]; then
  echo "exit code: expected 141, got $(cat "$work/code.txt")" >&2
  status=1
fi
if [ -n "$(ls -A "$work/tmp")" ]; then
  echo "the temporary folder is still there: $(ls -A "$work/tmp")" >&2
  status=1
fi
if [ -s "$work/stderr.txt" ]; then
  echo "errors that are not expected:" >&2
  cat "$work/stderr.txt" >&2
  status=1
fi
exit "$status"
