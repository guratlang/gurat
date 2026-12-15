# Security policy

## Report a security problem

Do not report a security problem in a public issue, a pull request or a
discussion.

Use GitHub private vulnerability reporting:

1. Go to the [Security tab](https://github.com/guratlang/gurat/security) of
   the repository.
2. Click **Report a vulnerability**.
3. Fill in the form.

Only you and the maintainers can see the report.

Write in the report:

- The Gurat version (`gurat --version`) or the commit.
- The steps or the input that show the problem.
- What can happen when somebody uses the problem.

## What happens next

1. The maintainers tell you that they have the report.
2. The maintainers check the problem and tell you the result.
3. When the problem is real, the maintainers make a fix in a private fork and
   then publish a security advisory with the fix. The advisory names you,
   if you agree.

Do not tell other people about the problem before the advisory is public.

## Supported versions

Gurat has no release yet. Only the latest commit on `develop` gets security
fixes. After the first release, only the latest release gets security fixes.

## What is a security problem

These are security problems:

- The compiler removes a check that the language promises, so that a Gurat
  program in a checked build mode can read or write memory that it must not.
- A problem in the CI workflows or the release files that lets somebody
  change the code or the programs that users get.
- A secret, for example a token, in the repository.

These are normal bugs. Report them in a public issue:

- The compiler crashes or stops on bad input.
- A program built in `release-fast` mode goes wrong after an integer
  overflow or an out-of-bounds access, because that mode turns the checks
  off.

Compile-time code can read files, start programs and use the network, as
the language design says. Build only code that you trust.
