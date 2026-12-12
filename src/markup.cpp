#include "markup.h"

#include <QSet>

#include <vector>

namespace {
constexpr int MaxDepth = 1000;
constexpr int MaxOutput = 32 * 1024 * 1024;

const QSet<QByteArray> Void = {"area", "base", "br", "col", "embed", "hr", "img", "input", "keygen",
                               "link", "meta", "param", "source", "track", "wbr"};
// Content kept verbatim and never parsed as markup.
const QSet<QByteArray> RawText = {"script", "style", "textarea", "title", "xmp", "iframe",
                                  "noembed", "noframes", "noscript"};
const QSet<QByteArray> Preformatted = {"pre", "listing"};
// Children around which whitespace never renders, so a container made only of
// these may be re-indented. Anything else (inline or unknown) freezes it.
const QSet<QByteArray> Block = {
    "html", "head", "body", "title", "meta", "link", "base", "style", "script", "noscript", "template",
    "address", "article", "aside", "blockquote", "details", "dialog", "dd", "div", "dl", "dt",
    "fieldset", "figcaption", "figure", "footer", "form", "h1", "h2", "h3", "h4", "h5", "h6",
    "header", "hgroup", "hr", "legend", "li", "main", "menu", "nav", "ol", "p", "pre", "section",
    "summary", "table", "caption", "colgroup", "col", "thead", "tbody", "tfoot", "tr", "td", "th",
    "ul", "option", "optgroup", "source", "track", "frameset", "frame", "search"};

bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }
bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

struct Node {
    QByteArray name;
    qsizetype begin = 0, end = 0, innerBegin = 0, innerEnd = 0;
    bool element = false, hasText = false, preserve = false;
    std::vector<int> children;
};

class Parser {
public:
    Parser(const QByteArray &s, bool h) : src(s), html(h) {}

    bool parse(QString &error)
    {
        nodes.push_back({});
        stack.push_back(0);
        const qsizetype n = src.size();
        while (pos < n && error.isEmpty()) {
            if (nodes.size() > 500000) {
                error = "Selecione até 500 mil elementos por vez.";
                return false;
            }
            if (src[pos] != '<' || !markup(error))
                text();
        }
        if (error.isEmpty() && stack.size() > 1) {
            const Node &open = nodes[stack.back()];
            fail(error, open.begin, QStringLiteral("o elemento <%1> não foi fechado (tags de fechamento "
                                                   "omitidas não são suportadas).")
                                        .arg(QString::fromUtf8(open.name)));
        }
        return error.isEmpty();
    }

    std::vector<Node> nodes;

private:
    const QByteArray &src;
    const bool html;
    qsizetype pos = 0;
    std::vector<int> stack;

    void fail(QString &error, qsizetype at, const QString &message) const
    {
        error = QStringLiteral("Linha %1: %2").arg(src.left(at).count('\n') + 1).arg(message);
    }

    bool startsWith(qsizetype at, QByteArrayView prefix, bool caseless = false) const
    {
        const QByteArrayView here = QByteArrayView(src).sliced(at, qMin(prefix.size(), src.size() - at));
        return caseless ? here.compare(prefix, Qt::CaseInsensitive) == 0 : here == prefix;
    }

    Node &parent() { return nodes[stack.back()]; }

    void text()
    {
        const qsizetype start = pos++;
        while (pos < src.size() && src[pos] != '<')
            ++pos;
        for (qsizetype i = start; i < pos; ++i)
            if (!isSpace(src[i])) {
                parent().hasText = true;
                break;
            }
    }

    int leaf(qsizetype begin, qsizetype end, QByteArray name = {})
    {
        Node node;
        node.name = std::move(name);
        node.begin = begin;
        node.end = end;
        nodes.push_back(std::move(node));
        const int index = int(nodes.size() - 1);
        parent().children.push_back(index);
        pos = end;
        return index;
    }

    bool isNameStart(char c) const
    {
        return html ? isAlpha(c) : (isAlpha(c) || c == '_' || c == ':' || uchar(c) >= 0x80);
    }

    QByteArray readName()
    {
        const qsizetype start = pos;
        while (pos < src.size() && !isSpace(src[pos]) && src[pos] != '>' && src[pos] != '/')
            ++pos;
        const QByteArray name = src.mid(start, pos - start);
        return html ? name.toLower() : name;
    }

    // Returns false when '<' is plain text (HTML only). Sets error on bad markup.
    bool markup(QString &error)
    {
        const qsizetype start = pos;
        auto close = [&](QByteArrayView terminator, const QString &what) {
            const qsizetype end = src.indexOf(terminator, pos);
            if (end < 0) {
                fail(error, start, QStringLiteral("%1 sem fechamento.").arg(what));
                return qsizetype(-1);
            }
            return end + terminator.size();
        };
        if (startsWith(pos, "<!--")) {
            pos += 4;
            if (const qsizetype end = close("-->", QStringLiteral("comentário")); end >= 0)
                leaf(start, end);
        } else if (startsWith(pos, "<![CDATA[")) {
            if (const qsizetype end = close("]]>", QStringLiteral("seção CDATA")); end >= 0) {
                leaf(start, end);
                parent().hasText = true;
            }
        } else if (startsWith(pos, "<!DOCTYPE", true)) {
            doctype(error);
        } else if (startsWith(pos, "<!")) {
            fail(error, start, QStringLiteral("declaração \"<!\" não suportada."));
        } else if (startsWith(pos, "<?")) {
            if (const qsizetype end = close(html ? ">" : "?>", QStringLiteral("instrução de processamento"));
                end >= 0)
                leaf(start, end);
        } else if (startsWith(pos, "</")) {
            endTag(error);
        } else if (pos + 1 < src.size() && isNameStart(src[pos + 1])) {
            startTag(error);
        } else if (html) {
            return false;
        } else {
            fail(error, start, QStringLiteral("\"<\" solto no texto; use &lt;."));
        }
        return true;
    }

    void doctype(QString &error)
    {
        const qsizetype start = pos;
        char quote = 0;
        int brackets = 0;
        for (pos += 2; pos < src.size(); ++pos) {
            const char c = src[pos];
            if (quote) {
                if (c == quote)
                    quote = 0;
            } else if (c == '"' || c == '\'') {
                quote = c;
            } else if (c == '[') {
                ++brackets;
            } else if (c == ']') {
                --brackets;
            } else if (c == '>' && brackets <= 0) {
                leaf(start, pos + 1);
                return;
            }
        }
        fail(error, start, QStringLiteral("declaração DOCTYPE sem fechamento."));
    }

    void startTag(QString &error)
    {
        const qsizetype start = pos++;
        QByteArray name = readName();
        bool selfClosing = false, preserve = false;
        while (true) {
            while (pos < src.size() && isSpace(src[pos]))
                ++pos;
            if (pos >= src.size()) {
                fail(error, start, QStringLiteral("tag <%1> sem \">\".").arg(QString::fromUtf8(name)));
                return;
            }
            if (src[pos] == '>')
                break;
            if (src[pos] == '/') {
                if (pos + 1 < src.size() && src[pos + 1] == '>') {
                    selfClosing = true;
                    ++pos;
                    break;
                }
                ++pos;
                continue;
            }
            const qsizetype attrStart = pos;
            while (pos < src.size() && !isSpace(src[pos]) && src[pos] != '=' && src[pos] != '>' && src[pos] != '/')
                ++pos;
            const QByteArray attr = src.mid(attrStart, pos - attrStart);
            while (pos < src.size() && isSpace(src[pos]))
                ++pos;
            if (pos >= src.size() || src[pos] != '=')
                continue;
            ++pos;
            while (pos < src.size() && isSpace(src[pos]))
                ++pos;
            if (pos < src.size() && (src[pos] == '"' || src[pos] == '\'')) {
                const qsizetype end = src.indexOf(src[pos], pos + 1);
                if (end < 0) {
                    fail(error, attrStart, QStringLiteral("valor de atributo sem aspas de fechamento."));
                    return;
                }
                if (!html && attr == "xml:space" && src.mid(pos + 1, end - pos - 1) == "preserve")
                    preserve = true;
                pos = end + 1;
            } else {
                while (pos < src.size() && !isSpace(src[pos]) && src[pos] != '>')
                    ++pos;
            }
        }
        ++pos;  // '>'

        if (html && (Void.contains(name) || selfClosing)) {
            if (selfClosing && !Void.contains(name) && !foreign(name)) {
                fail(error, start, QStringLiteral("<%1/> não fecha o elemento em HTML; use <%1></%1>.")
                                        .arg(QString::fromUtf8(name)));
                return;
            }
            leaf(start, pos, std::move(name));
            return;
        }
        if (selfClosing) {
            leaf(start, pos, std::move(name));
            return;
        }
        if (stack.size() > MaxDepth) {
            fail(error, start, QStringLiteral("aninhamento acima de %1 níveis.").arg(MaxDepth));
            return;
        }
        const qsizetype end = pos;
        const int index = leaf(start, end, std::move(name));
        Node &node = nodes[index];
        node.element = true;
        node.innerBegin = end;
        node.preserve = preserve || (html && Preformatted.contains(node.name));
        stack.push_back(index);
        if (html && RawText.contains(node.name) && !foreign(node.name)) {
            const QByteArray closing = "</" + node.name;
            for (qsizetype at = src.indexOf("</", pos); at >= 0; at = src.indexOf("</", at + 2)) {
                const qsizetype after = at + closing.size();
                if (startsWith(at, closing, true) && (after >= src.size() || isSpace(src[after])
                                                      || src[after] == '>' || src[after] == '/')) {
                    for (qsizetype i = pos; i < at; ++i)
                        if (!isSpace(src[i])) {
                            node.hasText = true;
                            break;
                        }
                    pos = at;
                    return;
                }
            }
            pos = src.size();  // reported as unclosed
        }
    }

    bool foreign(const QByteArray &name) const
    {
        if (name == "svg" || name == "math")
            return true;
        for (const int index : stack)
            if (nodes[index].name == "svg" || nodes[index].name == "math")
                return true;
        return false;
    }

    void endTag(QString &error)
    {
        const qsizetype start = pos;
        pos += 2;
        const QByteArray name = readName();
        while (pos < src.size() && isSpace(src[pos]))
            ++pos;
        if (name.isEmpty() || pos >= src.size() || src[pos] != '>') {
            fail(error, start, QStringLiteral("tag de fechamento malformada."));
            return;
        }
        ++pos;
        if (stack.size() == 1) {
            fail(error, start, QStringLiteral("</%1> sem elemento aberto correspondente.").arg(QString::fromUtf8(name)));
            return;
        }
        Node &node = nodes[stack.back()];
        if (node.name != name) {
            fail(error, start, QStringLiteral("</%1> não corresponde a <%2>, aberto na linha %3 (tags de "
                                              "fechamento omitidas não são suportadas).")
                                   .arg(QString::fromUtf8(name), QString::fromUtf8(node.name))
                                   .arg(src.left(node.begin).count('\n') + 1));
            return;
        }
        node.innerEnd = start;
        node.end = pos;
        stack.pop_back();
    }
};

class Writer {
public:
    Writer(const QByteArray &s, bool h, const std::vector<Node> &n, int spaces) : src(s), html(h), nodes(n)
    {
        const qsizetype nl = src.indexOf('\n'), cr = src.indexOf('\r');
        if (cr >= 0 && (nl < 0 || cr < nl))
            eol = cr + 1 < src.size() && src[cr + 1] == '\n' ? "\r\n" : "\r";
        if (spaces) indent = QByteArray(spaces, ' ');
        else detectIndent();
    }

    bool formattable(const Node &node) const
    {
        if (node.preserve || node.hasText || node.children.empty())
            return false;
        if (html)
            for (const int child : node.children)
                if (!nodes[child].name.isEmpty() && !Block.contains(nodes[child].name))
                    return false;
        return true;
    }

    QByteArray run()
    {
        const Node &root = nodes[0];
        if (!formattable(root))
            return src;
        out.reserve(src.size() + src.size() / 4);
        for (size_t i = 0; i < root.children.size(); ++i) {
            if (i)
                out += eol;
            write(root.children[i], 0);
            if (out.size() > MaxOutput) break;
        }
        if (src.endsWith('\n') || src.endsWith('\r'))
            out += eol;
        return out;
    }

private:
    const QByteArray &src;
    const bool html;
    const std::vector<Node> &nodes;
    QByteArray out, eol = "\n", indent = "  ";

    QByteArrayView slice(qsizetype from, qsizetype to) const { return QByteArrayView(src).sliced(from, to - from); }

    void write(int index, int depth)
    {
        const Node &node = nodes[index];
        if (!node.element || !formattable(node)) {
            out += slice(node.begin, node.end);
            return;
        }
        out += slice(node.begin, node.innerBegin);
        for (const int child : node.children) {
            out += eol;
            out += indent.repeated(depth + 1);
            write(child, depth + 1);
            if (out.size() > MaxOutput) return;
        }
        out += eol;
        out += indent.repeated(depth);
        out += slice(node.innerEnd, node.end);
    }

    // Tabs if most indented markup lines use them, else the smallest space step.
    void detectIndent()
    {
        int tabs = 0, spaced = 0, step = 0;
        for (qsizetype at = 0; at < src.size(); ++at) {
            if (src[at] != '\n')
                continue;
            qsizetype i = at + 1;
            while (i < src.size() && src[i] == ' ')
                ++i;
            if (i < src.size() && src[i] == '\t') {
                tabs += i == at + 1;
            } else if (i < src.size() && src[i] == '<' && i > at + 1) {
                ++spaced;
                const int width = int(i - at - 1);
                step = step ? qMin(step, width) : width;
            }
        }
        if (tabs > spaced)
            indent = "\t";
        else if (step)
            indent = QByteArray(qMin(step, 8), ' ');
    }
};

QByteArray withoutSpace(const QByteArray &bytes)
{
    QByteArray stripped;
    stripped.reserve(bytes.size());
    for (const char c : bytes)
        if (!isSpace(c))
            stripped += c;
    return stripped;
}
}  // namespace

bool formatMarkup(const QByteArray &source, bool html, QByteArray &result, QString &error, int spaces)
{
    error.clear();
    Parser parser(source, html);
    if (!parser.parse(error))
        return false;
    QByteArray formatted = Writer(source, html, parser.nodes, spaces).run();
    if (formatted.size() > MaxOutput) {
        error = "A indentação excederia 32 MiB. Formate uma seleção menor.";
        return false;
    }
    // Safety net: formatting may only ever move whitespace between markup.
    if (formatted != source && withoutSpace(formatted) != withoutSpace(source)) {
        error = QStringLiteral("Falha interna ao formatar; o texto não foi alterado.");
        return false;
    }
    result = std::move(formatted);
    return true;
}
