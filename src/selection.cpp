#include "editor.h"

#include <QApplication>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <algorithm>

namespace {
// Scintilla positions are UTF-8 byte offsets. Keep the direction and the
// primary selection even when the user added cursors out of document order.
struct Range {
    int anchor, caret;
    bool primary;
    int start() const { return std::min(anchor, caret); }
    int end() const { return std::max(anchor, caret); }
};

QVector<Range> selections(const Editor &editor) {
    const int count = editor.SendScintilla(Editor::SCI_GETSELECTIONS);
    const int main = editor.SendScintilla(Editor::SCI_GETMAINSELECTION);
    QVector<Range> ranges;
    ranges.reserve(count);
    for (int i = 0; i < count; ++i) {
        const int anchor = editor.SendScintilla(Editor::SCI_GETSELECTIONNANCHOR, i);
        const int caret = editor.SendScintilla(Editor::SCI_GETSELECTIONNCARET, i);
        ranges.append({anchor, caret, i == main});
    }
    std::sort(ranges.begin(), ranges.end(), [](Range a, Range b) {
        return std::pair(a.start(), a.end()) < std::pair(b.start(), b.end());
    });
    return ranges;
}

void restore(Editor &editor, const QVector<Range> &ranges) {
    int main = 0;
    for (int i = 0; i < ranges.size(); ++i) {
        const auto &range = ranges[i];
        if (i == 0) editor.SendScintilla(Editor::SCI_SETSEL, range.anchor, range.caret);
        else editor.SendScintilla(Editor::SCI_ADDSELECTION, range.caret, range.anchor);
        if (range.primary) main = i;
    }
    editor.SendScintilla(Editor::SCI_SETMAINSELECTION, main);
    editor.SendScintilla(Editor::SCI_SCROLLCARET);
}
}

void Editor::splitColumn() {
    const int mode = SendScintilla(SCI_GETSELECTIONMODE);
    if (mode != SC_SEL_RECTANGLE && mode != SC_SEL_THIN) return;
    // Switching to stream mode retains the individual ranges, but also
    // turns on sticky selection. Repeat the command to turn that flag off.
    SendScintilla(SCI_SETSELECTIONMODE, SC_SEL_STREAM);
    if (SendScintilla(SCI_GETMOVEEXTENDSSELECTION))
        SendScintilla(SCI_SETSELECTIONMODE, SC_SEL_STREAM);
}

void Editor::selectNext() {
    splitColumn();
    if (SendScintilla(SCI_GETSELECTIONEMPTY)) {
        QVector<Range> words;
        for (auto range : selections(*this)) {
            range.anchor = SendScintilla(SCI_WORDSTARTPOSITION, range.caret, 1);
            range.caret = SendScintilla(SCI_WORDENDPOSITION, range.caret, 1);
            if (!words.isEmpty() && words.last().anchor == range.anchor && words.last().caret == range.caret)
                words.last().primary |= range.primary;
            else
                words.append(range);
        }
        restore(*this, words);
    } else {
        SendScintilla(SCI_SETSEARCHFLAGS, SCFIND_MATCHCASE);
        SendScintilla(SCI_TARGETWHOLEDOCUMENT);
        SendScintilla(SCI_MULTIPLESELECTADDNEXT);
        SendScintilla(SCI_SCROLLCARET);
    }
}

bool Editor::surround(const QString &text) {
    if (text.size() != 1 || isReadOnly()) return false;
    const char open[] = {text.front().toLatin1(), 0};
    char close[] = {open[0], 0};
    switch (open[0]) {
    case '"': case '\'': case '`': break;
    case '(': close[0] = ')'; break;
    case '[': close[0] = ']'; break;
    case '{': close[0] = '}'; break;
    default: return false;
    }
    if (SendScintilla(SCI_GETSELECTIONEMPTY)) return false;
    auto ranges = selections(*this);
    // Insert from the end so earlier offsets stay valid. No need to copy or
    // re-encode the selected text, even when it spans a large file.
    beginUndoAction();
    for (auto it = ranges.crbegin(); it != ranges.crend(); ++it) {
        if (it->start() != it->end()) SendScintilla(SCI_INSERTTEXT, it->end(), close);
        SendScintilla(SCI_INSERTTEXT, it->start(), open);
    }
    endUndoAction();

    int shift = 0;
    for (auto &range : ranges) {
        // Empty cursors receive only the typed character.
        range.anchor += shift + 1;
        range.caret += shift + 1;
        shift += range.anchor == range.caret ? 1 : 2;
    }
    restore(*this, ranges);
    return true;
}

void Editor::keyPressEvent(QKeyEvent *event) {
    const auto mods = event->modifiers() & ~Qt::KeypadModifier;
    const int key = event->key();
    if (key == Qt::Key_Escape && SendScintilla(SCI_GETSELECTIONS) > 1) {
        SendScintilla(SCI_SETEMPTYSELECTION, SendScintilla(SCI_GETCURRENTPOS));
        return;
    }
    if (mods == Qt::ControlModifier && key == Qt::Key_C && SendScintilla(SCI_GETSELECTIONEMPTY)) {
        SendScintilla(SCI_COPYALLOWLINE);
        return;
    }
    if (mods == Qt::ControlModifier && key == Qt::Key_D) {
        selectNext();
        return;
    }
    // Let Alt+Shift+arrows continue building a rectangle. Normal navigation
    // should instead act on every row, including after inserting text.
    if (!(mods & Qt::AltModifier) &&
        ((key >= Qt::Key_Home && key <= Qt::Key_PageDown) ||
         key == Qt::Key_Return || key == Qt::Key_Enter ||
         key == Qt::Key_Delete || key == Qt::Key_Backspace))
        splitColumn();
    if (mods == (Qt::ControlModifier | Qt::ShiftModifier) && key == Qt::Key_Right) {
        SendScintilla(SCI_WORDRIGHTENDEXTEND);
        return;
    }
    if ((mods == Qt::NoModifier || mods == Qt::ShiftModifier || mods.testFlag(Qt::GroupSwitchModifier))
        && surround(event->text()))
        return;
    QsciScintilla::keyPressEvent(event);
}

void Editor::inputMethodEvent(QInputMethodEvent *event) {
    if (event->preeditString().isEmpty() && !event->replacementLength() &&
        !event->replacementStart() && surround(event->commitString())) {
        event->accept();
        return;
    }
    QsciScintilla::inputMethodEvent(event);
}

void Editor::toggleCursor(QPoint point) {
    const int pos = SendScintilla(SCI_POSITIONFROMPOINT, point.x(), point.y());
    if (pos < 0) return;
    splitColumn();
    const int count = SendScintilla(SCI_GETSELECTIONS);
    for (int i = 0; i < count; ++i) {
        if (pos >= SendScintilla(SCI_GETSELECTIONNSTART, i) &&
            pos <= SendScintilla(SCI_GETSELECTIONNEND, i)) {
            if (count > 1) SendScintilla(SCI_DROPSELECTIONN, i);
            return;
        }
    }
    SendScintilla(SCI_ADDSELECTION, pos, pos);
}

// On Linux QScintilla treats Ctrl+press as the start of a rectangle, even
// for a click. Wait for movement before handing a drag to the native widget.
void Editor::mousePressEvent(QMouseEvent *event) {
    pendingClick.reset();
    if (event->button() == Qt::LeftButton && event->pos().x() >= marginWidth(0) &&
        (event->modifiers() == Qt::ControlModifier || event->modifiers() == Qt::AltModifier)) {
        setFocus(Qt::MouseFocusReason);
        pendingClick = event->pos();
        return;
    }
    QsciScintilla::mousePressEvent(event);
}

void Editor::mouseMoveEvent(QMouseEvent *event) {
    if (pendingClick && event->buttons().testFlag(Qt::LeftButton)) {
        if ((event->pos() - *pendingClick).manhattanLength() < QApplication::startDragDistance()) return;
        QMouseEvent press(QEvent::MouseButtonPress, *pendingClick, viewport()->mapToGlobal(*pendingClick),
                          Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
        pendingClick.reset();
        QsciScintilla::mousePressEvent(&press);
    }
    QsciScintilla::mouseMoveEvent(event);
}

void Editor::mouseReleaseEvent(QMouseEvent *event) {
    if (pendingClick && event->button() == Qt::LeftButton) {
        toggleCursor(*pendingClick);
        pendingClick.reset();
        return;
    }
    // The native autoscroll timer can skip the last move of a fast drag.
    // Give it the release coordinates while the mouse is still captured.
    if (event->button() == Qt::LeftButton && SendScintilla(SCI_SELECTIONISRECTANGLE)) {
        QMouseEvent move(QEvent::MouseMove, event->position(), event->globalPosition(),
                         Qt::NoButton, Qt::LeftButton, event->modifiers());
        QsciScintilla::mouseMoveEvent(&move);
    }
    QsciScintilla::mouseReleaseEvent(event);
}
