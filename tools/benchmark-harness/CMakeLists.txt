# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

add_executable(benchmark-harness BenchmarkHarness.cpp)
# The harness builds the C references with the Clang and the LLD of the same
# LLVM as gurat, and with the Cortex-M settings of GuratCortexM.cmake.
list(JOIN GURAT_MPS2_AN386_FLAGS " " _flags)
target_compile_definitions(benchmark-harness PRIVATE
  "GURAT_LLVM_TOOLS_FOLDER=\"${LLVM_TOOLS_BINARY_DIR}\""
  "GURAT_CORTEX_M_LIBS=\"${GURAT_CORTEX_M_LIBS}\""
  "GURAT_MPS2_AN386_TRIPLE=\"${GURAT_MPS2_AN386_TRIPLE}\""
  "GURAT_MPS2_AN386_FLAGS=\"${_flags}\""
  "GURAT_MPS2_AN386_LINKER_SCRIPT=\"${GURAT_MPS2_AN386_LINKER_SCRIPT}\"")
target_link_libraries(benchmark-harness PRIVATE gurat_compile_options)
gurat_use_llvm_support(benchmark-harness)
