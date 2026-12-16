// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_DRIVER_BUILDANDRUN_H
#define GURAT_DRIVER_BUILDANDRUN_H

#include "gurat/diagnostics/SetupError.h"
#include "gurat/driver/CommandLine.h"
#include "gurat/ir/Ir.h"
#include "gurat/target/Target.h"

#include <expected>

namespace gurat {

/// Check that this machine has what is necessary to make programs for
/// BuildTarget. The front end also needs this for a target that is not native,
/// because the C headers of the target are in its libraries.
std::expected<void, SetupError> checkBuildTarget(Target BuildTarget);

/// Do `gurat build` or `gurat run` for a program with no errors. Return the
/// exit code of gurat. For `run`, this is the exit code of the program.
///
/// Only Linux can do this. On other systems, the result is always an error.
std::expected<int, SetupError> buildAndRun(const ir::Module &Program,
                                           const CommandLine &Command);

} // namespace gurat

#endif // GURAT_DRIVER_BUILDANDRUN_H
