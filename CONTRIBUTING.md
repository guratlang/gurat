# Contributing to Gurat

Thank you for your help. This guide gives the rules for branches, commits,
tests and pull requests. The [README](README.md) tells you how to build
Gurat and run the tests.

Gurat is not ready for use yet, and the design changes fast. Before you
start a large change, open an issue and talk about it first.

To report a security problem, read [SECURITY.md](SECURITY.md). Do not open
a public issue for it.

## Before you start

- Each change has a ticket or an issue. The maintainers give each ticket an
  ID such as `GUR-6`. When there is no ticket or issue for your change, open
  an issue first.
- Use the words in [GLOSSARY.md](GLOSSARY.md). One word has one meaning.
- Each C++, CMake, script and C file starts with this license line, in the
  comment form of the file:

  ```text
  SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
  ```

- You agree that your contribution has the license of the project:
  [Apache License 2.0 with LLVM exceptions](LICENSE).

## Branches

The project uses git flow.

| Branch                | Use                                                                 |
| --------------------- | ------------------------------------------------------------------- |
| `main`                | Released versions only. Each release has a tag `vX.Y.Z`.            |
| `develop`             | The next version. This is the default branch.                      |
| `feature/<ticket>-<slug>` | One change, for example `feature/GUR-6-glossary`. Starts from `develop`. |
| `release/<version>`   | A release in preparation. Starts from `develop`.                    |
| `hotfix/<version>`    | An urgent fix for a release. Starts from `main`.                    |

- Nobody pushes to `main` or `develop`. All changes go in through a pull
  request.
- A feature branch goes into `develop` with a squash merge. The title of
  the pull request becomes the commit message.
- A release or hotfix branch goes into `main` with a merge commit. Then it
  goes back into `develop`. [docs/releasing.md](docs/releasing.md) gives
  the release steps.

## Commit messages

Commit messages and pull request titles are
[Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/):

```text
<type>(<scope>): <summary>
```

- The scope is optional. Use lowercase letters, digits and `-`, for example
  `cli` or `golden-runner`.
- Write the summary as an instruction, in lowercase, with no full stop at
  the end. For example: `feat(cli): show the toolchain version`.
- A breaking change has `!` before the `:`, for example
  `feat(cli)!: change the exit codes`. [ADR 0001](docs/adr/0001-versioning.md)
  tells you which changes are breaking changes.

| Type       | Use                                                      |
| ---------- | -------------------------------------------------------- |
| `feat`     | A new feature that a user can see.                       |
| `fix`      | A bug fix.                                               |
| `perf`     | A change that makes the compiler or the programs faster or smaller. |
| `refactor` | A change to the code that does not change the behavior. |
| `test`     | A new or changed test only.                              |
| `docs`     | Documentation only.                                      |
| `build`    | The build files, for example CMake.                      |
| `ci`       | The CI workflows.                                        |
| `style`    | Format only.                                             |
| `chore`    | Other work, for example a release.                       |
| `revert`   | Undo an earlier commit.                                  |

The `pr-title` CI job checks the form of the pull request title: a known
type, the scope, the `!`, one space after `:`, and no full stop at the end.
It does not check the case of the summary. To check a title on your
machine:

```sh
sh scripts/check-pr-title.sh "docs: add the glossary"
```

## Tests

- Write the test first. Run it and see it fail for the right reason. Then
  write the code that makes it pass.
- Test what a user sees: the output, the errors and the exit code of
  `gurat`. Do not test the internal functions of the compiler. Then the
  compiler can change and the tests stay the same.
- Most tests are golden tests. A golden test is one folder in
  `tests/golden/`, with the `gurat` command line and the expected output.
  The [README](README.md#tests) tells you the files of a test, the keys of
  `test.txt` and the options of the runner. A new test needs no C++ code.
- A test for a target that is not `native` names its targets with the
  `targets` key.
- When you change the output on purpose, run the golden runner with
  `--bless`. It writes the new output into the expected files. Then read
  the change with `git diff` before you commit it:

  ```sh
  build/debug/tools/golden-runner/golden-runner --bless \
    --gurat build/debug/src/gurat/gurat tests/golden
  ```

  Add `--filter <text>` to run only the tests whose path below the test
  folder contains the text. Add `--target <name>` to run the tests for an
  other target.
- All tests must pass with the `debug` and the `asan` presets before you
  open a pull request.

## Pull requests

- One pull request has one change. Open it into `develop`.
- The title is a Conventional Commit (see above).
- The description links the ticket or the issue, for example
  `Closes #12` or `Ticket: GUR-6`. It also tells what changed and why,
  and how you tested it.
- All required CI jobs must pass.
- A maintainer reviews the pull request and merges it.
