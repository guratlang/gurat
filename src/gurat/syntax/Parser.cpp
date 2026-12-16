// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/syntax/Parser.h"

#include "gurat/diagnostics/Diagnostic.h"
#include "gurat/syntax/Ast.h"
#include "gurat/syntax/Lexer.h"
#include "gurat/syntax/Token.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/Twine.h"

#include <cstdint>
#include <expected>
#include <optional>
#include <utility>

using namespace gurat;

namespace {

class Parser {
public:
  explicit Parser(llvm::StringRef Text) : Lex(Text), Current(Lex.next()) {}

  std::expected<ast::File, Diagnostic> parseFile();

private:
  std::expected<ast::Function, Diagnostic> parseFunction();
  std::expected<ast::ReturnStatement, Diagnostic> parseReturn();

  // Go to the next token and return the one before it.
  Token advance() { return std::exchange(Current, Lex.next()); }

  // Read a token of one kind. What names the token for the error text.
  std::expected<Token, Diagnostic> expect(TokenKind Kind, llvm::StringRef What);

  // Read the end of a statement. A statement also ends before a '}' and at
  // the end of the file.
  std::expected<void, Diagnostic> expectStatementEnd();

  [[nodiscard]] std::unexpected<Diagnostic>
  makeExpectedError(llvm::StringRef What) const {
    return std::unexpected(Diagnostic{
        .Range = Current.Range,
        .Message = ("expected " + What).str(),
    });
  }

  Lexer Lex;
  Token Current;
};

} // namespace

std::expected<Token, Diagnostic> Parser::expect(TokenKind Kind,
                                                llvm::StringRef What) {
  if (Current.Kind != Kind)
    return makeExpectedError(What);
  return advance();
}

std::expected<void, Diagnostic> Parser::expectStatementEnd() {
  if (Current.Kind == TokenKind::RightBrace ||
      Current.Kind == TokenKind::EndOfFile)
    return {};
  if (auto End = expect(TokenKind::StatementEnd, "a new line"); !End)
    return std::unexpected(End.error());
  return {};
}

std::expected<ast::ReturnStatement, Diagnostic> Parser::parseReturn() {
  ast::ReturnStatement Return = {
      .Range = advance().Range,
      .Value = std::nullopt,
  };
  if (Current.Kind == TokenKind::IntegerLiteral) {
    Token Literal = advance();
    ast::IntegerLiteral Number = {
        .Range = Literal.Range,
        .Value = std::nullopt,
    };
    std::uint64_t Value = 0;
    // getAsInteger gives true when the number does not fit.
    if (!Literal.Text.getAsInteger(/*Radix=*/10, Value))
      Number.Value = Value;
    Return.Value = Number;
  }
  if (auto End = expectStatementEnd(); !End)
    return std::unexpected(End.error());
  return Return;
}

std::expected<ast::Function, Diagnostic> Parser::parseFunction() {
  if (auto Fn = expect(TokenKind::KeywordFn, "`fn`"); !Fn)
    return std::unexpected(Fn.error());
  auto Name = expect(TokenKind::Identifier, "a function name");
  if (!Name)
    return std::unexpected(Name.error());
  ast::Function Function;
  Function.FunctionName = {.Range = Name->Range, .Text = Name->Text};
  if (auto Paren = expect(TokenKind::LeftParen, "`(`"); !Paren)
    return std::unexpected(Paren.error());
  if (auto Paren = expect(TokenKind::RightParen, "`)`"); !Paren)
    return std::unexpected(Paren.error());

  if (Current.Kind == TokenKind::Arrow) {
    advance();
    auto Type = expect(TokenKind::Identifier, "a return type");
    if (!Type)
      return std::unexpected(Type.error());
    Function.ReturnType = {.Range = Type->Range, .Text = Type->Text};
  }

  if (auto Brace = expect(TokenKind::LeftBrace, "`{`"); !Brace)
    return std::unexpected(Brace.error());
  while (Current.Kind == TokenKind::KeywordReturn) {
    auto Return = parseReturn();
    if (!Return)
      return std::unexpected(Return.error());
    Function.Body.push_back(*Return);
  }
  auto Brace = expect(TokenKind::RightBrace, "a statement or `}`");
  if (!Brace)
    return std::unexpected(Brace.error());
  Function.BodyEnd = Brace->Range;
  if (auto End = expectStatementEnd(); !End)
    return std::unexpected(End.error());
  return Function;
}

std::expected<ast::File, Diagnostic> Parser::parseFile() {
  ast::File Tree;
  while (Current.Kind != TokenKind::EndOfFile) {
    auto Function = parseFunction();
    if (!Function)
      return std::unexpected(Function.error());
    Tree.Functions.push_back(std::move(*Function));
  }
  return Tree;
}

std::expected<ast::File, Diagnostic> gurat::parse(llvm::StringRef Text) {
  return Parser(Text).parseFile();
}
