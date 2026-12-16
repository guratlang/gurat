# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

cmake_minimum_required(VERSION 3.28)

# The toolchain version is set here and only here. A release changes
# VERSION and GURAT_VERSION_LABEL. An empty label means a release build.
# C is enabled because the LLVM CMake package runs C checks.
project(Gurat
  VERSION 0.1.0
  DESCRIPTION "The Gurat programming language"
  LANGUAGES C CXX)
set(GURAT_VERSION_LABEL "dev")

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Gurat does not use C++ modules. Without this line, new CMake versions build
# the standard library module, and the strict warnings fail in its sources.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(GuratLLVM)
include(GuratCompileOptions)

# The install folder of scripts/build-cortex-m-libs.sh. gurat links Cortex-M
# programs with the libraries in this folder, so do not move it. When it is
# set, the tests also run programs on the QEMU board mps2-an386.
set(GURAT_CORTEX_M_LIBS "" CACHE PATH
  "Folder with the Cortex-M target libraries (empty: no Cortex-M programs)")
if(GURAT_CORTEX_M_LIBS)
  include(GuratCortexM)
endif()

add_subdirectory(src)
add_subdirectory(tools)

enable_testing()
add_subdirectory(tests)
