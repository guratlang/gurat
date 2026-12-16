// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/sema/Sema.h"

#include "gurat/cimport/CImport.h"
#include "gurat/diagnostics/Diagnostic.h"
#include "gurat/diagnostics/ErrorCodes.h"
#include "gurat/ir/Type.h"
#include "gurat/support/EditDistance.h"
#include "gurat/support/Utf8.h"
#include "gurat/syntax/Ast.h"
#include "gurat/target/Target.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/StringSwitch.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/FormatVariadic.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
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

// The type in the form "it has the type ..." for an error message.
llvm::StringRef describeType(Type T) {
  switch (T) {
  case Type::I32:
    return "has the type `i32`";
  case Type::CStr:
    return "has the type `cstr`";
  case Type::StringLiteral:
    return "is a string";
  case Type::None:
    break;
  }
  llvm_unreachable("a call that gives no value has its own error");
}

// True when a value can be an argument or a result of the type Expected. Each
// string literal has a zero byte at its end, so it is also a C string.
bool isConvertible(Type Actual, Type Expected) {
  return Actual == Expected ||
         (Actual == Type::StringLiteral && Expected == Type::CStr);
}

// Write a function the same as in Gurat, for example `puts(cstr) -> i32`.
std::string formatSignature(llvm::StringRef Name, const Signature &Function) {
  llvm::SmallVector<llvm::StringRef, 4> Parameters;
  for (Type Parameter : Function.Parameters)
    Parameters.push_back(getTypeName(Parameter));
  if (Function.IsVariadic)
    Parameters.push_back("...");
  std::string Result = (Name + "(" + llvm::join(Parameters, ", ") + ")").str();
  if (Function.ReturnType != Type::None)
    Result += (" -> " + getTypeName(Function.ReturnType)).str();
  return Result;
}

class Analyzer {
public:
  explicit Analyzer(Target AnalyzedTarget) : BuildTarget(AnalyzedTarget) {}

  std::expected<SemanticInfo, std::vector<Diagnostic>>
  analyzeFile(const ast::File &Tree);

private:
  void importCHeader(const ast::CImport &Import);
  void declareFunction(const ast::Function &Function);
  void checkBody(const ast::Function &Function, std::optional<Type> ReturnType);
  void checkReturn(const ast::ReturnStatement &Return,
                   std::optional<Type> ReturnType);
  void checkCallStatement(const ast::Call &Call);

  // These functions give the type of the value, or no value after an error.
  std::optional<Type> checkCall(const ast::Call &Call);
  std::optional<Type> checkExpression(const ast::Expression &Expression);
  // The same, but a call with no result is an error.
  std::optional<Type> checkValue(const ast::Expression &Expression);

  // Report a C name that this version cannot import. Give false for all other
  // names.
  bool reportUnsupportedCName(const ast::Name &Name);

  void reportUnknownName(const ast::Name &Name);
  // Find the function whose name is most like an unknown name, for example
  // `puts` (from "stdio.h"). Give an empty text when no name is near.
  [[nodiscard]] std::string describeNearestName(llvm::StringRef Name) const;

  // Report the name of a type. Give false for all other names.
  bool reportTypeInExpression(const ast::Name &Name);

  // Find a function, or give no value after an error.
  std::optional<Signature> findFunction(const ast::Name &Name);

  void report(std::optional<SourceRange> Range, std::string Message,
              std::string Help) {
    Errors.push_back({
        .Range = Range,
        .Message = std::move(Message),
        .Help = std::move(Help),
    });
  }

  void reportWrongType(SourceRange Range, Type Actual, Type Expected,
                       std::string Help) {
    report(Range,
           ("this value must have the type `" + getTypeName(Expected) +
            "`, but it " + describeType(Actual))
               .str(),
           std::move(Help));
  }

  Target BuildTarget;
  SemanticInfo Info;
  // The Gurat functions. A function with an unknown type has no value.
  llvm::StringMap<std::optional<Signature>> Functions;
  // The C header that gives each C function, for error messages.
  llvm::StringMap<std::string> CFunctionHeaders;
  // The function whose body is in analysis.
  llvm::StringRef CurrentFunction;
  // True after an error in a C import. Then some names are not known.
  bool HasUnknownCHeader = false;
  std::vector<Diagnostic> Errors;
};

} // namespace

bool Analyzer::reportUnsupportedCName(const ast::Name &Name) {
  const auto &Names = Info.CDeclarations.UnsupportedNames;
  auto Entry = Names.find(Name.Text);
  if (Entry == Names.end())
    return false;
  report(Name.Range,
         "C " + Entry->second.Kind + " `" + Name.Text.str() +
             "` cannot be imported yet",
         Entry->second.Help);
  return true;
}

std::string Analyzer::describeNearestName(llvm::StringRef Name) const {
  // A short name is near to too many names, so the distance must also be less
  // than half the length of the name.
  auto Limit =
      static_cast<unsigned>(std::min<std::size_t>(2, (Name.size() - 1) / 2));
  // When two names have the same distance, the first kind wins, and then the
  // alphabet decides. The start value wins over each name that is not near.
  enum class NameKind : std::uint8_t { Gurat, C, NotUsable };
  std::tuple<unsigned, NameKind, llvm::StringRef> Nearest = {
      Limit + 1, NameKind::Gurat, ""};
  auto Compare = [&](llvm::StringRef Candidate, NameKind Kind) {
    // C uses `_` at the start for special functions. For example, `_exit` does
    // not write the buffered output, so it must not replace `exit`.
    if (Kind != NameKind::Gurat && Candidate.starts_with("_") &&
        !Name.starts_with("_"))
      return;
    // A function that calls itself never ends, because this version of Gurat
    // has no conditions. The same is true for a call of `main`.
    if (Candidate == MainName || Candidate == CurrentFunction)
      Kind = NameKind::NotUsable;
    Nearest = std::min(
        Nearest, {getEditDistance(Name, Candidate, Limit), Kind, Candidate});
  };
  for (llvm::StringRef Candidate : Functions.keys())
    Compare(Candidate, NameKind::Gurat);
  for (llvm::StringRef Candidate : Info.CDeclarations.Functions.keys())
    Compare(Candidate, NameKind::C);
  for (llvm::StringRef Candidate : Info.CDeclarations.UnsupportedNames.keys())
    Compare(Candidate, NameKind::NotUsable);
  auto [_, Kind, Result] = Nearest;
  // When the user wants a name that is not usable here, each other name is
  // wrong.
  if (Result.empty() || Kind == NameKind::NotUsable)
    return "";
  std::string Description = "`" + Result.str() + "`";
  if (Kind == NameKind::C)
    Description += " (from \"" + CFunctionHeaders.at(Result) + "\")";
  return Description;
}

void Analyzer::reportUnknownName(const ast::Name &Name) {
  std::string Help = "declare it, or import the C header that declares it";
  if (std::string Nearest = describeNearestName(Name.Text); !Nearest.empty())
    Help = "did you mean " + Nearest + "?";
  const ErrorCode &Code = error_codes::UnknownName;
  Errors.push_back({
      .Code = &Code,
      .Range = Name.Range,
      .Message = (Code.Title + " `" + Name.Text + "`").str(),
      .Label = "no function, variable or type has this name",
      .Help = std::move(Help),
  });
}

bool Analyzer::reportTypeInExpression(const ast::Name &Name) {
  if (Name.Text != "i32" && !isPlannedType(Name.Text))
    return false;
  report(Name.Range, "a type in an expression is not supported yet",
         "this version of Gurat has only the type `i32`, and only as a return "
         "type");
  return true;
}

std::optional<Signature> Analyzer::findFunction(const ast::Name &Name) {
  if (auto Entry = Functions.find(Name.Text); Entry != Functions.end())
    return Entry->second;
  const auto &CFunctions = Info.CDeclarations.Functions;
  if (auto Entry = CFunctions.find(Name.Text); Entry != CFunctions.end())
    return Entry->second.Type;
  // The wrong name of a header must not give an error for each of its names.
  if (!reportUnsupportedCName(Name) && !reportTypeInExpression(Name) &&
      !HasUnknownCHeader)
    reportUnknownName(Name);
  return std::nullopt;
}

std::optional<Type> Analyzer::checkCall(const ast::Call &Call) {
  std::optional<Signature> Expected = findFunction(Call.Callee);
  std::vector<std::optional<Type>> Arguments;
  Arguments.reserve(Call.Arguments.size());
  for (const ast::Expression &Argument : Call.Arguments)
    Arguments.push_back(checkValue(Argument));
  if (!Expected)
    return std::nullopt;

  llvm::StringRef Name = Call.Callee.Text;
  std::string Help = "the call must match the function `" +
                     formatSignature(Name, *Expected) + "`";
  std::size_t Count = Expected->Parameters.size();
  if (Arguments.size() < Count ||
      (Arguments.size() > Count && !Expected->IsVariadic)) {
    bool IsOne = Count == 1 && !Expected->IsVariadic;
    report(Call.Callee.Range,
           llvm::formatv("`{0}` needs {1}{2} argument{3}, but this call has "
                         "{4}",
                         Name, Count, Expected->IsVariadic ? " or more" : "",
                         IsOne ? "" : "s", Arguments.size())
               .str(),
           Help);
    return Expected->ReturnType;
  }
  // The arguments after the parameters of a variadic function can have all
  // types.
  for (const auto &[Parameter, Actual, Argument] :
       llvm::zip_first(Expected->Parameters, Arguments, Call.Arguments))
    if (Actual && !isConvertible(*Actual, Parameter))
      reportWrongType(Argument.Range, *Actual, Parameter, Help);
  return Expected->ReturnType;
}

std::optional<Type>
Analyzer::checkExpression(const ast::Expression &Expression) {
  if (const auto *Call = std::get_if<ast::Call>(&Expression.Node))
    return checkCall(*Call);
  if (const auto *Name = std::get_if<ast::Name>(&Expression.Node)) {
    if (std::optional<Signature> Function = findFunction(*Name)) {
      bool HasArguments = !Function->Parameters.empty();
      report(Name->Range, "a function as a value is not supported yet",
             "to call the function, write `" + Name->Text.str() +
                 (HasArguments ? "(...)` with its arguments in the `(` and `)`"
                               : "()`"));
    }
    return std::nullopt;
  }
  if (std::holds_alternative<ast::StringLiteral>(Expression.Node))
    return Type::StringLiteral;
  constexpr std::uint64_t LargestI32 = std::numeric_limits<std::int32_t>::max();
  const auto &Number = std::get<ast::IntegerLiteral>(Expression.Node);
  if (!Number.Value || *Number.Value > LargestI32) {
    report(Expression.Range, "this number is too large for `i32`",
           "the largest value of `i32` is 2147483647");
    return std::nullopt;
  }
  return Type::I32;
}

std::optional<Type> Analyzer::checkValue(const ast::Expression &Expression) {
  std::optional<Type> Result = checkExpression(Expression);
  if (Result != Type::None)
    return Result;
  llvm::StringRef Name = std::get<ast::Call>(Expression.Node).Callee.Text;
  report(Expression.Range, "this call gives no value",
         "write the call of `" + Name.str() +
             "` as a statement on its own line");
  return std::nullopt;
}

void Analyzer::checkCallStatement(const ast::Call &Call) {
  std::optional<Type> Result = checkCall(Call);
  if (!Result || *Result == Type::None)
    return;
  std::string Name = Call.Callee.Text.str();
  if (Functions.contains(Name))
    report(Call.Callee.Range,
           "a call that does not use the result of a Gurat function is not "
           "supported yet",
           "use the result of `" + Name + "`, for example `return " + Name +
               "()` in a function with the return type `i32`");
}

void Analyzer::checkReturn(const ast::ReturnStatement &Return,
                           std::optional<Type> ReturnType) {
  std::optional<Type> Actual;
  if (Return.Value)
    Actual = checkValue(*Return.Value);
  if (ReturnType == Type::None) {
    if (Return.Value)
      report(Return.Value->Range,
             "this `return` has a value, but the function has no return type",
             "add the return type `-> i32` before the `{`, or remove the "
             "value");
    return;
  }
  if (!ReturnType)
    return;
  if (!Return.Value)
    report(Return.Range, "this `return` needs a value of type `i32`",
           "write the value on the same line, for example `return 0`");
  else if (Actual && !isConvertible(*Actual, *ReturnType))
    reportWrongType(Return.Value->Range, *Actual, *ReturnType,
                    "return a whole number, for example `return 0`");
}

void Analyzer::checkBody(const ast::Function &Function,
                         std::optional<Type> ReturnType) {
  CurrentFunction = Function.FunctionName.Text;
  bool HasReturn = false;
  for (const ast::Statement &Statement : Function.Body) {
    if (const auto *Call = std::get_if<ast::Call>(&Statement)) {
      checkCallStatement(*Call);
      continue;
    }
    checkReturn(std::get<ast::ReturnStatement>(Statement), ReturnType);
    HasReturn = true;
  }
  if (ReturnType && *ReturnType != Type::None && !HasReturn)
    report(Function.BodyEnd,
           "the function `" + Function.FunctionName.Text.str() +
               "` returns `i32`, but it has no `return`",
           "add a `return` with a value before this `}`, for example "
           "`return 0`");
}

void Analyzer::importCHeader(const ast::CImport &Import) {
  auto Header = readCHeader(Import.Header, BuildTarget);
  if (!Header) {
    HasUnknownCHeader = true;
    std::string Name = makePrintable(Import.Header);
    if (Header.error().IsNotFound)
      report(Import.HeaderRange, "cannot find the C header `" + Name + "`",
             BuildTarget == Target::Native
                 ? "correct the name, or install the package that has this "
                   "header"
                 : "correct the name, or use a different header: `mps2-an386` "
                   "has no operating system, so its C library has fewer "
                   "headers");
    else
      report(Import.HeaderRange,
             "Clang cannot read the C header `" + Name +
                 "`: " + makePrintable(Header.error().Message),
             "make sure that a C program with only `#include <" + Name +
                 ">` compiles");
    return;
  }
  for (auto &Entry : Header->UnsupportedNames)
    Info.CDeclarations.UnsupportedNames.try_emplace(
        Entry.getKey(), std::move(Entry.getValue()));
  for (auto &Entry : Header->Functions) {
    // The header of a C program can declare `main`. Then the Gurat `main` is
    // that function.
    if (Entry.getKey() == MainName)
      continue;
    CFunctionHeaders.try_emplace(Entry.getKey(), makePrintable(Import.Header));
    Info.CDeclarations.Functions.try_emplace(Entry.getKey(),
                                             std::move(Entry.getValue()));
  }
}

void Analyzer::declareFunction(const ast::Function &Function) {
  const ast::Name &Name = Function.FunctionName;
  std::optional<Signature> Type = Signature();
  if (Function.ReturnType) {
    Type->ReturnType = Type::I32;
    llvm::StringRef TypeName = Function.ReturnType->Text;
    if (TypeName != "i32") {
      if (!reportUnsupportedCName(*Function.ReturnType))
        report(Function.ReturnType->Range,
               isPlannedType(TypeName)
                   ? "the type `" + TypeName.str() + "` is not supported yet"
                   : "unknown type `" + TypeName.str() + "`",
               "this version of Gurat has only the type `i32`");
      Type = std::nullopt;
    }
  }
  Info.Functions.push_back({
      .Type = Type.value_or(Signature()),
      .IsMain = Name.Text == MainName,
  });
  if (auto Header = CFunctionHeaders.find(Name.Text);
      Header != CFunctionHeaders.end())
    report(Name.Range,
           "the C header `" + Header->second + "` already has a function `" +
               Name.Text.str() + "`",
           "give your function a different name");
  if (!Functions.try_emplace(Name.Text, Type).second)
    report(Name.Range,
           "there is more than one function `" + Name.Text.str() + "`",
           "give each function a different name");
}

std::expected<SemanticInfo, std::vector<Diagnostic>>
Analyzer::analyzeFile(const ast::File &Tree) {
  for (const ast::CImport &Import : Tree.CImports)
    importCHeader(Import);
  // A function can call a function that comes after it, so all names must be
  // known before the first body.
  for (const ast::Function &Function : Tree.Functions)
    declareFunction(Function);
  for (const ast::Function &Function : Tree.Functions) {
    const std::optional<Signature> &Type =
        Functions.at(Function.FunctionName.Text);
    checkBody(Function, Type ? std::optional(Type->ReturnType) : std::nullopt);
  }
  if (!Functions.contains(MainName))
    report(std::nullopt, "there is no function `main`",
           "a program starts at `main`: add `fn main() { }`");
  if (Errors.empty())
    return std::move(Info);
  // An error with no range is about the full file, and it comes last.
  llvm::stable_sort(Errors, [](const Diagnostic &A, const Diagnostic &B) {
    return A.Range && (!B.Range || A.Range->Begin < B.Range->Begin);
  });
  return std::unexpected(std::move(Errors));
}

std::expected<SemanticInfo, std::vector<Diagnostic>>
gurat::analyze(const ast::File &Tree, Target BuildTarget) {
  return Analyzer(BuildTarget).analyzeFile(Tree);
}
