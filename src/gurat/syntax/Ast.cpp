// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/syntax/Ast.h"

#include "llvm/Support/raw_ostream.h"

void gurat::ast::dump(llvm::raw_ostream &OS, const File &Tree) {
  OS << "File\n";
  for (const Function &Fn : Tree.Functions) {
    OS << "  Function " << Fn.FunctionName.Text;
    if (Fn.ReturnType)
      OS << " -> " << Fn.ReturnType->Text;
    OS << "\n";
    for (const ReturnStatement &Return : Fn.Body) {
      OS << "    Return\n";
      if (Return.Value) {
        OS << "      IntegerLiteral ";
        if (const auto &Value = Return.Value->Value)
          OS << *Value;
        else
          OS << "too large";
        OS << "\n";
      }
    }
  }
}
