# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# exit.txt is a folder, so --bless cannot write it. It must then also
# keep stdout.txt.
echo "new"
exit 3
