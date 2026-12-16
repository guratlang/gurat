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

Today, a program can only call functions and return an exit code, and it runs
only on Linux x86-64:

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

`import c "<header>"` reads a C header with Clang, and then the program can
call the C functions in it. This version can call only C functions with the
types `int` (`i32` in Gurat), `char *` and `const char *` (`cstr` in Gurat).
A string literal goes to a C function with no copy. The compiler searches the
same folders for the header as `clang` does for `#include <...>`.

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

An error with a code, for example `E0001`, has the same meaning in all
versions. For an unknown name, the help line gives the nearest name:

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
| `cortex-m` | Debug build, and only the tests on the QEMU board `mps2-an386`.   |

To run only one step, use `cmake --preset <name>`,
`cmake --build --preset <name>` or `ctest --preset <name>`.

### Cortex-M in QEMU

Gurat is also for Cortex-M microcontrollers. The Cortex-M tests run programs
on the QEMU board `mps2-an386` (Cortex-M4 with FPU). The compiler cannot make
Cortex-M programs yet, so today these tests run C programs only: the
reference program `reference/hello.c` and the tests in `tests/cortex-m/`.

You need QEMU, meson and xz in addition to the packages above:

```sh
sudo pacman -S --needed qemu-system-arm meson xz        # Arch Linux
sudo apt install qemu-system-arm meson xz-utils          # Ubuntu 24.04
```

The C library ([picolibc](https://github.com/picolibc/picolibc)) and the
compiler-rt builtins for this target do not come in the Linux packages. The
script [`scripts/build-cortex-m-libs.sh`](scripts/build-cortex-m-libs.sh)
downloads pinned source releases, checks them and builds them with Clang 23.
Then the `cortex-m` preset builds the programs and runs them in QEMU:

```sh
sh scripts/build-cortex-m-libs.sh build/cortex-m-libs
cmake --workflow --preset cortex-m
```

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
  --gurat build/debug/src/gurat/gurat tests/golden --filter cli/version
```

| Option            | Use                                                      |
| ----------------- | -------------------------------------------------------- |
| `--gurat <path>`  | The `gurat` program to test. Required.                   |
| `--filter <text>` | Run only the tests whose path below the test folder contains the text, for example `cli/version`. |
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

## License

Gurat is licensed under the [Apache License 2.0 with LLVM
exceptions](LICENSE), the same license as LLVM. You can use Gurat to build
closed-source programs and firmware.
