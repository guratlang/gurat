// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_TARGET_TARGET_H
#define GURAT_TARGET_TARGET_H

#include "gurat/diagnostics/SetupError.h"

#include "llvm/ADT/StringRef.h"

#include <cstdint>
#include <expected>
#include <optional>

namespace gurat {

/// A machine that gurat can build programs for.
enum class Target : std::uint8_t {
  /// The machine that runs gurat.
  Native,
  /// The Arm MPS2 board with the AN386 image (Cortex-M4 with FPU) in QEMU.
  Mps2An386,
};

/// The LLVM triple and the CPU name of a Cortex-M4 with FPU.
/// cmake/GuratCortexM.cmake and scripts/build-cortex-m-libs.sh have the same
/// values.
inline constexpr llvm::StringLiteral CortexM4Triple = "thumbv7em-none-eabihf";
inline constexpr llvm::StringLiteral CortexM4Cpu = "cortex-m4";

/// Find a target by its name on the command line.
std::optional<Target> findTarget(llvm::StringRef Name);

/// Make sure that the C library of a target is there. For `native`, the linker
/// finds this problem.
std::expected<void, SetupError> checkTargetLibraries(Target BuildTarget);

} // namespace gurat

#endif // GURAT_TARGET_TARGET_H
