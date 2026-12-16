// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/driver/CommandLine.h"

#include "gurat/diagnostics/SetupError.h"
#include "gurat/target/Target.h"

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"

#include <expected>
#include <string>
#include <utility>

using namespace gurat;

namespace {

std::unexpected<SetupError> usageError(std::string Message) {
  return std::unexpected(SetupError{
      .Message = std::move(Message),
      .Help = "run 'gurat --help' to see the usage",
  });
}

std::unexpected<SetupError> unknownOption(llvm::StringRef Word) {
  return usageError("unknown option '" + Word.str() + "'");
}

std::unexpected<SetupError> unexpectedArgument(llvm::StringRef Word) {
  return usageError("unexpected argument '" + Word.str() + "'");
}

// Read a command line with no command, for example --version. --help wins
// over --version.
std::expected<CommandLine, SetupError>
parseGlobalOptions(llvm::ArrayRef<const char *> Words) {
  CommandLine Result;
  Result.Kind = Action::ShowVersion;
  for (llvm::StringRef Word : Words) {
    if (Word == "--help")
      Result.Kind = Action::ShowHelp;
    else if (Word.starts_with("-") && Word != "--version")
      return unknownOption(Word);
    else if (Word != "--version")
      return unexpectedArgument(Word);
  }
  return Result;
}

std::expected<DumpStage, SetupError> parseDumpStage(llvm::StringRef Name) {
  if (Name == "ast")
    return DumpStage::Ast;
  if (Name == "ir")
    return DumpStage::Ir;
  if (Name == "llvm")
    return DumpStage::LlvmIr;
  return usageError("unknown stage '" + Name.str() + "' for '--dump'");
}

// Read the words after 'build' or 'run'.
std::expected<CommandLine, SetupError>
parseBuildOptions(Action Kind, llvm::ArrayRef<const char *> Words) {
  CommandLine Result;
  Result.Kind = Kind;
  while (!Words.empty()) {
    llvm::StringRef Word = Words.consume_front();
    if ((Word == "-o" && Kind == Action::Build) || Word == "--target") {
      if (Words.empty())
        return usageError("the option '" + Word.str() + "' needs a value");
      llvm::StringRef Value = Words.consume_front();
      if (Word == "-o") {
        Result.OutputPath = Value.str();
        continue;
      }
      auto NewTarget = findTarget(Value);
      if (!NewTarget)
        return std::unexpected(SetupError{
            .Message = "unknown target '" + Value.str() + "'",
            .Help = "the known targets are 'native' and 'mps2-an386'",
        });
      Result.BuildTarget = *NewTarget;
    } else if (Word.consume_front("--dump=")) {
      auto Stage = parseDumpStage(Word);
      if (!Stage)
        return std::unexpected(Stage.error());
      Result.Dump = *Stage;
    } else if (Word.starts_with("-")) {
      return unknownOption(Word);
    } else if (!Result.InputPath.empty()) {
      return unexpectedArgument(Word);
    } else {
      Result.InputPath = Word.str();
    }
  }
  if (Result.InputPath.empty())
    return usageError("the source file is missing");
  return Result;
}

} // namespace

std::expected<CommandLine, SetupError>
gurat::parseCommandLine(llvm::ArrayRef<const char *> Arguments) {
  if (Arguments.empty())
    return CommandLine();
  llvm::StringRef First = Arguments.front();
  if (First.starts_with("-"))
    return parseGlobalOptions(Arguments);
  if (First == "build")
    return parseBuildOptions(Action::Build, Arguments.drop_front());
  if (First == "run")
    return parseBuildOptions(Action::Run, Arguments.drop_front());
  return usageError("unknown command '" + First.str() + "'");
}
