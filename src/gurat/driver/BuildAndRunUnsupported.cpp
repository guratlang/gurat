// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Windows and macOS use this file in place of BuildAndRun.cpp.

#include "gurat/diagnostics/SetupError.h"
#include "gurat/driver/BuildAndRun.h"
#include "gurat/driver/CommandLine.h"
#include "gurat/ir/Ir.h"
#include "gurat/target/Target.h"

#include <expected>

using namespace gurat;

namespace {

std::unexpected<SetupError> onlyOnLinux() {
  return std::unexpected(SetupError{
      .Message = "this version of Gurat can make programs only on Linux",
      .Help = "use Linux x86-64 to build and run this program; on this "
              "system, gurat can only find the errors in a source file",
  });
}

} // namespace

std::expected<void, SetupError> gurat::checkBuildTarget(Target BuildTarget) {
  // The front end can find the errors in a native program with no libraries.
  if (BuildTarget == Target::Native)
    return {};
  return onlyOnLinux();
}

std::expected<int, SetupError>
gurat::buildAndRun(const ir::Module & /*Program*/,
                   const CommandLine & /*Command*/) {
  return onlyOnLinux();
}
