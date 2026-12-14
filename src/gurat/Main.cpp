// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/Version.h"

#include "llvm/Support/raw_ostream.h"

int main() {
  llvm::outs() << "gurat " << gurat::VersionString << "\n";
  return 0;
}
