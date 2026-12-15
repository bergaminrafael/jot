#include "comparison.h"
#include "editor.h"
#include "style.h"

#include <QDialog>
#include <QFile>
#include <QFutureWatcher>
#include <QLabel>
#include <QProcess>
#include <QShortcut>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtConcurrentRun>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

namespace {
constexpr int maxBytes = 8 * 1024 * 1024;
constexpr int maxLines = 100000;

// Keep even unsaved drafts anonymous. Only the diff child inherits these two
// memory files. Its output is a list of line ranges, never the actual text.
bool prepare(QFile &file, const QByteArray &data) {
    const int fd = memfd_create("jot", MFD_CLOEXEC);
    if (fd < 0) return false;
    if (!file.open(fd, QIODevice::ReadWrite, QFileDevice::AutoCloseHandle)) {
        close(fd);
        return false;
    }
    return file.write(data) == data.size() && file.seek(0);
}

struct Source {
    const QByteArray &text;
    Side &side;
    int line = 1;
    qsizetype offset = 0;

    int append(bool gap = false) {
        if (!side.numbers.isEmpty()) side.text += '\n';
        side.numbers.append(gap ? 0 : line++);
        const int start = side.text.size();
        if (gap) return start;
        const auto lf = text.indexOf('\n', offset);
        auto end = lf < 0 ? text.size() : lf;
        if (lf >= 0 && end > offset && text[end-1] == '\r') --end;
        side.text.append(text.constData() + offset, end - offset);
        offset = lf < 0 ? text.size() : lf + 1;
        return start;
    }
};

bool continuation(char byte) { return (byte & 0xc0) == 0x80; }

struct Fragment {
    Side &side;
    int start;
    QByteArrayView text;
    QVector<int> offsets;

    Fragment(Side &s, int at) : side(s), start(at), text(QByteArrayView(s.text).sliced(at)) {}

    void trim(int prefix, int suffix) {
        start += prefix;
        text = text.sliced(prefix, text.size() - prefix - suffix);
    }

    void index() {
        for (int i = 0; i < text.size(); ++i)
            if (!continuation(text[i])) offsets.append(i);
        offsets.append(text.size());
    }

    QByteArrayView character(int i) const {
        return text.sliced(offsets[i], offsets[i + 1] - offsets[i]);
    }

    void mark(int from, int to) {
        if (to > from) side.highlights.append({start + from, to - from});
    }
};

// Strip the common edges first, then find equal islands between separate edits.
// Limit the LCS table per pair and across the comparison so very long lines
// still get a useful highlight without quadratic memory or CPU growth.
void highlightPair(Fragment a, Fragment b, int &budget) {
    const int n = a.text.size(), m = b.text.size();
    int prefix = 0, suffix = 0;
    while (prefix < qMin(n, m) && a.text[prefix] == b.text[prefix]) ++prefix;
    while (prefix && prefix < n && continuation(a.text[prefix])) --prefix;
    while (suffix < qMin(n, m) - prefix && a.text[n-1-suffix] == b.text[m-1-suffix]) ++suffix;
    while (suffix && continuation(a.text[n-suffix])) --suffix;
    a.trim(prefix, suffix);
    b.trim(prefix, suffix);
    const auto cost = (a.text.size() + 1) * (b.text.size() + 1);
    if (a.text.isEmpty() || b.text.isEmpty() || cost > qMin(250000, budget)) {
        a.mark(0, a.text.size());
        b.mark(0, b.text.size());
        return;
    }
    budget -= cost;
    a.index();
    b.index();
    const int rows = a.offsets.size() - 1, cols = b.offsets.size() - 1;
    QVector<int> lengths((rows + 1) * (cols + 1));
    auto cell = [&](int i, int j) -> int & { return lengths[i * (cols + 1) + j]; };
    for (int i = rows - 1; i >= 0; --i)
        for (int j = cols - 1; j >= 0; --j)
            cell(i, j) = a.character(i) == b.character(j)
                           ? 1 + cell(i+1, j+1) : qMax(cell(i+1, j), cell(i, j+1));
    int x = 0, y = 0, i = 0, j = 0;
    while (i < rows && j < cols) {
        if (a.character(i) == b.character(j)) {
            a.mark(x, a.offsets[i]);
            b.mark(y, b.offsets[j]);
            x = a.offsets[++i];
            y = b.offsets[++j];
        } else if (cell(i+1, j) >= cell(i, j+1)) ++i;
        else ++j;
    }
    a.mark(x, a.text.size());
    b.mark(y, b.text.size());
}

}

Comparison compareText(const QByteArray &left, const QByteArray &right) {
    Comparison result;
    QFile a, b;
    if (!prepare(a, left) || !prepare(b, right)) {
        result.error = "Não foi possível preparar os textos na memória.";
        return result;
    }
    QProcess diff;
    diff.setChildProcessModifier([x = a.handle(), y = b.handle()] {
        fcntl(x, F_SETFD, 0);
        fcntl(y, F_SETFD, 0);
    });
    const QString format = "%df %dn %dF %dN\n";
    diff.start("/usr/bin/diff", {"--text", "--unchanged-group-format=", "--old-group-format=" + format,
        "--new-group-format=" + format, "--changed-group-format=" + format,
        "/proc/self/fd/" + QString::number(a.handle()), "/proc/self/fd/" + QString::number(b.handle())});
    if (!diff.waitForStarted()) {
        result.error = "Instale o GNU diffutils para comparar abas.";
        return result;
    }
    if (!diff.waitForFinished(10000)) {
        diff.kill();
        diff.waitForFinished();
        result.error = "A comparação excedeu o limite de 10 segundos.";
        return result;
    }
    if (diff.exitStatus() != QProcess::NormalExit || diff.exitCode() > 1) {
        result.error = "O GNU diff não conseguiu comparar os textos.";
        return result;
    }

    Source l{left, result.left}, r{right, result.right};
    int budget = 8000000;
    while (diff.canReadLine()) {
        const auto range = diff.readLine().trimmed().split(' ');
        if (range.size() != 4) {
            result.error = "Resposta inesperada do GNU diff.";
            return result;
        }
        const int first = range[0].toInt(), oldCount = range[1].toInt();
        const int next = range[2].toInt(), newCount = range[3].toInt();
        if (first < l.line || first - l.line != next - r.line ||
            first + oldCount > maxLines + 1 || next + newCount > maxLines + 1) {
            result.error = "Intervalo inválido na comparação.";
            return result;
        }
        while (l.line < first) { l.append(); r.append(); }
        result.changes << result.left.numbers.size();
        for (int i = 0; i < qMax(oldCount, newCount); ++i) {
            const int row = result.left.numbers.size();
            Fragment a(result.left, l.append(i >= oldCount));
            Fragment b(result.right, r.append(i >= newCount));
            if (i >= oldCount || i >= newCount || a.text == b.text)
                result.fullRows << row; // Whole line added, removed, or only its ending changed.
            else
                highlightPair(std::move(a), std::move(b), budget);
        }
    }
    while (l.offset < left.size()) { l.append(); r.append(); }
    return result;
}

namespace {
void fill(Editor *pane, const Side &side, const QVector<int> &changes, const QColor &color, const QColor &highlight) {
    pane->setReadOnly(false);
    pane->setText(QString::fromUtf8(side.text));
    pane->setReadOnly(true);
    pane->setCaretLineVisible(false);
    pane->setMarginType(0, Editor::TextMarginRightJustified);
    pane->setMargins(2);
    pane->setMarginType(1, Editor::SymbolMarginDefaultBackgroundColor);
    pane->setMarginWidth(1, 8);
    pane->setMarginMarkerMask(1, 1 << 3);
    pane->markerDefine(Editor::LeftRectangle, 3);
    pane->setMarkerBackgroundColor(Theme::gold, 3);
    pane->markerDefine(Editor::Background, 1);
    pane->setMarkerBackgroundColor(color, 1);
    pane->markerDefine(Editor::Background, 2);
    pane->setMarkerBackgroundColor(Theme::highlightLow, 2);
    for (int i = 0; i < side.numbers.size(); ++i) {
        if (const int n = side.numbers[i])
            pane->setMarginText(i, QString::number(n), Editor::STYLE_LINENUMBER);
        else pane->markerAdd(i, 2);
    }
    for (int row : changes)
        if (side.numbers[row]) pane->markerAdd(row, 1);
    constexpr int indicator = 8;
    pane->SendScintilla(Editor::SCI_INDICSETSTYLE, indicator, Editor::INDIC_STRAIGHTBOX);
    pane->SendScintilla(Editor::SCI_INDICSETFORE, indicator, highlight);
    pane->SendScintilla(Editor::SCI_INDICSETUNDER, indicator, 1);
    pane->SendScintilla(Editor::SCI_INDICSETALPHA, indicator, 92);
    pane->SendScintilla(Editor::SCI_INDICSETOUTLINEALPHA, indicator, 145);
    pane->SendScintilla(Editor::SCI_SETINDICATORCURRENT, indicator);
    for (auto span : side.highlights)
        pane->SendScintilla(Editor::SCI_INDICATORFILLRANGE, span.start, span.length);
    pane->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    pane->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
}
}

void showComparison(QWidget *parent, const Editor &left, const Editor &right, int fontSize) {
    auto *dialog = new QDialog(parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("Comparar abas — Jot");
    dialog->resize(parent->size().expandedTo({760, 420}));
    auto *layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto *toolbar = new QWidget;
    toolbar->setObjectName("compareBar");
    toolbar->setFixedHeight(44);
    auto *top = new QHBoxLayout(toolbar);
    top->setContentsMargins(14, 0, 9, 0);
    top->setSpacing(5);
    auto *icon = new QLabel;
    icon->setPixmap(Style::icon("compare", Theme::rose).pixmap(17, 17));
    top->addWidget(icon);
    top->addSpacing(4);
    auto *status = new QLabel("Comparando…");
    status->setObjectName("compareStatus");
    status->setTextFormat(Qt::PlainText);
    auto *prev = Style::button("up", "Alteração anterior  ·  Shift+F7");
    auto *next = Style::button("down", "Próxima alteração  ·  F7");
    auto *close = Style::button("close", "Fechar  ·  Esc");
    top->addWidget(status, 1);
    top->addWidget(prev);
    top->addWidget(next);
    top->addWidget(close);
    layout->addWidget(toolbar);
    prev->hide();
    next->hide();
    QObject::connect(close, &QToolButton::clicked, dialog, &QDialog::reject);
    new QShortcut(QKeySequence("F7"), dialog, [next] { next->click(); });
    new QShortcut(QKeySequence("Shift+F7"), dialog, [prev] { prev->click(); });

    auto *content = new QWidget;
    auto *panes = new QHBoxLayout(content);
    panes->setContentsMargins(0, 0, 0, 0);
    panes->setSpacing(1);
    layout->addWidget(content, 1);
    auto *problem = new QLabel;
    problem->setAlignment(Qt::AlignCenter);
    problem->setWordWrap(true);
    problem->setTextFormat(Qt::PlainText);
    problem->hide();
    layout->addWidget(problem, 1);
    auto fail = [=](const QString &error) {
        content->hide();
        status->setText("Não foi possível comparar");
        problem->setText(error);
        problem->show();
    };
    Session settings;
    settings.fontSize = fontSize;
    auto pane = [&](const Editor &original, const QColor &color) {
        auto *column = new QVBoxLayout;
        column->setSpacing(0);
        auto *heading = new QLabel;
        heading->setTextFormat(Qt::PlainText);
        heading->setStyleSheet(QString("font-weight:600; color:%1; background:%2; padding:8px 14px;"
                                      "border-bottom:1px solid %3")
                                   .arg(color.name(), Theme::overlay.name(), Theme::highlightMed.name()));
        auto title = heading->fontMetrics().elidedText(original.tab.title, Qt::ElideMiddle, 220);
        if (original.length()) {
            title += original.eolMode() == Editor::EolWindows ? "  ·  CRLF" : "  ·  LF";
            if (original.SendScintilla(Editor::SCI_GETCHARAT, original.length() - 1) != '\n')
                title += "  ·  sem quebra final";
        }
        heading->setText(title);
        heading->setToolTip(original.tab.path);
        column->addWidget(heading);
        auto *editor = new Editor({}, settings);
        editor->setReadOnly(true);
        column->addWidget(editor, 1);
        panes->addLayout(column, 1);
        return editor;
    };
    auto *a = pane(left, Theme::love), *b = pane(right, Theme::foam);
    dialog->open();
    if (qMax(left.length(), right.length()) > maxBytes || qMax(left.lines(), right.lines()) > maxLines) {
        fail("Compare até 8 MiB e 100 mil linhas por aba.");
        return;
    }
    auto *worker = new QFutureWatcher<Comparison>(dialog);
    QObject::connect(worker, &QFutureWatcher<Comparison>::finished, dialog, [=] {
        const auto result = worker->result();
        worker->deleteLater();
        if (!result.error.isEmpty()) {
            fail(result.error);
            return;
        }
        fill(a, result.left, result.fullRows, Theme::tint(Theme::love, 18), Theme::love);
        fill(b, result.right, result.fullRows, Theme::tint(Theme::pine, 40), Theme::foam);
        for (auto *pane : {a, b}) {
            auto *other = pane == a ? b : a;
            QObject::connect(pane, &Editor::SCN_UPDATEUI, other, [pane, other](int changed) {
                if ((changed & Editor::SC_UPDATE_V_SCROLL) && pane->firstVisibleLine() != other->firstVisibleLine())
                    other->setFirstVisibleLine(pane->firstVisibleLine());
            });
        }
        if (result.changes.isEmpty()) {
            status->setText("Os textos são idênticos.");
            return;
        }
        const auto jump = [a, b, status, changes = result.changes](int step) {
            const int count = changes.size();
            const int i = (status->property("change").toInt() + step + count) % count;
            status->setProperty("change", i);
            status->setText(QString("Alteração %1 de %2").arg(i + 1).arg(count));
            for (auto *pane : {a, b}) {
                pane->markerDeleteAll(3);
                pane->markerAdd(changes[i], 3);
                pane->setFirstVisibleLine(qMax(0, changes[i] - 3));
            }
        };
        for (auto *button : {prev, next}) button->setVisible(result.changes.size() > 1);
        QObject::connect(prev, &QToolButton::clicked, dialog, [jump] { jump(-1); });
        QObject::connect(next, &QToolButton::clicked, dialog, [jump] { jump(1); });
        jump(0);
    });
    worker->setFuture(QtConcurrent::run(compareText, left.data(), right.data()));
}
