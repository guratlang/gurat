# Releasing Gurat

This document gives the steps to release a new version of the Gurat
toolchain. The version rules are in
[ADR 0001](adr/0001-versioning.md).

A release needs a maintainer who can merge into `main` and push `v*`
tags. The rulesets block direct pushes to `main` and `develop`, and
protect the `v*` tags.

## Branches

- `develop` holds the next version, with the label `dev`.
- `main` holds released versions only. Each release is one merge commit
  on `main` with a `vX.Y.Z` tag.
- `release/X.Y.Z` prepares a release from `develop`.
- `hotfix/X.Y.Z` prepares a patch release from `main`.

## Release from `develop`

In these steps, `X.Y.Z` is the new version, for example `0.1.0`.

### 1. Make sure that `develop` is ready

1. Make sure that CI on `develop` is green.
2. Make sure that all tickets of the milestone are done.
3. Measure the compile time and the run time of the benchmarks on the laptop
   `takumu-83kr`, and compare them with the baseline
   ([docs/benchmarks.md](benchmarks.md)).
4. Choose the version with the rules of ADR 0001. Before 1.0, a release
   from `develop` is a minor release (`0.Y.0`).

### 2. Make the release branch

```sh
git fetch origin
git switch -c release/X.Y.Z origin/develop
```

After this step, `develop` can get new features again. The release branch
gets only fixes for the release.

### 3. Set the version

1. In the top `CMakeLists.txt`, set `project(VERSION X.Y.Z)`.
2. In the same file, set `GURAT_VERSION_LABEL` to an empty string:
   `set(GURAT_VERSION_LABEL "")`.
3. Build, then update the expected output of the version golden test
   (`tests/golden/frontend/version/stdout.txt`) to `gurat X.Y.Z`. If the
   golden runner has the option `--bless`, use it to write the file.
4. Run all tests.
5. Commit: `chore(release): set the version to X.Y.Z`.

### 4. Write the changelog

> [!NOTE]
> The project chooses the changelog tool in M6. The tool must read the
> Conventional Commits since the last `v*` tag. When the project
> chooses the tool, this step gets the exact commands.

The changelog for `X.Y.Z` must have:

- A "Breaking changes" section first, made from the commits with `!`.
  Each entry tells the user what to change.
- The new features (`feat`) and the bug fixes (`fix`).

Commit: `docs(release): add the changelog for X.Y.Z`.

### 5. Open the pull request into `main`

1. Push the branch: `git push -u origin release/X.Y.Z`.
2. Open a pull request from `release/X.Y.Z` into `main` with the title
   `chore(release): X.Y.Z`.
3. If the pull request has a conflict (for example after a hotfix),
   merge `origin/main` into `release/X.Y.Z`. In the version lines of
   `CMakeLists.txt` and in the version golden test, keep `X.Y.Z` with no
   label. Do not merge `origin/develop`: it can bring new features into
   the release.
4. Wait until all required CI jobs are green.
5. Merge with **Create a merge commit**. Do not squash and do not rebase.

### 6. Tag the release

Put an annotated tag on the merge commit on `main`:

```sh
git fetch origin
git switch --detach origin/main
git tag -a vX.Y.Z -m "Gurat X.Y.Z"
git push origin vX.Y.Z
```

Make sure that `git describe` on `origin/main` writes `vX.Y.Z`.

### 7. Make the GitHub release

```sh
gh release create vX.Y.Z --verify-tag --title "Gurat X.Y.Z" \
  --notes-file <the changelog part for X.Y.Z>
```

From M6, attach the release binaries.

### 8. Merge back into `develop`

The merge back brings the release fixes and the tag into `develop`, and
starts the next version.

1. Move the release branch to the tagged commit. This is a fast-forward,
   because the merge commit on `main` has the release branch as its
   parent:

   ```sh
   git switch release/X.Y.Z
   git merge --ff-only vX.Y.Z
   ```

2. Set the next version. Before 1.0 this is the next minor version
   (`0.Y+1.0`):
   1. Set `project(VERSION <next>)` and
      `set(GURAT_VERSION_LABEL "dev")`.
   2. Update `tests/golden/frontend/version/stdout.txt` to
      `gurat <next>-dev`.
   3. Run all tests.
   4. Commit: `chore: start version <next>-dev`.
3. Push the branch. If GitHub deleted the branch after the merge into
   `main`, the push makes it again.
4. Open a pull request from `release/X.Y.Z` into `develop` with the
   title `chore(release): merge X.Y.Z back into develop`.
5. Merge with **Create a merge commit**. A squash loses the link to the
   tag, and then `git describe` on `develop` cannot find the last release.
6. Delete the branch `release/X.Y.Z`.

## Patch release from `main` (hotfix)

Use a hotfix for an urgent bug in a released version. In these steps,
`X.Y.Z` is the new patch version, for example `0.1.1`. A patch release
never breaks (ADR 0001).

1. Make the branch from the last release tag:

   ```sh
   git fetch origin --tags
   git switch -c hotfix/X.Y.Z vX.Y.<Z-1>
   ```

2. Fix the bug. Write the test first, and use a `fix` commit.
3. Measure the times of the benchmarks, as in step 1 of "Release from
   `develop`".
4. Do steps 3 to 7 of "Release from `develop`" with the branch
   `hotfix/X.Y.Z`.
5. Do step 8 with the branch `hotfix/X.Y.Z`, but do not start a new
   version: `develop` already has the next version. If the pull request
   has a conflict, merge `origin/develop` into the hotfix branch. In the
   version lines of `CMakeLists.txt` and in the version golden test, keep
   the version of `develop`.
