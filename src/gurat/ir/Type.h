// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_IR_TYPE_H
#define GURAT_IR_TYPE_H

#include "llvm/ADT/StringRef.h"

#include <cstdint>
#include <vector>

namespace gurat {

/// The type of a value or of the result of a function.
enum class Type : std::uint8_t {
  /// The result type of a function that gives no result.
  None,
  I32,
  /// A pointer to the characters of a C string, with a zero byte at the end.
  CStr,
  /// A string literal before it has a type from its use. The IR does not have
  /// this type.
  StringLiteral,
};

/// The name of a type in Gurat, for example `i32`. For Type::None it is `none`,
/// which only the IR dump shows. A string literal has no type name.
llvm::StringRef getTypeName(Type T);

/// The types of the parameters and the result of a function.
struct Signature {
  std::vector<Type> Parameters;
  Type ReturnType = Type::None;
  /// True for a C function that takes more arguments after the parameters.
  bool IsVariadic = false;
};

} // namespace gurat

#endif // GURAT_IR_TYPE_H
