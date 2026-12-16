// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/syntax/Parser.h"

#include "gurat/diagnostics/Diagnostic.h"
#include "gurat/support/Utf8.h"
#include "gurat/syntax/Ast.h"
#include "gurat/syntax/Lexer.h"
#include "gurat/syntax/Token.h"

#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/FormatVariadic.h"
#include "llvm/Support/Regex.h"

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

// An error for correct Gurat code that this version cannot compile. Subject
// starts the message, for example "comments are".
Diagnostic makeNotSupportedError(SourceRange Range,
                                 const llvm::Twine &Subject) {
  return {
      .Range = Range,
      .Message = (Subject + " not supported yet").str(),
      .Help = "this is a limit of this version of Gurat: a function can only "
              "return a whole number",
  };
}

llvm::StringRef makeCharacterHelp(std::uint32_t Value, std::size_t Position) {
  if (Value == 0x00A0) // No-break space
    return "replace this character with a normal space";
  if (Value == 0xFEFF && Position == 0) // Byte order mark
    return "save the file as UTF-8 without a byte order mark";
  return "replace or remove this character: Gurat code has only the "
         "characters of an English keyboard";
}

// The error for a character that is not printable ASCII. The message has the
// number of the character, because the user possibly cannot see it.
Diagnostic makeCharacterError(const Token &Character) {
  std::optional<std::uint32_t> Value = decodeCodePoint(Character.Text).Value;
  if (!Value)
    return {
        .Range = Character.Range,
        .Message = "this text is not UTF-8",
        .Help = "save the file with the encoding UTF-8",
    };
  return {
      .Range = Character.Range,
      .Message = llvm::formatv("unexpected character U+{0:X-4}", *Value).str(),
      .Help = makeCharacterHelp(*Value, Character.Range.Begin).str(),
  };
}

// True for a character that no token starts with, if the list has it.
bool isOneOf(const Token &Character, llvm::StringRef Characters) {
  return Character.Kind == TokenKind::Unknown &&
         Characters.contains(Character.Text);
}

// The keywords that start a declaration or a statement in a later version.
bool isPlannedKeyword(const Token &Word) {
  return Word.Kind == TokenKind::Identifier &&
         llvm::StringSwitch<bool>(Word.Text)
             .Cases({"import", "export", "const", "let", "var"}, true)
             .Cases({"struct", "enum", "if", "match", "for", "while"}, true)
             .Cases({"defer", "errdefer", "try", "unsafe", "unchecked"}, true)
             .Default(false);
}

// True for a fraction, or a number with an exponent, a base or separators.
bool isPlannedNumber(llvm::StringRef Text) {
  return llvm::Regex("^([0-9](_?[0-9])*([.][0-9](_?[0-9])*)?"
                     "([eE][+-]?[0-9](_?[0-9])*)?"
                     "|0[xX][0-9a-fA-F](_?[0-9a-fA-F])*"
                     "|0[oO][0-7](_?[0-7])*"
                     "|0[bB][01](_?[01])*)$")
      .match(Text);
}

bool isPlannedOperator(const Token &Operator) {
  return isOneOf(Operator, "+-*/%<>=!&|^?") ||
         (Operator.Kind == TokenKind::Identifier && Operator.Text == "as");
}

// True for a value that a later version has, for example a name, a string, a
// negative number or a list.
bool startsPlannedValue(const Token &First) {
  return First.Kind == TokenKind::Identifier ||
         First.Kind == TokenKind::LeftParen || isOneOf(First, "\"'-!.[");
}

class Parser {
public:
  explicit Parser(llvm::StringRef Text)
      : Source(Text), Lex(Text), Current(Lex.next()) {}

  std::expected<ast::File, Diagnostic> parseFile();

private:
  std::expected<ast::Function, Diagnostic> parseFunction();
  std::expected<ast::ReturnStatement, Diagnostic>
  parseReturn(const ast::Function &Function);
  std::expected<ast::IntegerLiteral, Diagnostic> parseInteger();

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

  // True when Current is a directive, for example `#run`.
  [[nodiscard]] bool isAtDirective() const;

  // True when Current is the sign in a number such as `1e-5`.
  [[nodiscard]] bool isAtExponentSign(const Token &Number) const;

  // The errors for a Current token that is not correct at its position.
  [[nodiscard]] Diagnostic makeExpectedError(llvm::StringRef What,
                                             llvm::StringRef Help) const;
  [[nodiscard]] Diagnostic makeDeclarationError() const;
  [[nodiscard]] std::string makeStatementEndHelp() const;
  [[nodiscard]] Diagnostic
  makeStatementError(const ast::Function &Function) const;

  llvm::StringRef Source;
  Lexer Lex;
  Token Current;
  // The end of the token before Current.
  std::size_t PreviousEnd = 0;
};

} // namespace

bool Parser::isAtDirective() const {
  llvm::StringRef After = Source.substr(Current.Range.End);
  return isOneOf(Current, "#") && !After.empty() &&
         llvm::isAlpha(After.front());
}

bool Parser::isAtExponentSign(const Token &Number) const {
  llvm::StringRef Text = Source.slice(Number.Range.Begin, PreviousEnd);
  return isOneOf(Current, "+-") && Text.ends_with_insensitive("e") &&
         !Text.starts_with_insensitive("0x");
}

Diagnostic Parser::makeExpectedError(llvm::StringRef What,
                                     llvm::StringRef Help) const {
  if (Current.Kind == TokenKind::Comment)
    return makeNotSupportedError(Current.Range, "comments are");
  if (isAtDirective())
    return makeNotSupportedError(Current.Range, "directives are");
  if (Current.Kind == TokenKind::Unknown && !llvm::isPrint(Current.Text[0]))
    return makeCharacterError(Current);
  SourceRange Range = Current.Range;
  // At the end of a line, the missing part belongs after the last token.
  if (Current.Kind == TokenKind::StatementEnd ||
      Current.Kind == TokenKind::EndOfFile)
    Range = {.Begin = PreviousEnd, .End = PreviousEnd};
  return {
      .Range = Range,
      .Message = ("expected " + What).str(),
      .Help = Help.str(),
  };
}

Diagnostic Parser::makeDeclarationError() const {
  if (isPlannedKeyword(Current))
    return makeNotSupportedError(Current.Range, "`" + Current.Text + "` is");
  if (Current.Kind == TokenKind::RightBrace)
    return {
        .Range = Current.Range,
        .Message = "this `}` has no matching `{`",
        .Help = "remove this `}`",
    };
  return makeExpectedError("`fn`", FunctionHelp);
}

Diagnostic Parser::makeStatementError(const ast::Function &Function) const {
  constexpr llvm::StringLiteral What = "a statement or `}`";
  if (isPlannedKeyword(Current))
    return makeNotSupportedError(Current.Range, "`" + Current.Text + "` is");
  if (Current.Kind == TokenKind::Identifier) {
    Token Next = Lexer(Lex).next();
    if (Next.Kind == TokenKind::Comment)
      return makeNotSupportedError(Next.Range, "comments are");
    if (Next.Kind == TokenKind::LeftParen)
      return makeNotSupportedError(Current.Range, "function calls are");
    // For example `a = 1`, `a.b = 1` and `a[0] = 1`.
    if (isPlannedOperator(Next) || isOneOf(Next, ".["))
      return makeNotSupportedError(Current.Range, "this kind of statement is");
  }
  if (Current.Kind == TokenKind::KeywordFn)
    return makeExpectedError(What, makeMissingBraceHelp(Function));
  if (Current.Kind == TokenKind::IntegerLiteral && Function.ReturnType)
    return makeExpectedError(What, "to return this value, write `return " +
                                       Current.Text.str() + "` on one line");
  return makeExpectedError(What,
                           "a function can have only `return` statements in "
                           "this version of Gurat");
}

std::expected<Token, Diagnostic>
Parser::expect(TokenKind Kind, llvm::StringRef What, llvm::StringRef Help) {
  if (Current.Kind != Kind)
    return std::unexpected(makeExpectedError(What, Help));
  return advance();
}

// The help for text between a statement and the end of its line. To follow the
// help must not remove correct code.
std::string Parser::makeStatementEndHelp() const {
  if (Current.Kind == TokenKind::KeywordFn ||
      Current.Kind == TokenKind::KeywordReturn ||
      Current.Kind == TokenKind::Identifier)
    return "start each statement and each function on a new line";
  llvm::StringRef After = Source.substr(Current.Range.End).ltrim(" \t\r;");
  if (Current.Text == ";" && !After.empty() && After.front() != '\n' &&
      After.front() != '}')
    return "replace the `;` with a new line";
  if (Current.Kind == TokenKind::LeftParen ||
      Current.Kind == TokenKind::LeftBrace || isOneOf(Current, "#\"'["))
    return "remove the text after the statement: a new line ends a statement";
  return "remove the `" + Current.Text.str() + "`: a new line ends a statement";
}

std::expected<void, Diagnostic> Parser::expectStatementEnd() {
  if (Current.Kind == TokenKind::RightBrace ||
      Current.Kind == TokenKind::EndOfFile)
    return {};
  if (auto End =
          expect(TokenKind::StatementEnd, "a new line", makeStatementEndHelp());
      !End)
    return std::unexpected(End.error());
  return {};
}

std::expected<ast::IntegerLiteral, Diagnostic> Parser::parseInteger() {
  Token Literal = advance();
  // A later version has more forms of numbers, for example `0x2A` and `7.5`.
  while (Current.Range.Begin == PreviousEnd &&
         (Current.Kind == TokenKind::Identifier ||
          Current.Kind == TokenKind::IntegerLiteral || isOneOf(Current, ".") ||
          isAtExponentSign(Literal)))
    advance();
  if (PreviousEnd != Literal.Range.End) {
    SourceRange Range = {.Begin = Literal.Range.Begin, .End = PreviousEnd};
    if (isPlannedNumber(Source.slice(Range.Begin, Range.End)))
      return std::unexpected(
          makeNotSupportedError(Range, "this kind of number is"));
    return std::unexpected(Diagnostic{
        .Range = Range,
        .Message = "this is not a correct number",
        .Help = "write a whole number with only the digits 0 to 9",
    });
  }
  ast::IntegerLiteral Number = {
      .Range = Literal.Range,
      .Value = std::nullopt,
  };
  std::uint64_t Value = 0;
  // getAsInteger gives true when the number does not fit.
  if (!Literal.Text.getAsInteger(/*Radix=*/10, Value))
    Number.Value = Value;
  return Number;
}

std::expected<ast::ReturnStatement, Diagnostic>
Parser::parseReturn(const ast::Function &Function) {
  ast::ReturnStatement Return = {
      .Range = advance().Range,
      .Value = std::nullopt,
  };
  if (Current.Kind == TokenKind::IntegerLiteral) {
    auto Number = parseInteger();
    if (!Number)
      return std::unexpected(Number.error());
    Return.Value = *Number;
    if (isPlannedOperator(Current))
      return std::unexpected(
          makeNotSupportedError(Current.Range, "operators are"));
  } else if (startsPlannedValue(Current)) {
    return std::unexpected(
        makeNotSupportedError(Current.Range, "this kind of value is"));
  } else if (Current.Kind != TokenKind::StatementEnd &&
             Current.Kind != TokenKind::RightBrace &&
             Current.Kind != TokenKind::EndOfFile && Current.Text != ";") {
    return std::unexpected(makeExpectedError(
        "a value or a new line",
        Function.ReturnType
            ? "write a whole number after `return`, for example `return 0`"
            : "remove the `" + Current.Text.str() + "`: the function `" +
                  Function.FunctionName.Text.str() + "` has no return type"));
  }
  if (auto End = expectStatementEnd(); !End)
    return std::unexpected(End.error());
  return Return;
}

std::expected<ast::Function, Diagnostic> Parser::parseFunction() {
  if (Current.Kind != TokenKind::KeywordFn)
    return std::unexpected(makeDeclarationError());
  advance();
  auto Name = expect(TokenKind::Identifier, "a function name", FunctionHelp);
  if (!Name)
    return std::unexpected(Name.error());
  ast::Function Function;
  Function.FunctionName = {.Range = Name->Range, .Text = Name->Text};
  if (isOneOf(Current, "["))
    return std::unexpected(
        makeNotSupportedError(Current.Range, "generic functions are"));
  if (auto Paren = expect(TokenKind::LeftParen, "`(`", FunctionHelp); !Paren)
    return std::unexpected(Paren.error());
  if (Current.Kind == TokenKind::Identifier)
    return std::unexpected(
        makeNotSupportedError(Current.Range, "function parameters are"));
  if (auto Paren = expect(TokenKind::RightParen, "`)`", FunctionHelp); !Paren)
    return std::unexpected(Paren.error());

  if (Current.Kind == TokenKind::Arrow) {
    advance();
    if (isOneOf(Current, "?"))
      return std::unexpected(
          makeNotSupportedError(Current.Range, "optionals are"));
    auto Type = expect(TokenKind::Identifier, "a return type", FunctionHelp);
    if (!Type)
      return std::unexpected(Type.error());
    Function.ReturnType = {.Range = Type->Range, .Text = Type->Text};
    if (isOneOf(Current, "["))
      return std::unexpected(
          makeNotSupportedError(Current.Range, "generic types are"));
    if (isOneOf(Current, "!"))
      return std::unexpected(
          makeNotSupportedError(Current.Range, "error types are"));
  }

  auto BodyBegin = expect(TokenKind::LeftBrace, "`{`", FunctionHelp);
  if (!BodyBegin)
    return std::unexpected(BodyBegin.error());
  while (Current.Kind == TokenKind::KeywordReturn) {
    auto Return = parseReturn(Function);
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
  if (Current.Kind != TokenKind::RightBrace)
    return std::unexpected(makeStatementError(Function));
  Function.BodyEnd = advance().Range;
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
