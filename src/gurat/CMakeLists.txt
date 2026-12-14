# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

if(GURAT_VERSION_LABEL)
  set(GURAT_VERSION_STRING "${PROJECT_VERSION}-${GURAT_VERSION_LABEL}")
else()
  set(GURAT_VERSION_STRING "${PROJECT_VERSION}")
endif()
configure_file(Version.h.in
  "${CMAKE_CURRENT_BINARY_DIR}/include/gurat/Version.h" @ONLY)

add_executable(gurat Main.cpp)
target_include_directories(gurat PRIVATE
  "${CMAKE_CURRENT_BINARY_DIR}/include")
target_link_libraries(gurat PRIVATE gurat_compile_options)
gurat_use_llvm_support(gurat)
