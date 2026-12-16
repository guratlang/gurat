# Coding conventions

These rules apply to all C++ code in this repository: the compiler, the
tools and the tests. Read them before you write code.

Gurat uses the LLVM API, so Gurat follows the
[LLVM coding standards](https://llvm.org/docs/CodingStandards.html). This
document gives the rules that are different from LLVM, and the rules that
LLVM does not give. When this document and the LLVM standards do not agree,
this document is correct.

Two tools check most of the rules. CI runs both on each pull request. The
format check also checks the C reference programs and the C test programs.
The tidy check reads the compile commands of the debug preset, so it checks
the compiler and the tools, but not the C programs for Cortex-M.

| CI job   | Tool             | Config          | Run it on your machine                     |
| -------- | ---------------- | --------------- | ------------------------------------------ |
| `format` | clang-format 23  | `.clang-format` | `sh scripts/check-format.sh`               |
| `tidy`   | clang-tidy 23    | `.clang-tidy`   | `sh scripts/check-tidy.sh <build folder>`  |

Both scripts need version 23 of the tool, because each major version gives
different results. The tidy script needs a build folder that Clang
configured, because clang-tidy does not know some GCC warning options:

```sh
CC=clang CXX=clang++ cmake --preset debug -B build/tidy
sh scripts/check-tidy.sh build/tidy
```

To correct the format of a file, run `clang-format -i <file>`.

## Naming

The names follow LLVM. clang-tidy checks them
(`readability-identifier-naming`).

| Kind of name                                   | Style        | Example            |
| ---------------------------------------------- | ------------ | ------------------ |
| Types (classes, structs, enums, type aliases)  | `CamelCase`  | `TestCase`         |
| Variables, parameters, members, constants      | `CamelCase`  | `WorkFolder`       |
| Enumerators                                    | `CamelCase`  | `EditKind::Added`  |
| Functions                                      | `camelBack`  | `runTest`          |
| Namespaces                                     | `lower_case` | `gurat`            |
| Files                                          | `CamelCase`  | `GoldenRunner.cpp` |
| Folders                                        | `lower-case` | `golden-runner`    |

- A type name is a noun. A function name is a verb phrase: `findTests`,
  `printUnifiedDiff`.
- Short names such as `I`, `OS` and `EC` are correct only in a small scope.
- Use the words of `GLOSSARY.md` in names, so that the code and the docs
  use one word for one meaning.

## File layout

- Each source file starts with the SPDX line:
  `// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception`.
  CMake files and scripts use `#` in place of `//`.
- After the SPDX line, a file can have a short comment that says what the
  file is for.
- C++ source files use `.cpp`, and headers use `.h`.
- The compiler is in `src/gurat/`, with one folder for each part, for example
  `src/gurat/syntax/` for the lexer and the parser. The tools (for
  example the golden-file test runner) are in `tools/`. A header is in the
  same folder as its source file.
- Gurat headers are included with a path that starts with `gurat/`, for
  example `#include "gurat/Version.h"`.
- Each header has an include guard. The guard is the include path in upper
  case, with `_` in place of `/` and `.`: `gurat/Version.h` has the guard
  `GURAT_VERSION_H`.
- clang-format sorts the includes in groups, with a blank line between the
  groups:
  1. the header of this file
  2. Gurat headers
  3. LLVM, Clang and LLD headers
  4. the C++ standard library
- File-local functions and types go in an anonymous namespace.

## The C++ language

- The code uses C++23. Do not use compiler extensions.
- **No exceptions.** The build uses `-fno-exceptions`, the same as LLVM. Do
  not use functions that tell about errors only with an exception, for
  example `std::vector::at` or `std::stoi`. `std::get` on a `std::variant`
  is correct only when the code already knows the type of the value.
- **No RTTI.** The build uses `-fno-rtti`. Do not use `dynamic_cast` or
  `typeid`. For a class hierarchy, use the LLVM casts `llvm::isa`,
  `llvm::cast` and `llvm::dyn_cast`.
- Write output with `llvm::raw_ostream` (`llvm::outs()`, `llvm::errs()`).
  Do not use `<iostream>`, because it makes the program start slower.
- Use the LLVM data types where they help: `llvm::StringRef`,
  `llvm::ArrayRef`, `llvm::SmallVector`, `llvm::DenseMap`.
- Use `auto` only when the type is clear from the line, or when the type
  name is long and gives no information (for example an iterator).
- A body of one simple statement has no braces. When one branch of an `if`
  has braces, all branches have braces.
- A line has a maximum of 80 characters.

## Errors

- A function that can fail returns `std::expected<T, E>`. The error type
  `E` tells the caller what went wrong.
- `llvm::Expected` and `llvm::Error` stay at the edge of the LLVM API. When
  Gurat code calls an LLVM function that returns them, change the result
  into `std::expected` at that point.
- A bug in the compiler is not an error of the user. Use `assert` for a
  condition that must always be true, and `llvm_unreachable` for a code
  path that must never run.
- Do not ignore a return value that tells about an error. If the error
  does not stop the work, write a comment that says why.
- The exit codes of `gurat` are part of the public interface: 0 = success,
  1 = the input has errors, 2 = wrong command line or a set-up problem,
  3 = internal compiler error.

## Warnings

Warnings are errors on all compilers. The flags are in
`cmake/GuratCompileOptions.cmake`.

GCC and Clang:

```text
-Werror -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow
-Wold-style-cast -Wnon-virtual-dtor -Woverloaded-virtual -Wcast-align
-Wcast-qual -Wnull-dereference -Wdouble-promotion -Wformat=2
-Wimplicit-fallthrough -Wmissing-declarations -Wundef
```

GCC only:

```text
-Wduplicated-cond -Wduplicated-branches -Wlogical-op -Wuseless-cast
```

MSVC (the optional Windows job):

```text
/W4 /WX /wd4244 /wd4702 /permissive- /Zc:preprocessor
/EHs-c- /D_HAS_EXCEPTIONS=0 /GR- /utf-8
```

The LLVM, Clang and LLD headers are SYSTEM headers, so these warnings apply
only to Gurat code.

## clang-tidy

`.clang-tidy` turns on these check groups, and each finding is an error:
`bugprone`, `cert`, `clang-analyzer`, `concurrency`, `cppcoreguidelines`,
`llvm`, `misc`, `modernize`, `performance`, `portability` and
`readability`.

Some checks are off. Each one has a comment with the reason in
`.clang-tidy`. To turn off a check for one line, put a comment on the line
before it. The comment names the check and gives the reason:

```cpp
// NOLINTNEXTLINE(bugprone-check-name): the reason
```

A `NOLINT` comment without a check name and a reason is not permitted.

## Comments

- Write comments in simplified English, with the rules of
  [ASD-STE100](https://www.asd-ste100.org/): short sentences, one
  instruction in each sentence, the active voice, and one word for one
  meaning.
- A comment says **why** the code does something. The code shows what it
  does. Do not write a comment that only says the code again.
- A declaration in a header has a `///` comment that tells the caller how
  to use it. Other comments use `//`.
- When an argument is a literal value with no clear meaning, write its
  parameter name: `getFile(Path, /*IsText=*/false)`.
