// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/diagnostics/Diagnostic.h"

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <cstddef>
#include <string>

using namespace gurat;

namespace {

// Write the position, the source line and a mark below the range.
void printSource(llvm::raw_ostream &OS, llvm::StringRef FilePath,
                 llvm::StringRef Text, SourceRange Range) {
  llvm::StringRef Before = Text.take_front(Range.Begin);
  // rfind gives npos on the first line, and npos + 1 is 0.
  std::size_t LineBegin = Before.rfind('\n') + 1;
  llvm::StringRef LineBefore = Before.substr(LineBegin);
  llvm::StringRef Line = Text.substr(LineBegin).split('\n').first;
  // An empty range gives the position where something is missing.
  std::size_t MarkWidth = std::max<std::size_t>(Range.End - Range.Begin, 1);

  std::string LineNumber = std::to_string(Before.count('\n') + 1);
  std::string Gutter(LineNumber.size() + 1, ' ');
  OS << Gutter.substr(1) << "--> " << FilePath << ":" << LineNumber << ":"
     << LineBefore.size() + 1 << "\n"
     << Gutter << "|\n"
     << LineNumber << " | " << Line << "\n"
     << Gutter << "| " << std::string(LineBefore.size(), ' ')
     << std::string(MarkWidth, '^') << "\n"
     << Gutter << "|\n";
}

} // namespace

void gurat::printDiagnostics(llvm::raw_ostream &OS, llvm::StringRef FilePath,
                             llvm::StringRef Text,
                             llvm::ArrayRef<Diagnostic> Diagnostics) {
  llvm::StringRef Separator;
  for (const Diagnostic &Diag : Diagnostics) {
    OS << Separator << "error: " << Diag.Message << "\n";
    if (Diag.Range)
      printSource(OS, FilePath, Text, *Diag.Range);
    else
      OS << " --> " << FilePath << "\n";
    OS << "help: " << Diag.Help << "\n";
    Separator = "\n";
  }
}
