// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// The list of all error codes of the compiler. A code is a public interface:
// it never changes its meaning, and a new error never gets the code of an old
// error. A new error gets the next free number at the end of the list.

#ifndef GURAT_DIAGNOSTICS_ERRORCODES_H
#define GURAT_DIAGNOSTICS_ERRORCODES_H

#include "llvm/ADT/StringRef.h"

namespace gurat {

/// A kind of error that has a stable code.
struct ErrorCode {
  /// `E` and four digits.
  llvm::StringLiteral Code;
  /// Names the kind of error, for example "unknown name".
  llvm::StringLiteral Title;
  /// Tells the user the usual reasons for the error and how to correct it.
  llvm::StringLiteral Explanation;
};

namespace error_codes {

/// For a name in an expression that has no declaration. An unknown type after
/// `->` has a different error.
inline constexpr ErrorCode UnknownName = {
    .Code = "E0001",
    .Title = "unknown name",
    .Explanation =
        "The program uses a name that no function, variable or type has.\n"
        "\n"
        "The usual reasons are:\n"
        "\n"
        "- The name has a typing mistake. The help line gives the nearest "
        "name, if there is one.\n"
        "- The declaration is missing. Add it to the file.\n"
        "- The name comes from a C header that the file does not import. Add "
        "the import, for example `import c \"stdio.h\"` for `puts`.\n",
};

} // namespace error_codes

} // namespace gurat

#endif // GURAT_DIAGNOSTICS_ERRORCODES_H
