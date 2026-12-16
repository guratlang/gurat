# Gurat

**Gurat: easy to learn, as fast as C, from game engines to microcontrollers.**

Gurat is a compiled programming language for game developers and embedded
programmers. The compiler is written in C++23 and makes machine code through
LLVM. A Gurat program can use a C header directly with `import c "header.h"`.
Source files use the extension `.gur`.

## Status

> [!WARNING]
> Gurat is **not ready for use**. The compiler can compile only very small
> programs. The language, the command line and the file formats can change at any
> time. Do not use Gurat in a real project.

Today, a program can only call functions and return an exit code. It runs on
Linux x86-64 and on a Cortex-M4 board in QEMU:

```text
import c "stdio.h"

fn main() -> i32 {
    puts("Hello from Gurat")
    return 0
}
```

`gurat run` builds the program in a temporary folder, runs it and exits with
its exit code. `gurat build` makes an executable file:

```console
$ gurat run hello.gur
Hello from Gurat
$ gurat build hello.gur -o hello
$ ./hello
Hello from Gurat
```

The option `--target mps2-an386` makes a program for a Cortex-M4
microcontroller. `gurat run` then starts it in QEMU, and no separate Arm
compiler or linker is necessary (see
[Cortex-M in QEMU](#cortex-m-in-qemu)):

```console
$ gurat run --target mps2-an386 hello.gur
Hello from Gurat
$ gurat build --target mps2-an386 hello.gur
$ file hello.elf
hello.elf: ELF 32-bit LSB executable, ARM, EABI5 version 1 (SYSV), statically linked, with debug_info, not stripped
```

`import c "<header>"` reads a C header with Clang, and then the program can
call the C functions in it. This version can call only C functions with the
types `int` (`i32` in Gurat), `char *` and `const char *` (`cstr` in Gurat).
A string literal goes to a C function with no copy. The compiler searches the
same folders for the header as `clang` does for `#include <...>`. For
`mps2-an386`, it reads the headers of picolibc.

A `main` with no return type exits with 0. A new line ends a statement.

An error shows the position, the source line and what to do next. A feature
that is planned gives a "not supported yet" error:

```console
$ gurat run answer.gur
error: `let` is not supported yet
 --> answer.gur:2:5
  |
2 |     let answer = 42
  |     ^^^
  |
help: this is a limit of this version of Gurat: a function can only call functions and return a whole number
```

A code such as `E0001` has the same meaning in all versions. When a known name
is near to an unknown name, the help line gives it:

```console
$ gurat run hello.gur
error[E0001]: unknown name `put`
 --> hello.gur:4:5
  |
4 |     put("Hello from Gurat")
  |     ^^^ no function, variable or type has this name
  |
help: did you mean `puts` (from "stdio.h")?
```

## Build from source

You need:

- CMake 3.28 or later and Ninja
- GCC 14 or later, or Clang 23
- LLVM, Clang and LLD 23.x with their CMake packages
- The C library with its development files, to link Gurat programs (Arch
  Linux: `base-devel`, Ubuntu: `build-essential`)

### Arch Linux

```sh
sudo pacman -S --needed base-devel cmake ninja llvm clang lld
```

### Ubuntu 24.04

Ubuntu 24.04 does not have LLVM 23, so get it from
[apt.llvm.org](https://apt.llvm.org). The script
[`scripts/install-llvm-ubuntu.sh`](scripts/install-llvm-ubuntu.sh) adds the
apt.llvm.org repository and installs the packages:

```sh
sudo apt install cmake ninja-build g++-14
sudo sh scripts/install-llvm-ubuntu.sh
export CMAKE_PREFIX_PATH=/usr/lib/llvm-23
```

CMake must find LLVM 23 before an other LLVM version, so keep
`CMAKE_PREFIX_PATH` set when you configure.

### Build and test

One command configures, builds and runs all tests:

```sh
cmake --workflow --preset debug
```

The program is then at `build/debug/src/gurat/gurat`:

```console
$ build/debug/src/gurat/gurat --version
gurat 0.1.0-dev
```

The presets are:

| Preset     | Use                                                               |
| ---------- | ----------------------------------------------------------------- |
| `debug`    | Daily work. Debug information, no optimization.                   |
| `release`  | Optimized build.                                                  |
| `asan`     | Debug build with AddressSanitizer and UndefinedBehaviorSanitizer. |
| `cortex-m` | Debug build that can also make Cortex-M programs, and only the tests on the QEMU board `mps2-an386`. |

To run only one step, use `cmake --preset <name>`,
`cmake --build --preset <name>` or `ctest --preset <name>`.

### Windows and macOS

`gurat` cannot make programs on Windows and macOS yet. It builds there, but it
can only find the errors in a source file. Two CI jobs build it with MSVC on
Windows x86-64 and with Clang 23 on macOS arm64, so that problems are visible
early. The steps are in [`ci.yml`](.github/workflows/ci.yml).

### Cortex-M in QEMU

Gurat is also for Cortex-M microcontrollers. The target `mps2-an386` is a
board with a Cortex-M4 and an FPU, and QEMU can run its programs on your
machine.

You need QEMU, meson and xz in addition to the packages above:

```sh
sudo pacman -S --needed qemu-system-arm meson xz        # Arch Linux
sudo apt install qemu-system-arm meson xz-utils          # Ubuntu 24.04
```

The C library ([picolibc](https://github.com/picolibc/picolibc)) and the
compiler-rt builtins for this target do not come in the Linux packages. The
script [`scripts/build-cortex-m-libs.sh`](scripts/build-cortex-m-libs.sh)
downloads pinned source releases, checks them and builds them with Clang 23.
Then the `cortex-m` preset builds `gurat` with these libraries, and runs the
tests in QEMU:

```sh
sh scripts/build-cortex-m-libs.sh build/cortex-m-libs
cmake --workflow --preset cortex-m
build/cortex-m/src/gurat/gurat run --target mps2-an386 hello.gur
```

For the other presets, set the CMake option `GURAT_CORTEX_M_LIBS` to the folder
of the libraries. `gurat` reads the libraries from this folder each time it
makes a Cortex-M program, so do not move the folder or the repository.

A program on the board is different from a program on Linux:

- The program uses semihosting: QEMU writes its output to stdout, and the exit
  code of `main` becomes the exit code of `gurat run`. The error output of the
  program also goes to stdout.
- Semihosting also lets the program open, change and delete the files of your
  computer, for example with `fopen` and `remove`. QEMU does not isolate them.
- The program gets no input. A function that reads input, for example
  `getchar`, waits until you stop `gurat` with Ctrl-C.
- The board has no operating system, so functions such as `system` and `fork`
  do not work, and `getenv` finds no variables.

## Tests

The tests are golden tests: each test runs `gurat` and compares its output,
its errors and its exit code with stored files. One test is one folder in
`tests/golden/`:

| File         | Content                                                    |
| ------------ | ---------------------------------------------------------- |
| `test.txt`   | The test settings: one `key: value` on each line.          |
| `stdout.txt` | The expected output. No file means "no output".            |
| `stderr.txt` | The expected errors. No file means "no errors".            |
| `exit.txt`   | The expected exit code. No file means 0.                   |

The keys in `test.txt` are:

| Key           | Value                                                       |
| ------------- | ----------------------------------------------------------- |
| `args`        | The `gurat` command line. Required.                         |
| `targets`     | The targets of the test: `native`, `mps2-an386` or both. The default is `native` only. |
| `env`         | `NAME=VALUE` sets an environment variable, and `NAME=` removes it. Can occur more than one time. |
| `expect-file` | A file that `gurat` must make, relative to the work folder. The file must not be in the test folder. Can occur more than one time. |
| `skip`        | A reason. The runner does not run the test and shows the reason. |

The tests in `tests/golden/frontend/` import no C header and link no program.
Of the tests in `tests/golden/`, only these also run on Windows and macOS.

For example:

```text
args: build main.gur -o out/prog
expect-file: out/prog
```

The test runner copies each test folder to a new temporary folder and runs
`gurat` there, so a test never changes the source tree. For a target that is
not `native`, the runner adds `--target <name>` to the command line. Before
it compares, it changes CRLF to LF and writes `$DIR` in place of the
temporary folder path. When a test fails, the runner shows a unified diff.

`ctest` runs the runner for you. To run it yourself, for example after a
`debug` build:

```sh
build/debug/tools/golden-runner/golden-runner \
  --gurat build/debug/src/gurat/gurat tests/golden --filter cli/help
```

| Option            | Use                                                      |
| ----------------- | -------------------------------------------------------- |
| `--gurat <path>`  | The `gurat` program to test. Required.                   |
| `--filter <text>` | Run only the tests whose path below the test folder contains the text, for example `cli/help`. |
| `--target <name>` | Run only the tests for this target. The default is `native`. |
| `--bless`         | Write the actual output into the expected files of each test whose output or exit code is different. |

The runner writes one line for each test: `PASS`, `FAIL` (with the diff),
`SKIP` (with the reason) or `BLESS`, and then a summary line. Its exit code
is 0 when all tests pass, 1 when one or more tests fail, and 2 for a wrong
command line or a set-up problem, for example a missing program.

`--bless` removes `stdout.txt` and `stderr.txt` when the output is empty,
and `exit.txt` when the exit code is 0. A test that also fails for an other
reason, for example a missing `expect-file`, keeps its files.

When you change the output of `gurat` on purpose, run the runner with
`--bless`. Then examine the changes with `git diff` before you commit.

## Benchmarks

The benchmark harness builds the same program in Gurat and in C and compares
the size, the instruction count, the compile time and the run time. CI fails
when the size or the instruction count of the Gurat program becomes more than
10% worse. [docs/benchmarks.md](docs/benchmarks.md) tells how to measure and
how to update the baselines.

## License

Gurat is licensed under the [Apache License 2.0 with LLVM
exceptions](LICENSE), the same license as LLVM. You can use Gurat to build
closed-source programs and firmware.
