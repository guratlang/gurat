// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/support/MsvcClangFix.h"

#include "clang/Basic/Diagnostic.h"

#include <memory>

void std::default_delete<clang::DiagnosticConsumer>::operator()(
    clang::DiagnosticConsumer *Consumer) const noexcept {
  // A deleter must delete its pointer.
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
  delete Consumer;
}
