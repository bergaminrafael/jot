#pragma once

#include <QByteArray>
#include <QString>

// Conservative, lossless re-indentation of XML or HTML. Only whitespace between
// markup changes, and only inside elements whose content is made of elements
// (no character data, CDATA or, in HTML, inline children). Tags, attributes,
// quotes, entities, comments, mixed content, pre/textarea/script/style and
// xml:space="preserve" subtrees are copied byte for byte. The line ending and
// the presence of a final newline follow the source. Unsupported or malformed
// input (omitted end tags, unclosed constructs, <div/> in HTML...) is rejected
// with a message in Portuguese, leaving result untouched. Nothing is fetched.
bool formatMarkup(const QByteArray &source, bool html, QByteArray &result, QString &error, int spaces = 0);
