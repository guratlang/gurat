// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/sema/Sema.h"

#include "gurat/diagnostics/Diagnostic.h"
#include "gurat/ir/Type.h"
#include "gurat/syntax/Ast.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/StringSet.h"

#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace gurat;

namespace {

class Analyzer {
public:
  std::expected<SemanticInfo, std::vector<Diagnostic>>
  analyzeFile(const ast::File &Tree);

private:
  void analyzeFunction(const ast::Function &Function);
  void checkReturn(const ast::ReturnStatement &Return, Type ReturnType);

  void report(SourceRange Range, std::string Message) {
    Errors.push_back({.Range = Range, .Message = std::move(Message)});
  }

  SemanticInfo Info;
  std::vector<Diagnostic> Errors;
};

} // namespace

void Analyzer::checkReturn(const ast::ReturnStatement &Return,
                           Type ReturnType) {
  if (ReturnType == Type::None) {
    if (Return.Value)
      report(Return.Value->Range, "this `return` has a value, but the function "
                                  "has no return type");
    return;
  }
  if (!Return.Value) {
    report(Return.Range, "this `return` needs a value of type `i32`");
    return;
  }
  // A literal is never negative, so it has 31 bits of an i32.
  if (Return.Value->Value.getActiveBits() > 31)
    report(Return.Value->Range, "this number is too large for `i32` (the "
                                "largest value is 2147483647)");
}

void Analyzer::analyzeFunction(const ast::Function &Function) {
  Type ReturnType = Type::None;
  if (Function.ReturnType) {
    if (Function.ReturnType->Text != "i32") {
      // The return statements are correct or not only for a known type.
      report(Function.ReturnType->Range,
             "unknown type `" + Function.ReturnType->Text.str() + "`");
      return;
    }
    ReturnType = Type::I32;
  }
  Info.Functions.push_back({.ReturnType = ReturnType});
  for (const ast::ReturnStatement &Return : Function.Body)
    checkReturn(Return, ReturnType);
  if (ReturnType != Type::None && Function.Body.empty())
    report(Function.BodyEnd, "the function `" +
                                 Function.FunctionName.Text.str() +
                                 "` returns `i32`, but it has no `return`");
}

std::expected<SemanticInfo, std::vector<Diagnostic>>
Analyzer::analyzeFile(const ast::File &Tree) {
  llvm::StringSet<> Names;
  for (const ast::Function &Function : Tree.Functions) {
    const ast::Name &Name = Function.FunctionName;
    if (!Names.insert(Name.Text).second)
      report(Name.Range,
             "there is more than one function `" + Name.Text.str() + "`");
    analyzeFunction(Function);
  }
  if (!Names.contains("main"))
    report(SourceRange(), "there is no function `main`");
  if (!Errors.empty())
    return std::unexpected(std::move(Errors));
  return std::move(Info);
}

std::expected<SemanticInfo, std::vector<Diagnostic>>
gurat::analyze(const ast::File &Tree) {
  return Analyzer().analyzeFile(Tree);
}
