// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/syntax/Lexer.h"

#include "gurat/support/Utf8.h"
#include "gurat/syntax/Token.h"

#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/StringSwitch.h"

#include <algorithm>
#include <cstddef>

using namespace gurat;

namespace {

// An identifier has only ASCII letters, digits and '_'.
bool isIdentifierCharacter(char C) { return llvm::isAlnum(C) || C == '_'; }

// True for a blank or a printable ASCII character.
bool isSourceCharacter(char C) {
  return llvm::isPrint(C) || llvm::StringRef("\t\r\n").contains(C);
}

// A newline after one of these tokens ends the statement. After all other
// tokens the statement continues on the next line.
bool canEndStatement(TokenKind Kind) {
  switch (Kind) {
  case TokenKind::Identifier:
  case TokenKind::IntegerLiteral:
  case TokenKind::KeywordReturn:
  case TokenKind::RightParen:
  case TokenKind::RightBrace:
    return true;
  default:
    return false;
  }
}

} // namespace

Token Lexer::make(TokenKind Kind, std::size_t Length) {
  Token Result = {
      .Kind = Kind,
      .Range = {.Begin = Position, .End = Position + Length},
      .Text = Text.substr(Position, Length),
  };
  Position += Length;
  NewlineEndsStatement = canEndStatement(Kind);
  return Result;
}

Token Lexer::next() {
  llvm::StringRef Blanks = NewlineEndsStatement ? " \t\r" : " \t\r\n";
  Position = std::min(Text.find_first_not_of(Blanks, Position), Text.size());
  llvm::StringRef Rest = Text.substr(Position);
  if (Rest.empty())
    return make(TokenKind::EndOfFile, 0);

  if (llvm::isDigit(Rest.front()))
    return make(TokenKind::IntegerLiteral,
                Rest.take_while(llvm::isDigit).size());
  if (isIdentifierCharacter(Rest.front())) {
    llvm::StringRef Word = Rest.take_while(isIdentifierCharacter);
    llvm::StringRef AfterWord = Rest.substr(Word.size());
    // In a word such as `café`, the wrong character is the mistake, and not
    // the part before it.
    if (!AfterWord.empty() && !isSourceCharacter(AfterWord.front())) {
      Position += Word.size();
      return make(TokenKind::Unknown, decodeCodePoint(AfterWord).Length);
    }
    TokenKind Kind = llvm::StringSwitch<TokenKind>(Word)
                         .Case("fn", TokenKind::KeywordFn)
                         .Case("return", TokenKind::KeywordReturn)
                         .Default(TokenKind::Identifier);
    return make(Kind, Word.size());
  }
  if (Rest.starts_with("->"))
    return make(TokenKind::Arrow, 2);
  if (Rest.starts_with("//") || Rest.starts_with("/*")) {
    llvm::StringRef Line = Rest.split('\n').first.rtrim('\r');
    std::size_t End = Line.find("*/", 2);
    if (Rest[1] == '/' || End == llvm::StringRef::npos)
      return make(TokenKind::Comment, Line.size());
    return make(TokenKind::Comment, End + 2);
  }
  switch (Rest.front()) {
  case '\n':
    return make(TokenKind::StatementEnd, 1);
  case '(':
    return make(TokenKind::LeftParen, 1);
  case ')':
    return make(TokenKind::RightParen, 1);
  case '{':
    return make(TokenKind::LeftBrace, 1);
  case '}':
    return make(TokenKind::RightBrace, 1);
  default:
    return make(TokenKind::Unknown, decodeCodePoint(Rest).Length);
  }
}
