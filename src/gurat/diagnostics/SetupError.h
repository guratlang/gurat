// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_DIAGNOSTICS_SETUPERROR_H
#define GURAT_DIAGNOSTICS_SETUPERROR_H

#include <string>

namespace gurat {

/// A problem that is not in the source code of the user: a wrong command
/// line, a missing file or a problem on the machine.
struct SetupError {
  std::string Message;
  /// What the user can do next. Empty when the message says it.
  std::string Help;
};

} // namespace gurat

#endif // GURAT_DIAGNOSTICS_SETUPERROR_H
