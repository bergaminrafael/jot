#include "lines.h"

#include <QByteArrayView>
#include <QList>
#include <QSet>
#include <algorithm>

namespace {
bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f';
}

QByteArrayView trimmedEnd(QByteArrayView line) {
    auto size = line.size();
    while (size > 0 && isSpace(line[size - 1])) --size;
    return line.first(size);
}
}

QByteArray transformTextLines(const QByteArray &source, LineOp op) {
    if (source.isEmpty()) return {};
    const auto firstLf = source.indexOf('\n');
    const QByteArrayView eol = firstLf > 0 && source[firstLf - 1] == '\r' ? "\r\n" : "\n";

    // Views into source: no per-line allocation.
    const QByteArrayView text(source);
    QList<QByteArrayView> rows;
    rows.reserve(source.count('\n') + 1);
    qsizetype start = 0;
    while (start < text.size()) {
        const auto lf = source.indexOf('\n', start);
        if (lf < 0) {
            rows.append(text.sliced(start));
            break;
        }
        const auto end = lf > start && text[lf - 1] == '\r' ? lf - 1 : lf;
        rows.append(text.sliced(start, end - start));
        start = lf + 1;
    }

    switch (op) {
    case LineOp::Sort:
        std::sort(rows.begin(), rows.end(), [](auto a, auto b) { return a < b; });
        break;
    case LineOp::SortDescending:
        std::sort(rows.begin(), rows.end(), [](auto a, auto b) { return b < a; });
        break;
    case LineOp::Unique: {
        QSet<QByteArrayView> seen;
        rows.removeIf([&](QByteArrayView row) {
            const auto before = seen.size();
            seen.insert(row);
            return seen.size() == before;
        });
        break;
    }
    case LineOp::RemoveBlank:
        rows.removeIf([](QByteArrayView row) { return trimmedEnd(row).isEmpty(); });
        break;
    case LineOp::TrimEnd:
        for (auto &row : rows) row = trimmedEnd(row);
        break;
    case LineOp::Reverse:
        std::reverse(rows.begin(), rows.end());
        break;
    }
    if (rows.isEmpty()) return {};

    QByteArray result;
    result.reserve(source.size() + (eol.size() - 1) * rows.size());
    for (qsizetype i = 0; i < rows.size(); ++i) {
        if (i > 0) result.append(eol);
        result.append(rows[i]);
    }
    if (source.endsWith('\n')) result.append(eol);
    return result;
}
