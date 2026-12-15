#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Build the target libraries for the QEMU board mps2-an386 (Cortex-M4 with
# FPU, thumbv7em-none-eabihf): picolibc with its semihosting library, and the
# compiler-rt builtins library. The Linux packages do not give a set that
# Clang 23 can use for this target, so this script builds both from pinned
# source releases. It stops when a download does not have the expected
# SHA-256 sum.
#
# Usage: sh scripts/build-cortex-m-libs.sh <install-folder>
#
# The script finds Clang 23 and the LLVM tools through llvm-config-23 or
# llvm-config. Set LLVM_BIN to use an other folder. It also needs meson,
# ninja, cmake, curl, tar and xz.
#
# The install folder gets include/ (picolibc headers) and lib/ (crt0 files,
# libc.a, libsemihost.a, picolibc.ld and libclang_rt.builtins.a).

set -eu

PICOLIBC_VERSION=1.8.12
PICOLIBC_SHA256=64e8c412e1c40fa6eb1a72d2b5cdbcbfe6ceca4cbea454edbad54557ffc747fa
# The builtins come from this LLVM release. Any Clang 23.x can build them,
# because the builtins ABI does not change in one major release.
LLVM_VERSION=23.1.8
LLVM_SHA256=3c29e3e3f31b01df916fabbbf3590bb1901e6e88f96daa1891f9722a33916433

TRIPLE=thumbv7em-none-eabihf
TARGET_FLAGS="-mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard"

if [ $# -ne 1 ]; then
  echo "usage: sh scripts/build-cortex-m-libs.sh <install-folder>" >&2
  exit 2
fi

if [ -z "${LLVM_BIN:-}" ]; then
  LLVM_BIN=$(llvm-config-23 --bindir 2>/dev/null || llvm-config --bindir)
fi
clang_version=$("$LLVM_BIN/clang" -dumpversion)
case $clang_version in
  23.*) ;;
  *)
    echo "error: $LLVM_BIN/clang is version $clang_version, but Clang 23 is necessary" >&2
    exit 2
    ;;
esac

# The script removes the libraries of an earlier run, so that a failed run
# cannot leave new and old libraries together. It removes them only in a
# folder that has its mark file, so it cannot remove files of other programs.
mark=.cortex-m-libs
if [ -d "$1" ] && [ -n "$(ls -A "$1")" ] && [ ! -f "$1/$mark" ]; then
  echo "error: $1 is not empty, and this script did not make it" >&2
  exit 2
fi
mkdir -p "$1"
prefix=$(cd "$1" && pwd)
rm -rf "$prefix/include" "$prefix/lib" "$prefix/.work"
touch "$prefix/$mark"

work=$prefix/.work
mkdir -p "$work"
# The work folder stays after a failure, so that the build logs are there.

# Download a file and stop when its SHA-256 sum is not the expected sum.
fetch() {
  url=$1
  sum=$2
  file=$work/$(basename "$url")
  curl -fsSL "$url" -o "$file"
  if ! echo "$sum  $file" | sha256sum -c --quiet -; then
    echo "error: $url does not have the expected SHA-256 sum" >&2
    exit 1
  fi
}

fetch "https://github.com/picolibc/picolibc/releases/download/$PICOLIBC_VERSION/picolibc-$PICOLIBC_VERSION.tar.xz" \
  "$PICOLIBC_SHA256"
fetch "https://github.com/llvm/llvm-project/releases/download/llvmorg-$LLVM_VERSION/llvm-project-$LLVM_VERSION.src.tar.xz" \
  "$LLVM_SHA256"

tar -xf "$work/picolibc-$PICOLIBC_VERSION.tar.xz" -C "$work"
# The builtins need only compiler-rt and the shared CMake modules.
llvm_src=llvm-project-$LLVM_VERSION.src
tar -xf "$work/$llvm_src.tar.xz" -C "$work" "$llvm_src/compiler-rt" "$llvm_src/cmake"

# picolibc. The cross file gives meson the compiler, the tools and the
# target. The meson checks link small programs with LLD, because the system
# linker cannot link Arm code. The libraries are not linked here, so meson
# does not check that the compiler can link a complete program.
flags=""
for flag in $TARGET_FLAGS; do
  flags="$flags, '$flag'"
done
cat >"$work/cross.txt" <<EOF
[binaries]
c = ['$LLVM_BIN/clang', '--target=$TRIPLE'$flags, '-nostdlib']
ar = '$LLVM_BIN/llvm-ar'
nm = '$LLVM_BIN/llvm-nm'
strip = '$LLVM_BIN/llvm-strip'

[host_machine]
system = 'none'
cpu_family = 'arm'
cpu = 'arm'
endian = 'little'

[properties]
c_link_args = ['-fuse-ld=lld']
skip_sanity_check = true
EOF

meson setup "$work/picolibc-build" "$work/picolibc-$PICOLIBC_VERSION" \
  --cross-file "$work/cross.txt" \
  --prefix "$prefix" --libdir lib --includedir include \
  -Dmultilib=false -Dsemihost=true -Dpicocrt=true -Dtests=false \
  -Dspecsdir=none
meson install -C "$work/picolibc-build"

# compiler-rt builtins, as in the LLVM guide "How to cross compile the
# compiler-rt builtins for Arm", without the tests.
cmake -G Ninja -S "$work/$llvm_src/compiler-rt" -B "$work/builtins-build" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$LLVM_BIN/clang" \
  -DCMAKE_C_COMPILER_TARGET=$TRIPLE \
  -DCMAKE_C_FLAGS="$TARGET_FLAGS" \
  -DCMAKE_ASM_COMPILER="$LLVM_BIN/clang" \
  -DCMAKE_ASM_COMPILER_TARGET=$TRIPLE \
  -DCMAKE_ASM_FLAGS="$TARGET_FLAGS" \
  -DCMAKE_AR="$LLVM_BIN/llvm-ar" \
  -DCMAKE_NM="$LLVM_BIN/llvm-nm" \
  -DCMAKE_RANLIB="$LLVM_BIN/llvm-ranlib" \
  -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
  -DCOMPILER_RT_BAREMETAL_BUILD=ON \
  -DCOMPILER_RT_OS_DIR=baremetal \
  -DCOMPILER_RT_DEFAULT_TARGET_ONLY=ON \
  -DCOMPILER_RT_BUILD_BUILTINS=ON \
  -DCOMPILER_RT_BUILD_CRT=OFF \
  -DCOMPILER_RT_BUILD_CTX_PROFILE=OFF \
  -DCOMPILER_RT_BUILD_LIBFUZZER=OFF \
  -DCOMPILER_RT_BUILD_MEMPROF=OFF \
  -DCOMPILER_RT_BUILD_ORC=OFF \
  -DCOMPILER_RT_BUILD_PROFILE=OFF \
  -DCOMPILER_RT_BUILD_SANITIZERS=OFF \
  -DCOMPILER_RT_BUILD_XRAY=OFF \
  -DCOMPILER_RT_INCLUDE_TESTS=OFF
cmake --build "$work/builtins-build"
builtins=$(find "$work/builtins-build" -name 'libclang_rt.builtins*.a' | head -n 1)
if [ -z "$builtins" ]; then
  echo "error: the compiler-rt build did not make the builtins library" >&2
  exit 1
fi
cp "$builtins" "$prefix/lib/libclang_rt.builtins.a"

rm -rf "$work"

echo "Cortex-M libraries are in $prefix"
