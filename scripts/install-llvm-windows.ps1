# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Download the LLVM, Clang and LLD 23 development files for Windows x86-64 and
# MSVC, and unpack them into a new folder. Add the static zlib and zstd, which
# LLVM uses but which are not in its archive. CI uses this script. Then set
# CMAKE_PREFIX_PATH to the folder. The programs vcpkg and zstd must be in PATH.
#
# Usage: scripts/install-llvm-windows.ps1 -Folder <folder>

param([Parameter(Mandatory)][string]$Folder)

$ErrorActionPreference = 'Stop'

# The LLVM project does not make this archive for each release.
$Version = '23.1.7'
# The script stops when the downloaded archive is a different archive.
$Sha256 = '525654af41500b4ead89a02f1657d23fc1351ffb3950a936155fd19bf77c5322'

$Name = "clang+llvm-$Version-x86_64-pc-windows-msvc.tar.zst"
$Url = "https://github.com/llvm/llvm-project/releases/download/llvmorg-$Version/$Name"
$Archive = Join-Path ([IO.Path]::GetTempPath()) $Name
$Tar = $Archive -replace '\.zst$', ''

if (Test-Path $Folder) {
  throw "'$Folder' exists already"
}
foreach ($Program in 'vcpkg', 'zstd') {
  if (-not (Get-Command $Program -ErrorAction SilentlyContinue)) {
    throw "cannot find $Program in PATH"
  }
}
curl.exe --fail --silent --show-error --location --retry 3 --output $Archive $Url
if ($LASTEXITCODE -ne 0) { throw "cannot download $Url" }
try {
  if ((Get-FileHash -Algorithm SHA256 $Archive).Hash -ne $Sha256) {
    throw "$Name does not have the expected SHA-256 hash"
  }
  New-Item -ItemType Directory $Folder | Out-Null
  # The tar of Windows can read zstd archives, but not with a window of this
  # size.
  zstd --decompress --quiet --long=31 $Archive -o $Tar
  if ($LASTEXITCODE -ne 0) { throw "cannot decompress $Name" }
  & "$env:SystemRoot\System32\tar.exe" -xf $Tar -C $Folder --strip-components 1
  if ($LASTEXITCODE -ne 0) { throw "cannot unpack $Name" }

  vcpkg install "--x-install-root=$Folder/vcpkg" `
    zlib:x64-windows-static zstd:x64-windows-static
  if ($LASTEXITCODE -ne 0) { throw 'cannot install zlib and zstd' }
  # CMake and LLVM look for these file names.
  $Libraries = "$Folder/vcpkg/x64-windows-static"
  Copy-Item "$Libraries/lib/libzs.lib" "$Folder/lib/zlib.lib"
  Copy-Item "$Libraries/lib/zstd.lib" "$Folder/lib/zstd_static.lib"
  Copy-Item "$Libraries/include/*.h" "$Folder/include"
} catch {
  # An incomplete folder must not stop the next run of this script.
  Remove-Item -Recurse -Force $Folder -ErrorAction SilentlyContinue
  throw
} finally {
  Remove-Item $Archive, $Tar -ErrorAction SilentlyContinue
}
