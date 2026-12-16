// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// The IR: the typed form of a program between the syntax tree and LLVM IR.

#ifndef GURAT_IR_IR_H
#define GURAT_IR_IR_H

#include "gurat/ir/Type.h"

#include "llvm/Support/raw_ostream.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace gurat::ir {

/// The result of an earlier call in the same block.
struct CallResult {
  /// The index in Block::Calls.
  std::size_t Call = 0;
};

/// A constant or the result of a call, with its type.
struct Value {
  Type ValueType = Type::I32;
  /// A number has the type I32. A string has the type CStr, and the program
  /// stores it with a zero byte at the end.
  std::variant<std::int32_t, std::string, CallResult> Content;
};

/// Calls a function.
struct Call {
  /// The index in Module::Functions.
  std::size_t Callee = 0;
  std::vector<Value> Arguments;
};

/// Ends the function and gives its result. A function with the return type
/// None returns no value.
struct Return {
  std::optional<Value> Result;
};

/// A list of instructions that run in order. The last one leaves the block.
struct Block {
  std::vector<Call> Calls;
  Return Terminator;
};

/// A function with its instructions, or a C function that a library has.
struct Function {
  /// For a C function, this is the name in the object file.
  std::string Name;
  Signature Type;
  /// The program starts at this function. Its result is the exit code.
  bool IsMain = false;
  /// The function starts at the first block. A C function has no blocks.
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
