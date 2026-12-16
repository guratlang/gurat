// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// The first run takes no time, the second run takes 20 ms and the third run
// takes 200 ms, so the median of three runs is 20 ms. The program counts its
// runs with a file next to it.

#include <poll.h>
#include <stdio.h>

int main(int argc, char **argv) {
  (void)argc;
  char path[4096];
  snprintf(path, sizeof(path), "%s.runs", argv[0]);
  FILE *runs = fopen(path, "a");
  if (runs == NULL)
    return 1;
  fputc('x', runs);
  long count = ftell(runs);
  fclose(runs);
  if (count == 1)
    return 0;
  return poll(NULL, 0, count == 2 ? 20 : 200);
}
