// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_SYNTAX_TOKEN_H
#define GURAT_SYNTAX_TOKEN_H

#include "gurat/diagnostics/Diagnostic.h"

#include "llvm/ADT/StringRef.h"

#include <cstdint>

namespace gurat {

/// The kinds of words and marks in the source text.
enum class TokenKind : std::uint8_t {
  Identifier,
  IntegerLiteral,
  /// A string with its quotes. The lexer does not check the escapes.
  StringLiteral,
  /// From a `"` to the end of the line, when there is no second `"`.
  StringWithNoEnd,
  KeywordFn,
  KeywordImport,
  KeywordReturn,
  LeftParen,
  RightParen,
  LeftBrace,
  RightBrace,
  Comma,
  Arrow,
  /// The end of a statement: a newline after a token that can end one.
  StatementEnd,
  EndOfFile,
  /// From `//` to the end of the line, or from `/*` to `*/` on one line.
  Comment,
  /// A character that no token starts with.
  Unknown,
};

/// One word or mark of the source text.
struct Token {
  TokenKind Kind = TokenKind::EndOfFile;
  SourceRange Range;
  /// The source text of the token.
  llvm::StringRef Text;
};

} // namespace gurat

#endif // GURAT_SYNTAX_TOKEN_H
