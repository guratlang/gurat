// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Windows and macOS use this file in place of BuildAndRun.cpp.

#include "gurat/diagnostics/SetupError.h"
#include "gurat/driver/BuildAndRun.h"
#include "gurat/driver/CommandLine.h"
#include "gurat/ir/Ir.h"

#include <expected>

using namespace gurat;

std::expected<int, SetupError>
gurat::buildAndRun(const ir::Module & /*Program*/,
                   const CommandLine & /*Command*/) {
  return std::unexpected(SetupError{
      .Message = "this version of Gurat can make programs only on Linux",
      .Help = "use Linux x86-64 to build and run this program; on this "
              "system, gurat can only find the errors in a source file",
  });
}
