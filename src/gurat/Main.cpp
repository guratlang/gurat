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

// Exit codes are part of the public interface.
constexpr int ExitSuccess = 0;
constexpr int ExitUsageError = 2;

} // namespace

int main(int Argc, char **Argv) {
  bool ShowHelp = Argc == 1;
  // Check all words first, so that an unknown word is an error also when a
  // known option comes before it.
  for (int I = 1; I < Argc; ++I) {
    llvm::StringRef Arg = Argv[I];
    if (Arg == "--help") {
      ShowHelp = true;
    } else if (Arg != "--version") {
      // A word that starts with '-' is an option. Any other word is a
      // command.
      llvm::StringRef Kind = Arg.starts_with("-") ? "option" : "command";
      llvm::errs() << "error: unknown " << Kind << " '" << Arg << "'\n"
                   << "help: run 'gurat --help' to see the usage\n";
      return ExitUsageError;
    }
  }
  // --help wins over --version.
  if (ShowHelp)
    llvm::outs() << UsageText;
  else
    llvm::outs() << "gurat " << gurat::VersionString << "\n";
  return ExitSuccess;
}
