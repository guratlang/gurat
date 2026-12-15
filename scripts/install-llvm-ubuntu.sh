#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Install the LLVM, Clang and LLD 23 development packages from apt.llvm.org on
# Ubuntu 24.04, with the sanitizer libraries for Clang, clang-format and
# clang-tidy. CI uses this script.
# Run it with sudo or as root.

set -eu

LLVM_MAJOR=23
CODENAME=noble
KEYRING=/usr/share/keyrings/apt.llvm.org.gpg
# The fingerprint of the apt.llvm.org signing key. The script stops when the
# downloaded key is a different key.
KEY_FINGERPRINT=6084F3CF814B57C1CF12EFD515CF4D18AF4F7421

apt-get update
apt-get install -y --no-install-recommends ca-certificates curl gnupg

key_file=$(mktemp)
trap 'rm -f "$key_file"' EXIT
curl -fsSL https://apt.llvm.org/llvm-snapshot.gpg.key -o "$key_file"
if ! gpg --show-keys --with-colons "$key_file" |
  grep -q "^fpr:::::::::${KEY_FINGERPRINT}:$"; then
  echo "error: the apt.llvm.org key does not have the expected fingerprint" >&2
  exit 1
fi
gpg --dearmor --yes -o "$KEYRING" "$key_file"

echo "deb [signed-by=$KEYRING] https://apt.llvm.org/$CODENAME/ llvm-toolchain-$CODENAME-$LLVM_MAJOR main" \
  >/etc/apt/sources.list.d/llvm-$LLVM_MAJOR.list
apt-get update
apt-get install -y --no-install-recommends \
  "clang-$LLVM_MAJOR" \
  "clang-format-$LLVM_MAJOR" \
  "clang-tidy-$LLVM_MAJOR" \
  "lld-$LLVM_MAJOR" \
  "libclang-rt-$LLVM_MAJOR-dev" \
  "llvm-$LLVM_MAJOR-dev" \
  "libclang-$LLVM_MAJOR-dev" \
  "liblld-$LLVM_MAJOR-dev"
