# Gurat

**Gurat: easy to learn, as fast as C, from game engines to microcontrollers.**

Gurat is a compiled programming language for game developers and embedded
programmers. The compiler is written in C++23 and makes machine code through
LLVM. A Gurat program can use a C header directly with `import c "header.h"`.
Source files use the extension `.gur`.

## Status

> [!WARNING]
> Gurat is **not ready for use**. The compiler cannot compile programs yet.
> The language, the command line and the file formats can change at any
> time. Do not use Gurat in a real project.

Today, `gurat` can only show its version and its help text.

## Build from source

You need:

- CMake 3.28 or later and Ninja
- GCC 14 or later, or Clang 23
- LLVM, Clang and LLD 23.x with their CMake packages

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
| `test.txt`   | `args: <the gurat command line>`                           |
| `stdout.txt` | The expected output. No file means "no output".            |
| `stderr.txt` | The expected errors. No file means "no errors".            |
| `exit.txt`   | The expected exit code. No file means 0.                   |

The test runner copies each test folder to a new temporary folder and runs
`gurat` there. Before it compares, it changes CRLF to LF and writes `$DIR` in
place of the temporary folder path. When a test fails, the runner shows a
unified diff.

## License

Gurat is licensed under the [Apache License 2.0 with LLVM
exceptions](LICENSE), the same license as LLVM. You can use Gurat to build
closed-source programs and firmware.
