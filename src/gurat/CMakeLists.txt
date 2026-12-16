# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

if(GURAT_VERSION_LABEL)
  set(GURAT_VERSION_STRING "${PROJECT_VERSION}-${GURAT_VERSION_LABEL}")
else()
  set(GURAT_VERSION_STRING "${PROJECT_VERSION}")
endif()
configure_file(Version.h.in
  "${CMAKE_CURRENT_BINARY_DIR}/include/gurat/Version.h" @ONLY)

add_executable(gurat
  Main.cpp
  cimport/CImport.cpp
  codegen/CodeGen.cpp
  diagnostics/Diagnostic.cpp
  driver/CommandLine.cpp
  driver/Driver.cpp
  driver/StopSignals.cpp
  ir/Ir.cpp
  ir/Lowering.cpp
  ir/Type.cpp
  link/Link.cpp
  sema/Sema.cpp
  support/EditDistance.cpp
  support/Utf8.cpp
  syntax/Ast.cpp
  syntax/Lexer.cpp
  syntax/Parser.cpp
  target/Target.cpp)
target_include_directories(gurat PRIVATE
  "${PROJECT_SOURCE_DIR}/src"
  "${CMAKE_CURRENT_BINARY_DIR}/include")
# The Clang driver library finds the Clang files (for example the compiler-rt
# libraries) from the path of the clang program of the same LLVM install.
target_compile_definitions(gurat PRIVATE
  "GURAT_CLANG_PATH=\"${LLVM_TOOLS_BINARY_DIR}/clang\""
  "GURAT_CORTEX_M_LIBS=\"${GURAT_CORTEX_M_LIBS}\""
  "GURAT_MPS2_AN386_LINKER_SCRIPT=\"${GURAT_MPS2_AN386_LINKER_SCRIPT}\"")
target_link_libraries(gurat PRIVATE gurat_compile_options)
gurat_use_llvm_compiler(gurat)
