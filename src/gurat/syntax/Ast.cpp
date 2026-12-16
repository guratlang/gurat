// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/syntax/Ast.h"

#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/Support/raw_ostream.h"

#include <variant>

using namespace gurat;

namespace {

// Writes one line for each node, with two more spaces for each level.
class Dumper {
public:
  explicit Dumper(llvm::raw_ostream &Stream) : OS(&Stream) {}

  void dumpFile(const ast::File &Tree) {
    startLine() << "File\n";
    nest([&] {
      for (const ast::CImport &Import : Tree.CImports)
        startLine() << "CImport " << Import.Header << "\n";
      for (const ast::Function &Function : Tree.Functions)
        dumpFunction(Function);
    });
  }

private:
  llvm::raw_ostream &startLine() { return OS->indent(Indent); }

  void nest(llvm::function_ref<void()> DumpChildren) {
    Indent += 2;
    DumpChildren();
    Indent -= 2;
  }

  void dumpFunction(const ast::Function &Function) {
    startLine() << "Function " << Function.FunctionName.Text;
    if (Function.ReturnType)
      *OS << " -> " << Function.ReturnType->Text;
    *OS << "\n";
    nest([&] {
      for (const ast::Statement &Statement : Function.Body) {
        if (const auto *Call = std::get_if<ast::Call>(&Statement))
          dumpCall(*Call);
        else
          dumpReturn(std::get<ast::ReturnStatement>(Statement));
      }
    });
  }

  void dumpReturn(const ast::ReturnStatement &Return) {
    startLine() << "Return\n";
    if (Return.Value)
      nest([&] { dumpExpression(*Return.Value); });
  }

  void dumpCall(const ast::Call &Call) {
    startLine() << "Call " << Call.Callee.Text << "\n";
    nest([&] {
      for (const ast::Expression &Argument : Call.Arguments)
        dumpExpression(Argument);
    });
  }

  void dumpExpression(const ast::Expression &Expression) {
    if (const auto *Call = std::get_if<ast::Call>(&Expression.Node)) {
      dumpCall(*Call);
    } else if (const auto *String =
                   std::get_if<ast::StringLiteral>(&Expression.Node)) {
      startLine() << "StringLiteral \"";
      OS->write_escaped(String->Value) << "\"\n";
    } else if (const auto *Name = std::get_if<ast::Name>(&Expression.Node)) {
      startLine() << "Name " << Name->Text << "\n";
    } else {
      startLine() << "IntegerLiteral ";
      if (const auto &Value =
              std::get<ast::IntegerLiteral>(Expression.Node).Value)
        *OS << *Value << "\n";
      else
        *OS << "too large\n";
    }
  }

  llvm::raw_ostream *OS;
  unsigned Indent = 0;
};

} // namespace

void ast::dump(llvm::raw_ostream &OS, const File &Tree) {
  Dumper(OS).dumpFile(Tree);
}
