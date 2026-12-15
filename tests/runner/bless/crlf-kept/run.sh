# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Only stderr is different. --bless must keep stdout.txt as it is (CRLF).
echo "same"
echo "new" >&2
