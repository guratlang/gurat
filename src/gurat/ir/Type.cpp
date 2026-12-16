// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/ir/Type.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/ErrorHandling.h"

using namespace gurat;

llvm::StringRef gurat::getTypeName(Type T) {
  switch (T) {
  case Type::None:
    return "none";
  case Type::I32:
    return "i32";
  case Type::CStr:
    return "cstr";
  case Type::StringLiteral:
    break;
  }
  llvm_unreachable("a string literal has no type name");
}
