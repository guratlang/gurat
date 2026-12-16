// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_DRIVER_BUILDANDRUN_H
#define GURAT_DRIVER_BUILDANDRUN_H

#include "gurat/diagnostics/SetupError.h"
#include "gurat/driver/CommandLine.h"
#include "gurat/ir/Ir.h"

#include <expected>

namespace gurat {

/// Do `gurat build` or `gurat run` for a program with no errors. Return the
/// exit code of gurat. For `run`, this is the exit code of the program.
///
/// Only Linux can do this. On other systems, the result is always an error.
std::expected<int, SetupError> buildAndRun(const ir::Module &Program,
                                           const CommandLine &Command);

} // namespace gurat

#endif // GURAT_DRIVER_BUILDANDRUN_H
