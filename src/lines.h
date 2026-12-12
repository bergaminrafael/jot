#pragma once

#include <QByteArray>

enum class LineOp { Sort, SortDescending, Unique, RemoveBlank, TrimEnd, Reverse };

// Transforms whole lines of UTF-8 text. Lines end in LF or CRLF; the first
// ending found is used for the whole result, and a final one is kept when
// present. Sorting follows code point order (case-sensitive, not locale-aware)
// and Unique keeps the first copy of byte-identical lines. Only ASCII
// whitespace counts for RemoveBlank and TrimEnd.
QByteArray transformTextLines(const QByteArray &source, LineOp op);
