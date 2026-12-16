// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_CIMPORT_CIMPORT_H
#define GURAT_CIMPORT_CIMPORT_H

#include "gurat/ir/Type.h"
#include "gurat/target/Target.h"

#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringRef.h"

#include <expected>
#include <string>

namespace gurat {

/// A C function that Gurat code can call.
struct CFunction {
  /// The name in the object file. A C header can give a function a name there
  /// that is different from its name in C.
  std::string Symbol;
  Signature Type;
};

/// A C name that Gurat code cannot use yet.
struct UnsupportedCName {
  /// The kind of the C declaration, for example "macro".
  std::string Kind;
  /// Tells the user why this version cannot import the name.
  std::string Help;
};

/// What Gurat knows about the declarations of a C header.
struct CHeader {
  /// A name can be in both maps. Then it means the function.
  llvm::StringMap<CFunction> Functions;
  llvm::StringMap<UnsupportedCName> UnsupportedNames;
};

/// Tells why Clang cannot read a C header.
struct CHeaderError {
  /// True when there is no header with this name.
  bool IsNotFound = false;
  /// The first error of Clang, with its position in the headers.
  std::string Message;
};

/// Read a C header of a target with the Clang libraries. Header is the name
/// between `<` and `>` in C.
std::expected<CHeader, CHeaderError> readCHeader(llvm::StringRef Header,
                                                 Target BuildTarget);

} // namespace gurat

#endif // GURAT_CIMPORT_CIMPORT_H
