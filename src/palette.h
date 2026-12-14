#pragma once

#include <QAction>
#include <QPointer>
#include <QWidget>

class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;

struct PaletteCommand {
    QPointer<QAction> action;
    QString icon, keywords, prefix;
};

class CommandPalette final : public QWidget {
public:
    explicit CommandPalette(QWidget *parent);
    void open(QList<PaletteCommand> commands, QWidget *editor);
    void dismiss();

private:
    QFrame *panel;
    QLineEdit *input;
    QListWidget *results;
    QLabel *empty, *count;
    QPointer<QWidget> previous, target;
    QList<PaletteCommand> commands;
    void filter();
    void placePanel();
    void execute();
    bool eventFilter(QObject *object, QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
};
