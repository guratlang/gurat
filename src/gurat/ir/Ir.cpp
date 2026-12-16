// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/ir/Ir.h"

#include "gurat/ir/Type.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/raw_ostream.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>

using namespace gurat;

namespace {

llvm::StringRef typeName(Type T) {
  switch (T) {
  case Type::None:
    return "none";
  case Type::I32:
    return "i32";
  case Type::CStr:
    return "cstr";
  case Type::StringLiteral:
    break;
  }
  llvm_unreachable("the IR does not have this type");
}

void dumpValue(llvm::raw_ostream &OS, const ir::Value &Value) {
  OS << typeName(Value.ValueType) << " ";
  if (const auto *Number = std::get_if<std::int32_t>(&Value.Content))
    OS << *Number;
  else if (const auto *Text = std::get_if<std::string>(&Value.Content))
    (OS << "\"").write_escaped(*Text) << "\"";
  else
    OS << "%" << std::get<ir::CallResult>(Value.Content).Call;
}

void dumpBlock(llvm::raw_ostream &OS, const ir::Module &Program,
               const ir::Block &Block) {
  for (std::size_t I = 0; I < Block.Calls.size(); ++I) {
    const ir::Call &Call = Block.Calls[I];
    OS << "    %" << I << " = call " << Program.Functions[Call.Callee].Name
       << "(";
    llvm::StringRef Separator;
    for (const ir::Value &Argument : Call.Arguments) {
      OS << Separator;
      dumpValue(OS, Argument);
      Separator = ", ";
    }
    OS << ")\n";
  }
  OS << "    return";
  if (const auto &Result = Block.Terminator.Result) {
    OS << " ";
    dumpValue(OS, *Result);
  }
  OS << "\n";
}

void dumpFunction(llvm::raw_ostream &OS, const ir::Module &Program,
                  const ir::Function &Function) {
  OS << (Function.Blocks.empty() ? "c function " : "function ") << Function.Name
     << "(";
  llvm::StringRef Separator;
  for (Type Parameter : Function.Type.Parameters) {
    OS << Separator << typeName(Parameter);
    Separator = ", ";
  }
  if (Function.Type.IsVariadic)
    OS << Separator << "...";
  OS << ") -> " << typeName(Function.Type.ReturnType) << "\n";
  for (std::size_t I = 0; I < Function.Blocks.size(); ++I) {
    OS << "  block" << I << ":\n";
    dumpBlock(OS, Program, Function.Blocks[I]);
  }
}

} // namespace

void ir::dump(llvm::raw_ostream &OS, const Module &Program) {
  OS << "module\n";
  for (const Function &Function : Program.Functions)
    dumpFunction(OS, Program, Function);
}
