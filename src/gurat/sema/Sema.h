// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_SEMA_SEMA_H
#define GURAT_SEMA_SEMA_H

#include "gurat/diagnostics/Diagnostic.h"
#include "gurat/ir/Type.h"
#include "gurat/syntax/Ast.h"

#include <expected>
#include <vector>

namespace gurat {

/// What semantic analysis knows about one function.
struct FunctionInfo {
  Type ReturnType = Type::None;
  /// The program starts at this function.
  bool IsMain = false;
};

/// The results of semantic analysis, one entry for each declaration.
struct SemanticInfo {
  /// In the order of ast::File::Functions.
  std::vector<FunctionInfo> Functions;
};

/// Check the names and the types of a file. On failure, the list has all errors
/// in source order.
std::expected<SemanticInfo, std::vector<Diagnostic>>
analyze(const ast::File &Tree);

} // namespace gurat

#endif // GURAT_SEMA_SEMA_H
