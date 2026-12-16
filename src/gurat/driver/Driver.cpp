// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/driver/Driver.h"

#include "gurat/Version.h"
#include "gurat/codegen/CodeGen.h"
#include "gurat/diagnostics/Diagnostic.h"
#include "gurat/diagnostics/SetupError.h"
#include "gurat/driver/BuildAndRun.h"
#include "gurat/driver/CommandLine.h"
#include "gurat/driver/ExitCodes.h"
#include "gurat/ir/Ir.h"
#include "gurat/ir/Lowering.h"
#include "gurat/sema/Sema.h"
#include "gurat/syntax/Ast.h"
#include "gurat/syntax/Parser.h"
#include "gurat/target/Target.h"

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/raw_ostream.h"

#include <expected>

using namespace gurat;

namespace {

namespace path = llvm::sys::path;

constexpr llvm::StringLiteral UsageText =
    "Gurat: easy to learn, as fast as C, from game engines to "
    "microcontrollers.\n"
    "\n"
    "Usage: gurat <command> [options]\n"
    "\n"
    "Commands:\n"
    "  build <file.gur>  Make an executable file from a Gurat program.\n"
    "  run <file.gur>    Build a Gurat program and run it.\n"
    "\n"
    "Options for build and run:\n"
    "  --target <name>   Build for this target. The default is 'native', which "
    "is\n"
    "                    this machine. 'mps2-an386' is a Cortex-M4 board in "
    "QEMU.\n"
    "\n"
    "Options for build:\n"
    "  -o <path>         Write the executable file to this path. The default "
    "is\n"
    "                    the name of the source file with no extension, or "
    "with\n"
    "                    '.elf' for 'mps2-an386'.\n"
    "\n"
    "Options:\n"
    "  --help            Show this help text.\n"
    "  --version         Show the version of the Gurat toolchain.\n";

constexpr llvm::StringLiteral SourceExtension = ".gur";

int fail(const SetupError &Error) {
  llvm::errs() << "error: " << Error.Message << "\n";
  if (!Error.Help.empty())
    llvm::errs() << "help: " << Error.Help << "\n";
  return ExitSetupError;
}

// Compile the source text to the IR. On failure, write the errors.
std::expected<ir::Module, int> compileToIr(const CommandLine &Command,
                                           llvm::StringRef Text) {
  auto Tree = parse(Text);
  if (!Tree) {
    printDiagnostics(llvm::errs(), Command.InputPath, Text, Tree.error());
    return std::unexpected(ExitInputError);
  }
  if (Command.Dump == DumpStage::Ast)
    ast::dump(llvm::outs(), *Tree);
  auto Info = analyze(*Tree, Command.BuildTarget);
  if (!Info) {
    printDiagnostics(llvm::errs(), Command.InputPath, Text, Info.error());
    return std::unexpected(ExitInputError);
  }
  return lower(*Tree, *Info);
}

int buildOrRun(const CommandLine &Command) {
  // The program gets its name from the source file. A name such as '.gur' or
  // '..gur' leaves no name for the program.
  llvm::StringRef ProgramName = path::filename(Command.InputPath);
  if (!ProgramName.consume_back(SourceExtension) ||
      ProgramName.ltrim('.').empty())
    return fail({
        .Message = "'" + Command.InputPath + "' is not a Gurat source file",
        .Help = "the name of a source file ends with '.gur'",
    });
  auto Source = llvm::MemoryBuffer::getFile(Command.InputPath);
  if (!Source)
    return fail({
        .Message = "cannot read '" + Command.InputPath +
                   "': " + Source.getError().message(),
        .Help = "",
    });
  if (auto Found = checkTargetLibraries(Command.BuildTarget); !Found)
    return fail(Found.error());
  auto Program = compileToIr(Command, (*Source)->getBuffer());
  if (!Program)
    return Program.error();

  switch (Command.Dump) {
  case DumpStage::Ast:
    return ExitSuccess;
  case DumpStage::Ir:
    ir::dump(llvm::outs(), *Program);
    return ExitSuccess;
  case DumpStage::LlvmIr:
    if (auto Dumped = dumpLlvmIr(llvm::outs(), *Program, Command.BuildTarget);
        !Dumped)
      return fail(Dumped.error());
    return ExitSuccess;
  case DumpStage::None:
    break;
  }

  auto ExitCode = buildAndRun(*Program, Command);
  return ExitCode ? *ExitCode : fail(ExitCode.error());
}

} // namespace

int gurat::runCommandLine(llvm::ArrayRef<const char *> Arguments) {
  auto Command = parseCommandLine(Arguments);
  if (!Command)
    return fail(Command.error());
  switch (Command->Kind) {
  case Action::ShowHelp:
    llvm::outs() << UsageText;
    return ExitSuccess;
  case Action::ShowVersion:
    llvm::outs() << "gurat " << VersionString << "\n";
    return ExitSuccess;
  case Action::Build:
  case Action::Run:
    return buildOrRun(*Command);
  }
  llvm_unreachable("unknown action");
}
