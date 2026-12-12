#pragma once

#include <QByteArray>
#include <QVector>
#include <QString>

class Editor;
class QWidget;

struct Side {
    QByteArray text;
    QVector<int> numbers; // 1-based source lines, zero for alignment gaps
};
struct Comparison {
    Side left, right;
    QVector<int> changes, changedRows;
    QString error;
};

Comparison compareText(const QByteArray &left, const QByteArray &right);
void showComparison(QWidget *parent, const Editor &left, const Editor &right, int fontSize);
