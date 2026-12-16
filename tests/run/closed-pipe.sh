# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Run `gurat run` with an error message that goes to a closed pipe, for example
# the same as `gurat run main.gur 2>&1 | head -1`. The temporary folder must not
# stay.
#
# Usage: sh closed-pipe.sh <gurat> <source> <work>
#   <source>  a program that stops with a signal, so that gurat writes an error
#   <work>    a folder for the files of this test

set -eu
gurat=$1
source=$2
work=$3

rm -rf "$work"
mkdir -p "$work/tmp"
ulimit -c 0

# The pipe is closed when the file "closed" exists. The CI can ignore SIGPIPE,
# so env sets the signal back.
{
  until [ -e "$work/closed" ]; do sleep 0.1; done
  code=0
  TMPDIR="$work/tmp" env --default-signal=PIPE "$gurat" run "$source" 2>&1 ||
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
exit "$status"
