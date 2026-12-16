// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_DRIVER_COMMANDLINE_H
#define GURAT_DRIVER_COMMANDLINE_H

#include "gurat/diagnostics/SetupError.h"
#include "gurat/target/Target.h"

#include "llvm/ADT/ArrayRef.h"

#include <cstdint>
#include <expected>
#include <string>

namespace gurat {

/// What the user wants gurat to do.
enum class Action : std::uint8_t { ShowHelp, ShowVersion, Build, Run };

/// A compiler stage that the hidden option --dump can print.
enum class DumpStage : std::uint8_t { None, Ast, Ir, LlvmIr };

/// A correct command line. The fields after Kind are only for Build and Run.
/// An empty command line shows the help text.
struct CommandLine {
  Action Kind = Action::ShowHelp;
  std::string InputPath;
  /// Empty when the command line has no -o.
  std::string OutputPath;
  Target BuildTarget = Target::Native;
  DumpStage Dump = DumpStage::None;
};

/// Read the command line. Arguments does not have the program name.
std::expected<CommandLine, SetupError>
parseCommandLine(llvm::ArrayRef<const char *> Arguments);

} // namespace gurat

#endif // GURAT_DRIVER_COMMANDLINE_H
