// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/ir/Lowering.h"

#include "gurat/ir/Ir.h"
#include "gurat/ir/Type.h"
#include "gurat/sema/Sema.h"
#include "gurat/syntax/Ast.h"

#include "llvm/ADT/STLExtras.h"

#include <cstdint>

using namespace gurat;

namespace {

ir::Constant lowerLiteral(const ast::IntegerLiteral &Literal) {
  // Semantic analysis checked that the value fits in an i32.
  return {
      .ValueType = Type::I32,
      .Value = static_cast<std::int32_t>(Literal.Value.getZExtValue()),
  };
}

ir::Function lowerFunction(const ast::Function &Function,
                           const FunctionInfo &Info) {
  // The C start-up code calls main and uses its result as the exit code. A
  // main with no return type exits with 0.
  bool ExitsWithZero =
      Function.FunctionName.Text == "main" && Info.ReturnType == Type::None;
  ir::Function Result = {
      .Name = Function.FunctionName.Text.str(),
      .ReturnType = ExitsWithZero ? Type::I32 : Info.ReturnType,
      .Blocks = {},
  };
  ir::Block Entry;
  if (ExitsWithZero) {
    Entry.Terminator.Value = ir::Constant{.ValueType = Type::I32, .Value = 0};
  } else if (!Function.Body.empty()) {
    // The statements after the first return never run, so they give no IR.
    if (const auto &Value = Function.Body.front().Value)
      Entry.Terminator.Value = lowerLiteral(*Value);
  }
  Result.Blocks.push_back(Entry);
  return Result;
}

} // namespace

ir::Module gurat::lower(const ast::File &Tree, const SemanticInfo &Info) {
  ir::Module Program;
  for (const auto &[Function, FunctionInfo] :
       llvm::zip_equal(Tree.Functions, Info.Functions))
    Program.Functions.push_back(lowerFunction(Function, FunctionInfo));
  return Program;
}
