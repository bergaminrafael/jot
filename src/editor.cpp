#include "editor.h"

#include <QFileInfo>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QSet>
#include <Qsci/qscilexerbash.h>
#include <Qsci/qscilexercpp.h>
#include <Qsci/qscilexercss.h>
#include <Qsci/qscilexerhtml.h>
#include <Qsci/qscilexerjavascript.h>
#include <Qsci/qscilexerjson.h>
#include <Qsci/qscilexerlua.h>
#include <Qsci/qscilexermarkdown.h>
#include <Qsci/qscilexerpython.h>
#include <Qsci/qscilexersql.h>
#include <Qsci/qscilexerxml.h>
#include <Qsci/qscilexeryaml.h>

namespace {
struct Language {
    QString name;
    QStringList extensions;
    QsciLexer *(*create)(QObject *);
};
template<class T> QsciLexer *makeLexer(QObject *parent) { return new T(parent); }
const Language options[] = {
    {"Texto simples", {"txt", "log"}, nullptr},
    {"C++", {"cpp", "h", "c", "hpp", "cc"}, makeLexer<QsciLexerCPP>},
    {"CSS", {"css"}, makeLexer<QsciLexerCSS>},
    {"HTML", {"html", "htm"}, makeLexer<QsciLexerHTML>},
    {"JavaScript", {"js", "mjs", "jsx"}, makeLexer<QsciLexerJavaScript>},
    {"JSON", {"json", "jsonl", "jsonc"}, makeLexer<QsciLexerJSON>},
    {"Lua", {"lua"}, makeLexer<QsciLexerLua>},
    {"Markdown", {"md", "markdown"}, makeLexer<QsciLexerMarkdown>},
    {"Python", {"py"}, makeLexer<QsciLexerPython>},
    {"Shell", {"sh", "bash", "zsh"}, makeLexer<QsciLexerBash>},
    {"SQL", {"sql"}, makeLexer<QsciLexerSQL>},
    {"XML", {"xml", "svg"}, makeLexer<QsciLexerXML>},
    {"YAML", {"yaml", "yml"}, makeLexer<QsciLexerYAML>},
};
const QColor canvas("#191c22"), ink("#dce2ed"), accent("#ffb36b");
QFont mono(int pixels) {
    QFont font;
    font.setFamilies({"JetBrainsMonoNL Nerd Font Mono", "JetBrains Mono", "DejaVu Sans Mono"});
    font.setPointSizeF(pixels * 72.0 / 96);
    return font;
}

QColor tokenColor(const QString &description) {
    const auto s = description.toLower();
    if (s.contains("comment")) return QColor("#808b9d");
    if (s.contains("property") || s.contains("attribute") || s.contains("key name")) return QColor("#8ec5ff");
    if (s.contains("string") || s.contains("quoted") || s.contains("character")) return QColor("#a7d9a0");
    if (s.contains("number") || s.contains("value") || s.contains("constant")) return accent;
    if (s.contains("keyword") || s.contains("tag") || s.contains("class")) return QColor("#c7a6ff");
    if (s.contains("function") || s.contains("identifier") || s.contains("header")) return QColor("#80d4cd");
    if (s.contains("operator")) return QColor("#b4c0d4");
    if (s.contains("error")) return QColor("#ff8891");
    return ink;
}
}

QStringList Editor::languages() {
    QStringList result;
    for (const auto &item : options) result << item.name;
    return result;
}

QString Editor::languageFor(const QString &path) {
    const auto suffix = QFileInfo(path).suffix().toLower();
    for (const auto &item : options)
        if (item.extensions.contains(suffix)) return item.name;
    return options[0].name;
}

Editor::Editor(TabState state, const Session &settings, QWidget *parent)
    : QsciScintilla(parent), tab(std::move(state)), sizePx(settings.fontSize) {
    setUtf8(true);
    setFrameStyle(QFrame::NoFrame);
    setMargins(1);
    setMarginType(0, NumberMargin);
    setMarginLineNumbers(0, true);
    setIndentationsUseTabs(false);
    setTabWidth(4);
    setAutoIndent(true);
    setCaretWidth(2);
    setCaretForegroundColor(accent);
    setCaretLineVisible(true);
    setCaretLineBackgroundColor(QColor("#21262f"));
    setSelectionBackgroundColor(QColor("#394d68"));
    resetSelectionForegroundColor();
    SendScintilla(SCI_SETMULTIPLESELECTION, 1);
    SendScintilla(SCI_SETADDITIONALSELECTIONTYPING, 1);
    SendScintilla(SCI_SETMULTIPASTE, SC_MULTIPASTE_EACH);
    SendScintilla(SCI_SETADDITIONALCARETFORE, accent);
    SendScintilla(SCI_SETADDITIONALSELBACK, QColor("#435977"));
    SendScintilla(SCI_SETRECTANGULARSELECTIONMODIFIER, SCMOD_ALT);
    SendScintilla(SCI_SETVIRTUALSPACEOPTIONS, SCVS_RECTANGULARSELECTION);
    SendScintilla(SCI_SETMARGINLEFT, 0, 18);
    SendScintilla(SCI_SETMARGINRIGHT, 0, 14);
    SendScintilla(SCI_SETEXTRAASCENT, 3);
    SendScintilla(SCI_SETEXTRADESCENT, 3);
    SendScintilla(SCI_SETSCROLLWIDTH, 1);
    SendScintilla(SCI_SETSCROLLWIDTHTRACKING, 1);
    SendScintilla(SCI_SETIDLESTYLING, SC_IDLESTYLING_TOVISIBLE);
    setWrap(settings.wrap);
    const auto lf = tab.content.indexOf('\n');
    setEolMode(lf > 0 && tab.content[lf - 1] == '\r' ? EolWindows : EolUnix);
    SendScintilla(SCI_SETUNDOCOLLECTION, 0);
    if (!tab.content.isEmpty()) {
        // The widget is still being constructed. Avoid copying the entire
        // initial buffer into notifications for each connected observer.
        const int mask = SendScintilla(SCI_GETMODEVENTMASK);
        SendScintilla(SCI_SETMODEVENTMASK, 0);
        SendScintilla(SCI_ALLOCATE, int(tab.content.size()) + 8192);
        SendScintilla(SCI_ADDTEXT, tab.content.size(), tab.content.constData());
        SendScintilla(SCI_SETEMPTYSELECTION, 0);
        SendScintilla(SCI_SETMODEVENTMASK, mask);
    }
    SendScintilla(SCI_SETUNDOCOLLECTION, 1);
    SendScintilla(SCI_EMPTYUNDOBUFFER);
    // QScintilla's accessibility bridge needs character offsets, not bytes.
    // Keep a per-line index so a keystroke near EOF needn't scan the file.
    if (tab.content.size() > 1024 * 1024)
        SendScintilla(SCI_ALLOCATELINECHARACTERINDEX, SC_LINECHARACTERINDEX_UTF32);
    setModified(false);
    if (!tab.needsSnapshot()) tab.content.clear();
    setLanguage(tab.language.isEmpty() ? languageFor(tab.path) : tab.language);
    connect(this, &Editor::linesChanged, this, &Editor::updateGutter);
    connect(this, &Editor::textChanged, this, [this] {
        dirty = true;
        tab.modified = true;
    });
}

QByteArray Editor::data() const {
    QByteArray bytes(length() + 1, Qt::Uninitialized);
    SendScintilla(SCI_GETTEXT, bytes.size(), static_cast<void *>(bytes.data()));
    bytes.chop(1);
    return bytes;
}

TabState Editor::snapshot() {
    if (dirty) {
        tab.content = data();
        dirty = false;
    }
    tab.cursor = SendScintilla(SCI_GETCURRENTPOS);
    tab.anchor = SendScintilla(SCI_GETANCHOR);
    tab.firstLine = SendScintilla(SCI_GETFIRSTVISIBLELINE);
    tab.xOffset = SendScintilla(SCI_GETXOFFSET);
    return tab;
}

void Editor::restorePosition() {
    SendScintilla(SCI_SETSEL, qMin(tab.anchor, length()), qMin(tab.cursor, length()));
    SendScintilla(SCI_SETFIRSTVISIBLELINE, tab.firstLine);
    SendScintilla(SCI_SETXOFFSET, tab.xOffset);
}

void Editor::setLanguage(QString language) {
    auto *old = lexer();
    setLexer(nullptr);
    delete old;
    tab.language = options[0].name;
    setPaper(canvas);
    setColor(ink);
    for (const auto &item : options) {
        if (item.name != language || !item.create) continue;
        tab.language = language;
        auto *lex = item.create(this);
        lex->setDefaultColor(ink);
        lex->setDefaultPaper(canvas);
        lex->setPaper(canvas);
        for (int i = 0; i < 128; ++i) {
            const auto name = lex->description(i);
            if (name.isEmpty()) continue;
            lex->setColor(tokenColor(name), i);
            lex->setEolFill(false, i);
        }
        setLexer(lex);
        break;
    }
    setSize(sizePx);
}

void Editor::setSize(int pixels) {
    sizePx = pixels;
    const auto font = mono(pixels);
    if (lexer()) {
        lexer()->setDefaultFont(font);
        lexer()->setFont(font);
    } else {
        setFont(font);
    }
    setMarginsFont(mono(pixels - 2));
    setMarginsBackgroundColor(canvas);
    setMarginsForegroundColor(QColor("#758194"));
    digits = 0;
    updateGutter();
}

void Editor::updateGutter() {
    const int width = qMax(3, QString::number(lines()).size());
    if (width == digits) return;
    digits = width;
    setMarginWidth(0, QString(width + 2, '9'));
}

void Editor::setWrap(bool wrap) {
    setWrapMode(wrap ? WrapWord : WrapNone);
    setHorizontalScrollBarPolicy(wrap ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
}

void Editor::selectNext() {
    if (SendScintilla(SCI_GETSELECTIONEMPTY)) {
        const int pos = SendScintilla(SCI_GETCURRENTPOS);
        SendScintilla(SCI_SETSEL, SendScintilla(SCI_WORDSTARTPOSITION, pos, 1),
                      SendScintilla(SCI_WORDENDPOSITION, pos, 1));
    } else {
        SendScintilla(SCI_SETSEARCHFLAGS, SCFIND_MATCHCASE);
        SendScintilla(SCI_TARGETWHOLEDOCUMENT);
        SendScintilla(SCI_MULTIPLESELECTADDNEXT);
    }
    SendScintilla(SCI_SCROLLCARET);
}

void Editor::keyPressEvent(QKeyEvent *event) {
    if (event->modifiers() == Qt::ControlModifier && event->key() == Qt::Key_D) {
        selectNext();
        return;
    }
    QsciScintilla::keyPressEvent(event);
}

bool Editor::search(const QString &query, bool previous) {
    if (query.isEmpty()) return false;
    const auto needle = query.toUtf8();
    const int start = SendScintilla(previous ? SCI_GETSELECTIONSTART : SCI_GETSELECTIONEND);
    SendScintilla(SCI_SETSEARCHFLAGS, 0);
    for (int from : {start, previous ? length() : 0}) {
        SendScintilla(SCI_SETTARGETRANGE, from, previous ? 0 : length());
        if (SendScintilla(SCI_SEARCHINTARGET, needle.size(), needle.constData()) < 0) continue;
        SendScintilla(SCI_SETSEL, SendScintilla(SCI_GETTARGETSTART), SendScintilla(SCI_GETTARGETEND));
        SendScintilla(SCI_SCROLLCARET);
        return true;
    }
    return false;
}

void Editor::transformLines(bool deduplicate) {
    int start = 0, end = length();
    if (hasSelectedText()) {
        const int a = SendScintilla(SCI_GETSELECTIONSTART), b = SendScintilla(SCI_GETSELECTIONEND);
        start = SendScintilla(SCI_POSITIONFROMLINE, SendScintilla(SCI_LINEFROMPOSITION, a));
        end = SendScintilla(SCI_GETLINEENDPOSITION, SendScintilla(SCI_LINEFROMPOSITION, b - 1));
    }
    auto bytes = data().mid(start, end - start);
    const bool finalBreak = bytes.endsWith('\n');
    const QByteArray eol = eolMode() == EolWindows ? "\r\n" : "\n";
    bytes.replace("\r\n", "\n");
    if (finalBreak) bytes.chop(1);
    auto rows = bytes.split('\n');
    if (deduplicate) {
        QSet<QByteArray> seen;
        rows.removeIf([&](const auto &row) {
            if (seen.contains(row)) return true;
            seen.insert(row);
            return false;
        });
    } else {
        std::sort(rows.begin(), rows.end());
    }
    auto result = rows.join(eol);
    if (finalBreak) result += eol;
    beginUndoAction();
    SendScintilla(SCI_SETTARGETRANGE, start, end);
    SendScintilla(SCI_REPLACETARGET, result.size(), result.constData());
    SendScintilla(SCI_SETSEL, start, start + result.size());
    endUndoAction();
}

bool Editor::formatJson(bool compact, QString &error) {
    if (SendScintilla(SCI_GETSELECTIONS) != 1) {
        error = "Use uma única seleção para formatar JSON.";
        return false;
    }
    const bool selected = hasSelectedText();
    const int start = selected ? SendScintilla(SCI_GETSELECTIONSTART) : 0;
    const int end = selected ? SendScintilla(SCI_GETSELECTIONEND) : length();
    if (end - start > 8 * 1024 * 1024) {
        error = "Selecione até 8 MiB de JSON por vez.";
        return false;
    }
    QByteArray input(end - start + 1, Qt::Uninitialized);
    SendScintilla(SCI_GETTEXTRANGE, start, end, input.data());
    input.chop(1);
    QJsonParseError issue;
    if (QJsonDocument::fromJson(input, &issue).isNull()) {
        error = QString("Esperava um objeto ou uma lista JSON. Verifique o byte %1.").arg(issue.offset);
        return false;
    }

    // Reflow only whitespace. A parse/serialize round trip can reorder keys,
    // round large numbers or lose duplicate properties.
    QByteArray out;
    out.reserve(input.size());
    const QByteArray newline = eolMode() == EolWindows ? "\r\n" : "\n";
    int depth = 0;
    bool quoted = false, escaped = false;
    char previous = 0;
    auto indent = [&] {
        if (!compact) {
            out += newline;
            out += QByteArray(depth * 2, ' ');
        }
    };
    for (char c : input) {
        if (out.size() > 32 * 1024 * 1024) {
            error = "A indentação excederia 32 MiB. Formate uma seleção menor.";
            return false;
        }
        if (quoted) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') quoted = false;
            out += c;
        } else {
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
            const bool opened = previous == '{' || previous == '[';
            if (c == '}' || c == ']') {
                --depth;
                if (!opened) indent();
            } else if (opened || previous == ',') {
                indent();
            }
            out += c;
            if (c == '{' || c == '[') ++depth;
            if (c == ':' && !compact) out += ' ';
            if (c == '"') quoted = true;
        }
        previous = c;
    }
    if (input.endsWith('\n')) out += newline;
    if (out != input) {
        beginUndoAction();
        SendScintilla(SCI_SETTARGETRANGE, start, end);
        SendScintilla(SCI_REPLACETARGET, out.size(), out.constData());
        if (selected) SendScintilla(SCI_SETSEL, start, start + out.size());
        else SendScintilla(SCI_SETEMPTYSELECTION, 0);
        endUndoAction();
    }
    return true;
}
