#pragma once

#include "session.h"
#include <QTimer>
#include <QFutureWatcher>
#include <QWidget>

class CommandPalette;
class Editor;
enum class SearchAction;
class QLabel;
class QTabBar;
class QLineEdit;
class QToolButton;
class Folder;
class QStackedWidget;
class QSplitter;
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
    QTimer autosave, diskTimer;
    bool checkingDisk = false;
    QWidget *diskBar;
    QLabel *diskNotice;
    QToolButton *reloadButton;
    void scanFiles();
    void observe(Editor *editor, const DiskVersion &version);
    void updateDiskBar();
    void reloadCurrent();
    QFutureWatcher<QString> writer;
    Session collect();
    void backgroundSave();
    QString failure;
    QTabBar *tabs;
    QStackedWidget *stack;
    Folder *side;
    QSplitter *body;
    QToolButton *toggleSide, *wrap, *language, *indent;
    QLabel *indicator, *status, *position, *encoding;
    QWidget *header, *findBar, *goBar, *draftHints;
    QLineEdit *lineNumber, *draftName;
    QLabel *prompt;
    QToolButton *applyPrompt;
    QLabel *lineRange;
    QLineEdit *query, *replacement;
    QToolButton *matchCase, *regex, *expand;
    QLabel *feedback;

    Editor *at(int index) const;
    void buildUi();
    CommandPalette *palette;
    void commands(QMenu *menu, QMenu *spaces, QMenu *languages);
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
    void showPrompt(bool naming);
    void buildDraftHints(QAction *openFile, QAction *showPalette);
    void updateDraftHints();
    void goToLine();
    void toggleSearch(bool visible, bool replace = false);
    void search(SearchAction action);
    void zoom(int change);
    void maximize();
};
