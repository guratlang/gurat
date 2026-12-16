// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/ir/Lowering.h"

#include "gurat/cimport/CImport.h"
#include "gurat/ir/Ir.h"
#include "gurat/ir/Type.h"
#include "gurat/sema/Sema.h"
#include "gurat/syntax/Ast.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/ErrorHandling.h"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <variant>

using namespace gurat;

namespace {

ir::Value makeNumber(std::int32_t Number) {
  return {.ValueType = Type::I32, .Content = Number};
}

class Lowerer {
public:
  explicit Lowerer(const SemanticInfo &SemanticResults)
      : Info(&SemanticResults) {}

  ir::Module lowerFile(const ast::File &Tree);

private:
  std::size_t findFunction(llvm::StringRef Name);
  ir::Value lowerCall(const ast::Call &Call, ir::Block &Block);
  ir::Value lowerExpression(const ast::Expression &Expression,
                            ir::Block &Block);
  ir::Block lowerBody(const ast::Function &Function);

  const SemanticInfo *Info;
  ir::Module Program;
  // The index of each function in Program. A C function gets its index at its
  // first call.
  llvm::StringMap<std::size_t> FunctionIndexes;
};

} // namespace

std::size_t Lowerer::findFunction(llvm::StringRef Name) {
  auto [Entry, IsNew] =
      FunctionIndexes.try_emplace(Name, Program.Functions.size());
  if (IsNew) {
    const CFunction &Function = Info->CDeclarations.Functions.at(Name);
    Program.Functions.push_back({
        .Name = Function.Symbol,
        .Type = Function.Type,
        .IsMain = false,
        .Blocks = {},
    });
  }
  return Entry->second;
}

ir::Value Lowerer::lowerCall(const ast::Call &Call, ir::Block &Block) {
  ir::Call Result = {
      .Callee = findFunction(Call.Callee.Text),
      .Arguments = {},
  };
  // The arguments can be calls, and these calls come first in the block.
  for (const ast::Expression &Argument : Call.Arguments)
    Result.Arguments.push_back(lowerExpression(Argument, Block));
  Type ResultType = Program.Functions[Result.Callee].Type.ReturnType;
  Block.Calls.push_back(std::move(Result));
  return {
      .ValueType = ResultType,
      .Content = ir::CallResult{.Call = Block.Calls.size() - 1},
  };
}

ir::Value Lowerer::lowerExpression(const ast::Expression &Expression,
                                   ir::Block &Block) {
  if (const auto *Call = std::get_if<ast::Call>(&Expression.Node))
    return lowerCall(*Call, Block);
  // A string literal has a zero byte at its end, so it is a C string.
  if (const auto *String = std::get_if<ast::StringLiteral>(&Expression.Node))
    return {.ValueType = Type::CStr, .Content = String->Value};
  const auto &Literal = std::get<ast::IntegerLiteral>(Expression.Node);
  if (!Literal.Value)
    llvm_unreachable("semantic analysis rejects a number that is too large");
  return makeNumber(static_cast<std::int32_t>(*Literal.Value));
}

ir::Block Lowerer::lowerBody(const ast::Function &Function) {
  ir::Block Result;
  for (const ast::Statement &Statement : Function.Body) {
    if (const auto *Call = std::get_if<ast::Call>(&Statement)) {
      lowerCall(*Call, Result);
    } else if (const auto *Return =
                   std::get_if<ast::ReturnStatement>(&Statement)) {
      if (Return->Value)
        Result.Terminator.Result = lowerExpression(*Return->Value, Result);
      // The statements after the first return never run, so they give no IR.
      break;
    }
  }
  return Result;
}

ir::Module Lowerer::lowerFile(const ast::File &Tree) {
  for (const auto &[Function, FunctionInfo] :
       llvm::zip_equal(Tree.Functions, Info->Functions)) {
    llvm::StringRef Name = Function.FunctionName.Text;
    FunctionIndexes.try_emplace(Name, Program.Functions.size());
    Program.Functions.push_back({
        .Name = Name.str(),
        .Type = FunctionInfo.Type,
        .IsMain = FunctionInfo.IsMain,
        .Blocks = {},
    });
  }
  for (std::size_t I = 0; I < Tree.Functions.size(); ++I) {
    ir::Block Body = lowerBody(Tree.Functions[I]);
    // The new C functions can move the list, so get the function after them.
    ir::Function &Function = Program.Functions[I];
    // The C start-up code calls main and uses its result as the exit code. A
    // main with no return type exits with 0.
    if (Function.IsMain && Function.Type.ReturnType == Type::None) {
      Function.Type.ReturnType = Type::I32;
      Body.Terminator.Result = makeNumber(0);
    }
    Function.Blocks.push_back(std::move(Body));
  }
  return std::move(Program);
}

ir::Module gurat::lower(const ast::File &Tree, const SemanticInfo &Info) {
  return Lowerer(Info).lowerFile(Tree);
}
