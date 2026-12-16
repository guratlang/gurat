# Benchmarks

Gurat must be as fast as C, and its programs must be as small. The benchmark
harness measures this. It builds each benchmark pair, a Gurat program and its
C reference, for the same target and with the same LLVM optimization level
(`-O2`). Both programs link with LLD.

The pairs are in `reference/`. The two files of a pair have the same name:
`hello.gur` is the Gurat program, and `hello.c` is its C reference. This name
is also the name of the benchmark, so two pairs cannot have the same name.

## The numbers

| Number            | What it is                                        | Targets       |
| ----------------- | ------------------------------------------------- | ------------- |
| `size-bytes`      | The code and the data of the program (`text` and `data` of `llvm-size`). `bss` is not in it. | `native`, `mps2-an386` |
| `instructions`    | The instructions that the program runs from the start of `main` until `main` returns, with the functions that it calls. | `native` |
| `compile-time-us` | The time from the source file to the executable file, in microseconds. | `native` |
| `run-time-us`     | The time to start the program and to wait for its end, in microseconds. | `native` |

A smaller number is always better.

Valgrind (`callgrind`) counts the instructions. The start and the end of the
process are not in the count. In hello, they are about 115 000 instructions,
most of them in the dynamic loader of Linux, and `main` with its calls is about
3 000. In a full count, a `main` that is four times slower changes the number
by less than 10%.

Almost all of the 3 000 instructions of hello are in the C library, in `puts`.
The code that Gurat makes for hello is only 6 instructions. So for this pair,
the size shows more about the compiler than the instruction count does.

The two times are the median of 101 runs. The Gurat program and the C program
take turns, so a machine that becomes slower changes both.

## Measure

`measure` gives the size and the instructions, and needs Valgrind for
`native`:

```sh
build/debug/tools/benchmark-harness/benchmark-harness measure \
  --gurat build/debug/src/gurat/gurat reference/hello.gur
```

`time` gives the two times. Use a `release` build of `gurat`, because a
`debug` build compiles more slowly:

```sh
build/release/tools/benchmark-harness/benchmark-harness time \
  --gurat build/release/src/gurat/gurat reference/hello.gur
```

Both write a Markdown table to stdout.

| Option            | Use                                                      |
| ----------------- | -------------------------------------------------------- |
| `--gurat <path>`  | The `gurat` program to measure. Required.                |
| `--json <file>`   | Also write the numbers into a JSON file.                 |
| `--target <name>` | Only for `measure`: the target. Can occur more than one time. The default is `native`. `mps2-an386` needs the `cortex-m` preset. |
| `--runs <number>` | Only for `time`: how many times to build and to run each program. The default is 101. |

## The baselines

A baseline is a stored result file in `benchmarks/`:

| File                | Numbers               | Machine                        |
| ------------------- | --------------------- | ------------------------------ |
| `ci.json`           | Size and instructions | The CI job `cortex-m`          |
| `takumu-83kr.json`  | Compile and run time  | The laptop of the maintainer   |

`check` compares the Gurat numbers of a new result file with a baseline:

```console
$ benchmark-harness check benchmarks/ci.json build/benchmarks.json
OK hello native size-bytes: 1697, baseline 1697 (+0.0%)
WORSE hello native instructions: 3250, baseline 2922 (+11.2%)
OK hello mps2-an386 size-bytes: 1124, baseline 1124 (+0.0%)
```

Its exit code is 1 when a number is more than 10% worse than its baseline,
when a number has no baseline, or when a baseline has no number. It is 2 for a
wrong command line or a set-up problem. The numbers of the C reference are in
the files for information only.

The CI job `cortex-m` does this check on each pull request. CI does not check
the times, because the times of a shared CI machine change by more than 10%
from run to run. Before each release, and for a change that is about speed,
measure the times on the laptop and compare them with `takumu-83kr.json`.

## Update a baseline

Update a baseline only in a pull request that tells why the number changes:
for example a new benchmark pair, a new LLVM version, or a feature that is
worth its size. Also update it when a change makes a number much better, so
that the gate keeps the better number.

- For `ci.json`, copy the JSON text from the log of the CI step "Measure the
  size and the instructions of the benchmarks". Do not use the numbers of an
  other machine, because its C library can be different.
- For `takumu-83kr.json`, run `time` with `--json benchmarks/takumu-83kr.json`
  on that laptop.
