// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// The syntax tree of one source file. The names in the tree point into the
// source text, so the text must live longer than the tree.

#ifndef GURAT_SYNTAX_AST_H
#define GURAT_SYNTAX_AST_H

#include "gurat/diagnostics/Diagnostic.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/raw_ostream.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace gurat::ast {

/// A name in the source, for example the name of a function or a type.
struct Name {
  SourceRange Range;
  llvm::StringRef Text;
};

/// An integer literal. It is never negative.
struct IntegerLiteral {
  SourceRange Range;
  /// No value when the number does not fit in 64 bits.
  std::optional<std::uint64_t> Value;
};

/// A `return`, with or without a value.
struct ReturnStatement {
  SourceRange Range;
  std::optional<IntegerLiteral> Value;
};

/// A function with its body.
struct Function {
  Name FunctionName;
  /// No value when the function has no return type.
  std::optional<Name> ReturnType;
  std::vector<ReturnStatement> Body;
  /// The '}' at the end of the body.
  SourceRange BodyEnd;
};

/// The full content of one source file.
struct File {
  std::vector<Function> Functions;
};

/// Write the tree as text, for work on the compiler.
void dump(llvm::raw_ostream &OS, const File &Tree);

} // namespace gurat::ast

#endif // GURAT_SYNTAX_AST_H
