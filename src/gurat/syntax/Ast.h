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
#include <string>
#include <variant>
#include <vector>

namespace gurat::ast {

/// A name in the source, for example the name of a function or a type.
struct Name {
  SourceRange Range;
  llvm::StringRef Text;
};

/// An integer literal. It is never negative.
struct IntegerLiteral {
  /// No value when the number does not fit in 64 bits.
  std::optional<std::uint64_t> Value;
};

/// A string literal.
struct StringLiteral {
  /// The text between the quotes, with a character in place of each escape.
  std::string Value;
};

struct Expression;

/// A call of a function.
struct Call {
  Name Callee;
  std::vector<Expression> Arguments;
};

/// A part of the source that gives a value.
struct Expression {
  SourceRange Range;
  std::variant<IntegerLiteral, StringLiteral, Name, Call> Node;
};

/// A `return`, with or without a value.
struct ReturnStatement {
  SourceRange Range;
  std::optional<Expression> Value;
};

/// One statement in the body of a function. A call can be a statement.
using Statement = std::variant<ReturnStatement, Call>;

/// A C import, for example `import c "stdio.h"`.
struct CImport {
  SourceRange HeaderRange;
  /// The name of the C header, the same as between `<` and `>` in C.
  std::string Header;
};

/// A function with its body.
struct Function {
  Name FunctionName;
  /// No value when the function has no return type.
  std::optional<Name> ReturnType;
  std::vector<Statement> Body;
  /// The '}' at the end of the body.
  SourceRange BodyEnd;
};

/// The full content of one source file.
struct File {
  std::vector<CImport> CImports;
  std::vector<Function> Functions;
};

/// Write the tree as text, for work on the compiler.
void dump(llvm::raw_ostream &OS, const File &Tree);

} // namespace gurat::ast

#endif // GURAT_SYNTAX_AST_H
