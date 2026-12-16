# Gurat glossary

The words that issues, specs, code and docs use for Gurat. Each term has one
meaning. When a term has other common names, the list under _Avoid_ gives
them: do not use those names for this meaning.

## Language

**Optional**:
A value of type `?T` that can be empty. Gurat has no null pointers.
_Avoid_: nullable, null pointer, option

**Tagged union**:
An enum whose cases carry data. A `match` on it must cover every case.
_Avoid_: sum type, variant, enum with data

**Error type**:
The enum after `!` in a return type (`T ! E`). It can carry data.
_Avoid_: exception, error code

**Check**:
A run-time test that the compiler adds: array bounds, integer overflow,
the range of an `as` conversion, `else panic`, and divide by zero.
_Avoid_: assertion, safety check

**Panic handler**:
The function that runs when a check fails. Firmware can set its own with
`#panic_handler`.

**Unsafe block**:
`unsafe { }`: the only place for pointer arithmetic, pointer casts, raw C
pointer indexing and inline assembly.

**Build mode**:
One of `debug` (all checks), `release` (optimized, checks on) or
`release-fast` (optimized, checks off). It applies to a Gurat program, not
to the build of the compiler itself.
_Avoid_: profile, configuration, preset

## Memory

**Allocator**:
A value that gives and frees memory. A function that allocates takes one as
a parameter.

**Debug allocator**:
The default allocator in debug builds and tests. It finds leaks, double free
and use after free.

## Compile-time code

**Compile-time code**:
Normal Gurat code that runs while the compiler works, inside directives such
as `#run` and `#insert`.
_Avoid_: macro, metaprogram

**Directive**:
A word that starts with `#` and marks a compile-time or placement feature,
for example `#address` and `#interrupt`.
_Avoid_: attribute, annotation, pragma

**Sealed build**:
`gurat build --sealed`: compile-time code cannot use the network or start
processes.

## Embedded

**Packed struct**:
A struct with an exact bit layout, for hardware registers and file formats.
_Avoid_: bit-field struct

**Register block**:
A struct of `Volatile[T]` fields at a hardware address that `#address`
gives.
_Avoid_: peripheral struct

**Semihosting**:
A way for a program on a board to use the machine that runs the debugger or
QEMU: it writes output there and gives its exit code. `gurat run` uses it for
the **Target** `mps2-an386`.
_Avoid_: debug console, host I/O

## C import

**C import**:
`import c "header.h"`: the compiler reads a C header with Clang and gives
Gurat declarations.
_Avoid_: bindings, FFI

**Level 1 and level 2 import**:
The two scopes of C import. Level 1 is in v0.1.0. Level 2 adds bit fields,
`static inline` functions and platform headers.

## Compiler and tools

**IR**:
The compiler's own small typed intermediate form between the AST and LLVM
IR. Always write "LLVM IR" for the LLVM form.
_Avoid_: MIR, bytecode

**Target**:
The machine that a Gurat program is built for, for example `native` or
`mps2-an386`. The option `--target` selects it.
_Avoid_: platform, triple

**Error code**:
A stable code such as `E0012` for each compiler error. `gurat explain`
shows its page.

**Toolchain release**:
One release of the compiler, the standard library and the tools, with one
version.
_Avoid_: compiler version, stdlib version

**Beginner tour**:
The first part of the docs. It teaches every feature that the two demos
use, and no compile-time code.
_Avoid_: tutorial, getting started

## Tests

**Golden test**:
A test that runs `gurat` and compares its output, its errors and its exit
code with stored files. One test is one folder.
_Avoid_: snapshot test, expect test, UI test

**C reference**:
The same program as a Gurat demo or test, written in C and built with Clang
from the same LLVM. Demos and benchmarks compare Gurat with it.
_Avoid_: C baseline, C version

**Benchmark pair**:
A Gurat program and its **C reference**, built for the same **Target** with
the same LLVM optimization level. The benchmark harness measures both.
_Avoid_: benchmark (for only one of the two programs), comparison

**Baseline**:
A stored number of a **Benchmark pair**. CI fails when the size or the
instruction count of the Gurat program is more than 10% worse than its
baseline.
_Avoid_: reference value, target value, C baseline

**Tracer bullet**:
One thin path through all parts of a system that works from end to end. The
tracer bullet of Gurat is the hello program: it goes through each stage of
the compiler, and runs on Linux and in QEMU.
_Avoid_: prototype, proof of concept, MVP

## Relationships

- A failed **Check** calls the **Panic handler**.
- The **Build mode** decides which **Checks** run: `release-fast` turns them
  off, and `unchecked { }` turns them off in one place.
- A **Baseline** is a number of the Gurat program from before, not a number of
  its **C reference**. So a program that is larger than C can pass, but a
  program that becomes more than 10% larger cannot.
- A **Golden test** checks what a user sees, so a change to the **IR** or
  other compiler internals does not change it.
