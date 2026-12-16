// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_SYNTAX_LEXER_H
#define GURAT_SYNTAX_LEXER_H

#include "gurat/syntax/Token.h"

#include "llvm/ADT/StringRef.h"

#include <cstddef>

namespace gurat {

/// Changes source text into tokens, one at a time. The source text must live
/// longer than the lexer and its tokens.
class Lexer {
public:
  explicit Lexer(llvm::StringRef SourceText) : Text(SourceText) {}

  /// Read the next token. At the end of the text, each call gives EndOfFile.
  Token next();

private:
  Token make(TokenKind Kind, std::size_t Length);

  llvm::StringRef Text;
  std::size_t Position = 0;
  // True when a newline at this position ends a statement.
  bool NewlineEndsStatement = false;
};

} // namespace gurat

#endif // GURAT_SYNTAX_LEXER_H
