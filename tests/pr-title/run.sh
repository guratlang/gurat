# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Test the pull request title script through its command line.
#
# - The script must accept each title in good-titles.txt, with no output.
# - For each title in bad-titles.txt (a line that starts with "== "), the
#   script must write the lines after the title to stderr. It must exit with
#   the code on the "exit:" line.
# - The script must not accept a title with an empty summary.
# - With no title, the script must write its usage and exit with 2.
#
# Usage: sh run.sh <check script>

set -eu

if [ $# -ne 1 ]; then
  echo "usage: sh run.sh <check script>" >&2
  exit 2
fi
check=$1
tests=$(dirname "$0")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failed=0

while IFS= read -r title; do
  status=0
  sh "$check" "$title" >"$work/out" 2>&1 </dev/null || status=$?
  if [ "$status" -ne 0 ] || [ -s "$work/out" ]; then
    printf "FAIL: the script does not accept the good title '%s':\n" "$title" >&2
    cat "$work/out" >&2
    failed=1
  fi
done <"$tests/good-titles.txt"

# With no title, the script must give the usage and exit with 2.
status=0
sh "$check" >"$work/out" 2>&1 </dev/null || status=$?
if [ "$status" -ne 2 ] || ! grep -q '^usage: ' "$work/out"; then
  echo "FAIL: with no title, the script must write the usage and exit with 2," \
    "but it exits with $status and writes:" >&2
  cat "$work/out" >&2
  failed=1
fi

# A title that ends with ': ' has an empty summary. This case is here and not
# in bad-titles.txt, because an editor can remove the space at the end of a
# line.
status=0
sh "$check" 'docs: ' >"$work/out" 2>&1 </dev/null || status=$?
if [ "$status" -ne 1 ]; then
  echo "FAIL: the script must not accept an empty summary, but it exits" \
    "with $status and writes:" >&2
  cat "$work/out" >&2
  failed=1
fi

# Run the script on each bad title, and write the results in the same form as
# bad-titles.txt. Then the two files must be the same.
first=1
sed -n 's/^== //p' "$tests/bad-titles.txt" | while IFS= read -r title; do
  if [ "$first" -eq 0 ]; then
    echo
  fi
  first=0
  printf '== %s\n' "$title"
  status=0
  sh "$check" "$title" 2>&1 >/dev/null </dev/null || status=$?
  echo "exit: $status"
done >"$work/actual"
if ! diff -u "$tests/bad-titles.txt" "$work/actual" >&2; then
  echo "FAIL: the errors for the bad titles are not the expected errors" >&2
  failed=1
fi

exit "$failed"
