// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_DRIVER_DRIVER_H
#define GURAT_DRIVER_DRIVER_H

#include "llvm/ADT/ArrayRef.h"

namespace gurat {

/// Run the gurat command line. Arguments does not have the program name.
/// Return the exit code.
int runCommandLine(llvm::ArrayRef<const char *> Arguments);

} // namespace gurat

#endif // GURAT_DRIVER_DRIVER_H
