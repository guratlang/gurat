// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/support/Utf8.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Support/ConvertUTF.h"
#include "llvm/Support/Unicode.h"

#include <cassert>
#include <cstddef>
#include <string>

using namespace gurat;

CodePoint gurat::decodeCodePoint(llvm::StringRef Text) {
  assert(!Text.empty() && "there is no first character");
  const llvm::UTF8 *Begin = Text.bytes_begin();
  const llvm::UTF8 *Next = Begin;
  llvm::UTF32 Value = 0;
  if (llvm::convertUTF8Sequence(&Next, Text.bytes_end(), &Value,
                                llvm::strictConversion) != llvm::conversionOK)
    return {};
  return {.Length = static_cast<std::size_t>(Next - Begin), .Value = Value};
}

std::string gurat::makePrintable(llvm::StringRef Line) {
  std::string Result;
  while (!Line.empty()) {
    CodePoint First = decodeCodePoint(Line);
    llvm::StringRef Character = Line.take_front(First.Length);
    if (Character == "\t")
      Result += "    ";
    else if (llvm::sys::unicode::columnWidthUTF8(Character) < 0)
      Result += "\xEF\xBF\xBD";
    else
      Result += Character;
    Line = Line.drop_front(First.Length);
  }
  return Result;
}

std::size_t gurat::countColumns(llvm::StringRef PrintableText) {
  int Columns = llvm::sys::unicode::columnWidthUTF8(PrintableText);
  assert(Columns >= 0 && "the text is not from makePrintable");
  return static_cast<std::size_t>(Columns);
}
