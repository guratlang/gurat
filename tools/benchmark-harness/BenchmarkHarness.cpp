// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// The benchmark harness. A benchmark is a pair: a Gurat program and its C
// reference, which has the same path with the extension .c.
//
// Usage: benchmark-harness measure --gurat <program> [--target <name>]...
//                                  [--json <file>] <Gurat file>...
//        benchmark-harness time --gurat <program> [--runs <number>]
//                               [--json <file>] <Gurat file>...
//        benchmark-harness check <baseline file> <result file>
//
// Exit codes: 0 = success, 1 = the check failed (a number is more than 10%
// worse than its baseline, has no baseline, or is missing), 2 = wrong command
// line or a set-up problem.

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Format.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

namespace fs = llvm::sys::fs;
namespace path = llvm::sys::path;

constexpr llvm::StringLiteral ClangPath = GURAT_LLVM_TOOLS_FOLDER "/clang";
constexpr llvm::StringLiteral LlvmSizePath =
    GURAT_LLVM_TOOLS_FOLDER "/llvm-size";

constexpr llvm::StringLiteral LldPath = GURAT_LLVM_TOOLS_FOLDER "/ld.lld";

constexpr llvm::StringLiteral NativeTarget = "native";
constexpr llvm::StringLiteral Mps2An386Target = "mps2-an386";

enum class Command : std::uint8_t { Measure, Time };

// A number can be this much worse than its baseline.
constexpr std::int64_t MaxWorsePercent = 10;

// One measured number of a benchmark pair. A smaller value is better.
struct Measurement {
  std::string Benchmark;
  std::string Target;
  // What the value is, with its unit, for example "size-bytes".
  std::string Number;
  std::int64_t Gurat = 0;
  std::int64_t C = 0;
};

// A set-up problem. It gives the exit code of the harness.
int setUpError(llvm::StringRef Message) {
  llvm::errs() << "error: " << Message << "\n";
  return 2;
}

int usageError(llvm::StringRef Message) {
  llvm::errs() << "error: " << Message << "\n"
               << "usage: benchmark-harness measure --gurat <program> "
                  "[--target <name>]... [--json <file>] <Gurat file>...\n"
                  "       benchmark-harness time --gurat <program> "
                  "[--runs <number>] [--json <file>] <Gurat file>...\n"
                  "       benchmark-harness check <baseline file> "
                  "<result file>\n";
  return 2;
}

// llvm::json calls this function for each element of the list.
bool fromJSON(const llvm::json::Value &Value, Measurement &Result,
              llvm::json::Path Path) {
  llvm::json::ObjectMapper Mapper(Value, Path);
  if (!Mapper || !Mapper.map("benchmark", Result.Benchmark) ||
      !Mapper.map("target", Result.Target) ||
      !Mapper.map("number", Result.Number) ||
      !Mapper.map("gurat", Result.Gurat) || !Mapper.map("c", Result.C))
    return false;
  // A value of 0 is a failed measurement, and a baseline of 0 has no
  // percentage.
  if (Result.Gurat > 0)
    return true;
  Path.field("gurat").report("expected a number above 0");
  return false;
}

std::expected<std::string, std::string> readFile(llvm::StringRef FilePath) {
  auto Buffer = llvm::MemoryBuffer::getFile(FilePath);
  if (!Buffer)
    return std::unexpected("cannot read '" + FilePath.str() +
                           "': " + Buffer.getError().message());
  return (*Buffer)->getBuffer().str();
}

bool isSameNumber(const Measurement &A, const Measurement &B) {
  return A.Benchmark == B.Benchmark && A.Target == B.Target &&
         A.Number == B.Number;
}

// Each number can occur only one time in a file. Two pairs with the same file
// name have the same numbers, and the check would see only the first pair.
std::expected<std::vector<Measurement>, std::string>
readMeasurements(llvm::StringRef FilePath) {
  auto Text = readFile(FilePath);
  if (!Text)
    return std::unexpected(Text.error());
  auto Measurements = llvm::json::parse<std::vector<Measurement>>(*Text);
  if (!Measurements)
    return std::unexpected("cannot read '" + FilePath.str() +
                           "': " + llvm::toString(Measurements.takeError()));
  for (auto It = Measurements->begin(); It != Measurements->end(); ++It)
    if (std::any_of(Measurements->begin(), It,
                    [&](const Measurement &M) { return isSameNumber(M, *It); }))
      return std::unexpected("cannot read '" + FilePath.str() +
                             "': " + It->Benchmark + " " + It->Target + " " +
                             It->Number + " occurs two times");
  return std::move(*Measurements);
}

// Run a program and wait for its end. Each exit code other than 0 is an
// error. The program gets an empty environment when HasEmptyEnvironment is
// true, and its stdout goes to StdoutPath (an empty path is the null device).
std::expected<void, std::string> runProgram(llvm::ArrayRef<std::string> Command,
                                            llvm::StringRef StdoutPath,
                                            bool HasEmptyEnvironment = false) {
  std::vector<llvm::StringRef> Args(Command.begin(), Command.end());
  std::optional<llvm::ArrayRef<llvm::StringRef>> Environment;
  if (HasEmptyEnvironment)
    Environment.emplace();
  const std::array<std::optional<llvm::StringRef>, 3> Redirects = {
      llvm::StringRef(),
      StdoutPath,
      std::nullopt,
  };
  std::string ErrorMessage;
  int ExitCode = llvm::sys::ExecuteAndWait(Args.front(), Args, Environment,
                                           Redirects, /*SecondsToWait=*/0,
                                           /*MemoryLimit=*/0, &ErrorMessage);
  if (ExitCode == 0)
    return {};
  if (ErrorMessage.empty())
    ErrorMessage = "the exit code is " + std::to_string(ExitCode);
  return std::unexpected("'" + llvm::join(Command, " ") +
                         "' failed: " + ErrorMessage);
}

// Run a program and give its stdout.
std::expected<std::string, std::string>
readProgramOutput(llvm::ArrayRef<std::string> Command,
                  const std::string &OutputPath) {
  if (auto Run = runProgram(Command, OutputPath); !Run)
    return std::unexpected(Run.error());
  return readFile(OutputPath);
}

// The bytes of code and data in a program. bss is not in this number, because
// it is only memory and not a part of the file.
std::expected<std::int64_t, std::string>
measureSize(const std::string &Program) {
  auto Output = readProgramOutput(
      {LlvmSizePath.str(), "--format=berkeley", Program}, Program + ".size");
  if (!Output)
    return std::unexpected(Output.error());
  // The second line starts with the sizes of text and data.
  llvm::SmallVector<llvm::StringRef> Words;
  llvm::SplitString(llvm::StringRef(*Output).split('\n').second, Words);
  std::int64_t Text = 0;
  std::int64_t Data = 0;
  if (Words.size() < 2 || Words[0].getAsInteger(10, Text) ||
      Words[1].getAsInteger(10, Data))
    return std::unexpected("cannot read the output of llvm-size: " + *Output);
  return Text + Data;
}

// The instructions that a native program runs from the start of main to its
// return, with the functions that main calls. The dynamic loader runs many more
// instructions before main than a small program does.
std::expected<std::int64_t, std::string>
measureInstructions(const std::string &Program) {
  auto Valgrind = llvm::sys::findProgramByName("valgrind");
  if (!Valgrind)
    return std::unexpected(std::string(
        "cannot find valgrind\nhelp: install valgrind (Arch Linux and "
        "Ubuntu: valgrind)"));
  const std::string CountPath = Program + ".callgrind";
  // When a program crashes, Valgrind writes a core file next to its log file.
  // Without a log file, the core file goes into the folder of the user.
  const std::string LogPath = Program + ".log";
  // With --quiet, the log has only errors. The environment is empty, because
  // variables such as LD_BIND_NOW and VALGRIND_OPTS change the count.
  if (auto Run = runProgram(
          {
              *Valgrind,
              "--quiet",
              "--tool=callgrind",
              "--toggle-collect=main",
              "--log-file=" + LogPath,
              "--callgrind-out-file=" + CountPath,
              Program,
          },
          /*StdoutPath=*/"", /*HasEmptyEnvironment=*/true);
      !Run) {
    if (auto Log = readFile(LogPath))
      llvm::errs() << *Log;
    return std::unexpected(Run.error());
  }
  auto Counts = readFile(CountPath);
  if (!Counts)
    return std::unexpected(Counts.error());
  llvm::StringRef Total =
      llvm::StringRef(*Counts).split("\nsummary: ").second.split('\n').first;
  std::int64_t Instructions = 0;
  if (Total.getAsInteger(10, Instructions))
    return std::unexpected("cannot find the summary in '" + CountPath + "'");
  return Instructions;
}

// Write the numbers as a Markdown table.
void printTable(llvm::ArrayRef<Measurement> Measurements) {
  llvm::outs() << "| Benchmark | Target | Number | Gurat | C | Gurat / C |\n"
               << "| --- | --- | --- | ---: | ---: | ---: |\n";
  for (const Measurement &M : Measurements)
    llvm::outs() << "| " << M.Benchmark << " | " << M.Target << " | "
                 << M.Number << " | " << M.Gurat << " | " << M.C << " | "
                 << llvm::format("%.2f", static_cast<double>(M.Gurat) /
                                             static_cast<double>(M.C))
                 << " |\n";
}

struct Options {
  std::string Gurat;
  // Only for `measure`.
  std::vector<std::string> Targets;
  // Only for `time`: how many times to build and to run each program.
  std::size_t Runs = 101;
  // The file for the numbers. Empty when the option is missing.
  std::string JsonPath;
  // The Gurat files of the pairs.
  std::vector<std::string> Sources;
};

// Give an empty word when the command line ends before Index.
llvm::StringRef wordAt(llvm::ArrayRef<const char *> Args, std::size_t Index) {
  return Index < Args.size() ? Args[Index] : "";
}

// Read the words after the command `measure` or `time`. A usage error gives the
// exit code of the harness.
std::expected<Options, int> parseOptions(Command Cmd,
                                         llvm::ArrayRef<const char *> Args) {
  Options Opts;
  std::string Runs;
  for (std::size_t I = 0; I < Args.size(); ++I) {
    llvm::StringRef Arg = Args[I];
    if (!Arg.starts_with("-")) {
      Opts.Sources.push_back(Arg.str());
      continue;
    }
    // Each option takes the next word as its value.
    std::string *Value = nullptr;
    llvm::StringRef ValueName;
    if (Arg == "--gurat") {
      Value = &Opts.Gurat;
      ValueName = "a program path";
    } else if (Arg == "--runs" && Cmd == Command::Time) {
      Value = &Runs;
      ValueName = "a number";
    } else if (Arg == "--target" && Cmd == Command::Measure) {
      Value = &Opts.Targets.emplace_back();
      ValueName = "a target name";
    } else if (Arg == "--json") {
      Value = &Opts.JsonPath;
      ValueName = "a file path";
    } else {
      return std::unexpected(usageError("unknown option '" + Arg.str() + "'"));
    }
    *Value = wordAt(Args, ++I);
    // An empty value is usually a shell variable that is not set. The table
    // goes to stdout, so the name "-" has no use.
    if (Value->empty() || *Value == "-")
      return std::unexpected(
          usageError(Arg.str() + " needs " + ValueName.str()));
  }
  if (Opts.Gurat.empty())
    return std::unexpected(usageError("--gurat is missing"));
  if (Opts.Sources.empty())
    return std::unexpected(usageError("no Gurat file"));
  for (const std::string &Target : Opts.Targets)
    if (Target != NativeTarget && Target != Mps2An386Target)
      return std::unexpected(usageError("unknown target '" + Target + "'"));
  if (!Runs.empty() &&
      (llvm::StringRef(Runs).getAsInteger(10, Opts.Runs) || Opts.Runs == 0))
    return std::unexpected(
        usageError("--runs needs a number above 0, not '" + Runs + "'"));
  if (Opts.Targets.empty())
    Opts.Targets.push_back(NativeTarget.str());
  return Opts;
}

std::expected<void, std::string> buildGurat(const std::string &Gurat,
                                            const std::string &Source,
                                            const std::string &Target,
                                            const std::string &Program) {
  return runProgram({Gurat, "build", Source, "--target", Target, "-o", Program},
                    /*StdoutPath=*/"");
}

// Build a C program for the machine that runs the harness.
std::expected<void, std::string> buildNativeC(const std::string &Source,
                                              const std::string &Program) {
  // gurat links with LLD, so the C program must use it too.
  return runProgram(
      {
          ClangPath.str(),
          "-std=c17",
          "-O2",
          "-fuse-ld=lld",
          Source,
          "-o",
          Program,
      },
      /*StdoutPath=*/"");
}

// Build a C program for the board. cmake/GuratCortexM.cmake has the same
// commands. Change them together.
std::expected<void, std::string> buildMps2An386C(const std::string &Source,
                                                 const std::string &Program) {
  const std::string Object = Program + ".o";
  std::vector<std::string> Compile = {
      ClangPath.str(),
      "--target=" GURAT_MPS2_AN386_TRIPLE,
  };
  llvm::SmallVector<llvm::StringRef> Flags;
  llvm::SplitString(GURAT_MPS2_AN386_FLAGS, Flags);
  for (llvm::StringRef Flag : Flags)
    Compile.push_back(Flag.str());
  for (const std::string &Arg : {
           std::string("-nostdlibinc"),
           std::string("-isystem"),
           std::string(GURAT_CORTEX_M_LIBS "/include"),
           std::string("-std=c17"),
           std::string("-O2"),
           std::string("-c"),
           Source,
           std::string("-o"),
           Object,
       })
    Compile.push_back(Arg);
  if (auto Build = runProgram(Compile, /*StdoutPath=*/""); !Build)
    return Build;
  const std::string Libraries = GURAT_CORTEX_M_LIBS "/lib";
  return runProgram(
      {
          LldPath.str(),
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
          Program,
      },
      /*StdoutPath=*/"");
}

// The files of a benchmark pair.
struct Pair {
  std::string Benchmark;
  std::string GuratSource;
  std::string CSource;
  std::string GuratProgram;
  std::string CProgram;
};

// Source is the Gurat file. The programs go into Folder.
Pair makePair(const std::string &Source, const std::string &Folder) {
  llvm::SmallString<256> CSource(Source);
  path::replace_extension(CSource, "c");
  return {
      .Benchmark = path::stem(Source).str(),
      .GuratSource = Source,
      .CSource = CSource.str().str(),
      .GuratProgram = Folder + "/gurat",
      .CProgram = Folder + "/c",
  };
}

// Build the two programs of a pair, and add their size and their instruction
// count to Measurements.
std::expected<void, std::string>
measurePair(const Options &Opts, const Pair &Files, const std::string &Target,
            std::vector<Measurement> &Measurements) {
  const bool IsNative = Target == NativeTarget;
  if (auto Build =
          buildGurat(Opts.Gurat, Files.GuratSource, Target, Files.GuratProgram);
      !Build)
    return Build;
  if (auto Build = IsNative ? buildNativeC(Files.CSource, Files.CProgram)
                            : buildMps2An386C(Files.CSource, Files.CProgram);
      !Build)
    return Build;

  auto Measure = [&](llvm::StringRef Number,
                     auto Function) -> std::expected<void, std::string> {
    auto Gurat = Function(Files.GuratProgram);
    if (!Gurat)
      return std::unexpected(Gurat.error());
    auto C = Function(Files.CProgram);
    if (!C)
      return std::unexpected(C.error());
    Measurements.push_back({
        .Benchmark = Files.Benchmark,
        .Target = Target,
        .Number = Number.str(),
        .Gurat = *Gurat,
        .C = *C,
    });
    return {};
  };
  if (auto Size = Measure("size-bytes", measureSize); !Size)
    return Size;
  // Valgrind cannot run the programs of the board.
  if (!IsNative)
    return {};
  return Measure("instructions", measureInstructions);
}

// Do the Gurat work and the C work Runs times, and give the median time of
// each in microseconds. The two take turns, so that a machine that becomes
// slower or faster changes both times.
std::expected<std::pair<std::int64_t, std::int64_t>, std::string>
timeWork(std::size_t Runs,
         llvm::function_ref<std::expected<void, std::string>()> DoGuratWork,
         llvm::function_ref<std::expected<void, std::string>()> DoCWork) {
  using Clock = std::chrono::steady_clock;
  std::vector<Clock::duration> GuratTimes;
  std::vector<Clock::duration> CTimes;
  for (std::size_t Run = 0; Run < Runs; ++Run) {
    const Clock::time_point Start = Clock::now();
    if (auto Done = DoGuratWork(); !Done)
      return std::unexpected(Done.error());
    const Clock::time_point Middle = Clock::now();
    if (auto Done = DoCWork(); !Done)
      return std::unexpected(Done.error());
    GuratTimes.push_back(Middle - Start);
    CTimes.push_back(Clock::now() - Middle);
  }
  auto GetMedian = [](std::vector<Clock::duration> &Times) {
    llvm::sort(Times);
    return std::int64_t{
        std::chrono::duration_cast<std::chrono::microseconds>(
            Times[Times.size() / 2])
            .count(),
    };
  };
  return std::pair(GetMedian(GuratTimes), GetMedian(CTimes));
}

// Add the compile time and the run time of a pair to Measurements.
std::expected<void, std::string>
timePair(const Options &Opts, const Pair &Files,
         std::vector<Measurement> &Measurements) {
  auto Time = [&](llvm::StringRef Number, auto DoGuratWork,
                  auto DoCWork) -> std::expected<void, std::string> {
    auto Times = timeWork(Opts.Runs, DoGuratWork, DoCWork);
    if (!Times)
      return std::unexpected(Times.error());
    Measurements.push_back({
        .Benchmark = Files.Benchmark,
        .Target = NativeTarget.str(),
        .Number = Number.str(),
        .Gurat = Times->first,
        .C = Times->second,
    });
    return {};
  };
  if (auto Compile = Time(
          "compile-time-us",
          [&] {
            return buildGurat(Opts.Gurat, Files.GuratSource, NativeTarget.str(),
                              Files.GuratProgram);
          },
          [&] { return buildNativeC(Files.CSource, Files.CProgram); });
      !Compile)
    return Compile;
  return Time(
      "run-time-us",
      [&] { return runProgram({Files.GuratProgram}, /*StdoutPath=*/""); },
      [&] { return runProgram({Files.CProgram}, /*StdoutPath=*/""); });
}

// Write the numbers as JSON, with one line for each number, so that a change
// of a baseline is easy to read in a diff.
std::expected<void, std::string>
writeJson(llvm::ArrayRef<Measurement> Measurements,
          const std::string &FilePath) {
  std::error_code EC;
  llvm::raw_fd_ostream OS(FilePath, EC);
  if (!EC) {
    OS << "[";
    llvm::StringRef Separator = "\n  ";
    for (const Measurement &M : Measurements) {
      llvm::json::Object Line;
      Line["benchmark"] = M.Benchmark;
      Line["target"] = M.Target;
      Line["number"] = M.Number;
      Line["gurat"] = M.Gurat;
      Line["c"] = M.C;
      OS << Separator << llvm::json::Value(std::move(Line));
      Separator = ",\n  ";
    }
    OS << "\n]\n";
    OS.close();
    EC = OS.error();
    OS.clear_error();
  }
  if (EC)
    return std::unexpected("cannot write '" + FilePath + "': " + EC.message());
  return {};
}

// Get the numbers of all pairs. The programs go into Folder.
std::expected<std::vector<Measurement>, std::string>
measurePairs(Command Cmd, const Options &Opts, const std::string &Folder) {
  std::vector<Measurement> Measurements;
  for (const std::string &Source : Opts.Sources) {
    const Pair Files = makePair(Source, Folder);
    if (Cmd == Command::Time) {
      if (auto Timed = timePair(Opts, Files, Measurements); !Timed)
        return std::unexpected(Timed.error());
      continue;
    }
    for (const std::string &Target : Opts.Targets)
      if (auto Measured = measurePair(Opts, Files, Target, Measurements);
          !Measured)
        return std::unexpected(Measured.error());
  }
  return Measurements;
}

// Run the command `measure` or `time`.
int runMeasure(Command Cmd, llvm::ArrayRef<const char *> Args) {
  auto Opts = parseOptions(Cmd, Args);
  if (!Opts)
    return Opts.error();
  llvm::SmallString<256> Folder;
  if (std::error_code EC = fs::createUniqueDirectory("gurat-benchmark", Folder))
    return setUpError("cannot make a temporary folder: " + EC.message());
  auto Measurements = measurePairs(Cmd, *Opts, Folder.str().str());
  // The numbers are correct also when the folder stays, so this is no error.
  if (std::error_code EC =
          fs::remove_directories(Folder, /*IgnoreErrors=*/false))
    llvm::errs() << "warning: cannot remove '" << Folder
                 << "': " << EC.message() << "\n";
  if (!Measurements)
    return setUpError(Measurements.error());
  printTable(*Measurements);
  if (!Opts->JsonPath.empty())
    if (auto Written = writeJson(*Measurements, Opts->JsonPath); !Written)
      return setUpError(Written.error());
  return 0;
}

// Compare the Gurat numbers with their baselines.
int runCheck(llvm::ArrayRef<const char *> Args) {
  if (Args.size() != 2)
    return usageError("check needs a baseline file and a result file");
  auto Baselines = readMeasurements(Args[0]);
  if (!Baselines)
    return setUpError(Baselines.error());
  auto Results = readMeasurements(Args[1]);
  if (!Results)
    return setUpError(Results.error());

  bool HasFailed = false;
  for (const Measurement &Baseline : *Baselines) {
    const auto Result = llvm::find_if(*Results, [&](const Measurement &M) {
      return isSameNumber(M, Baseline);
    });
    if (Result == Results->end()) {
      HasFailed = true;
      llvm::outs() << "MISSING " << Baseline.Benchmark << " " << Baseline.Target
                   << " " << Baseline.Number << ": no result, baseline "
                   << Baseline.Gurat << "\n";
      continue;
    }
    std::int64_t Change = Result->Gurat - Baseline.Gurat;
    bool IsWorse = Change * 100 > Baseline.Gurat * MaxWorsePercent;
    HasFailed = HasFailed || IsWorse;
    llvm::outs() << (IsWorse ? "WORSE " : "OK ") << Baseline.Benchmark << " "
                 << Baseline.Target << " " << Baseline.Number << ": "
                 << Result->Gurat << ", baseline " << Baseline.Gurat << " ("
                 << llvm::format("%+.1f%%",
                                 100.0 * static_cast<double>(Change) /
                                     static_cast<double>(Baseline.Gurat))
                 << ")\n";
  }
  for (const Measurement &Result : *Results) {
    if (llvm::any_of(*Baselines, [&](const Measurement &M) {
          return isSameNumber(M, Result);
        }))
      continue;
    HasFailed = true;
    llvm::outs() << "NEW " << Result.Benchmark << " " << Result.Target << " "
                 << Result.Number << ": " << Result.Gurat << ", no baseline\n";
  }
  return HasFailed ? 1 : 0;
}

} // namespace

int main(int Argc, char **Argv) {
  llvm::ArrayRef<const char *> Args(Argv, static_cast<std::size_t>(Argc));
  if (Args.size() < 2)
    return usageError("the command is missing");
  llvm::StringRef Name = Args[1];
  Args = Args.drop_front(2);
  if (Name == "measure")
    return runMeasure(Command::Measure, Args);
  if (Name == "time")
    return runMeasure(Command::Time, Args);
  if (Name == "check")
    return runCheck(Args);
  return usageError("unknown command '" + Name.str() + "'");
}
