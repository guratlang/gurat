# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Stop `gurat run` with a signal while the program runs, for example the same
# as Ctrl-C. The program must stop too, the temporary folder must not stay, and
# the exit code must be correct.
#
# Usage: sh stop-signal.sh <gurat> <source> <signal> <receiver> <exit> <work>
#   <receiver>  "all": gurat and the program get the signal, the same as from
#               a terminal. "gurat": only gurat gets it.
#   <work>      a folder for the files of this test
#
# The environment can have two more values:
#   IGNORED_SIGNAL  a signal that gurat ignores from its start, for example the
#                   same as from nohup
#   EXPECTED_ERROR  the error that gurat writes

set -eu
gurat=$1
source=$2
signal=$3
receiver=$4
expected=$5
work=$6

rm -rf "$work"
mkdir -p "$work/tmp"
ulimit -c 0

# The shell ignores SIGINT and SIGQUIT in a background command, so env sets the
# signals back. setsid gives gurat and the program their own process group.
TMPDIR="$work/tmp" env --default-signal=INT,QUIT \
  ${IGNORED_SIGNAL:+"--ignore-signal=$IGNORED_SIGNAL"} setsid \
  "$gurat" run "$source" 2>"$work/stderr.txt" &
process=$!
# Each exit from this script also stops the process group, because ctest waits
# for all processes. dash accepts a negative process ID only in this form.
trap 'kill -s KILL -- "-$process" 2>/dev/null || true' EXIT

seconds=0
until grep -q ready "$work/stderr.txt"; do
  if [ "$seconds" -ge 60 ]; then
    echo "the program did not start" >&2
    exit 1
  fi
  sleep 1
  seconds=$((seconds + 1))
done

case $receiver in
  all) kill -s "$signal" -- "-$process" ;;
  gurat) kill -s "$signal" "$process" ;;
esac
code=0
wait "$process" || code=$?

status=0
if [ "$code" -ne "$expected" ]; then
  echo "exit code: expected $expected, got $code" >&2
  status=1
fi
if [ -n "$(ls -A "$work/tmp")" ]; then
  echo "the temporary folder is still there: $(ls -A "$work/tmp")" >&2
  status=1
fi
if kill -s KILL -- "-$process" 2>/dev/null; then
  echo "the program still runs" >&2
  status=1
fi
if [ "$(grep -v ready "$work/stderr.txt")" != "${EXPECTED_ERROR-}" ]; then
  echo "the errors are not correct:" >&2
  cat "$work/stderr.txt" >&2
  status=1
fi
exit "$status"
