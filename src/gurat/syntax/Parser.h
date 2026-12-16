// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef GURAT_SYNTAX_PARSER_H
#define GURAT_SYNTAX_PARSER_H

#include "gurat/diagnostics/Diagnostic.h"
#include "gurat/syntax/Ast.h"

#include "llvm/ADT/StringRef.h"

#include <expected>

namespace gurat {

/// Parse the text of one source file. The parser stops at the first syntax
/// error. The tree points into Text.
std::expected<ast::File, Diagnostic> parse(llvm::StringRef Text);

} // namespace gurat

#endif // GURAT_SYNTAX_PARSER_H
