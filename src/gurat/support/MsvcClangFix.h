// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// MSVC 14.52 and later cannot compile clang/Basic/Diagnostic.h as C++23: a
// function there returns a std::unique_ptr<DiagnosticConsumer> before the
// definition of DiagnosticConsumer, and MSVC needs the destructor immediately.
// With this deleter, only MsvcClangFix.cpp needs the destructor.
//
// CMake adds this file to the start of each source file of gurat when the
// compiler is MSVC.

#ifndef GURAT_SUPPORT_MSVCCLANGFIX_H
#define GURAT_SUPPORT_MSVCCLANGFIX_H

#include <memory>

namespace clang {
class DiagnosticConsumer;
} // namespace clang

template <> struct std::default_delete<clang::DiagnosticConsumer> {
  void operator()(clang::DiagnosticConsumer *Consumer) const noexcept;
};

#endif // GURAT_SUPPORT_MSVCCLANGFIX_H
