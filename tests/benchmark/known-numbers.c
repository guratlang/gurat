// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Not the same program as known-numbers.gur, so that the test can tell the
// numbers of the two apart. This program has 4000 bytes of data and 4000 bytes
// of bss, and its main runs two instructions. The Gurat program has 3000 bytes
// of constants.

int Data[1000] = {1};
int Zeros[1000];

int main(void) { return 0; }
