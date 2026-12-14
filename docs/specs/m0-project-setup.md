# M0 spec: project setup

Status: Accepted (12 Dec 2026). Milestone: M0 Setup. Goal: the repository, the build, CI and the project rules are ready, so that M1 can start.

Name: the language was called "Aksara" until 12 Dec 2026. The design proposal v1 still uses that name. Its decisions apply to Gurat unchanged, except for the names in this spec.

This spec builds on the design proposal v1 (approved 12 Dec 2026). Decision numbers (R7.1, R8.3 and so on) refer to the decision table in that proposal.

## Problem Statement

Gurat has an approved design, but it has no repository, no build and no CI. A contributor cannot clone the project, build an empty compiler or run a test. Nobody can see the license, the version rules or the coding rules. Without these, the first compiler ticket (M1) has no base: it cannot prove that its code builds with LLVM 23, that it is free of memory errors, or that it runs on a Cortex-M in QEMU.

## Solution

Make the public repository `guratlang/gurat` with everything that every later ticket needs:

- A CMake build that finds LLVM 23 and makes a `gurat` program. In M0, the program only shows its version and its help text.
- A golden-file test runner, so that every later test is "run `gurat`, compare what the user sees with a stored file".
- GitHub Actions CI with the required jobs: Linux x86-64 (GCC and Clang, with sanitizers) and Cortex-M in QEMU. In M0, the Cortex-M job builds the C reference "hello" program and runs it in QEMU. This proves the QEMU, picolibc and Clang set-up before the compiler exists.
- The project rules as files: license, README, coding conventions, format and static-analysis checks, the versioning ADR, the release steps, the glossary, the security policy and the contribution guide.

The milestone demo is the first green CI run. It shows the Linux jobs and the Cortex-M job, with the C reference output "Hello from C" from QEMU.

## User Stories

1. As a game developer, I want to find the Gurat repository on GitHub with a clear README, so that I know what Gurat is and what state it is in.
2. As a game developer, I want the README to say that Gurat is not ready for use yet, so that I do not use it in a real project too early.
3. As an embedded programmer, I want to see the license in the repository, so that I know that I can use Gurat in closed firmware.
4. As a company lawyer, I want the license to be Apache-2.0 WITH LLVM-exception, the same as LLVM, so that the review is fast and the rules are familiar.
5. As a contributor, I want each source file to start with an SPDX license line, so that tools can check the license of each file.
6. As a contributor, I want to build the project with one CMake preset command, so that I do not need to know the build flags.
7. As a contributor, I want the build to stop with a clear message when LLVM 23 is not found or when the LLVM version is wrong, so that I know what to install.
8. As a contributor, I want the README to list the packages to install on Arch Linux and on Ubuntu 24.04, so that I can set up my machine in a few minutes.
9. As a contributor, I want a debug preset, a release preset and a sanitizer preset, so that I can build the same way as CI.
10. As a contributor, I want the build to use C++23 with no exceptions and no RTTI, the same as LLVM, so that the compiler links with LLVM with no problems.
11. As a contributor, I want warnings to fail the build, so that the code stays clean from the first commit.
12. As a user, I want `gurat --version` to show the toolchain version, so that I can say which version I use in a bug report.
13. As a user, I want `gurat --help` to show the commands, so that I can learn the tool from the tool.
14. As a user, I want an unknown command or option to give a clear message and a known exit code, so that scripts can find the problem.
15. As a maintainer, I want the version to be in one place in the source, so that a release changes one line.
16. As a contributor, I want to add a test by adding an input file and the expected output files, so that a test needs no C++ code.
17. As a contributor, I want the test runner to show a diff when the output is not the same as the expected file, so that I see the problem fast.
18. As a contributor, I want `--bless` to write the new output into the expected files, so that an intended change to the output is easy to accept.
19. As a contributor, I want to run one test or a group of tests by name, so that I can work fast on one problem.
20. As a contributor, I want the tests to run with `ctest`, so that CI and my machine use the same command.
21. As a contributor, I want the same golden test to run on Linux and on Cortex-M in QEMU, so that I do not write each test two times.
22. As a contributor, I want a test to say on which targets it runs, so that a host-only test does not fail on Cortex-M.
23. As a reviewer, I want CI to run on each pull request, so that I do not merge code that does not build.
24. As a reviewer, I want CI to build with GCC and with Clang, so that the code does not depend on one compiler.
25. As a reviewer, I want CI to run the tests with AddressSanitizer and UndefinedBehaviorSanitizer, so that memory errors in the compiler are found early.
26. As an embedded programmer, I want CI to run a program on a Cortex-M in QEMU from the start, so that the embedded path never breaks without notice.
27. As a maintainer, I want CI to check the format and to run clang-tidy, so that reviews talk about design and not about style.
28. As a maintainer, I want CI to check that the pull request title is a Conventional Commit, so that the squash commit on `develop` is correct for the changelog.
29. As a maintainer, I want the CI actions pinned to a commit and the token to have read-only rights, so that a changed third-party action cannot attack the repository.
30. As a maintainer, I want an automatic weekly update proposal for the pinned actions, so that the pins do not get old.
31. As a maintainer, I want the required CI jobs to be required checks on `develop` and `main`, so that nobody merges red code.
32. As a security researcher, I want a SECURITY.md and private vulnerability reporting, so that I can report a problem without making it public.
33. As a maintainer, I want secret scanning and push protection on, so that a token never goes into the public history.
34. As a contributor, I want docs/coding-conventions.md, so that I know the naming, the error handling and the comment rules before I write code.
35. As a contributor, I want each turned-off clang-tidy check to have a reason in the config, so that I know why the rule does not apply.
36. As a maintainer, I want an ADR that gives the versioning rules and the list of public interfaces, so that everybody knows which change is a breaking change.
37. As a maintainer, I want docs/releasing.md with the release steps, so that each release is the same.
38. As a contributor, I want GLOSSARY.md with the terms from the design, so that issues, specs and code use one word for one meaning.
39. As a contributor, I want CONTRIBUTING.md with the git flow, the commit rules and the test rules, so that my first pull request follows the project rules.
40. As the owner, I want the repository to become public only after the trademark search, so that a name problem does not force a rename of a public project.
41. As the owner, I want each M0 ticket to end with a visible result (a CI run, a terminal output, a rendered doc), so that I can see the progress.

## Implementation Decisions

### Repository

- One public repository `guratlang/gurat` (R8.4). `develop` is the default branch. `main` holds released versions only.
- The repository becomes public with its first commit. The first commit comes only after the trademark search (R1.5) is complete with no blocking result.
- The owner applies the rulesets and the security settings, because these are repository settings that only an organization admin can change. Rulesets: no direct push to `main` and `develop`; the required CI jobs are required checks on both; `v*` tags are protected. Security: secret scanning, push protection and private vulnerability reporting are on.
- Top-level parts of the repository: the compiler (C++), the golden tests, the C reference programs (used by tests, demos and benchmarks), the target support files (for example the Cortex-M linker script), the docs (specs, ADRs, guides), and the CMake modules.

### License and project files

- `LICENSE` holds the Apache License 2.0 text with the LLVM exception (R8.5). Each C++, CMake, script and C reference file starts with `SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception`. Gurat source files (`.gur`) get the line when the language has comments (M2).
- `README.md`: the pitch (R1.1), a clear "not ready for use" status, build steps for Arch Linux and Ubuntu 24.04, and the license.
- `GLOSSARY.md`: the glossary of the design proposal.
- `SECURITY.md`: how to report a problem through private vulnerability reporting.
- `CONTRIBUTING.md`: the git flow, Conventional Commits, the test rules (test first, golden files, `--bless`), and the rule that each pull request links its ticket.

### Build

- CMake 3.28 or later, C++23, Ninja generator (R7.1). CMake presets: `debug`, `release` and `asan` (AddressSanitizer and UndefinedBehaviorSanitizer, debug info).
- The build finds LLVM with the LLVM CMake package and accepts only version 23.x (R7.2). Any other version stops the configure step with a message that names the found version and the packages to install. The build also finds the Clang and LLD CMake packages of the same LLVM, because M1 needs them.
- Daily work and CI link the system LLVM (R7.2). The static release binary is out of scope for M0.
- Compiler flags: no exceptions and no RTTI. Warnings are errors. GCC and Clang use a strict warning set (at least `-Wall -Wextra -Wpedantic -Wconversion -Wshadow`). MSVC uses `/W4 /WX /permissive-` (M1, optional job). The exact list goes into the coding conventions.
- The LLVM, Clang and LLD headers are SYSTEM include folders, so that the strict warnings apply only to Gurat code.
- Functions that can fail return `std::expected` (R7.1).

### The `gurat` program in M0

- One program, `gurat`. In M0 it has these behaviours:
  - `gurat --version` writes `gurat <version>` to stdout and exits with 0.
  - `gurat --help` (and `gurat` with no arguments) writes the usage text to stdout and exits with 0. In M0 the usage text lists no commands yet.
  - An unknown option or command writes `error: unknown ...` and one `help:` line to stderr, and exits with 2.
- Exit codes are part of the public interface (R8.1): 0 = success, 1 = the input has errors (M1 and later), 2 = wrong command line or a set-up problem (for example a missing tool), 3 = internal compiler error.
- The version is in one place: the CMake `project(VERSION 0.1.0)` plus one CMake variable for the pre-release label. The build writes both into a generated header. Until the v0.1.0 release, the label is `dev`, and `gurat --version` writes `gurat 0.1.0-dev`.

### Golden-file test runner

- A small test runner written in C++ in the repository. It uses only the C++ standard library and the LLVM Support library (for processes, pipes, files and diffs). It needs no Python.
- One test is one folder. The folder has:
  - `test.txt`: one key and one value on each line. Keys: `args` (the `gurat` command line, required), `targets` (a list of target names; the default is `native` only, so a test for another target must name it), `env` (an environment variable to set or clear for this test, for example `PATH=`; the key can occur more than one time), `expect-file` (a file that the command must make, relative to the test's work folder; the key can occur more than one time), `skip` (a reason; the runner shows it).
  - Input files, for example `main.gur` (from M1).
  - `stdout.txt`, `stderr.txt`, `exit.txt`: the expected output. A file that is not there means "must be empty" for stdout and stderr, and "must be 0" for the exit code.
- The runner copies the test folder to a new temporary work folder, and runs `gurat` there. So a test never writes into the source tree. When the target is not `native`, the runner adds `--target <name>` to the command.
- Before it compares, the runner changes CRLF to LF and replaces the absolute path of the work folder with `$DIR`.
- Options: `--bless` (write the actual output into the expected files), `--filter <text>` (run only tests whose path contains the text), `--target <name>`, and `--gurat <path>` (the program under test). The runner shows a unified diff for each failed test and exits with 1 when one or more tests fail.
- CTest runs the runner once for each target. In M0 the only target is `native`. M1 adds `mps2-an386`. Each CI job runs only the targets that it has the tools for.
- The runner has its own tests: golden tests that run the runner on a small set of passing and failing example tests and check its output.

### C reference programs

- The repository keeps the C version of each demo program. In M0 there is one: `hello.c`, which calls `puts("Hello from C")` and returns 0.
- The C reference is built with Clang from the same LLVM 23 (R8.2). On `mps2-an386` it links the same target libraries as Gurat programs.

### Cortex-M set-up

- Target board: QEMU machine `mps2-an386` (Cortex-M4 with FPU, LLVM triple `thumbv7em-none-eabihf`).
- Target libraries: picolibc (C library, with its semihosting support) and the compiler-rt builtins library. The Linux distribution packages do not give a set that Clang 23 can use for this target (the compiler-rt builtins for Cortex-M are not in the apt.llvm.org packages). So a script in the repository builds both from pinned source versions with Clang 23 for `thumbv7em-none-eabihf`: picolibc at a pinned release, and the compiler-rt builtins from the same LLVM 23 release. CI caches the result. M6 puts the same build into the release binary.
- The repository has the linker script and the start-up settings for the `mps2-an386` memory map.
- The link line for this target is our own (start-up file, C library, semihosting library, builtins, linker script). It does not depend on the bare-metal library layout that the Clang driver expects.
- Output: QEMU writes semihosting console output to stderr unless a character device is set. So the run command connects the semihosting console to stdout through a `stdio` character device. QEMU's own messages stay on stderr. The program's exit code becomes the QEMU exit code.
- The run command (the ticket checks the exact options): `qemu-system-arm -M mps2-an386 -display none -monitor none -chardev stdio,id=out,mux=on -serial chardev:out -semihosting-config enable=on,target=native,chardev=out -kernel <elf>`. The same device later takes the UART output of the blink demo (M5).

### CI (GitHub Actions)

- One workflow runs on each pull request and on each push to `develop` and `main`.
- Required jobs (R8.3):
  - `linux-gcc`: Ubuntu 24.04, GCC 14, debug and release presets, all `native` tests.
  - `linux-clang-asan`: Ubuntu 24.04, Clang 23, the `asan` preset, all `native` tests.
  - `cortex-m`: Ubuntu 24.04, Clang 23, the Cortex-M target libraries (built by the repository script, cached), `qemu-system-arm`. In M0 it builds the C hello program for `mps2-an386`, runs it in QEMU and compares stdout and the exit code with the expected values. From M1 it runs all `mps2-an386` golden tests.
  - `format`: clang-format 23 check of all C++ files.
  - `tidy`: clang-tidy 23 on all C++ files.
  - `pr-title`: a small script in the repository checks that the pull request title is a Conventional Commit. It uses no third-party action.
- LLVM 23 packages come from apt.llvm.org.
- Each third-party action is pinned to a full commit SHA. The workflow token has `contents: read` only. Dependabot proposes updates to the pinned actions once a week.
- Windows and macOS jobs come in M1, as optional jobs (R8.3).

### Coding conventions

- `docs/coding-conventions.md` is agreed with the owner in its ticket, before the first compiler code (work style rule). It covers at least: naming, file layout, `std::expected` for errors, no exceptions and no RTTI, the warning list, the clang-tidy check set, and code comments in ASD-STE100 that say why.
- The clang-tidy config turns on a large set of checks. Each turned-off check has a comment with the reason. Each suppression in code names the check and the reason.

### Versioning ADR and release steps

- ADR 0001 (versioning): one toolchain version (R8.1); semantic versions; before 1.0 a minor version can break and a patch version never breaks; the list of public interfaces from R8.1; the version is in one place and `gurat --version` shows it; a breaking change uses `!` in its Conventional Commit.
- `docs/releasing.md`: the release steps from the work style guide (release branch, changelog, merge commit into `main`, tag `vX.Y.Z`, GitHub release, merge back into `develop`). The changelog tool is chosen in M6. Until then the document marks that step as "tool to be chosen".

## Testing Decisions

- A good test checks only what a user can see: the output, the error text and the exit code of `gurat`. It does not check internal functions. Then the compiler internals can change and the tests stay the same.
- The test seam is the `gurat` command line, through the golden-file runner. M0 adds no other seam.
- M0 tests:
  - Golden tests for `gurat --version`, `gurat --help`, `gurat` with no arguments, and an unknown option (stderr text and exit code 2).
  - Runner self-tests: a passing test, a test with different stdout, a test with a different exit code, a test with `skip`, a test for another target, `env`, `expect-file` (present and missing), a check that the source folder does not change, and `--bless` (the runner writes the files, and a second run passes).
  - The Cortex-M job: the C hello program in QEMU writes `Hello from C` and QEMU exits with 0.
- The CMake version check (wrong LLVM version) is checked by hand in QA, because CI has only LLVM 23.
- Prior art: none in this repository (it is new). The runner design follows the golden-file ("bless") style of compiler test suites.

## Out of Scope

- Any compiler work (lexer, parser, checks, code generation). This starts in M1.
- Windows and macOS CI jobs (M1, optional).
- The static release binary with LLVM, LLD and Clang inside (M6).
- The changelog tool and the first release (M6).
- Benchmarks and the benchmark CI gate (M1).
- Fuzz tests (after M1, when the parser is stable).
- The website repository and the domain `guratlang.org`.
- RISC-V (after v0.1.0).

## Further Notes

- Blocked by: the trademark search, and the GitHub organization `guratlang` (done 12 Dec 2026).
- The ticket order in the design proposal (M0-01 to M0-04) does not have tickets for the Cortex-M job and for the repository settings. The ticket breakdown adds them: one ticket for the Cortex-M CI job (blocked by M0-01), and one ticket for the owner to apply the rulesets and the security settings (ready for a human, blocked by M0-01).
- Each M0 ticket ends with a visual demo. For CI and docs tickets, the demo is the result page: the CI run, or the rendered document on GitHub. The Cortex-M ticket shows the QEMU output of the C hello program.
- The owner accepted this spec on 12 Dec 2026, with these choices that the design proposal did not settle: one test seam (the command line), an own C++ golden-file runner, picolibc and compiler-rt builtins built from pinned sources, the QEMU board `mps2-an386`, E0001 "unknown name" as the M1 error, and a CI benchmark gate on size and instruction count.
