// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_LINK_LINK_H
#define GURAT_LINK_LINK_H

#include "gurat/diagnostics/SetupError.h"

#include "llvm/ADT/StringRef.h"

#include <expected>

namespace gurat {

/// Link an object file with the C library of this machine into an
/// executable file. LLD runs inside this process. LLD and the Clang driver
/// write the details of an error to stderr.
std::expected<void, SetupError> linkProgram(llvm::StringRef ObjectPath,
                                            llvm::StringRef ProgramPath);

} // namespace gurat

#endif // GURAT_LINK_LINK_H
