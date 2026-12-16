// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/driver/Driver.h"

#include "llvm/ADT/ArrayRef.h"

#include <cstddef>

int main(int Argc, char **Argv) {
  llvm::ArrayRef<const char *> Arguments(Argv, static_cast<std::size_t>(Argc));
  return gurat::runCommandLine(Arguments.drop_front());
}
