// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/ir/Ir.h"

#include "gurat/ir/Type.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/raw_ostream.h"

#include <cstddef>

using namespace gurat;

namespace {

llvm::StringRef typeName(Type T) {
  switch (T) {
  case Type::None:
    return "none";
  case Type::I32:
    return "i32";
  }
  llvm_unreachable("unknown type");
}

} // namespace

void ir::dump(llvm::raw_ostream &OS, const Module &Program) {
  OS << "module\n";
  for (const Function &Fn : Program.Functions) {
    OS << "function " << Fn.Name << " -> " << typeName(Fn.ReturnType) << "\n";
    for (std::size_t I = 0; I < Fn.Blocks.size(); ++I) {
      OS << "  block" << I << ":\n    return";
      if (const auto &Value = Fn.Blocks[I].Terminator.Value)
        OS << " " << typeName(Value->ValueType) << " " << Value->Value;
      OS << "\n";
    }
  }
}
