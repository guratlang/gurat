// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/driver/Driver.h"

#include "gurat/Version.h"
#include "gurat/codegen/CodeGen.h"
#include "gurat/diagnostics/Diagnostic.h"
#include "gurat/diagnostics/SetupError.h"
#include "gurat/driver/CommandLine.h"
#include "gurat/driver/StopSignals.h"
#include "gurat/ir/Ir.h"
#include "gurat/ir/Lowering.h"
#include "gurat/link/Link.h"
#include "gurat/sema/Sema.h"
#include "gurat/syntax/Ast.h"
#include "gurat/syntax/Parser.h"
#include "gurat/target/Target.h"

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/Twine.h"
#include "llvm/Support/Errno.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"

#include <cerrno>
#include <expected>
#include <fcntl.h>
#include <optional>
#include <string>
// POSIX gives strsignal only in this header, not in <cstring>.
// NOLINTNEXTLINE(modernize-deprecated-headers): see above
#include <string.h>
#include <sys/wait.h>
#include <system_error>
#include <unistd.h>
#include <utility>
#include <vector>

using namespace gurat;

namespace {

namespace fs = llvm::sys::fs;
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

// Exit codes are part of the public interface.
constexpr int ExitSuccess = 0;
constexpr int ExitInputError = 1;
constexpr int ExitSetupError = 2;

constexpr llvm::StringLiteral SourceExtension = ".gur";

int fail(const SetupError &Error) {
  llvm::errs() << "error: " << Error.Message << "\n";
  if (!Error.Help.empty())
    llvm::errs() << "help: " << Error.Help << "\n";
  return ExitSetupError;
}

std::string pathError(llvm::StringRef Action, llvm::StringRef FilePath,
                      std::error_code EC) {
  return ("cannot " + Action + " '" + FilePath + "': " + EC.message()).str();
}

// A new folder for the files that gurat makes while it works. The destructor
// removes the folder with all its files.
class TemporaryFolder {
public:
  static std::expected<TemporaryFolder, SetupError> create() {
    llvm::SmallString<128> NewPath;
    if (std::error_code EC = fs::createUniqueDirectory("gurat", NewPath))
      return std::unexpected(SetupError{
          .Message = "cannot make a temporary folder: " + EC.message(),
          .Help = "make sure that the folder in TMPDIR exists and that you "
                  "can write to it",
      });
    return TemporaryFolder(NewPath);
  }

  TemporaryFolder(TemporaryFolder &&Other) noexcept
      : FolderPath(std::move(Other.FolderPath)) {
    Other.FolderPath.clear();
  }
  TemporaryFolder(const TemporaryFolder &) = delete;
  TemporaryFolder &operator=(const TemporaryFolder &) = delete;
  TemporaryFolder &operator=(TemporaryFolder &&) = delete;

  ~TemporaryFolder() {
    if (FolderPath.empty())
      return;
    if (std::error_code EC =
            fs::remove_directories(FolderPath, /*IgnoreErrors=*/false))
      llvm::errs() << "warning: " << pathError("remove", FolderPath, EC)
                   << "\n";
  }

  [[nodiscard]] std::string file(const llvm::Twine &Name) const {
    llvm::SmallString<128> FilePath(FolderPath);
    path::append(FilePath, Name);
    return FilePath.str().str();
  }

private:
  explicit TemporaryFolder(llvm::StringRef Path) : FolderPath(Path) {}

  llvm::SmallString<128> FolderPath;
};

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

// Write the program to ProgramPath. The object file goes into Folder.
std::expected<void, SetupError> makeProgram(const ir::Module &Program,
                                            Target BuildTarget,
                                            const TemporaryFolder &Folder,
                                            llvm::StringRef ProgramPath,
                                            StopSignals &Signals) {
  std::string ObjectPath = Folder.file("program.o");
  if (auto Written = writeObjectFile(Program, BuildTarget, ObjectPath);
      !Written)
    return Written;
  // LLD has a signal handler that removes its output file. Then LLD cannot
  // complete its work and writes an error that has no meaning for the user.
  Signals.block();
  auto Linked = linkProgram(BuildTarget, ObjectPath, ProgramPath);
  Signals.unblock();
  return Linked;
}

// A device such as /dev/null, or a pipe.
bool isDevice(llvm::StringRef FilePath) {
  return fs::exists(FilePath) && !fs::is_directory(FilePath) &&
         !fs::is_regular_file(FilePath);
}

// Make the folder for the output file. Also find the usual problems with the
// path here, because the errors of LLD do not tell the user what to do.
std::expected<void, std::error_code>
prepareOutputPath(llvm::StringRef OutputPath) {
  // LLVM gives the file name "." for a path that ends with a separator.
  if (fs::is_directory(OutputPath) || path::filename(OutputPath) == ".")
    return std::unexpected(std::make_error_code(std::errc::is_a_directory));
  // A device needs no new file in its folder.
  if (isDevice(OutputPath))
    return {};
  llvm::StringRef Parent = path::parent_path(OutputPath);
  if (Parent.empty())
    Parent = ".";
  // The umask of the user limits the permissions, the same as for mkdir.
  if (std::error_code EC = fs::create_directories(
          Parent, /*IgnoreExisting=*/true, fs::perms::all_all))
    return std::unexpected(EC);
  if (!fs::is_directory(Parent))
    return std::unexpected(std::make_error_code(std::errc::not_a_directory));
  if (std::error_code EC = fs::access(Parent, fs::AccessMode::Write))
    return std::unexpected(EC);
  return {};
}

std::expected<void, SetupError> buildProgram(const ir::Module &Program,
                                             const CommandLine &Command,
                                             const TemporaryFolder &Folder,
                                             StopSignals &Signals) {
  std::string OutputPath = Command.OutputPath;
  if (OutputPath.empty()) {
    OutputPath = path::stem(Command.InputPath).str();
    // The programmers for boards use this extension.
    if (Command.BuildTarget != Target::Native)
      OutputPath += ".elf";
  }
  if (fs::equivalent(Command.InputPath, OutputPath))
    return std::unexpected(SetupError{
        .Message = "the output file '" + OutputPath + "' is the source file",
        .Help = "give a different path with '-o'",
    });
  if (auto Prepared = prepareOutputPath(OutputPath); !Prepared)
    return std::unexpected(SetupError{
        .Message = pathError("write", OutputPath, Prepared.error()),
        .Help = "",
    });
  if (!isDevice(OutputPath))
    return makeProgram(Program, Command.BuildTarget, Folder, OutputPath,
                       Signals);
  // LLD stops gurat when it cannot write to a device, so LLD writes a file and
  // gurat copies it.
  std::string ProgramPath = Folder.file("program");
  if (auto Made = makeProgram(Program, Command.BuildTarget, Folder, ProgramPath,
                              Signals);
      !Made)
    return Made;
  if (std::error_code EC = fs::copy_file(ProgramPath, OutputPath))
    return std::unexpected(SetupError{
        .Message = pathError("write", OutputPath, EC),
        .Help = "",
    });
  return {};
}

// The command that runs a program on a target.
struct RunCommand {
  std::string Executable;
  // The first argument is the name of the executable.
  std::vector<std::string> Arguments;
  // An empty path means the null device. No value means the stdin of gurat.
  std::optional<llvm::StringRef> Stdin;
};

std::expected<RunCommand, SetupError>
makeRunCommand(Target BuildTarget, const std::string &ProgramPath) {
  if (BuildTarget == Target::Native)
    return RunCommand{
        .Executable = ProgramPath,
        .Arguments = {ProgramPath},
        .Stdin = std::nullopt,
    };
  auto Emulator = llvm::sys::findProgramByName("qemu-system-arm");
  if (!Emulator)
    return std::unexpected(SetupError{
        .Message = "cannot find 'qemu-system-arm', which runs the programs for "
                   "'mps2-an386'",
        .Help = "install it (Arch Linux: sudo pacman -S qemu-system-arm, "
                "Ubuntu: sudo apt install qemu-system-arm)",
    });
  // cmake/CheckQemuRun.cmake has the same command for the C programs, and tells
  // why it has these options.
  return RunCommand{
      .Executable = *Emulator,
      .Arguments =
          {
              *Emulator,
              "-M",
              "mps2-an386",
              "-display",
              "none",
              "-monitor",
              "none",
              "-chardev",
              "stdio,id=out,mux=on",
              "-serial",
              "chardev:out",
              "-semihosting-config",
              "enable=on,target=native,chardev=out",
              "-kernel",
              ProgramPath,
          },
      // QEMU changes the settings of a terminal on stdin, and some keys then
      // control QEMU.
      .Stdin = "",
  };
}

// Keeps the settings of stdout, and sets them back at the end of the scope.
// QEMU makes its stdout non-blocking and does not set it back. The shell and
// the next command use the same stdout, and they would lose output.
class StdoutSettings {
public:
  StdoutSettings() = default;
  StdoutSettings(const StdoutSettings &) = delete;
  StdoutSettings &operator=(const StdoutSettings &) = delete;
  StdoutSettings(StdoutSettings &&) = delete;
  StdoutSettings &operator=(StdoutSettings &&) = delete;
  ~StdoutSettings() {
    // There are no flags when stdout is closed.
    if (Flags != -1)
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): the POSIX interface
      ::fcntl(STDOUT_FILENO, F_SETFL, Flags);
  }

private:
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): the POSIX interface
  int Flags = ::fcntl(STDOUT_FILENO, F_GETFL);
};

// Build the program in Folder, run it and return its exit code. The exit code
// has no meaning when Signals then has a signal.
std::expected<int, SetupError> runProgram(const ir::Module &Program,
                                          const CommandLine &Command,
                                          const TemporaryFolder &Folder,
                                          StopSignals &Signals) {
  std::string ProgramPath = Folder.file(path::stem(Command.InputPath));
  if (auto Made = makeProgram(Program, Command.BuildTarget, Folder, ProgramPath,
                              Signals);
      !Made)
    return std::unexpected(Made.error());
  if (Signals.hasSignal())
    return ExitInputError;
  auto Run = makeRunCommand(Command.BuildTarget, ProgramPath);
  if (!Run)
    return std::unexpected(Run.error());
  std::vector<llvm::StringRef> Arguments(Run->Arguments.begin(),
                                         Run->Arguments.end());
  std::string Message;
  bool CannotStart = false;
  StdoutSettings KeepSettings;
  // ExecuteAndWait cannot tell the exit codes 126 and 127 of the program from
  // a program that did not start, so gurat waits for the program itself.
  llvm::sys::ProcessInfo Process = llvm::sys::ExecuteNoWait(
      Run->Executable, Arguments, /*Env=*/std::nullopt,
      /*Redirects=*/{Run->Stdin, std::nullopt, std::nullopt},
      /*MemoryLimit=*/0, &Message, &CannotStart);
  if (CannotStart)
    return std::unexpected(SetupError{
        .Message = "cannot run the program: " + Message,
        .Help = "make sure that programs can run in the folder in "
                "TMPDIR",
    });
  Signals.startForwarding(Process.Pid);
  int Status = 0;
  if (llvm::sys::RetryAfterSignal(/*Fail=*/-1, ::waitpid, Process.Pid, &Status,
                                  /*options=*/0) == -1)
    return std::unexpected(SetupError{
        .Message = "cannot wait for the program: " +
                   std::error_code(errno, std::generic_category()).message(),
        .Help = "",
    });
  Signals.stopForwarding();
  // NOLINTBEGIN(misc-include-cleaner): glibc also has the status macros in
  // <stdlib.h>, and the check finds only that header.
  // A signal stopped the program, so there is no exit code.
  if (WIFSIGNALED(Status)) {
    // For example, the user stopped the program, or closed the pipe that gets
    // its output. This is not an error.
    if (Signals.stopWith(WTERMSIG(Status)))
      return ExitInputError;
    // NOLINTNEXTLINE(concurrency-mt-unsafe): gurat has only one thread here
    const char *Reason = ::strsignal(WTERMSIG(Status));
    llvm::errs() << "error: the program stopped: " << Reason << "\n";
    return ExitInputError;
  }
  // A program can handle a signal and continue. But QEMU exits with 0 after a
  // signal from the user, and the program on the board does not get the signal.
  if (Command.BuildTarget == Target::Native)
    Signals.forget();
  return WEXITSTATUS(Status);
  // NOLINTEND(misc-include-cleaner)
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
        .Message = pathError("read", Command.InputPath, Source.getError()),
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

  // The destructors run in the opposite order: first gurat removes the folder,
  // and then it can stop from a signal.
  StopSignals Signals;
  auto Folder = TemporaryFolder::create();
  if (!Folder)
    return fail(Folder.error());
  if (Command.Kind == Action::Run) {
    auto ExitCode = runProgram(*Program, Command, *Folder, Signals);
    return ExitCode ? *ExitCode : fail(ExitCode.error());
  }
  if (auto Built = buildProgram(*Program, Command, *Folder, Signals); !Built)
    return fail(Built.error());
  return ExitSuccess;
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
