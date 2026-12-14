// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/Version.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/raw_ostream.h"

namespace {

constexpr llvm::StringLiteral UsageText =
    "Gurat: easy to learn, as fast as C, from game engines to "
    "microcontrollers.\n"
    "\n"
    "Usage: gurat [options]\n"
    "\n"
    "Options:\n"
    "  --help     Show this help text.\n"
    "  --version  Show the version of the Gurat toolchain.\n";

} // namespace

int main(int Argc, char **Argv) {
  if (Argc == 1 || llvm::StringRef(Argv[1]) == "--help") {
    llvm::outs() << UsageText;
    return 0;
  }
  llvm::outs() << "gurat " << gurat::VersionString << "\n";
  return 0;
}
