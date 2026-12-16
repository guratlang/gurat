// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_SEMA_SEMA_H
#define GURAT_SEMA_SEMA_H

#include "gurat/cimport/CImport.h"
#include "gurat/diagnostics/Diagnostic.h"
#include "gurat/ir/Type.h"
#include "gurat/syntax/Ast.h"
#include "gurat/target/Target.h"

#include <expected>
#include <vector>

namespace gurat {

/// What semantic analysis knows about one function.
struct FunctionInfo {
  Signature Type;
  /// The program starts at this function.
  bool IsMain = false;
};

/// The results of semantic analysis. A function is never in both lists.
struct SemanticInfo {
  /// In the order of ast::File::Functions.
  std::vector<FunctionInfo> Functions;
  /// The declarations of all C headers that the file imports.
  CHeader CDeclarations;
};

/// Read the C headers that a file imports, for a target, and check the names
/// and the types of the file. On failure, the list has all errors in source
/// order.
std::expected<SemanticInfo, std::vector<Diagnostic>>
analyze(const ast::File &Tree, Target BuildTarget);

} // namespace gurat

#endif // GURAT_SEMA_SEMA_H
