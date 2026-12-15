# One toolchain version with semantic versioning

Status: accepted (12 Dec 2026, design proposal decision R8.1)

Gurat has one version for the full toolchain: the compiler, the standard
library and the tools. The version follows
[Semantic Versioning 2.0.0](https://semver.org/spec/v2.0.0.html). A user
must see from the version number alone if an update can break their
program. Thus this ADR gives the public parts and the rules for each
version number.

## Decision

### One version

- The compiler, the standard library and the tools have the same version.
  The project releases them together, as one toolchain release.
- `gurat --version` writes this version, for example `gurat 0.1.0`.

### The version is in one place

- The top `CMakeLists.txt` holds the version and nothing else does:
  - `project(VERSION X.Y.Z)` holds the numbers. CMake accepts only numbers
    here.
  - `GURAT_VERSION_LABEL` holds the pre-release label. It is `dev` on
    `develop` and empty in a release.
- The build writes the version into a generated header. With a label, the
  version is `X.Y.Z-<label>`, for example `0.1.0-dev`.
- The golden test of `gurat --version` keeps the expected output. That
  file is a test of the version, not a second place for it.

### Version numbers

| Change      | Before 1.0                     | From 1.0                      |
| ----------- | ------------------------------ | ----------------------------- |
| Patch (`Z`) | Bug fixes only. Never breaks.  | Bug fixes only. Never breaks. |
| Minor (`Y`) | New features. Can break.       | New features. Never breaks.   |
| Major (`X`) | Stays 0.                       | Breaking changes.             |

- A patch release never breaks. This rule applies before 1.0 too.
- Before 1.0, a breaking change goes into the next minor release.
- Gurat has no editions before 1.0. The project decides about editions
  when it prepares 1.0.

### Public interfaces

A breaking change is a change to a public interface that can make a
working program, build or script fail, or give a different result. These
are the public interfaces:

1. The language syntax and meaning.
2. The standard library API.
3. The command line: the commands, the options and their meaning.
4. The exit codes: 0 = success, 1 = the input has errors, 2 = wrong
   command line or a set-up problem, 3 = internal compiler error.
5. The target names, for example `native` and `mps2-an386`.
6. The `gurat.toml` format.
7. The C ABI rules: `export`, and the layout of structs.
8. The meaning of each error code, for example `E0001`.
9. The `--diagnostics=json` schema.

These are not public interfaces:

- The compiler internals, the AST and the IR.
- The text of error messages and of the `help:` lines in diagnostics.
- Hidden options for compiler work, for example `--dump`.

An error code never changes its meaning, also in a major release. When an
error goes away, the project does not use its code again.

An addition is not a breaking change. Examples: a new command, a new
option, a new target, a new error code, a new standard library function.

### Commit messages

A commit with a breaking change uses `!` in its Conventional Commit type,
for example `feat(cli)!: rename the option --out to -o`. The commit body
or a `BREAKING CHANGE:` footer tells the user what to change.

A feature branch goes into `develop` as one squash commit. The pull
request title and the squash commit message must both have the `!`.
GitHub does not always use the pull request title as the squash commit
message, so check the message in the merge dialog before the merge.

The changelog tool (chosen in M6) must put the commits with `!` in their
own section.

## Considered options

- **A different version for each part** (for example a compiler version
  and a standard library version). Rejected: users must then find a set of
  versions that work together. One toolchain version removes this problem.
- **Editions before 1.0** (an edition setting for each project, as Rust
  does). Rejected for now: before 1.0 the language changes fast, and the
  compiler would have to keep each old edition. A minor release can break
  before 1.0, so editions give no value yet.

## Consequences

- A release changes two lines in `CMakeLists.txt` and the expected output
  of the version golden test. `docs/releasing.md` gives the steps.
- Each pull request that changes a public interface must say if the
  change breaks. The reviewer checks the `!` in the title and in the
  squash commit message.
- Before 1.0, users must read the breaking changes section of the
  changelog before each minor update.
