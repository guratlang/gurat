// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/diagnostics/Diagnostic.h"

#include "gurat/support/Utf8.h"

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>

using namespace gurat;

namespace {

// Write the position, the source line and a mark below the range, with the
// label after it.
void printSource(llvm::raw_ostream &OS, llvm::StringRef FileName,
                 llvm::StringRef Text, SourceRange Range,
                 const std::optional<std::string> &Label) {
  llvm::StringRef Before = Text.take_front(Range.Begin);
  // rfind gives npos on the first line, and npos + 1 is 0.
  std::size_t LineBegin = Before.rfind('\n') + 1;
  llvm::StringRef LineBefore = Before.substr(LineBegin);
  llvm::StringRef Line = Text.substr(LineBegin).split('\n').first.rtrim('\r');
  llvm::StringRef Marked = Text.slice(Range.Begin, Range.End);
  std::size_t MarkBegin = countColumns(makePrintable(LineBefore));
  // An empty range gives the position where something is missing.
  std::size_t MarkWidth =
      std::max<std::size_t>(countColumns(makePrintable(Marked)), 1);

  std::string LineNumber = std::to_string(Before.count('\n') + 1);
  std::string Gutter(LineNumber.size() + 1, ' ');
  OS << Gutter.substr(1) << "--> " << FileName << ":" << LineNumber << ":"
     << LineBefore.size() + 1 << "\n"
     << Gutter << "|\n"
     << LineNumber << " | " << makePrintable(Line) << "\n"
     << Gutter << "| " << std::string(MarkBegin, ' ')
     << std::string(MarkWidth, '^');
  if (Label)
    OS << " " << *Label;
  OS << "\n" << Gutter << "|\n";
}

} // namespace

void gurat::printDiagnostics(llvm::raw_ostream &OS, llvm::StringRef FilePath,
                             llvm::StringRef Text,
                             llvm::ArrayRef<Diagnostic> Diagnostics) {
  std::string FileName = makePrintable(FilePath);
  llvm::StringRef Separator;
  for (const Diagnostic &Diag : Diagnostics) {
    OS << Separator << "error";
    if (Diag.Code != nullptr)
      OS << "[" << Diag.Code->Code << "]";
    OS << ": " << Diag.Message << "\n";
    if (Diag.Range)
      printSource(OS, FileName, Text, *Diag.Range, Diag.Label);
    else
      OS << " --> " << FileName << "\n";
    OS << "help: " << Diag.Help << "\n";
    Separator = "\n";
  }
}
