// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_SYNTAX_TOKEN_H
#define GURAT_SYNTAX_TOKEN_H

#include "gurat/diagnostics/Diagnostic.h"

#include "llvm/ADT/StringRef.h"

#include <cstdint>

namespace gurat {

enum class TokenKind : std::uint8_t {
  Identifier,
  IntegerLiteral,
  KeywordFn,
  KeywordReturn,
  LeftParen,
  RightParen,
  LeftBrace,
  RightBrace,
  Arrow,
  // The end of a statement: a newline after a token that can end one.
  StatementEnd,
  EndOfFile,
  // A character that no token starts with.
  Unknown,
};

struct Token {
  TokenKind Kind = TokenKind::EndOfFile;
  SourceRange Range;
  /// The source text of the token.
  llvm::StringRef Text;
};

} // namespace gurat

#endif // GURAT_SYNTAX_TOKEN_H
