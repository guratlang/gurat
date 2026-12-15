// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// The golden-file test runner. One test is one folder with a test.txt file
// and the expected output files. The runner copies the folder to a new
// temporary folder, runs the program under test there, and compares what the
// program wrote with the expected files.
//
// Usage: golden-runner [--bless] [--filter <text>] [--target <name>]
//                      --gurat <program> <test folder>...
//
// Exit codes: 0 = all tests passed, 1 = one or more tests failed,
// 2 = wrong command line or a set-up problem.

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

// The environment of the runner (POSIX).
extern "C" char **environ;

namespace {

namespace fs = llvm::sys::fs;
namespace path = llvm::sys::path;

// A test that runs longer than this is stopped and fails. The limit is high,
// because the sanitizer builds are slow.
constexpr unsigned TimeoutSeconds = 120;

// The targets that a test can name. The program runs on the build machine
// for 'native', and the runner gives it no --target option.
constexpr llvm::StringLiteral NativeTarget = "native";
constexpr llvm::StringLiteral KnownTargets[] = {NativeTarget, "mps2-an386"};

bool isKnownTarget(llvm::StringRef Target) {
  return llvm::is_contained(KnownTargets, Target);
}

// The number of unchanged lines that the diff shows around a change.
constexpr std::size_t DiffContext = 3;

struct TestCase {
  std::string Name;
  std::string Folder;
};

struct TestSpec {
  std::vector<std::string> Args;
  // The targets that the test runs on.
  std::vector<std::string> Targets = {NativeTarget.str()};
  // Changes to the environment, in order: "NAME=VALUE" sets a variable, and
  // "NAME=" removes it.
  std::vector<std::string> EnvChanges;
  // Files that the program must make, relative to the work folder.
  std::vector<std::string> ExpectFiles;
  // The reason to skip the test. No value when the test runs.
  std::optional<std::string> SkipReason;
};

enum class Outcome : std::uint8_t {
  Pass,
  Fail,
  Bless,
  Skip,
  OtherTarget,
  // The program under test cannot start: a set-up problem, not a failure.
  CannotStart,
};

struct TestResult {
  Outcome Kind;
  // The failure report, or the reason to skip the test.
  std::string Report;
};

struct RunError {
  std::string Message;
  bool CannotStart = false;
};

struct RunResult {
  std::string Stdout;
  std::string Stderr;
  int ExitCode = 0;
};

// Read a whole file. A file that does not exist gives an empty optional.
std::optional<std::string> readFile(llvm::StringRef FilePath) {
  auto Buffer = llvm::MemoryBuffer::getFile(FilePath, /*IsText=*/false,
                                            /*RequiresNullTerminator=*/false);
  if (!Buffer)
    return std::nullopt;
  return (*Buffer)->getBuffer().str();
}

std::string replaceAll(std::string Text, llvm::StringRef From,
                       llvm::StringRef To) {
  if (From.empty())
    return Text;
  std::size_t Pos = 0;
  while ((Pos = Text.find(From.data(), Pos, From.size())) !=
         std::string::npos) {
    Text.replace(Pos, From.size(), To.data(), To.size());
    Pos += To.size();
  }
  return Text;
}

// Make output the same on all machines: CRLF becomes LF, and the absolute
// path of the work folder becomes $DIR.
std::string normalize(std::string Text,
                      llvm::ArrayRef<std::string> WorkFolders) {
  Text = replaceAll(std::move(Text), "\r\n", "\n");
  for (const std::string &Folder : WorkFolders)
    Text = replaceAll(std::move(Text), Folder, "$DIR");
  return Text;
}

std::expected<TestSpec, std::string> parseTestFile(llvm::StringRef Text) {
  TestSpec Spec;
  bool HasArgs = false;
  llvm::SmallVector<llvm::StringRef> Lines;
  Text.split(Lines, '\n');
  for (llvm::StringRef Line : Lines) {
    Line = Line.trim();
    if (Line.empty())
      continue;
    auto [Key, Value] = Line.split(':');
    Key = Key.trim();
    Value = Value.trim();
    if (Key == "args") {
      llvm::SmallVector<llvm::StringRef> Parts;
      llvm::SplitString(Value, Parts);
      for (llvm::StringRef Part : Parts)
        Spec.Args.push_back(Part.str());
      HasArgs = true;
      continue;
    }
    if (Key == "targets") {
      llvm::SmallVector<llvm::StringRef> Parts;
      llvm::SplitString(Value, Parts);
      if (Parts.empty())
        return std::unexpected(std::string(
            "test.txt: the key 'targets' needs one or more target names"));
      for (llvm::StringRef Part : Parts)
        if (!isKnownTarget(Part))
          return std::unexpected("test.txt: unknown target '" + Part.str() +
                                 "'");
      Spec.Targets.assign(Parts.begin(), Parts.end());
      continue;
    }
    if (Key == "env") {
      if (!Value.contains('=') || Value.starts_with("="))
        return std::unexpected(
            std::string("test.txt: the key 'env' needs NAME=VALUE, or NAME= "
                        "to remove a variable"));
      Spec.EnvChanges.push_back(Value.str());
      continue;
    }
    if (Key == "expect-file") {
      if (Value.empty())
        return std::unexpected(
            std::string("test.txt: the key 'expect-file' needs a file name"));
      if (path::is_absolute(Value) ||
          llvm::is_contained(
              llvm::make_range(path::begin(Value), path::end(Value)), ".."))
        return std::unexpected("test.txt: the key 'expect-file' needs a path "
                               "in the work folder, not '" +
                               Value.str() + "'");
      Spec.ExpectFiles.push_back(Value.str());
      continue;
    }
    if (Key == "skip") {
      if (Value.empty())
        return std::unexpected(
            std::string("test.txt: the key 'skip' needs a reason"));
      Spec.SkipReason = Value.str();
      continue;
    }
    return std::unexpected("test.txt: unknown key '" + Key.str() + "'");
  }
  if (!HasArgs)
    return std::unexpected(std::string("test.txt: the key 'args' is missing"));
  return Spec;
}

// Copy all files and folders in From into To.
std::expected<void, std::string> copyFolder(llvm::StringRef From,
                                            llvm::StringRef To) {
  std::error_code EC = fs::create_directories(To);
  if (EC)
    return std::unexpected("cannot make '" + To.str() + "': " + EC.message());
  for (fs::recursive_directory_iterator It(From, EC), End; It != End && !EC;
       It.increment(EC)) {
    llvm::StringRef Source = It->path();
    llvm::SmallString<256> Target(To);
    path::append(Target, Source.drop_front(From.size()));
    if (It->type() == fs::file_type::directory_file) {
      EC = fs::create_directories(Target);
    } else {
      EC = fs::copy_file(Source, Target);
    }
    if (EC)
      return std::unexpected("cannot copy '" + Source.str() +
                             "': " + EC.message());
  }
  if (EC)
    return std::unexpected("cannot read '" + From.str() + "': " +
                           EC.message());
  return {};
}

// Make the environment for the program: the environment of the runner with
// the changes of the test.
std::vector<std::string>
makeEnvironment(llvm::ArrayRef<std::string> EnvChanges) {
  std::vector<std::string> Env;
  for (char **Var = environ; *Var != nullptr; ++Var)
    Env.emplace_back(*Var);
  for (llvm::StringRef Change : EnvChanges) {
    auto [Name, Value] = Change.split('=');
    llvm::erase_if(Env, [&](llvm::StringRef Var) {
      return Var.split('=').first == Name;
    });
    if (!Value.empty())
      Env.push_back(Change.str());
  }
  return Env;
}

// Run the program in WorkFolder and collect its output.
std::expected<RunResult, RunError>
runProgram(llvm::StringRef Program, const TestSpec &Spec,
           llvm::StringRef RunFolder, llvm::StringRef WorkFolder) {
  llvm::SmallString<256> StdoutPath(RunFolder);
  path::append(StdoutPath, "stdout");
  llvm::SmallString<256> StderrPath(RunFolder);
  path::append(StderrPath, "stderr");

  std::vector<llvm::StringRef> Argv;
  Argv.push_back(Program);
  for (const std::string &Arg : Spec.Args)
    Argv.push_back(Arg);
  std::vector<std::string> Env = makeEnvironment(Spec.EnvChanges);
  std::vector<llvm::StringRef> EnvRefs(Env.begin(), Env.end());
  // An empty string sends stdin from the null device.
  std::optional<llvm::StringRef> Redirects[] = {
      llvm::StringRef(), llvm::StringRef(StdoutPath),
      llvm::StringRef(StderrPath)};

  // ExecuteAndWait has no work folder argument, so the runner changes its
  // own work folder. The runner has only one thread, so this is safe.
  llvm::SmallString<256> OldFolder;
  if (std::error_code EC = fs::current_path(OldFolder))
    return std::unexpected(
        RunError{"cannot get the work folder: " + EC.message()});
  if (std::error_code EC = fs::set_current_path(WorkFolder))
    return std::unexpected(
        RunError{"cannot go to '" + WorkFolder.str() + "': " + EC.message()});
  std::string ErrorMessage;
  bool ExecutionFailed = false;
  int ExitCode = llvm::sys::ExecuteAndWait(
      Program, Argv, EnvRefs, Redirects, TimeoutSeconds,
      /*MemoryLimit=*/0, &ErrorMessage, &ExecutionFailed);
  if (std::error_code EC = fs::set_current_path(OldFolder))
    return std::unexpected(RunError{"cannot go back to '" +
                                    OldFolder.str().str() +
                                    "': " + EC.message()});

  if (ExecutionFailed)
    return std::unexpected(RunError{"cannot run the program '" +
                                        Program.str() + "': " + ErrorMessage,
                                    /*CannotStart=*/true});
  // ExecuteAndWait gives a negative value when the program crashed or ran
  // too long. A real exit code is never negative.
  if (ExitCode < 0)
    return std::unexpected(
        RunError{"'" + Program.str() + "' did not finish: " + ErrorMessage});

  RunResult Result;
  Result.Stdout = readFile(StdoutPath).value_or("");
  Result.Stderr = readFile(StderrPath).value_or("");
  Result.ExitCode = ExitCode;
  return Result;
}

// Split text into lines. Each line keeps its '\n', so that a missing newline
// at the end of the file is a difference too.
std::vector<llvm::StringRef> splitLines(llvm::StringRef Text) {
  std::vector<llvm::StringRef> Lines;
  while (!Text.empty()) {
    std::size_t End = Text.find('\n');
    if (End == llvm::StringRef::npos) {
      Lines.push_back(Text);
      break;
    }
    Lines.push_back(Text.take_front(End + 1));
    Text = Text.drop_front(End + 1);
  }
  return Lines;
}

enum class EditKind : std::uint8_t { Same, Removed, Added };

struct Edit {
  EditKind Kind;
  llvm::StringRef Line;
};

// Find the shortest list of edits from Old to New with the longest common
// subsequence. The expected outputs are small, so the simple O(N*M) table is
// fast enough.
std::vector<Edit> diffLines(llvm::ArrayRef<llvm::StringRef> Old,
                            llvm::ArrayRef<llvm::StringRef> New) {
  std::size_t N = Old.size();
  std::size_t M = New.size();
  std::vector<std::uint32_t> Table((N + 1) * (M + 1), 0);
  auto At = [&](std::size_t I, std::size_t J) -> std::uint32_t & {
    return Table[I * (M + 1) + J];
  };
  for (std::size_t I = N; I-- > 0;)
    for (std::size_t J = M; J-- > 0;)
      At(I, J) = Old[I] == New[J] ? At(I + 1, J + 1) + 1
                                  : std::max(At(I + 1, J), At(I, J + 1));

  std::vector<Edit> Edits;
  std::size_t I = 0;
  std::size_t J = 0;
  while (I < N || J < M) {
    if (I < N && J < M && Old[I] == New[J]) {
      Edits.push_back({EditKind::Same, Old[I]});
      ++I;
      ++J;
    } else if (J == M || (I < N && At(I + 1, J) >= At(I, J + 1))) {
      Edits.push_back({EditKind::Removed, Old[I]});
      ++I;
    } else {
      Edits.push_back({EditKind::Added, New[J]});
      ++J;
    }
  }
  return Edits;
}

void printDiffLine(llvm::raw_ostream &OS, char Mark, llvm::StringRef Line) {
  OS << Mark << Line;
  if (!Line.ends_with("\n"))
    OS << "\n\\ No newline at end of file\n";
}

// Write one side of a hunk header, the same as GNU diff: "start,count", or
// only "start" when the count is 1. An empty side starts at the line before
// the hunk.
void printHunkRange(llvm::raw_ostream &OS, std::size_t LinesBefore,
                    std::size_t Count) {
  if (Count == 1) {
    OS << LinesBefore + 1;
    return;
  }
  OS << (Count == 0 ? LinesBefore : LinesBefore + 1) << "," << Count;
}

void printUnifiedDiff(llvm::raw_ostream &OS, llvm::StringRef OldName,
                      llvm::StringRef NewName, llvm::StringRef OldText,
                      llvm::StringRef NewText) {
  std::vector<llvm::StringRef> OldLines = splitLines(OldText);
  std::vector<llvm::StringRef> NewLines = splitLines(NewText);
  std::vector<Edit> Edits = diffLines(OldLines, NewLines);

  OS << "--- " << OldName << "\n+++ " << NewName << "\n";
  std::size_t OldBefore = 0;
  std::size_t NewBefore = 0;
  std::size_t Index = 0;
  while (Index < Edits.size()) {
    if (Edits[Index].Kind == EditKind::Same) {
      ++OldBefore;
      ++NewBefore;
      ++Index;
      continue;
    }
    // Index is the first change of a hunk. Two changes go into one hunk
    // when their context lines touch.
    std::size_t Begin = Index >= DiffContext ? Index - DiffContext : 0;
    std::size_t LastChange = Index;
    std::size_t Scan = Index;
    while (Scan < Edits.size()) {
      if (Edits[Scan].Kind != EditKind::Same) {
        LastChange = Scan++;
        continue;
      }
      std::size_t RunEnd = Scan;
      while (RunEnd < Edits.size() && Edits[RunEnd].Kind == EditKind::Same)
        ++RunEnd;
      if (RunEnd == Edits.size() || RunEnd - Scan > 2 * DiffContext)
        break;
      Scan = RunEnd;
    }
    std::size_t End = std::min(Edits.size(), LastChange + 1 + DiffContext);

    std::size_t OldCount = 0;
    std::size_t NewCount = 0;
    for (std::size_t K = Begin; K < End; ++K) {
      if (Edits[K].Kind != EditKind::Added)
        ++OldCount;
      if (Edits[K].Kind != EditKind::Removed)
        ++NewCount;
    }
    // The context lines before Index were counted in OldBefore and
    // NewBefore, so take them away again.
    std::size_t Lead = Index - Begin;
    OS << "@@ -";
    printHunkRange(OS, OldBefore - Lead, OldCount);
    OS << " +";
    printHunkRange(OS, NewBefore - Lead, NewCount);
    OS << " @@\n";
    for (std::size_t K = Begin; K < End; ++K) {
      const Edit &E = Edits[K];
      char Mark = E.Kind == EditKind::Same      ? ' '
                  : E.Kind == EditKind::Removed ? '-'
                                                : '+';
      printDiffLine(OS, Mark, E.Line);
    }
    OldBefore = OldBefore - Lead + OldCount;
    NewBefore = NewBefore - Lead + NewCount;
    Index = End;
  }
}

// Write an expected file. No file means "empty" for stdout and stderr and
// "0" for the exit code, so empty content removes the file.
std::expected<void, std::string> writeExpectedFile(llvm::StringRef FilePath,
                                                   llvm::StringRef Content) {
  std::error_code EC;
  if (Content.empty()) {
    EC = fs::remove(FilePath);
  } else {
    llvm::raw_fd_ostream OS(FilePath, EC);
    if (!EC) {
      OS << Content;
      OS.close();
      EC = OS.error();
    }
  }
  if (EC)
    return std::unexpected("cannot write '" + FilePath.str() +
                           "': " + EC.message());
  return {};
}

// The path of a file in the source folder of a test.
llvm::SmallString<256> testPath(const TestCase &Test, llvm::StringRef Name) {
  llvm::SmallString<256> FilePath(Test.Folder);
  path::append(FilePath, Name);
  return FilePath;
}

TestResult failure(std::string Report) {
  return {Outcome::Fail, std::move(Report)};
}

// Run one test. With Bless, write the actual output into the expected files
// of a test that does not pass.
TestResult runTest(llvm::StringRef Program, llvm::StringRef Target, bool Bless,
                   const TestCase &Test) {
  llvm::SmallString<256> TestFile = testPath(Test, "test.txt");
  std::optional<std::string> TestText = readFile(TestFile);
  if (!TestText)
    return failure("cannot read '" + TestFile.str().str() + "'\n");
  auto Spec = parseTestFile(*TestText);
  if (!Spec)
    return failure(Spec.error() + "\n");
  if (!llvm::is_contained(Spec->Targets, Target))
    return {Outcome::OtherTarget, ""};
  if (Target != NativeTarget) {
    Spec->Args.push_back("--target");
    Spec->Args.push_back(Target.str());
  }
  if (Spec->SkipReason)
    return {Outcome::Skip, *Spec->SkipReason};

  // The work folder starts as a copy of the test folder. So an expected file
  // that is in the test folder already proves nothing.
  for (const std::string &File : Spec->ExpectFiles)
    if (fs::exists(testPath(Test, File)))
      return failure("expect-file: '" + File +
                     "' is already in the test folder\n");

  llvm::SmallString<256> TempRoot;
  path::system_temp_directory(/*ErasedOnReboot=*/true, TempRoot);
  path::append(TempRoot, "gurat-golden");
  llvm::SmallString<256> RunFolder;
  if (std::error_code EC = fs::createUniqueDirectory(TempRoot, RunFolder))
    return failure("cannot make a temporary folder: " + EC.message() + "\n");
  llvm::SmallString<256> WorkFolder(RunFolder);
  path::append(WorkFolder, "work");

  auto Copied = copyFolder(Test.Folder, WorkFolder);
  std::expected<RunResult, RunError> Result =
      Copied ? runProgram(Program, *Spec, RunFolder, WorkFolder)
             : std::unexpected(RunError{Copied.error()});

  // The temporary folder can have a symbolic link in its path (for example
  // /tmp on macOS), and the program can show either path. Replace the
  // longer path first.
  std::vector<std::string> WorkFolders = {WorkFolder.str().str()};
  llvm::SmallString<256> RealWorkFolder;
  if (!fs::real_path(WorkFolder, RealWorkFolder) &&
      RealWorkFolder != WorkFolder)
    WorkFolders.push_back(RealWorkFolder.str().str());
  llvm::sort(WorkFolders, [](const std::string &A, const std::string &B) {
    return A.size() > B.size();
  });

  // Look for the expected files before the work folder is removed.
  std::vector<llvm::StringRef> MissingFiles;
  if (Result) {
    for (const std::string &File : Spec->ExpectFiles) {
      llvm::SmallString<256> FilePath(WorkFolder);
      path::append(FilePath, File);
      if (!fs::exists(FilePath))
        MissingFiles.push_back(File);
    }
  }

  fs::remove_directories(RunFolder);
  if (!Result && Result.error().CannotStart)
    return {Outcome::CannotStart, Result.error().Message};
  if (!Result)
    return failure(Result.error().Message + "\n");

  std::string Report;
  llvm::raw_string_ostream OS(Report);
  for (llvm::StringRef File : MissingFiles)
    OS << "expect-file: the program did not make '" << File << "'\n";

  // The expected files, each with the actual content that --bless writes.
  struct ExpectedFile {
    llvm::StringRef Name;
    std::string Actual;
  };
  const ExpectedFile Outputs[] = {
      {"stdout.txt", normalize(Result->Stdout, WorkFolders)},
      {"stderr.txt", normalize(Result->Stderr, WorkFolders)},
  };
  std::string ExitCode =
      Result->ExitCode == 0 ? "" : std::to_string(Result->ExitCode) + "\n";
  const ExpectedFile Exit = {"exit.txt", ExitCode};

  // The expected files that are different, which --bless writes.
  std::vector<const ExpectedFile *> Different;
  for (const ExpectedFile &File : Outputs) {
    std::string Expected =
        normalize(readFile(testPath(Test, File.Name)).value_or(""), {});
    if (Expected == File.Actual)
      continue;
    Different.push_back(&File);
    if (!Bless)
      printUnifiedDiff(OS, File.Name,
                       ("actual " + File.Name.drop_back(4)).str(), Expected,
                       File.Actual);
  }

  std::string ExitText = readFile(testPath(Test, Exit.Name)).value_or("0");
  llvm::StringRef ExitValue = llvm::StringRef(ExitText).trim();
  int ExpectedExit = 0;
  if (ExitValue.getAsInteger(10, ExpectedExit)) {
    Different.push_back(&Exit);
    if (!Bless)
      OS << "exit.txt: '" << ExitValue << "' is not a number\n";
  } else if (ExpectedExit != Result->ExitCode) {
    Different.push_back(&Exit);
    if (!Bless)
      OS << "exit code: expected " << ExpectedExit << ", got "
         << Result->ExitCode << "\n";
  }

  // A test that fails for a reason that --bless cannot fix keeps its
  // expected files.
  if (!Report.empty())
    return failure(Report);
  if (Different.empty())
    return {Outcome::Pass, ""};
  // Check all files first, so that a test that --bless cannot write keeps
  // all its files.
  for (const ExpectedFile *File : Different) {
    llvm::SmallString<256> FilePath = testPath(Test, File->Name);
    if (fs::is_directory(FilePath) ||
        (fs::exists(FilePath) && !fs::can_write(FilePath)))
      return failure("--bless: cannot write '" + File->Name.str() +
                     "': it is a folder or it is read-only\n");
  }
  for (const ExpectedFile *File : Different) {
    if (auto Written =
            writeExpectedFile(testPath(Test, File->Name), File->Actual);
        !Written)
      return failure(Written.error() + "\n");
  }
  return {Outcome::Bless, ""};
}

// Find all test folders (folders with a test.txt file) below Root.
std::expected<std::vector<TestCase>, std::string>
findTests(llvm::StringRef Root) {
  if (!fs::is_directory(Root))
    return std::unexpected("'" + Root.str() + "' is not a folder");
  std::vector<TestCase> Tests;
  std::error_code EC;
  for (fs::recursive_directory_iterator It(Root, EC), End; It != End && !EC;
       It.increment(EC)) {
    if (It->type() != fs::file_type::directory_file)
      continue;
    llvm::SmallString<256> TestFile(It->path());
    path::append(TestFile, "test.txt");
    if (!fs::exists(TestFile))
      continue;
    llvm::StringRef Name = llvm::StringRef(It->path()).drop_front(Root.size());
    Name = Name.ltrim(path::get_separator());
    Tests.push_back({path::convert_to_slash(Name), It->path()});
  }
  if (EC)
    return std::unexpected("cannot read '" + Root.str() +
                           "': " + EC.message());
  llvm::sort(Tests, [](const TestCase &A, const TestCase &B) {
    return A.Name < B.Name;
  });
  return Tests;
}

int usageError(llvm::StringRef Message) {
  llvm::errs() << "error: " << Message << "\n"
               << "usage: golden-runner [--bless] [--filter <text>] "
                  "[--target <name>] --gurat <program> <test folder>...\n";
  return 2;
}

} // namespace

int main(int Argc, char **Argv) {
  std::string Program;
  std::string Target = NativeTarget.str();
  std::string Filter;
  bool Bless = false;
  std::vector<std::string> Roots;
  for (int I = 1; I < Argc; ++I) {
    llvm::StringRef Arg = Argv[I];
    if (Arg == "--gurat") {
      if (I + 1 == Argc)
        return usageError("--gurat needs a program path");
      Program = Argv[++I];
    } else if (Arg == "--bless") {
      Bless = true;
    } else if (Arg == "--filter") {
      if (I + 1 == Argc)
        return usageError("--filter needs a text");
      Filter = Argv[++I];
    } else if (Arg == "--target") {
      if (I + 1 == Argc)
        return usageError("--target needs a target name");
      Target = Argv[++I];
    } else if (Arg.starts_with("-")) {
      return usageError("unknown option '" + Arg.str() + "'");
    } else {
      Roots.push_back(Arg.str());
    }
  }
  if (Program.empty())
    return usageError("--gurat is missing");
  if (!isKnownTarget(Target))
    return usageError("unknown target '" + Target + "'");
  if (Roots.empty())
    return usageError("no test folder");

  // The runner changes its work folder for each test, so all paths must be
  // absolute.
  llvm::SmallString<256> AbsoluteProgram(Program);
  fs::make_absolute(AbsoluteProgram);
  if (!fs::can_execute(AbsoluteProgram))
    return usageError("the program '" + Program +
                      "' does not exist or cannot run");

  std::size_t Passed = 0;
  std::size_t Blessed = 0;
  std::size_t Failed = 0;
  std::size_t Skipped = 0;
  for (const std::string &Root : Roots) {
    llvm::SmallString<256> AbsoluteRoot(Root);
    fs::make_absolute(AbsoluteRoot);
    path::remove_dots(AbsoluteRoot, /*remove_dot_dot=*/true);
    auto Tests = findTests(AbsoluteRoot);
    if (!Tests)
      return usageError(Tests.error());
    for (const TestCase &Test : *Tests) {
      if (!llvm::StringRef(Test.Name).contains(Filter))
        continue;
      TestResult Result = runTest(AbsoluteProgram, Target, Bless, Test);
      switch (Result.Kind) {
      case Outcome::Pass:
        llvm::outs() << "PASS " << Test.Name << "\n";
        ++Passed;
        break;
      case Outcome::Bless:
        llvm::outs() << "BLESS " << Test.Name << "\n";
        ++Blessed;
        break;
      case Outcome::Fail:
        llvm::outs() << "FAIL " << Test.Name << "\n" << Result.Report;
        ++Failed;
        break;
      case Outcome::Skip:
        llvm::outs() << "SKIP " << Test.Name << ": " << Result.Report << "\n";
        ++Skipped;
        break;
      case Outcome::OtherTarget:
        break;
      case Outcome::CannotStart:
        return usageError(Result.Report);
      }
    }
  }
  std::size_t Total = Passed + Blessed + Failed + Skipped;
  if (Total == 0)
    return usageError("no tests for target '" + Target + "'" +
                      (Filter.empty() ? "" : " with filter '" + Filter + "'"));

  llvm::outs() << "\n"
               << Total << (Total == 1 ? " test: " : " tests: ") << Passed
               << " passed, ";
  if (Bless)
    llvm::outs() << Blessed << " blessed, ";
  llvm::outs() << Failed << " failed, " << Skipped << " skipped\n";
  return Failed == 0 ? 0 : 1;
}
