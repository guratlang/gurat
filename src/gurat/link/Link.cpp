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
// The default argument of the Clang driver needs the full type.
#include "llvm/Support/VirtualFileSystem.h" // IWYU pragma: keep
#include "llvm/Support/raw_ostream.h"
#include "llvm/TargetParser/Host.h"

#include <expected>
#include <memory>
#include <string>
#include <vector>

// The ELF linker of LLD.
LLD_HAS_DRIVER(elf)

using namespace gurat;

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
  std::string Object = ObjectPath.str();
  std::string Output = ProgramPath.str();
  std::unique_ptr<clang::driver::Compilation> Compilation(
      Driver.BuildCompilation(
          {GURAT_CLANG_PATH, Object.c_str(), "-o", Output.c_str()}));

  SetupError LinkError = {
      .Message = "cannot link '" + Output + "'",
      .Help = "if a C library file is missing, install the C development "
              "files (Arch Linux: base-devel, Ubuntu: build-essential)",
  };
  if (!Compilation || Compilation->containsError() ||
      Compilation->getJobs().size() != 1)
    return std::unexpected(LinkError);

  // Use the arguments of the link command, but not its linker program.
  std::vector<const char *> Arguments = {"ld.lld"};
  const clang::driver::Command &Command = *Compilation->getJobs().begin();
  Arguments.insert(Arguments.end(), Command.getArguments().begin(),
                   Command.getArguments().end());
  lld::Result Result = lld::lldMain(Arguments, llvm::outs(), llvm::errs(),
                                    {{.f = lld::Gnu, .d = &lld::elf::link}});
  if (Result.retCode != 0)
    return std::unexpected(LinkError);
  return {};
}
