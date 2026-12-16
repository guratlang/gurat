// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/syntax/Parser.h"

#include "gurat/diagnostics/Diagnostic.h"
#include "gurat/syntax/Ast.h"
#include "gurat/syntax/Lexer.h"
#include "gurat/syntax/Token.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/Twine.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <utility>

using namespace gurat;

namespace {

// The help for all errors in the first line of a function.
constexpr llvm::StringLiteral FunctionHelp =
    "a function starts with one line, for example `fn main() -> i32 {`";

std::string makeMissingBraceHelp(const ast::Function &Function) {
  return "add a `}` at the end of the function `" +
         Function.FunctionName.Text.str() + "`";
}

class Parser {
public:
  explicit Parser(llvm::StringRef Text) : Lex(Text), Current(Lex.next()) {}

  std::expected<ast::File, Diagnostic> parseFile();

private:
  std::expected<ast::Function, Diagnostic> parseFunction();
  std::expected<ast::ReturnStatement, Diagnostic> parseReturn();

  // Go to the next token and return the one before it.
  Token advance() {
    PreviousEnd = Current.Range.End;
    return std::exchange(Current, Lex.next());
  }

  // Read a token of one kind. What names the token for the error text.
  std::expected<Token, Diagnostic> expect(TokenKind Kind, llvm::StringRef What,
                                          llvm::StringRef Help);

  // Read the end of a statement. A statement also ends before a '}' and at
  // the end of the file.
  std::expected<void, Diagnostic> expectStatementEnd();

  [[nodiscard]] std::unexpected<Diagnostic>
  makeExpectedError(llvm::StringRef What, llvm::StringRef Help) const {
    SourceRange Range = Current.Range;
    // At the end of a line, the missing part belongs after the last token.
    if (Current.Kind == TokenKind::StatementEnd ||
        Current.Kind == TokenKind::EndOfFile)
      Range = {.Begin = PreviousEnd, .End = PreviousEnd};
    return std::unexpected(Diagnostic{
        .Range = Range,
        .Message = ("expected " + What).str(),
        .Help = Help.str(),
    });
  }

  // The help for a token that cannot start a statement of this function.
  [[nodiscard]] std::string
  makeStatementHelp(const ast::Function &Function) const;

  Lexer Lex;
  Token Current;
  // The end of the token before Current.
  std::size_t PreviousEnd = 0;
};

} // namespace

std::string Parser::makeStatementHelp(const ast::Function &Function) const {
  switch (Current.Kind) {
  case TokenKind::KeywordFn:
    return makeMissingBraceHelp(Function);
  case TokenKind::IntegerLiteral:
    return "to return this value, write `return " + Current.Text.str() +
           "` on one line";
  default:
    return "a function can have only `return` statements in this version of "
           "Gurat";
  }
}

std::expected<Token, Diagnostic>
Parser::expect(TokenKind Kind, llvm::StringRef What, llvm::StringRef Help) {
  if (Current.Kind != Kind)
    return makeExpectedError(What, Help);
  return advance();
}

std::expected<void, Diagnostic> Parser::expectStatementEnd() {
  if (Current.Kind == TokenKind::RightBrace ||
      Current.Kind == TokenKind::EndOfFile)
    return {};
  llvm::StringRef Help =
      Current.Text == ";"
          ? "remove the `;`: a new line ends a statement"
          : "start each statement and each function on a new line";
  if (auto End = expect(TokenKind::StatementEnd, "a new line", Help); !End)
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
  if (auto Fn = expect(TokenKind::KeywordFn, "`fn`", FunctionHelp); !Fn)
    return std::unexpected(Fn.error());
  auto Name = expect(TokenKind::Identifier, "a function name", FunctionHelp);
  if (!Name)
    return std::unexpected(Name.error());
  ast::Function Function;
  Function.FunctionName = {.Range = Name->Range, .Text = Name->Text};
  if (auto Paren = expect(TokenKind::LeftParen, "`(`", FunctionHelp); !Paren)
    return std::unexpected(Paren.error());
  if (auto Paren = expect(TokenKind::RightParen, "`)`", FunctionHelp); !Paren)
    return std::unexpected(Paren.error());

  if (Current.Kind == TokenKind::Arrow) {
    advance();
    auto Type = expect(TokenKind::Identifier, "a return type", FunctionHelp);
    if (!Type)
      return std::unexpected(Type.error());
    Function.ReturnType = {.Range = Type->Range, .Text = Type->Text};
  }

  auto BodyBegin = expect(TokenKind::LeftBrace, "`{`", FunctionHelp);
  if (!BodyBegin)
    return std::unexpected(BodyBegin.error());
  while (Current.Kind == TokenKind::KeywordReturn) {
    auto Return = parseReturn();
    if (!Return)
      return std::unexpected(Return.error());
    Function.Body.push_back(*Return);
  }
  if (Current.Kind == TokenKind::EndOfFile)
    return std::unexpected(Diagnostic{
        .Range = BodyBegin->Range,
        .Message = "this `{` has no matching `}`",
        .Help = makeMissingBraceHelp(Function),
    });
  auto Brace = expect(TokenKind::RightBrace, "a statement or `}`",
                      makeStatementHelp(Function));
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
