// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_CODEGEN_CODEGEN_H
#define GURAT_CODEGEN_CODEGEN_H

#include "gurat/diagnostics/SetupError.h"
#include "gurat/ir/Ir.h"
#include "gurat/target/Target.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/raw_ostream.h"

#include <expected>

namespace gurat {

/// Compile a program to an object file for a target, with LLVM optimization
/// level 2.
std::expected<void, SetupError> writeObjectFile(const ir::Module &Program,
                                                Target BuildTarget,
                                                llvm::StringRef ObjectPath);

/// Write the LLVM IR of a program before optimization, for work on the
/// compiler.
std::expected<void, SetupError> dumpLlvmIr(llvm::raw_ostream &OS,
                                           const ir::Module &Program,
                                           Target BuildTarget);

} // namespace gurat

#endif // GURAT_CODEGEN_CODEGEN_H
