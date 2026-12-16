// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Errors in the Gurat source code of the user, and the source positions that
// they show.

#ifndef GURAT_DIAGNOSTICS_DIAGNOSTIC_H
#define GURAT_DIAGNOSTICS_DIAGNOSTIC_H

#include "gurat/diagnostics/ErrorCodes.h"

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/raw_ostream.h"

#include <cstddef>
#include <optional>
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
  /// Points to an entry of the error code list. Null when the error has no code
  /// yet.
  const ErrorCode *Code = nullptr;
  /// No value when the error is about the full file.
  std::optional<SourceRange> Range;
  std::string Message;
  /// A short text after the mark. No value when the mark needs no text.
  std::optional<std::string> Label = std::nullopt;
  /// What the user can do next.
  std::string Help;
};

/// Write errors, each with its code, its position, the source line, a mark
/// below the range and a help line. Text is the full source text of the file.
void printDiagnostics(llvm::raw_ostream &OS, llvm::StringRef FilePath,
                      llvm::StringRef Text,
                      llvm::ArrayRef<Diagnostic> Diagnostics);

} // namespace gurat

#endif // GURAT_DIAGNOSTICS_DIAGNOSTIC_H
