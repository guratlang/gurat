// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_IR_TYPE_H
#define GURAT_IR_TYPE_H

#include <cstdint>

namespace gurat {

/// The type of a value or of the result of a function.
enum class Type : std::uint8_t {
  /// The result type of a function that gives no result.
  None,
  I32,
};

} // namespace gurat

#endif // GURAT_IR_TYPE_H
