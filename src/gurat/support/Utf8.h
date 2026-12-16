// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// UTF-8 text, which is the encoding of all Gurat source files.

#ifndef GURAT_SUPPORT_UTF8_H
#define GURAT_SUPPORT_UTF8_H

#include "llvm/ADT/StringRef.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace gurat {

/// One Unicode character at the start of a text.
struct CodePoint {
  /// The number of bytes in the text.
  std::size_t Length = 1;
  /// No value when the text is not UTF-8. Then the length is 1.
  std::optional<std::uint32_t> Value;
};

/// Read the first character of a text that is not empty.
CodePoint decodeCodePoint(llvm::StringRef Text);

/// Change one line of text so that a terminal shows each character: a tab
/// becomes four spaces, and U+FFFD replaces what is not printable or not UTF-8.
std::string makePrintable(llvm::StringRef Line);

/// The number of terminal columns of a text from makePrintable.
std::size_t countColumns(llvm::StringRef PrintableText);

} // namespace gurat

#endif // GURAT_SUPPORT_UTF8_H
