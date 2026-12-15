#include "editor.h"
#include "markup.h"
#include "theme.h"

#include <QFileInfo>
#include <QFontDatabase>
#include <QJsonDocument>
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
    {"Python", {"py", "pyi", "pyw"}, makeLexer<QsciLexerPython>},
    {"Shell", {"sh", "bash", "zsh"}, makeLexer<QsciLexerBash>},
    {"SQL", {"sql"}, makeLexer<QsciLexerSQL>},
    {"XML", {"xml", "svg"}, makeLexer<QsciLexerXML>},
    {"YAML", {"yaml", "yml"}, makeLexer<QsciLexerYAML>},
};
QFont mono(int pixels) {
    // QScintilla forwards only the first family name to the native renderer.
    static const auto family = [] {
        const auto families = QFontDatabase::families();
        for (const auto &name : {"JetBrainsMonoNL Nerd Font Mono", "JetBrains Mono", "DejaVu Sans Mono"})
            if (families.contains(name)) return QString(name);
        return QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
    }();
    QFont font(family);
    font.setPointSizeF(pixels * 72.0 / 96);
    return font;
}

QColor tokenColor(const QString &description) {
    const auto s = description.toLower();
    if (s.contains("error") || s.contains("unclosed")) return Theme::love;
    if (s.contains("comment")) return Theme::subtle;
    if (s.contains("property") || s.contains("attribute") || s.contains("key name") ||
        s.contains("escape") || s.contains("decorator")) return Theme::iris;
    if (s.contains("string") || s.contains("quoted") || s.contains("character")) return Theme::gold;
    if (s.contains("number") || s.contains("value") || s.contains("constant") ||
        s.contains("function") || s.contains("header")) return Theme::rose;
    if (s.contains("keyword") || s.contains("tag") || s.contains("class") ||
        s.contains("type")) return Theme::foam;
    if (s.contains("operator")) return Theme::subtle;
    return Theme::text;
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
    setAutoIndent(true);
    setCaretWidth(2);
    setCaretForegroundColor(Theme::rose);
    setCaretLineVisible(true);
    setCaretLineBackgroundColor(Theme::highlightLow);
    setSelectionBackgroundColor(Theme::highlightMed);
    setSelectionForegroundColor(Theme::text);
    SendScintilla(SCI_SETMULTIPLESELECTION, 1);
    SendScintilla(SCI_SETADDITIONALSELECTIONTYPING, 1);
    SendScintilla(SCI_SETMULTIPASTE, SC_MULTIPASTE_EACH);
    SendScintilla(SCI_SETADDITIONALCARETFORE, Theme::rose);
    SendScintilla(SCI_SETADDITIONALSELBACK, Theme::highlightMed);
    SendScintilla(SCI_SETADDITIONALSELFORE, Theme::text);
    SendScintilla(SCI_SETVIRTUALSPACEOPTIONS, SCVS_RECTANGULARSELECTION);
    SendScintilla(SCI_SETMARGINLEFT, 0, 18);
    SendScintilla(SCI_SETMARGINRIGHT, 0, 14);
    SendScintilla(SCI_SETEXTRAASCENT, 3);
    SendScintilla(SCI_SETEXTRADESCENT, 3);
    SendScintilla(SCI_SETSCROLLWIDTH, 1);
    SendScintilla(SCI_SETSCROLLWIDTHTRACKING, 1);
    SendScintilla(SCI_SETIDLESTYLING, SC_IDLESTYLING_TOVISIBLE);
    setWrap(settings.wrap);
    loadContent();
    setLanguage(tab.language.isEmpty() ? languageFor(tab.path) : tab.language);
    connect(this, &Editor::linesChanged, this, &Editor::updateGutter);
    connect(this, &Editor::textChanged, this, [this] {
        emptyMatch = -1;
        dirty = true;
        tab.modified = true;
    });
}

void Editor::loadContent() {
    const auto lf = tab.content.indexOf('\n');
    setEolMode(lf > 0 && tab.content[lf - 1] == '\r' ? EolWindows : EolUnix);
    SendScintilla(SCI_SETUNDOCOLLECTION, 0);
    // Do not broadcast the entire document as an edit on open or reload.
    const int mask = SendScintilla(SCI_GETMODEVENTMASK);
    SendScintilla(SCI_SETMODEVENTMASK, 0);
    if (length()) SendScintilla(SCI_CLEARALL);
    if (!tab.content.isEmpty()) {
        SendScintilla(SCI_ALLOCATE, int(tab.content.size()) + 8192);
        SendScintilla(SCI_ADDTEXT, tab.content.size(), tab.content.constData());
        SendScintilla(SCI_SETEMPTYSELECTION, 0);
    }
    SendScintilla(SCI_SETMODEVENTMASK, mask);
    SendScintilla(SCI_SETUNDOCOLLECTION, 1);
    SendScintilla(SCI_EMPTYUNDOBUFFER);
    // QScintilla's accessibility bridge needs character offsets, not bytes.
    // Keep a per-line index so a keystroke near EOF needn't scan the file.
    if (tab.content.size() > 1024 * 1024 && !(SendScintilla(SCI_GETLINECHARACTERINDEX) & SC_LINECHARACTERINDEX_UTF32))
        SendScintilla(SCI_ALLOCATELINECHARACTERINDEX, SC_LINECHARACTERINDEX_UTF32);
    setModified(false);
    if (!tab.needsSnapshot()) tab.content.clear();
}

void Editor::reload(FileData file) {
    int line, column;
    getCursorPosition(&line, &column);
    const int first = firstVisibleLine();
    tab.content = std::move(file.content);
    tab.bom = file.bom;
    tab.observed = file.version;
    tab.diskHash = file.version.hash;
    tab.modified = dirty = keptLocal = false;
    emptyMatch = -1;
    loadContent();
    updateGutter();
    line = qMin(line, lines() - 1);
    const auto start = SendScintilla(SCI_POSITIONFROMLINE, line);
    const auto end = SendScintilla(SCI_GETLINEENDPOSITION, line);
    setCursorPosition(line, qMin(column, int(SendScintilla(SCI_COUNTCHARACTERS, start, end))));
    setFirstVisibleLine(first);
    SendScintilla(SCI_SCROLLCARET);
}

QByteArray Editor::data() const {
    QByteArray bytes(length() + 1, Qt::Uninitialized);
    SendScintilla(SCI_GETTEXT, bytes.size(), static_cast<void *>(bytes.data()));
    bytes.chop(1);
    return bytes;
}

TabState Editor::snapshot() {
    if (dirty) {
        tab.content.clear();
        tab.content = data();
        dirty = false;
    }
    tab.cursor = SendScintilla(SCI_GETCURRENTPOS);
    tab.anchor = SendScintilla(SCI_GETANCHOR);
    tab.firstLine = SendScintilla(SCI_GETFIRSTVISIBLELINE);
    tab.xOffset = SendScintilla(SCI_GETXOFFSET);
    auto state = tab;
    // An unanswered disk warning must survive a restart, even for a formerly
    // clean tab. The in-memory version is no longer recoverable from disk.
    if (state.diskChanged()) state.modified = true;
    return state;
}

void Editor::restorePosition() {
    auto boundary = [this](int pos) {
        pos = qMin(pos, length());
        while (pos > 0 && (SendScintilla(SCI_GETCHARAT, pos) & 0xc0) == 0x80) --pos;
        return pos;
    };
    SendScintilla(SCI_SETSEL, boundary(tab.anchor), boundary(tab.cursor));
    SendScintilla(SCI_SETFIRSTVISIBLELINE, tab.firstLine);
    SendScintilla(SCI_SETXOFFSET, tab.xOffset);
}

void Editor::setLanguage(QString language) {
    auto *old = lexer();
    setLexer(nullptr);
    delete old;
    tab.language = options[0].name;
    setPaper(Theme::base);
    setColor(Theme::text);
    for (const auto &item : options) {
        if (item.name != language || !item.create) continue;
        tab.language = language;
        auto *lex = item.create(this);
        lex->setDefaultColor(Theme::text);
        lex->setDefaultPaper(Theme::base);
        lex->setPaper(Theme::base);
        for (int i = 0; i < 128; ++i) {
            const auto name = lex->description(i);
            if (name.isEmpty()) continue;
            lex->setColor(tokenColor(name), i);
            lex->setEolFill(false, i);
        }
        setLexer(lex);
        break;
    }
    setSpaces(tab.indent);
    setSize(sizePx);
}

void Editor::setSpaces(int width) {
    tab.indent = width;
    if (!width) width = tab.language == "Python" || tab.language == "C++" || tab.language == "SQL" ? 4 : 2;
    setTabWidth(width);
    setIndentationWidth(width);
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
    setMarginsBackgroundColor(Theme::base);
    setMarginsForegroundColor(Theme::muted);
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

QByteArray Editor::range(int start, int end) const {
    QByteArray input(end - start + 1, Qt::Uninitialized);
    SendScintilla(SCI_GETTEXTRANGE, start, end, input.data());
    input.chop(1);
    return input;
}

void Editor::replaceRange(int start, int end, const QByteArray &result, bool select) {
    beginUndoAction();
    SendScintilla(SCI_SETTARGETRANGE, start, end);
    SendScintilla(SCI_REPLACETARGET, result.size(), result.constData());
    if (select) SendScintilla(SCI_SETSEL, start, start + result.size());
    else SendScintilla(SCI_SETEMPTYSELECTION, start);
    endUndoAction();
}

bool Editor::transformLines(LineOp op, QString &error) {
    if (SendScintilla(SCI_GETSELECTIONS) != 1) {
        error = "Use uma única seleção para transformar linhas.";
        return false;
    }
    int start = 0, end = length();
    if (hasSelectedText()) {
        const int a = SendScintilla(SCI_GETSELECTIONSTART), b = SendScintilla(SCI_GETSELECTIONEND);
        start = SendScintilla(SCI_POSITIONFROMLINE, SendScintilla(SCI_LINEFROMPOSITION, a));
        const int last = SendScintilla(SCI_LINEFROMPOSITION, b - 1);
        if (last + 1 < lines()) end = SendScintilla(SCI_POSITIONFROMLINE, last + 1);
    }
    if (SendScintilla(SCI_LINEFROMPOSITION, end) - SendScintilla(SCI_LINEFROMPOSITION, start) > 2000000) {
        error = "Selecione até 2 milhões de linhas por vez.";
        return false;
    }
    const auto input = range(start, end);
    const auto result = transformTextLines(input, op);
    if (result != input) replaceRange(start, end, result, true);
    return true;
}

bool Editor::format(QString language, bool compact, QString &error) {
    if (SendScintilla(SCI_GETSELECTIONS) != 1) {
        error = "Use uma única seleção para formatar o texto.";
        return false;
    }
    const bool selected = hasSelectedText();
    const int start = selected ? SendScintilla(SCI_GETSELECTIONSTART) : 0;
    const int end = selected ? SendScintilla(SCI_GETSELECTIONEND) : length();
    if (end - start > 8 * 1024 * 1024) {
        error = "Selecione até 8 MiB por vez.";
        return false;
    }
    const auto input = range(start, end);
    if (language.isEmpty()) {
        const auto prefix = input.trimmed().left(80).toLower();
        if (prefix.startsWith('{') || prefix.startsWith('[')) language = "JSON";
        else if (tab.language == "HTML" || tab.language == "XML") language = tab.language;
        else if (prefix.startsWith("<!doctype html") || prefix.startsWith("<html")) language = "HTML";
        else if (prefix.startsWith("<?xml")) language = "XML";
        else if (prefix.startsWith('<')) {
            error = "Escolha HTML ou XML no menu Formatar para este trecho.";
            return false;
        }
    }
    if (language == "XML" || language == "HTML") {
        QByteArray result;
        if (!formatMarkup(input, language == "HTML", result, error, indentationWidth())) return false;
        if (result != input) replaceRange(start, end, result, selected);
        return true;
    }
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
    const int spaces = indentationWidth();
    bool quoted = false, escaped = false;
    char previous = 0;
    auto indent = [&] {
        if (!compact) {
            out += newline;
            out += QByteArray(depth * spaces, ' ');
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
    if (out != input) replaceRange(start, end, out, selected);
    return true;
}
