#pragma once

#include "session.h"
#include "lines.h"
#include <Qsci/qsciscintilla.h>
#include <functional>
#include <optional>

enum class SearchAction { Next, Previous, Replace, ReplaceAll };
struct Search {
    QString query;
    bool regex = false, matchCase = false;
};

class Editor final : public QsciScintilla {
public:
    explicit Editor(TabState state, const Session &settings, QWidget *parent = nullptr);
    static QString languageFor(const QString &path);
    static QStringList languages();

    TabState tab;
    QByteArray data() const;
    TabState snapshot();
    void restorePosition();
    void reload(FileData file);
    bool keptLocal = false;
    void setLanguage(QString language);
    void setSize(int pixels);
    void setWrap(bool wrap);
    void setSpaces(int width);
    void selectNext();
    bool format(QString language, bool compact, QString &error);
    void formatPython(std::function<void(const QString &)> report);
    bool transformLines(LineOp op, QString &error);
    int search(const Search &options, SearchAction action, QString &error, const QString &replacement = {});
    bool dirty = false;
protected:
    void keyPressEvent(QKeyEvent *event) override;
    void inputMethodEvent(QInputMethodEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
private:
    QByteArray range(int start, int end) const;
    void replaceRange(int start, int end, const QByteArray &result, bool select);
    void loadContent();
    void updateGutter();
    void splitColumn();
    bool surround(const QString &text);
    void toggleCursor(QPoint point);
    std::optional<QPoint> pendingClick;
    int sizePx;
    int digits = 0;
    bool formatting = false;
    int emptyMatch = -1;
    QString emptyPattern;
};
