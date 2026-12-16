# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Find the LLVM, Clang and LLD CMake packages. Gurat accepts only LLVM 23.x,
# because the compiler uses the C++ API of LLVM, and that API changes in each
# major version.

set(GURAT_LLVM_MAJOR 23)

set(_gurat_llvm_install_help
  "Install the LLVM ${GURAT_LLVM_MAJOR} development packages:\n"
  "  Arch Linux:   sudo pacman -S llvm clang lld\n"
  "  Ubuntu 24.04: sudo sh scripts/install-llvm-ubuntu.sh "
  "(installs llvm-${GURAT_LLVM_MAJOR}-dev, libclang-${GURAT_LLVM_MAJOR}-dev "
  "and liblld-${GURAT_LLVM_MAJOR}-dev from https://apt.llvm.org)\n"
  "If LLVM ${GURAT_LLVM_MAJOR} is in a different folder, set "
  "-DCMAKE_PREFIX_PATH=/usr/lib/llvm-${GURAT_LLVM_MAJOR} (Ubuntu) or "
  "-DLLVM_DIR=<folder with LLVMConfig.cmake>.")

# Do not give a version to find_package. With a version, CMake skips a wrong
# version without a message, and the user does not see which LLVM it found.
find_package(LLVM CONFIG)
if(NOT LLVM_FOUND)
  message(FATAL_ERROR
    "LLVM ${GURAT_LLVM_MAJOR}.x was not found.\n" ${_gurat_llvm_install_help})
endif()
if(NOT LLVM_VERSION_MAJOR EQUAL GURAT_LLVM_MAJOR)
  message(FATAL_ERROR
    "Gurat needs LLVM ${GURAT_LLVM_MAJOR}.x, but CMake found LLVM "
    "${LLVM_PACKAGE_VERSION} in ${LLVM_DIR}.\n" ${_gurat_llvm_install_help})
endif()

# Gurat always makes Cortex-M programs too, so a user can select the target.
if(NOT "ARM" IN_LIST LLVM_TARGETS_TO_BUILD)
  message(FATAL_ERROR
    "The LLVM in ${LLVM_DIR} cannot make code for Arm.\n"
    ${_gurat_llvm_install_help})
endif()

# Clang and LLD must come from the same LLVM install, so look next to it
# first.
find_package(Clang CONFIG
  HINTS "${LLVM_DIR}/../clang" "${LLVM_LIBRARY_DIR}/cmake/clang")
if(NOT Clang_FOUND)
  message(FATAL_ERROR
    "The Clang ${GURAT_LLVM_MAJOR} CMake package was not found.\n"
    ${_gurat_llvm_install_help})
endif()
find_package(LLD CONFIG
  HINTS "${LLVM_DIR}/../lld" "${LLVM_LIBRARY_DIR}/cmake/lld")
if(NOT LLD_FOUND)
  message(FATAL_ERROR
    "The LLD ${GURAT_LLVM_MAJOR} CMake package was not found.\n"
    ${_gurat_llvm_install_help})
endif()

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION} in ${LLVM_DIR}")
message(STATUS "Found Clang in ${Clang_DIR}")
message(STATUS "Found LLD in ${LLD_DIR}")

# Some installs give only the shared libLLVM, and some give the component
# libraries too. Use the shared library when LLVM itself links to it.
if(LLVM_LINK_LLVM_DYLIB)
  set(GURAT_LLVM_SUPPORT_LIBS LLVM)
  set(GURAT_LLVM_COMPILER_LIBS LLVM)
else()
  llvm_map_components_to_libnames(GURAT_LLVM_SUPPORT_LIBS support)
  # ARM is the name of a target, and LLVM finds it only in upper case.
  llvm_map_components_to_libnames(GURAT_LLVM_COMPILER_LIBS
    analysis ARM core mc native passes support target targetparser)
endif()
# Clang has the same choice.
if(CLANG_LINK_CLANG_DYLIB)
  set(GURAT_CLANG_LIBS clang-cpp)
else()
  set(GURAT_CLANG_LIBS clangFrontend clangDriver clangBasic)
endif()

# Give a target the LLVM headers and the LLVM Support library. The headers
# are SYSTEM headers, so that the strict Gurat warnings do not apply to them.
function(gurat_use_llvm_support target)
  target_include_directories(${target} SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
  separate_arguments(_defs NATIVE_COMMAND "${LLVM_DEFINITIONS}")
  target_compile_definitions(${target} PRIVATE ${_defs})
  target_link_libraries(${target} PRIVATE ${GURAT_LLVM_SUPPORT_LIBS})
endfunction()

# Give a target all LLVM, Clang and LLD libraries that the compiler uses.
function(gurat_use_llvm_compiler target)
  gurat_use_llvm_support(${target})
  target_include_directories(${target} SYSTEM PRIVATE
    ${CLANG_INCLUDE_DIRS} ${LLD_INCLUDE_DIRS})
  target_link_libraries(${target} PRIVATE
    lldELF lldCommon ${GURAT_CLANG_LIBS} ${GURAT_LLVM_COMPILER_LIBS})
endfunction()
