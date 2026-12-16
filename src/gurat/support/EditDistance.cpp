// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/support/EditDistance.h"

#include "llvm/ADT/StringRef.h"

#include <algorithm>

using namespace gurat;

unsigned gurat::getEditDistance(llvm::StringRef A, llvm::StringRef B,
                                unsigned Limit) {
  // An edit is never necessary where the letters are the same.
  while (!A.empty() && !B.empty() && A.front() == B.front()) {
    A = A.drop_front();
    B = B.drop_front();
  }
  if (A.empty() && B.empty())
    return 0;
  if (Limit == 0)
    return 1;
  // LLVM also has an edit distance, but there a swap is two edits.
  unsigned Rest = Limit;
  if (!A.empty())
    Rest = std::min(Rest, getEditDistance(A.drop_front(), B, Limit - 1));
  if (!B.empty())
    Rest = std::min(Rest, getEditDistance(A, B.drop_front(), Limit - 1));
  if (!A.empty() && !B.empty())
    Rest = std::min(Rest,
                    getEditDistance(A.drop_front(), B.drop_front(), Limit - 1));
  if (A.size() > 1 && B.size() > 1 && A[0] == B[1] && A[1] == B[0])
    Rest = std::min(
        Rest, getEditDistance(A.drop_front(2), B.drop_front(2), Limit - 1));
  return Rest + 1;
}
