// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Compares names, to find the name that the user wanted to write.

#ifndef GURAT_SUPPORT_EDITDISTANCE_H
#define GURAT_SUPPORT_EDITDISTANCE_H

#include "llvm/ADT/StringRef.h"

namespace gurat {

/// The smallest number of edits that make B from A. One edit adds, removes or
/// changes one letter, or swaps two letters that are side by side. No edit goes
/// between two letters after a swap. The result is Limit + 1 when more than
/// Limit edits are necessary. Limit must be small, because the time grows fast
/// with it.
unsigned getEditDistance(llvm::StringRef A, llvm::StringRef B, unsigned Limit);

} // namespace gurat

#endif // GURAT_SUPPORT_EDITDISTANCE_H
