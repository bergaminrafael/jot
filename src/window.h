#pragma once

#include "session.h"
#include <QTimer>
#include <QFutureWatcher>
#include <QWidget>

class Editor;
class QLabel;
class QTabBar;
class QLineEdit;
class QToolButton;
class QListWidget;
class QStackedWidget;
class QMenu;

class Window final : public QWidget {
public:
    explicit Window(const QString &directory);
    ~Window() override;
    bool start(const QStringList &paths = {});
    void open(const QStringList &paths);
    bool checkpoint();
    Editor *current() const;
protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *object, QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    SessionStore store;
    Session settings;
    QTimer autosave;
    QFutureWatcher<QString> writer;
    Session collect();
    void backgroundSave();
    QString failure;
    QTabBar *tabs;
    QStackedWidget *stack;
    QListWidget *list;
    QToolButton *toggleSide, *wrap, *language;
    QLabel *indicator, *status, *position, *encoding;
    QWidget *header, *side, *findBar;
    QLineEdit *query;

    Editor *at(int index) const;
    void buildUi();
    void commands(QMenu *menu);
    void addTab(TabState state);
    void newDraft();
    void closeTab(int index);
    void rename();
    void chooseFiles();
    bool save(bool saveAs);
    void activate(int index);
    void refreshTab(int index);
    void updateStatus();
    void schedule();
    void toggleSearch(bool visible);
    void search(bool previous);
    void zoom(int change);
    void maximize();
};
