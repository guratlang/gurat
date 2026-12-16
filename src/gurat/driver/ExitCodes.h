// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_DRIVER_EXITCODES_H
#define GURAT_DRIVER_EXITCODES_H

namespace gurat {

// Exit codes are part of the public interface.

/// gurat did all its work.
constexpr int ExitSuccess = 0;
/// The source file has errors, or a signal stopped the program.
constexpr int ExitInputError = 1;
/// The command line is wrong, or there is a problem on the machine.
constexpr int ExitSetupError = 2;

} // namespace gurat

#endif // GURAT_DRIVER_EXITCODES_H
