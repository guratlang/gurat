# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Line 10 is in the same hunk as line 3 (six lines between them).
# Line 18 is in a new hunk (seven lines between them).
for i in $(seq 1 21); do
  case $i in
  3 | 10 | 18) echo "LINE $i" ;;
  *) echo "line $i" ;;
  esac
done
exit 1
