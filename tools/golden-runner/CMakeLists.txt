# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

add_executable(golden-runner GoldenRunner.cpp)
target_link_libraries(golden-runner PRIVATE gurat_compile_options)
gurat_use_llvm_support(golden-runner)
