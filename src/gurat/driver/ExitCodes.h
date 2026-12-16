// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_DRIVER_EXITCODES_H
#define GURAT_DRIVER_EXITCODES_H

namespace gurat {

// Exit codes are part of the public interface.
constexpr int ExitSuccess = 0;
constexpr int ExitInputError = 1;
constexpr int ExitSetupError = 2;

} // namespace gurat

#endif // GURAT_DRIVER_EXITCODES_H
