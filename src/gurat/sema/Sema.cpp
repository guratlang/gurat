// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/sema/Sema.h"

#include "gurat/diagnostics/Diagnostic.h"
#include "gurat/ir/Type.h"
#include "gurat/syntax/Ast.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/ADT/StringSwitch.h"

#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace gurat;

namespace {

// The program starts at the function with this name.
constexpr llvm::StringLiteral MainName = "main";

// The types that a later version of Gurat has.
bool isPlannedType(llvm::StringRef Name) {
  return llvm::StringSwitch<bool>(Name)
      .Cases({"i8", "i16", "i64", "isize"}, true)
      .Cases({"u8", "u16", "u32", "u64", "usize"}, true)
      .Cases({"f32", "f64", "bool", "str", "cstr"}, true)
      .Cases({"vec2", "vec3", "vec4", "ivec2", "ivec3", "ivec4"}, true)
      .Cases({"mat2", "mat3", "mat4", "quat"}, true)
      .Default(false);
}

class Analyzer {
public:
  std::expected<SemanticInfo, std::vector<Diagnostic>>
  analyzeFile(const ast::File &Tree);

private:
  void analyzeFunction(const ast::Function &Function);
  void checkReturn(const ast::ReturnStatement &Return, Type ReturnType);

  void report(std::optional<SourceRange> Range, std::string Message,
              std::string Help) {
    Errors.push_back({
        .Range = Range,
        .Message = std::move(Message),
        .Help = std::move(Help),
    });
  }

  SemanticInfo Info;
  std::vector<Diagnostic> Errors;
};

} // namespace

void Analyzer::checkReturn(const ast::ReturnStatement &Return,
                           Type ReturnType) {
  if (ReturnType == Type::None) {
    if (Return.Value)
      report(Return.Value->Range,
             "this `return` has a value, but the function has no return type",
             "add the return type `-> i32` before the `{`, or remove the "
             "value");
    return;
  }
  if (!Return.Value) {
    report(Return.Range, "this `return` needs a value of type `i32`",
           "write the value on the same line, for example `return 0`");
    return;
  }
  constexpr std::uint64_t LargestI32 = std::numeric_limits<std::int32_t>::max();
  const std::optional<std::uint64_t> &Value = Return.Value->Value;
  if (!Value || *Value > LargestI32)
    report(Return.Value->Range, "this number is too large for `i32`",
           "the largest value of `i32` is 2147483647");
}

void Analyzer::analyzeFunction(const ast::Function &Function) {
  Type ReturnType = Type::None;
  if (Function.ReturnType) {
    if (Function.ReturnType->Text != "i32") {
      // The return statements are correct or not only for a known type.
      llvm::StringRef Name = Function.ReturnType->Text;
      report(Function.ReturnType->Range,
             isPlannedType(Name)
                 ? "the type `" + Name.str() + "` is not supported yet"
                 : "unknown type `" + Name.str() + "`",
             "this version of Gurat has only the type `i32`");
      return;
    }
    ReturnType = Type::I32;
  }
  Info.Functions.push_back({
      .ReturnType = ReturnType,
      .IsMain = Function.FunctionName.Text == MainName,
  });
  for (const ast::ReturnStatement &Return : Function.Body)
    checkReturn(Return, ReturnType);
  if (ReturnType != Type::None && Function.Body.empty())
    report(Function.BodyEnd,
           "the function `" + Function.FunctionName.Text.str() +
               "` returns `i32`, but it has no `return`",
           "add a `return` with a value before this `}`, for example "
           "`return 0`");
}

std::expected<SemanticInfo, std::vector<Diagnostic>>
Analyzer::analyzeFile(const ast::File &Tree) {
  llvm::StringSet<> Names;
  for (const ast::Function &Function : Tree.Functions) {
    const ast::Name &Name = Function.FunctionName;
    if (!Names.insert(Name.Text).second)
      report(Name.Range,
             "there is more than one function `" + Name.Text.str() + "`",
             "give each function a different name");
    analyzeFunction(Function);
  }
  if (!Names.contains(MainName))
    report(std::nullopt, "there is no function `main`",
           "a program starts at `main`: add `fn main() { }`");
  if (!Errors.empty())
    return std::unexpected(std::move(Errors));
  return std::move(Info);
}

std::expected<SemanticInfo, std::vector<Diagnostic>>
gurat::analyze(const ast::File &Tree) {
  return Analyzer().analyzeFile(Tree);
}
