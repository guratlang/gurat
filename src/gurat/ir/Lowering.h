// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_IR_LOWERING_H
#define GURAT_IR_LOWERING_H

#include "gurat/ir/Ir.h"
#include "gurat/sema/Sema.h"
#include "gurat/syntax/Ast.h"

namespace gurat {

/// Change a checked syntax tree into the IR. Info must be the result of
/// analyze() for this tree.
ir::Module lower(const ast::File &Tree, const SemanticInfo &Info);

} // namespace gurat

#endif // GURAT_IR_LOWERING_H
