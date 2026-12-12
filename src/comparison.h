#pragma once

#include <QByteArray>
#include <QVector>
#include <QString>

class Editor;
class QWidget;

struct Highlight {
    int start, length; // UTF-8 byte offsets in the aligned text
};

struct Side {
    QByteArray text;
    QVector<Highlight> highlights;
    QVector<int> numbers; // 1-based source lines, zero for alignment gaps
};
struct Comparison {
    Side left, right;
    QVector<int> changes, fullRows;
    QString error;
};

Comparison compareText(const QByteArray &left, const QByteArray &right);
void showComparison(QWidget *parent, const Editor &left, const Editor &right, int fontSize);
