// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/diagnostics/Diagnostic.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/raw_ostream.h"

#include <cstddef>

void gurat::printDiagnostic(llvm::raw_ostream &OS, llvm::StringRef FilePath,
                            llvm::StringRef Text, const Diagnostic &Diag) {
  llvm::StringRef Before = Text.take_front(Diag.Range.Begin);
  std::size_t Line = Before.count('\n') + 1;
  // rfind gives npos on the first line, and npos + 1 is 0.
  std::size_t Column = Before.size() - (Before.rfind('\n') + 1) + 1;
  OS << "error: " << Diag.Message << "\n --> " << FilePath << ":" << Line << ":"
     << Column << "\n";
}
