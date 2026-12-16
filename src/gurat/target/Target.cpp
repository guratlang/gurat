// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/target/Target.h"

#include "gurat/diagnostics/SetupError.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/FileSystem.h"

#include <expected>
#include <optional>

using namespace gurat;

std::optional<Target> gurat::findTarget(llvm::StringRef Name) {
  if (Name == "native")
    return Target::Native;
  if (Name == "mps2-an386")
    return Target::Mps2An386;
  return std::nullopt;
}

std::expected<void, SetupError>
gurat::checkTargetLibraries(Target BuildTarget) {
  // Without the CMake option, the path starts with /lib. Linux can have a
  // libc.a there, but not this start-up file.
  if (BuildTarget == Target::Native ||
      llvm::sys::fs::exists(GURAT_CORTEX_M_LIBS "/lib/crt0-semihost.o"))
    return {};
  return std::unexpected(SetupError{
      .Message = "cannot find the Cortex-M libraries, which are necessary for "
                 "'mps2-an386'",
      .Help = "run 'sh scripts/build-cortex-m-libs.sh <folder>' in the Gurat "
              "repository, and then build gurat with the CMake option "
              "'-DGURAT_CORTEX_M_LIBS=<folder>'",
  });
}
