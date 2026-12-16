// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/link/Link.h"

#include "gurat/diagnostics/SetupError.h"

// NOLINTNEXTLINE(llvm-include-order): clang-format sorts LLD after Clang
#include "clang/Basic/Diagnostic.h"
#include "clang/Basic/DiagnosticIDs.h"
#include "clang/Basic/DiagnosticOptions.h"
#include "clang/Driver/Compilation.h"
#include "clang/Driver/Driver.h"
#include "clang/Driver/Job.h"
#include "clang/Frontend/TextDiagnosticPrinter.h"
#include "lld/Common/Driver.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/CrashRecoveryContext.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Signals.h"
// The default argument of the Clang driver needs the full type.
#include "llvm/Support/VirtualFileSystem.h" // IWYU pragma: keep
#include "llvm/Support/raw_ostream.h"
#include "llvm/TargetParser/Host.h"

#include <expected>
#include <memory>
#include <string>
#include <vector>

LLD_HAS_DRIVER(elf)

using namespace gurat;

namespace {

// Clang and LLD read a word that starts with '-' as an option, and LLD reads
// a word that starts with '@' as a file with more arguments. "./" in front of
// a relative path makes sure that it is only a path.
std::string makePathArgument(llvm::StringRef FilePath) {
  if (llvm::sys::path::is_absolute(FilePath))
    return FilePath.str();
  return ("./" + FilePath).str();
}

} // namespace

std::expected<void, SetupError>
gurat::linkProgram(llvm::StringRef ObjectPath, llvm::StringRef ProgramPath) {
  // The Clang driver knows where each Linux distribution has the C start-up
  // files and the C library. It only makes the link command here, and starts
  // no program.
  clang::DiagnosticOptions Options;
  clang::TextDiagnosticPrinter Printer(llvm::errs(), Options);
  clang::DiagnosticsEngine Diagnostics(clang::DiagnosticIDs::create(), Options,
                                       &Printer, /*ShouldOwnClient=*/false);
  clang::driver::Driver Driver(
      GURAT_CLANG_PATH, llvm::sys::getDefaultTargetTriple(), Diagnostics);
  std::string Object = makePathArgument(ObjectPath);
  std::string Output = makePathArgument(ProgramPath);
  std::unique_ptr<clang::driver::Compilation> Compilation(
      Driver.BuildCompilation(
          {GURAT_CLANG_PATH, Object.c_str(), "-o", Output.c_str()}));

  SetupError LinkError = {
      .Message = "cannot link '" + ProgramPath.str() + "'",
      .Help = "this version of Gurat can call only the functions of the C "
              "library; if a file of the C library is missing, install the C "
              "development files (Arch Linux: base-devel, Ubuntu: "
              "build-essential)",
  };
  if (!Compilation || Compilation->containsError() ||
      Compilation->getJobs().size() != 1)
    return std::unexpected(LinkError);

  // Use the arguments of the link command, but not its linker program.
  std::vector<const char *> Arguments = {"ld.lld"};
  const clang::driver::Command &Command = *Compilation->getJobs().begin();
  Arguments.insert(Arguments.end(), Command.getArguments().begin(),
                   Command.getArguments().end());
  // LLD writes the output through a memory map, so a full disk gives a signal.
  // The crash recovery changes the signal into an error.
  llvm::CrashRecoveryContext::Enable();
  lld::Result Result = lld::lldMain(Arguments, llvm::outs(), llvm::errs(),
                                    {{.f = lld::Gnu, .d = &lld::elf::link}});
  llvm::CrashRecoveryContext::Disable();
  // LLD adds signal handlers that remove an incomplete output file.
  llvm::sys::unregisterHandlers();
  if (!Result.canRunAgain)
    return std::unexpected(SetupError{
        .Message = "the linker stopped before '" + ProgramPath.str() +
                   "' was complete",
        .Help = "make sure that the disk is not full",
    });
  if (Result.retCode != 0)
    return std::unexpected(LinkError);
  return {};
}
