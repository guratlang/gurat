// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Errors in the Gurat source code of the user, and the source positions that
// they show.

#ifndef GURAT_DIAGNOSTICS_DIAGNOSTIC_H
#define GURAT_DIAGNOSTICS_DIAGNOSTIC_H

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/raw_ostream.h"

#include <cstddef>
#include <string>

namespace gurat {

/// A part of the source text, as byte offsets. End is the offset after the
/// last byte.
struct SourceRange {
  std::size_t Begin = 0;
  std::size_t End = 0;
};

/// One error in the source code of the user.
struct Diagnostic {
  SourceRange Range;
  std::string Message;
};

/// Write an error with the file, the line and the column where it starts.
/// Text is the full source text of the file.
void printDiagnostic(llvm::raw_ostream &OS, llvm::StringRef FilePath,
                     llvm::StringRef Text, const Diagnostic &Diag);

} // namespace gurat

#endif // GURAT_DIAGNOSTICS_DIAGNOSTIC_H
