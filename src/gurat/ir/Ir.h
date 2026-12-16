// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// The IR: the typed form of a program between the syntax tree and LLVM IR.

#ifndef GURAT_IR_IR_H
#define GURAT_IR_IR_H

#include "gurat/ir/Type.h"

#include "llvm/Support/raw_ostream.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace gurat::ir {

/// A constant value with its type.
struct Constant {
  Type ValueType = Type::I32;
  std::int32_t Value = 0;
};

/// Ends the function and gives its result. A function with the return type
/// None returns no value.
struct Return {
  std::optional<Constant> Value;
};

/// A list of instructions that run in order. The last one leaves the block,
/// and a return is the only instruction until the language has calls.
struct Block {
  Return Terminator;
};

/// A function with its instructions.
struct Function {
  std::string Name;
  Type ReturnType = Type::None;
  /// The program starts at this function. Its result is the exit code.
  bool IsEntry = false;
  /// The function starts at the first block.
  std::vector<Block> Blocks;
};

/// A full program.
struct Module {
  std::vector<Function> Functions;
};

/// Write the IR as text, for work on the compiler.
void dump(llvm::raw_ostream &OS, const Module &Program);

} // namespace gurat::ir

#endif // GURAT_IR_IR_H
