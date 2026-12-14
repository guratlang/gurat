# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Write to stderr with no newline at the end, but stderr.txt does not exist.
printf "unexpected" >&2
