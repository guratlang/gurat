#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Check that a pull request title is a Conventional Commit
# (https://www.conventionalcommits.org/en/v1.0.0/). A pull request into
# develop is squash merged, and its title becomes the commit message.
#
# The script checks the form of the title: a known type, the scope, the '!'
# and the summary. It does not check the case of the summary. The other
# commit rules are in CONTRIBUTING.md.
#
# Usage: sh check-pr-title.sh <title>
# Exit code: 0 = good title, 1 = bad title, 2 = wrong usage.

set -eu

# Character ranges such as [a-z] must not depend on the language settings.
export LC_ALL=C

# The types that a title can start with. The list is the same as the list in
# CONTRIBUTING.md.
types='build chore ci docs feat fix perf refactor revert style test'

if [ $# -ne 1 ]; then
  echo "usage: sh check-pr-title.sh <title>" >&2
  exit 2
fi
title=$1

# fail <problem> <help>
# printf and not echo: the dash echo reads a backslash in the title as an
# escape.
fail() {
  printf 'error: %s\n' "$1" >&2
  printf 'help: %s\n' "$2" >&2
  exit 1
}

case $title in
  *': '*) ;;
  *) fail "the title has no ': ' after the type" \
       "write '<type>: <summary>', for example 'docs: add the glossary'" ;;
esac

# The header is the text before the first ': '. It has the type, an optional
# scope in parentheses and an optional '!' for a breaking change.
header=${title%%': '*}
type=${header%%[(!]*}

known=0
for t in $types; do
  if [ "$type" = "$t" ]; then
    known=1
  fi
done
if [ "$known" -eq 0 ]; then
  fail "unknown type '$type'" \
    "use one of these types: $(echo "$types" | sed 's/ /, /g')"
fi

# The text after the type is empty, '(<scope>)', '!' or '(<scope>)!'.
rest=${header#"$type"}
scope=${rest%'!'}
case $scope in
  '') ;;
  '('*')')
    case $scope in
      '()' | '('*[!a-z0-9-]*')') fail "the scope '$scope' is not correct" \
        "write the scope in parentheses with lowercase letters, digits and '-', for example 'feat(golden-runner): add --bless'" ;;
    esac ;;
  *) fail "the text '$rest' after the type is not correct" \
       "write '<type>(<scope>)!: <summary>' for a breaking change, for example 'feat(cli)!: change the exit codes'" ;;
esac

summary=${title#*': '}
case $summary in
  '' | [[:space:]]*) fail "the summary after ': ' is empty or starts with a space" \
    "write one space after ':', then the summary, for example 'docs: add the glossary'" ;;
esac

case $summary in
  *.) fail "the summary ends with a full stop" \
    "remove the '.' at the end, for example 'docs: add the glossary'" ;;
esac
