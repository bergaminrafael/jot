#pragma once

#include <QWidget>

class QFileSystemModel;
class QListView;
class QLabel;
class QToolButton;

class Folder final : public QWidget {
    Q_OBJECT
public:
    explicit Folder(QWidget *parent = nullptr);
    void follow(const QString &file);
signals:
    void openFile(const QString &path);
private:
    QString directory, activeFile;
    QFileSystemModel *model;
    QListView *view;
    QLabel *empty;
    QToolButton *title, *up;

    void browse(const QString &path);
    void selectActive();
    void updateTitle();
    void updateEmpty();
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
};
