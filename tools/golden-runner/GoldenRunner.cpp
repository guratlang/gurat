// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// The golden-file test runner. One test is one folder with a test.txt file
// and the expected output files. The runner copies the folder to a new
// temporary folder, runs the program under test there, and compares what the
// program wrote with the expected files.
//
// Usage: golden-runner --gurat <program> <test folder>...
//
// Exit codes: 0 = all tests passed, 1 = one or more tests failed,
// 2 = wrong command line or a set-up problem.

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <array>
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

// A test that runs longer than this is stopped and fails. The limit is high,
// because the sanitizer builds are slow.
constexpr unsigned TimeoutSeconds = 120;

// The number of unchanged lines that the diff shows around a change.
constexpr std::size_t DiffContext = 3;

struct TestCase {
  std::string Name;
  std::string Folder;
};

struct TestSpec {
  std::vector<std::string> Args;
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
    return std::unexpected("cannot read '" + From.str() + "': " + EC.message());
  return {};
}

// Run the program in WorkFolder and collect its output.
std::expected<RunResult, std::string> runProgram(llvm::StringRef Program,
                                                 const TestSpec &Spec,
                                                 llvm::StringRef RunFolder,
                                                 llvm::StringRef WorkFolder) {
  llvm::SmallString<256> StdoutPath(RunFolder);
  path::append(StdoutPath, "stdout");
  llvm::SmallString<256> StderrPath(RunFolder);
  path::append(StderrPath, "stderr");

  std::vector<llvm::StringRef> Argv;
  Argv.push_back(Program);
  for (const std::string &Arg : Spec.Args)
    Argv.emplace_back(Arg);
  // An empty string sends stdin from the null device.
  std::array<std::optional<llvm::StringRef>, 3> Redirects = {
      llvm::StringRef(),
      llvm::StringRef(StdoutPath),
      llvm::StringRef(StderrPath),
  };

  // ExecuteAndWait has no work folder argument, so the runner changes its
  // own work folder. The runner has only one thread, so this is safe.
  llvm::SmallString<256> OldFolder;
  if (std::error_code EC = fs::current_path(OldFolder))
    return std::unexpected("cannot get the work folder: " + EC.message());
  if (std::error_code EC = fs::set_current_path(WorkFolder))
    return std::unexpected("cannot go to '" + WorkFolder.str() +
                           "': " + EC.message());
  std::string ErrorMessage;
  bool ExecutionFailed = false;
  int ExitCode = llvm::sys::ExecuteAndWait(
      Program, Argv, /*Env=*/std::nullopt, Redirects, TimeoutSeconds,
      /*MemoryLimit=*/0, &ErrorMessage, &ExecutionFailed);
  if (std::error_code EC = fs::set_current_path(OldFolder))
    return std::unexpected("cannot go back to '" + OldFolder.str().str() +
                           "': " + EC.message());

  if (ExecutionFailed)
    return std::unexpected("cannot run '" + Program.str() +
                           "': " + ErrorMessage);
  // ExecuteAndWait gives a negative value when the program crashed or ran
  // too long. A real exit code is never negative.
  if (ExitCode < 0)
    return std::unexpected("'" + Program.str() +
                           "' did not finish: " + ErrorMessage);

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
    return Table[(I * (M + 1)) + J];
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
      Edits.push_back({.Kind = EditKind::Same, .Line = Old[I]});
      ++I;
      ++J;
    } else if (J == M || (I < N && At(I + 1, J) >= At(I, J + 1))) {
      Edits.push_back({.Kind = EditKind::Removed, .Line = Old[I]});
      ++I;
    } else {
      Edits.push_back({.Kind = EditKind::Added, .Line = New[J]});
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

char diffMark(EditKind Kind) {
  switch (Kind) {
  case EditKind::Same:
    return ' ';
  case EditKind::Removed:
    return '-';
  case EditKind::Added:
    return '+';
  }
  llvm_unreachable("unknown edit kind");
}

// Find the end of the hunk that starts with the change at First. Two changes
// go into one hunk when their context lines touch.
std::size_t findHunkEnd(llvm::ArrayRef<Edit> Edits, std::size_t First) {
  std::size_t LastChange = First;
  std::size_t Scan = First;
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
  return std::min(Edits.size(), LastChange + 1 + DiffContext);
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
    // Index is the first change of a hunk.
    std::size_t Begin = Index >= DiffContext ? Index - DiffContext : 0;
    std::size_t End = findHunkEnd(Edits, Index);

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
      printDiffLine(OS, diffMark(Edits[K].Kind), Edits[K].Line);
    }
    OldBefore = OldBefore - Lead + OldCount;
    NewBefore = NewBefore - Lead + NewCount;
    Index = End;
  }
}

// Run one test. Return the failure report, or an empty string when the test
// passed.
std::string runTest(llvm::StringRef Program, const TestCase &Test) {
  std::string Report;
  llvm::raw_string_ostream OS(Report);

  llvm::SmallString<256> TestFile(Test.Folder);
  path::append(TestFile, "test.txt");
  std::optional<std::string> TestText = readFile(TestFile);
  if (!TestText)
    return "cannot read '" + TestFile.str().str() + "'\n";
  auto Spec = parseTestFile(*TestText);
  if (!Spec)
    return Spec.error() + "\n";

  llvm::SmallString<256> TempRoot;
  path::system_temp_directory(/*ErasedOnReboot=*/true, TempRoot);
  path::append(TempRoot, "gurat-golden");
  llvm::SmallString<256> RunFolder;
  if (std::error_code EC = fs::createUniqueDirectory(TempRoot, RunFolder))
    return "cannot make a temporary folder: " + EC.message() + "\n";
  llvm::SmallString<256> WorkFolder(RunFolder);
  path::append(WorkFolder, "work");

  auto Copied = copyFolder(Test.Folder, WorkFolder);
  std::expected<RunResult, std::string> Result =
      Copied ? runProgram(Program, *Spec, RunFolder, WorkFolder)
             : std::unexpected(Copied.error());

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

  // A temporary folder that stays is not a test failure, so only show a
  // warning.
  if (std::error_code EC = fs::remove_directories(RunFolder))
    llvm::errs() << "warning: cannot remove '" << RunFolder
                 << "': " << EC.message() << "\n";
  if (!Result)
    return Result.error() + "\n";

  auto ExpectedText = [&](llvm::StringRef FileName) {
    llvm::SmallString<256> FilePath(Test.Folder);
    path::append(FilePath, FileName);
    return normalize(readFile(FilePath).value_or(""), {});
  };
  struct Stream {
    llvm::StringRef ExpectedFile;
    llvm::StringRef ActualName;
    std::string Actual;
  };
  std::array<Stream, 2> Streams = {
      Stream{
          .ExpectedFile = "stdout.txt",
          .ActualName = "actual stdout",
          .Actual = normalize(Result->Stdout, WorkFolders),
      },
      Stream{
          .ExpectedFile = "stderr.txt",
          .ActualName = "actual stderr",
          .Actual = normalize(Result->Stderr, WorkFolders),
      },
  };
  for (const Stream &S : Streams) {
    std::string Expected = ExpectedText(S.ExpectedFile);
    if (Expected != S.Actual)
      printUnifiedDiff(OS, S.ExpectedFile, S.ActualName, Expected, S.Actual);
  }

  int ExpectedExit = 0;
  llvm::SmallString<256> ExitFile(Test.Folder);
  path::append(ExitFile, "exit.txt");
  if (std::optional<std::string> ExitText = readFile(ExitFile)) {
    if (llvm::StringRef(*ExitText).trim().getAsInteger(10, ExpectedExit))
      OS << "exit.txt: '" << llvm::StringRef(*ExitText).trim()
         << "' is not a number\n";
  }
  if (ExpectedExit != Result->ExitCode)
    OS << "exit code: expected " << ExpectedExit << ", got " << Result->ExitCode
       << "\n";
  return Report;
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
    Tests.push_back(
        {.Name = path::convert_to_slash(Name), .Folder = It->path()});
  }
  if (EC)
    return std::unexpected("cannot read '" + Root.str() + "': " + EC.message());
  llvm::sort(Tests, [](const TestCase &A, const TestCase &B) {
    return A.Name < B.Name;
  });
  return Tests;
}

int usageError(llvm::StringRef Message) {
  llvm::errs() << "error: " << Message << "\n"
               << "usage: golden-runner --gurat <program> <test folder>...\n";
  return 2;
}

} // namespace

int main(int Argc, char **Argv) {
  std::string Program;
  std::vector<std::string> Roots;
  for (int I = 1; I < Argc; ++I) {
    llvm::StringRef Arg = Argv[I];
    if (Arg == "--gurat") {
      if (I + 1 == Argc)
        return usageError("--gurat needs a program path");
      Program = Argv[++I];
    } else if (Arg.starts_with("-")) {
      return usageError("unknown option '" + Arg.str() + "'");
    } else {
      Roots.push_back(Arg.str());
    }
  }
  if (Program.empty())
    return usageError("--gurat is missing");
  if (Roots.empty())
    return usageError("no test folder");

  // The runner changes its work folder for each test, so all paths must be
  // absolute.
  llvm::SmallString<256> AbsoluteProgram(Program);
  if (std::error_code EC = fs::make_absolute(AbsoluteProgram))
    return usageError("cannot find the absolute path of '" + Program +
                      "': " + EC.message());

  std::size_t Passed = 0;
  std::size_t Failed = 0;
  for (const std::string &Root : Roots) {
    llvm::SmallString<256> AbsoluteRoot(Root);
    if (std::error_code EC = fs::make_absolute(AbsoluteRoot))
      return usageError("cannot find the absolute path of '" + Root +
                        "': " + EC.message());
    path::remove_dots(AbsoluteRoot, /*remove_dot_dot=*/true);
    auto Tests = findTests(AbsoluteRoot);
    if (!Tests)
      return usageError(Tests.error());
    for (const TestCase &Test : *Tests) {
      std::string Report = runTest(AbsoluteProgram, Test);
      if (Report.empty()) {
        llvm::outs() << "PASS " << Test.Name << "\n";
        ++Passed;
      } else {
        llvm::outs() << "FAIL " << Test.Name << "\n" << Report;
        ++Failed;
      }
    }
  }
  if (Passed + Failed == 0)
    return usageError("no tests found");

  llvm::outs() << "\n"
               << Passed + Failed << " tests: " << Passed << " passed, "
               << Failed << " failed\n";
  return Failed == 0 ? 0 : 1;
}
