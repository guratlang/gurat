// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/link/Link.h"

#include "gurat/diagnostics/SetupError.h"
#include "gurat/target/Target.h"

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
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Signals.h"
// The default argument of the Clang driver needs the full type.
#include "llvm/Support/VirtualFileSystem.h" // IWYU pragma: keep
#include "llvm/Support/raw_ostream.h"
#include "llvm/TargetParser/Host.h"

#include <expected>
#include <memory>
#include <optional>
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

// The arguments of LLD, without the program name. No value when a file of the
// C library is missing.
std::optional<std::vector<std::string>>
makeNativeArguments(const std::string &Object, const std::string &Output) {
  // The Clang driver knows where each Linux distribution has the C start-up
  // files and the C library. It only makes the link command here, and starts
  // no program.
  clang::DiagnosticOptions Options;
  clang::TextDiagnosticPrinter Printer(llvm::errs(), Options);
  clang::DiagnosticsEngine Diagnostics(clang::DiagnosticIDs::create(), Options,
                                       &Printer, /*ShouldOwnClient=*/false);
  clang::driver::Driver Driver(
      GURAT_CLANG_PATH, llvm::sys::getDefaultTargetTriple(), Diagnostics);
  std::unique_ptr<clang::driver::Compilation> Compilation(
      Driver.BuildCompilation(
          {GURAT_CLANG_PATH, Object.c_str(), "-o", Output.c_str()}));
  if (!Compilation || Compilation->containsError() ||
      Compilation->getJobs().size() != 1)
    return std::nullopt;

  // Use the arguments of the link command, but not its linker program.
  const clang::driver::Command &Command = *Compilation->getJobs().begin();
  return std::vector<std::string>(Command.getArguments().begin(),
                                  Command.getArguments().end());
}

// The link line for the board. cmake/GuratCortexM.cmake has the same line for
// the C programs.
std::vector<std::string> makeMps2An386Arguments(const std::string &Object,
                                                const std::string &Output) {
  const std::string Libraries = GURAT_CORTEX_M_LIBS "/lib";
  return {
      Libraries + "/crt0-semihost.o",
      Object,
      "--start-group",
      Libraries + "/libc.a",
      Libraries + "/libsemihost.a",
      "--end-group",
      Libraries + "/libclang_rt.builtins.a",
      "-L",
      Libraries,
      "-T",
      GURAT_MPS2_AN386_LINKER_SCRIPT,
      "-o",
      Output,
  };
}

std::optional<std::vector<std::string>>
makeLinkArguments(Target BuildTarget, const std::string &Object,
                  const std::string &Output) {
  switch (BuildTarget) {
  case Target::Native:
    return makeNativeArguments(Object, Output);
  case Target::Mps2An386:
    return makeMps2An386Arguments(Object, Output);
  }
  llvm_unreachable("unknown target");
}

// What the user can do when LLD cannot link the program.
llvm::StringRef makeLinkHelp(Target BuildTarget) {
  if (BuildTarget == Target::Native)
    return "this version of Gurat can call only the functions of the C "
           "library; if a file of the C library is missing, install the C "
           "development files (Arch Linux: base-devel, Ubuntu: "
           "build-essential)";
  return "this version of Gurat can call only the functions of the C library, "
         "and a function that needs an operating system does not work on "
         "'mps2-an386'; if a file is missing, build the Cortex-M libraries "
         "again with 'sh scripts/build-cortex-m-libs.sh <folder>' in the Gurat "
         "repository";
}

} // namespace

std::expected<void, SetupError>
gurat::linkProgram(Target BuildTarget, llvm::StringRef ObjectPath,
                   llvm::StringRef ProgramPath) {
  SetupError LinkError = {
      .Message = "cannot link '" + ProgramPath.str() + "'",
      .Help = makeLinkHelp(BuildTarget).str(),
  };
  auto LinkArguments = makeLinkArguments(
      BuildTarget, makePathArgument(ObjectPath), makePathArgument(ProgramPath));
  if (!LinkArguments)
    return std::unexpected(LinkError);
  std::vector<const char *> Arguments = {"ld.lld"};
  for (const std::string &Argument : *LinkArguments)
    Arguments.push_back(Argument.c_str());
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
