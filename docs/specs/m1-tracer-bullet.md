# M1 spec: tracer bullet ("hello" and one error)

Status: Accepted (12 Dec 2026). Milestone: M1 Tracer bullet. Goal: one thin path through all compiler layers, from a `.gur` file to a program that runs on Linux and on a Cortex-M in QEMU, plus one error message of the final quality.

Name: the language was called "Aksara" until 12 Dec 2026. The design proposal v1 still uses that name. Its decisions apply to Gurat unchanged, except for the names in this spec.

This spec builds on the design proposal v1 (approved 12 Dec 2026) and on the M0 spec (`docs/specs/m0-project-setup.md`). Decision numbers (R2.4, R7.3 and so on) refer to the decision table in the proposal.

## Problem Statement

After M0, the repository builds a `gurat` program that does nothing. Nobody knows yet if the planned compiler design works from end to end: the lexer, the parser, the checks, the typed IR, LLVM, C header import, the LLD link, and the Cortex-M path in QEMU. Each of these parts has risk. If we build each part fully before we connect them, we find the problems at the joins late, when they are expensive to fix. We also have no numbers yet: we do not know the binary size or the compile time of a Gurat program compared with the same program in C.

## Solution

Make the smallest program go through every layer:

```
import c "stdio.h"

fn main() -> i32 {
    puts("Hello from Gurat")
    return 0
}
```

- `gurat run hello.gur` builds this program and runs it on Linux x86-64. `gurat run --target mps2-an386 hello.gur` builds it for a Cortex-M4 and runs it in QEMU. Both write `Hello from Gurat`.
- `gurat build` makes the executable file and does not run it.
- When the user writes a name that does not exist (for example `put` in place of `puts`), the compiler gives error E0001 with the file, the line, a mark under the name, and a `help:` line with the nearest correct name.
- A benchmark harness builds the Gurat program and the C reference program and compares binary size, instruction count, compile time and run time. CI fails when the size or the instruction count becomes more than 10% worse than its baseline.

The milestone demo shows, side by side with the C version: the output on Linux and in QEMU, the E0001 error next to the Clang error for the same mistake in C, and the size table.

## User Stories

1. As a game developer, I want to write a "hello" program in five lines, so that my first contact with Gurat is easy.
2. As a game developer, I want to call a C function from a C header with `import c "stdio.h"` and no binding code, so that I can use C libraries at once (R6.1).
3. As a game developer, I want a string literal to go to a C function that takes `const char *` with no copy and no conversion call, so that C calls are short and fast (R2.4).
4. As a game developer, I want `gurat run hello.gur` to build and run my program in one step, so that I can try code fast.
5. As a game developer, I want `gurat build hello.gur` to make an executable file, so that I can give the program to other people.
6. As a game developer, I want `-o <path>` to set the name of the output file, so that I control where the file goes.
7. As a game developer, I want `main` to return an `i32` that becomes the exit code, so that scripts can see if my program worked.
8. As a game developer, I want `fn main()` with no return type to exit with 0, so that small programs stay short.
9. As a game developer, I want the executable file to need no extra runtime library from Gurat, so that I can copy one file to another Linux machine with the same C library.
10. As an embedded programmer, I want `gurat build --target mps2-an386 hello.gur` to make an ELF file for a Cortex-M4, so that I can use the same language for firmware.
11. As an embedded programmer, I want `gurat run --target mps2-an386 hello.gur` to start QEMU and show the program output, so that I can test firmware with no board.
12. As an embedded programmer, I want the exit code of `main` on the Cortex-M to become the exit code of `gurat run`, so that tests can check firmware results.
13. As an embedded programmer, I want a clear error when `qemu-system-arm` is not installed, with the package to install, so that I can fix my set-up.
14. As an embedded programmer, I want no separate Arm linker to be necessary, so that the toolchain is simple to install (R7.2).
15. As a beginner, I want an error for an unknown name to show the file, the line, the column and a mark under the name, so that I find the mistake at once (R7.4).
16. As a beginner, I want the error to give the nearest correct name (`did you mean puts?`), so that I can fix a typing mistake fast.
17. As a beginner, I want a `help:` line also when no name is near, so that I always know a next step (R1.3).
18. As a beginner, I want the unknown-name error to have a stable code (E0001), so that I can search for it on the web.
19. As a user, I want the compiler to stop with exit code 1 when my program has errors, so that build scripts stop.
20. As a user, I want all errors on stderr and the program output on stdout, so that I can redirect them separately.
21. As a user, I want a syntax error to show the file, the line and a mark too, so that the tracer bullet is useful for small mistakes.
22. As a user, I want a clear "not supported yet" error when I use a feature that M1 does not have, so that I know it is a limit of this version and not my mistake.
23. As a user, I want `gurat --help` to list `build` and `run`, so that I can find the commands.
24. As a contributor, I want the compiler stages to be separate (lexer, parser, AST, semantic analysis, typed IR, LLVM IR, object file, link), so that each later milestone extends one stage at a time (R7.3).
25. As a contributor, I want the typed IR to exist from M1, even for "hello", so that the compile-time interpreter and the language server can use it later (R7.3).
26. As a contributor, I want one list of error codes in the compiler, with a title and an explanation for each code, so that `gurat explain` can use it later.
27. As a contributor, I want to add a golden test for each new behaviour by adding a folder with `main.gur` and the expected output, so that tests need no C++ code.
28. As a contributor, I want the hello golden test to run on Linux and on Cortex-M in QEMU in CI, so that no change breaks one of the two paths.
29. As a contributor, I want a hidden option that prints the AST and the typed IR, so that I can debug the compiler.
30. As a maintainer, I want a benchmark harness that builds the Gurat and the C version of the same program and compares them, so that we check the "as fast as C" promise from the first program (R8.2).
31. As a maintainer, I want CI to fail when the binary size or the instruction count becomes more than 10% worse than its baseline, so that size and speed problems are found in the pull request that makes them.
32. As the owner, I want run times measured on my laptop takumu-83kr and stored in the repository, so that the numbers come from one known machine (R8.2).
33. As a Windows game developer, I want an optional Windows CI job from M1, so that Windows problems are visible early, even before Windows is fully supported.
34. As a macOS user, I want an optional macOS CI job from M1, so that macOS problems are visible early.
35. As the owner, I want the M1 demo to show Gurat and C side by side, so that I can see the result in one picture.

## Implementation Decisions

### Language subset in M1

M1 accepts only the language that the hello program and its error need. Each other feature gives the "not supported yet" error.

- Source files are UTF-8, with the extension `.gur`. Identifiers are ASCII letters, digits and `_`, and do not start with a digit. Unicode identifiers are decided in the M2 spec.
- A newline ends a statement (Go lexer rule, R2.2). The lexer adds the statement end after an identifier, a literal, `)`, `}` and `return` when the next character is a newline.
- Top-level items:
  - `import c "<header>"`. `import` is a keyword. `c` after `import` is a contextual word, not a keyword.
  - `fn <name>() { ... }` and `fn <name>() -> i32 { ... }`. M1 functions have no parameters.
- Statements: a call statement (`name(arguments)`), and `return <expression>` or `return` alone.
- Expressions: integer literals (decimal), string literals, and calls.
- The arguments of a call can be on more than one line. A `,` can also come after the last argument, so that the `)` can be on its own line (Go rule).
- A call can be an argument of an other call. A maximum of 256 calls can be inside each other, so that the compiler cannot use too much stack memory.
- String literal escapes in M1: `\n`, `\t`, `\\`, `\"`. Other escapes are decided in M2.
- Types in M1: `i32`, the string literal type, and `cstr` (a C string pointer, only from C import). An integer literal has the type `i32` (R2.3).
- A call statement can drop the result of a C function (the approved hello sample does this). The rule for the results of Gurat functions is decided in the M2 spec. Until then, a call statement that drops the result of a Gurat function gives the "not supported yet" error.
- `main` must exist. `main` with `-> i32` returns the exit code. `main` with no return type exits with 0.
- Comments are not in M1. They come in M2.

### C import (minimal, R6.1)

- `import c "<header>"` reads the header with the Clang libraries inside `gurat`, for the current target.
- M1 imports function declarations only: the name, the parameter types, the return type, and if the function is variadic. The importer keeps a list of the other names in the header. A use of such a name gives the "not supported yet" error, which names the kind of C declaration (for example "C macro `EOF` cannot be imported yet"). A name that is not in the header at all gives E0001.
- Type mapping in M1: `int` becomes `i32`; `const char *` and `char *` become `cstr`; `void` return becomes no result. A function that uses another type is not imported. A use of it gives the "not supported yet" error.
- A string literal converts to `cstr` with no copy, because each literal has a hidden zero byte (R2.4).
- Imported C names go into the file scope with no prefix (as in the approved hello sample). A Gurat function with the same name as an imported C function is an error. A C name that M1 cannot import is not in the file scope, so a Gurat function can have the same name.
- `int`, `char *` and `const char *` also count when the header gives them an other name with `typedef`. An argument after the parameters of a variadic function can be an `i32`, a `cstr` or a string literal.
- A function with its code in the header (for example `static inline`) cannot be imported in M1, because no C library has it. The same is true for a `static` function.
- A header can declare `int main(void)`. Then the Gurat `main` is that function.
- Each header is read alone, so one import does not change an other import.
- Header search paths: for `native`, the system C headers that the Clang driver finds; for `mps2-an386`, the picolibc headers. The Clang resource headers (for example `stddef.h`) come from the LLVM 23 installation in M1.

### Compiler stages (R7.3)

- Lexer: source text to tokens. Parser: tokens to the AST. Semantic analysis: name lookup, types, and C import. Lowering: AST to the typed IR. Code generation: typed IR to LLVM IR. LLVM: LLVM IR to an object file for the target. Link: object file to an executable file.
- The typed IR in M1 has: a module, functions, basic blocks, and the instructions `call`, `return` and constants. Each value has a type. The IR is internal and not a public interface (R8.1).
- Semantic results are kept for each declaration, not only for the whole file, so that the language server can use them later (R7.3).
- A hidden option `--dump=ast|ir|llvm` prints a stage to stdout. It is for compiler work only. It is not in the help text, not a public interface, and no golden test uses it.

### Link

- `gurat` links with LLD inside the `gurat` process (R7.2). It runs no external linker program.
- `native` (Linux x86-64): `gurat` uses the Clang driver library to find the C start-up files and the system C library, so that the link line is the same as Clang's link line. The result is a dynamic executable that needs only the system C library.
- `mps2-an386`: `gurat` uses its own link line from M0 (start-up file, picolibc, the semihosting library, the compiler-rt builtins and the linker script from the repository). The result is a static ELF file.

### Targets

- `--target <name>` selects the target. M1 has two targets:
  - `native`: the default. In M1 it is Linux x86-64 only.
  - `mps2-an386`: the Arm MPS2 AN386 board (Cortex-M4 with FPU, LLVM triple `thumbv7em-none-eabihf`) in QEMU.
- Target names are part of the command line, so they are a public interface (R8.1). Before 1.0 they can change in a minor version.

### Command line

- `gurat build <file.gur> [-o <path>] [--target <name>]`. The default output name is the input name with no extension (`native`) or with `.elf` (`mps2-an386`), in the current folder.
- `gurat run <file.gur> [--target <name>]` builds into a temporary folder and runs the program. For `native` it runs the file directly. For `mps2-an386` it runs QEMU with the M0 run command, so that the program output comes on stdout. `gurat run` forwards stdout and stderr of the program and exits with its exit code. When Ctrl-C, a closed pipe or an other signal of the user (`SIGHUP`, `SIGINT`, `SIGPIPE`, `SIGQUIT`, `SIGTERM`) stops the program or `gurat`, `gurat run` removes its temporary folder and stops with the same signal. When a different signal stops the program, for example `SIGSEGV`, `gurat run` writes an error and exits with 1.
- When `qemu-system-arm` is not found, `gurat run` writes an error with a `help:` line that names the package for Arch Linux and Ubuntu, and exits with 2.
- Exit codes are the M0 codes: 0 = success, 1 = the input has errors, 2 = wrong command line or a set-up problem, 3 = internal compiler error. For `gurat run`, a successful build gives the program's own exit code, so a program that exits with 1, 2 or 3 looks the same as a failed build. This is the same as `go run`. A script that must know the difference uses `gurat build` first.
- Build modes (`debug`, `release`, `release-fast`) are M3. M1 builds with LLVM optimization level 2 for both Gurat and the C reference, so that the comparison is fair.

### Diagnostics (R7.4)

- Errors go to stderr in this form:

```
error[E0001]: unknown name `put`
 --> hello.gur:4:5
  |
4 |     put("Hello from Gurat")
  |     ^^^ no function, variable or type has this name
  |
help: did you mean `puts` (from "stdio.h")?
```

- The nearest name: the name in scope (Gurat declarations and imported C functions) with the smallest edit distance, if the distance is 2 or less and less than half the length of the name. When there is no near name, the help line is: `help: declare it, or import the C header that declares it`.
  - One edit adds, removes or changes one letter, or swaps two letters that are side by side. So `ptus` is near to `puts`. No edit goes between two letters after a swap. The length is the length of the name that the user wrote.
  - When two names have the same distance, a Gurat function comes before a C function. Then the alphabet decides.
  - The near name is never `main` or the function that contains the unknown name. M1 has no conditions, so a function that calls itself never ends.
  - When one of these two names, or a C name that M1 cannot import, is nearer than all other names, there is no near name. For example, `fprint` is nearest to `fprintf`, so `dprintf` is not a good help.
  - A C name that starts with `_` is near only to a name that also starts with `_`. For example, `_exit` does not write the buffered output, so it must not replace `exit`.
  - The help line gives the header only for a C function: ``help: did you mean `helper`?`` for a Gurat function.
- An unknown type (for example `fn main() -> int`) has its own error with no code yet. The M2 spec gives it a code.
- A type in an expression (for example `i32(5)`) gives the "not supported yet" error, not E0001, because the name exists.
- When the compiler cannot read a C header, it shows the error of the import, but no E0001, because each unknown name can come from that header.
- Error codes have the form `E` and four digits. A code never changes its meaning and is never used again for a different error. The meaning of a code is a public interface; the message text is not (R8.1).
- The compiler has one error code list (a hot file, see "Hot files" in the Project choices of the proposal). Each entry has the code, a short title and an explanation text. M1 adds E0001. `gurat explain` (later) reads this list.
- Syntax errors and "not supported yet" errors in M1 have the same layout (location, source line, mark, `help:` line), but no code yet. The M2 spec gives them codes.
- An error about the full file, for example a missing `main`, shows only the file name after `-->`. It has no source line and no mark, because no line is wrong.
- The source line shows a tab as four spaces. `U+FFFD` replaces each character that a terminal cannot print and each byte that is not UTF-8.
- An empty line separates two errors.
- No colour in M1. `--diagnostics=json` is not in M1.
- After the first error in a file, M1 continues the semantic analysis and shows all unknown names. It stops at the first syntax error.

### Cortex-M path

- C library: picolibc with semihosting, plus the compiler-rt builtins, built by the M0 script. The Gurat program and the C reference use the same libraries. Output comes on stdout through the M0 QEMU command; the exit code of `main` becomes the QEMU exit code.
- In daily work and in CI, `gurat` finds the Cortex-M target libraries (built by the M0 script) through a CMake option set at build time. The release binary with these libraries inside is M6.
- When these libraries are not there, for example because `gurat` was built without the CMake option, `build` and `run` for `mps2-an386` write an error with a `help:` line that names the script and the option, and exit with 2.
- The error output of the program (`stderr` in C) also comes on stdout, because semihosting has only one console in QEMU.
- The program gets no input: `gurat run` gives QEMU an empty stdin. So QEMU does not change the settings of the terminal and does not read the keys of the user. A function that reads input waits until the user stops `gurat run`.
- A signal of the user (for example Ctrl-C) stops QEMU, and QEMU then exits with 0. `gurat run` stops with the signal, the same as for `native`. QEMU ignores a closed pipe, so the program continues to its end. A signal that only the QEMU process gets (for example `kill` with its process id) looks like a program that returns 0, because QEMU gives no other sign. QEMU does not get a signal that `gurat` ignores from its start, for example `SIGHUP` with `nohup`, so the program continues, the same as for `native`.
- QEMU makes its stdout non-blocking. `gurat run` makes it blocking again when QEMU ends, because the shell and the next command use the same stdout. A command that writes to the same stdout while QEMU runs can still lose output.
- The board has no operating system, so it has no signals. `abort` ends the program with the exit code of picolibc (134), and a hardware fault writes the registers and ends the program with 1.
- A C function that needs an operating system (for example `system`) is in the headers of picolibc, but a program that calls it cannot link. The error has a `help:` line that tells this, and the exit code is 2.
- A C header that picolibc does not have gives the error for an unknown header. Its `help:` line tells that the C library of the board has fewer headers.
- CI: the `cortex-m` job (from M0) builds `gurat` and runs all golden tests for the `mps2-an386` target in QEMU.

### Benchmark harness (R8.2)

- A benchmark is a pair: a Gurat program and its C reference. M1 has one pair: hello.
- The harness builds both with the same target and the same LLVM optimization level. The C reference uses Clang 23, and LLD links both programs.
- A build that fails, or a `native` program that does not exit with 0, gives an error and no numbers, because such a program can do less work. The harness does not run the `mps2-an386` programs: the golden tests do that.
- Numbers for each pair and each target:
  - Binary size (code and data, from `llvm-size`), for `native` and `mps2-an386`. Deterministic. `bss` is not in the size.
  - Instructions run, counted with Valgrind (`callgrind`) for `native`. Nearly deterministic. It is the CI measure of speed. The count starts at `main` and ends when `main` returns, with the functions that `main` calls. The start and the end of the process are not in the count: they are 97% of all instructions of hello, and they would hide a change in `main`. For hello, almost all counted instructions are in the C library (`puts`), so the gate sees only a large change in the code that Gurat makes. Pairs that compute come when the language has loops and arithmetic.
  - Compile time and run time (median of repeated runs) for `native`. Not deterministic. The compile time is the time from the source file to the executable file.
- Results go to a JSON file and to a Markdown table.
- Baselines are stored in the repository. The owner's laptop takumu-83kr gives the time baselines. CI gives the size and instruction count baselines.
- CI gate: CI fails when the size or the instruction count is more than 10% worse than its baseline. This is how M1 applies the rule "CI fails when a benchmark is more than 10% slower" (R8.2): shared CI machines give times that change by more than 10% from run to run, so CI uses the instruction count as its measure of speed. The gate compares the Gurat program with its own baseline, not with C. It also fails when a number has no baseline or when a baseline has no number, so that no benchmark can go away unseen. Times are measured on takumu-83kr before each release and in performance tickets.
- Benchmarks are only for development. The released toolchain does not contain them.

### Windows and macOS (R8.3)

- M1 adds two optional CI jobs: `windows-msvc` (Windows x86-64, MSVC, LLVM 23 from the official Windows archive) and `macos-arm64` (Homebrew LLVM 23). They are not required checks.
- In M1 these jobs build `gurat` and run only the golden tests in the `frontend` group. These tests import no C header and link no program (for example `--version`, and E0001 for `zzz()` in a file with no import). C import, linking and running on Windows and macOS come in M6.
- On these systems, `gurat build` and `gurat run` show the errors in a source file, the same as on Linux. For a program with no errors, they write the error "this version of Gurat can make programs only on Linux" with a `help:` line, and exit with 2. With `--target mps2-an386`, they always write this error, because the C headers of the board come with its libraries.

## Testing Decisions

- A good test checks only what the user sees: stdout, stderr and the exit code of `gurat`. It does not check the AST, the IR or other internals.
- The test seam is the `gurat` command line, through the golden-file runner from M0. M1 adds no other seam. The `--dump` option is not a test seam.
- Golden tests in M1, each on `native` and `mps2-an386` when it runs a program:
  - hello with `-> i32` returning 0: stdout `Hello from Gurat`, exit 0.
  - `main` with no return type: exit 0.
  - `main` returning 7: exit code 7 (checks the exit code path, also through QEMU; the ticket checks that picolibc and QEMU pass the code through the semihosting exit extension).
  - Two calls in sequence: two output lines in order.
  - A string with each M1 escape.
  - E0001 with a near name (`put`), with no near name (`zzz`), and two unknown names in one file.
  - A syntax error (missing `}`), and a "not supported yet" error (for example `let`).
  - No `main`: a clear error.
  - `gurat build -o out/hello` makes the file at that path, and `gurat build` with no `-o` makes the file with the default name (checked with `expect-file`), for both targets.
  - E0001 for `zzz()` in a file with no import (group `frontend`, also on Windows and macOS).
  - A use of a C name that M1 cannot import (for example the macro `EOF`): "not supported yet" error.
  - `gurat run` with no `qemu-system-arm` in `PATH`: error and exit code 2.
  - Unknown target name: error and exit code 2.
- The benchmark harness runs in CI after the tests. Its own check is the size and instruction count gate.
- QA checks by hand what the golden runner cannot see: `llvm-readelf` shows that the `native` file needs only the system C library (user story 9), and that the `mps2-an386` file is an Arm ELF file for a Cortex-M4 (user story 10).
- Prior art: the M0 golden tests and the runner self-tests.

## Out of Scope

- All language features after hello: `let`, `var`, parameters, other types, structs, control flow, enums, optionals, comments (M2); allocators, errors, generics, build modes, `unsafe` (M3).
- C import beyond function declarations: structs, enums, typedefs, macros, globals (M4, level 1 complete).
- `gurat.toml`, `build.gur` and projects with more than one file.
- `gurat explain`, `--diagnostics=json` and coloured output.
- `gurat fmt` and DWARF debug info (M6).
- Linking and running on Windows and macOS (M6).
- The static release binary with LLVM, LLD, Clang and picolibc inside (M6).
- Fuzz tests of the lexer and parser (a ticket after M1; it adds an in-process parser seam only for fuzzing).
- The 10,000-line debug build target (R8.2): M1 measures the compile time of hello as a first baseline only.

## Further Notes

- Blocked by: M0 complete.
- The M1 tickets run in order (M1-01 to M1-06 in the design proposal), because each ticket changes hot files (R8.4). The optional Windows and macOS jobs can be a separate ticket that runs in parallel, because they change only the CI workflow.
- M1 demo: three PNG images in project files, each with Gurat on the left and C on the right: the output on Linux, the output in QEMU, and the E0001 error next to the Clang error for `put("Hello from C")`. Plus the benchmark table (size, instructions, compile time, run time).
- New glossary terms for `GLOSSARY.md`: target, golden test, semihosting, tracer bullet, benchmark pair, baseline.
- The owner accepted this spec on 12 Dec 2026, with these choices that the design proposal did not settle: one test seam (the command line), an own C++ golden-file runner, picolibc and compiler-rt builtins built from pinned sources, the QEMU board `mps2-an386`, E0001 "unknown name" as the M1 error, and a CI benchmark gate on size and instruction count.
