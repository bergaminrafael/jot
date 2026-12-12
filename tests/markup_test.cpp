#include "markup.h"

#include <QCoreApplication>
#include <QDebug>

#define CHECK(expr) do { if (!(expr)) { qCritical() << __LINE__ << #expr << error << result; return 1; } } while (false)

namespace {
QString error;
QByteArray result;

// Formats and checks that formatting the result again changes nothing.
bool format(const QByteArray &source, bool html, const QByteArray &expected)
{
    if (!formatMarkup(source, html, result, error) || result != expected)
        return false;
    QByteArray again;
    return formatMarkup(result, html, again, error) && again == result;
}

bool rejects(const QByteArray &source, bool html, const QString &fragment)
{
    result = "intacto";
    return !formatMarkup(source, html, result, error) && result == "intacto" && error.contains(fragment);
}
}  // namespace

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);

    // XML: declaration, entities, quotes, comments, empty and mixed content.
    CHECK(format("<?xml version=\"1.0\"?>\n<a><b x='1 > 0' y=\"&quot;\">t &amp; u</b><c/><!-- nota --><d>  </d>"
                 "<e><f/>\n</e><p>Olá <i>mundo</i>\n   fim</p></a>\n",
                 false,
                 "<?xml version=\"1.0\"?>\n<a>\n  <b x='1 > 0' y=\"&quot;\">t &amp; u</b>\n  <c/>\n  <!-- nota -->\n"
                 "  <d>  </d>\n  <e>\n    <f/>\n  </e>\n  <p>Olá <i>mundo</i>\n   fim</p>\n</a>\n"));
    // CRLF, no final newline, tab indentation detected, multi-line tag kept.
    CHECK(format("<r>\r\n\t<a\r\n   k=\"v\"><b/></a></r>", false,
                 "<r>\r\n\t<a\r\n   k=\"v\">\r\n\t\t<b/>\r\n\t</a>\r\n</r>"));
    // Four-space indentation detected; xml:space and CDATA preserved.
    CHECK(format("<r>\n    <s xml:space=\"preserve\"><x/>  <y/></s><c><![CDATA[ <a> ]]><z/></c>\n</r>\n", false,
                 "<r>\n    <s xml:space=\"preserve\"><x/>  <y/></s>\n    <c><![CDATA[ <a> ]]><z/></c>\n</r>\n"));
    // DOCTYPE with internal subset, processing instructions, namespaces.
    CHECK(format("<!DOCTYPE r [<!ENTITY e \"]>\">]><?pi a?><n:r xmlns:n=\"u\"><n:a>&e;</n:a></n:r>", false,
                 "<!DOCTYPE r [<!ENTITY e \"]>\">]>\n<?pi a?>\n<n:r xmlns:n=\"u\">\n  <n:a>&e;</n:a>\n</n:r>"));
    // Already formatted or nothing to format: unchanged.
    CHECK(format("<a>\n  <b/>\n</a>\n", false, "<a>\n  <b/>\n</a>\n"));
    CHECK(format("texto solto", false, "texto solto"));
    CHECK(format("", false, ""));

    // HTML: void elements, raw text, pre, inline containers left alone.
    const QByteArray page =
        "<!doctype html><HTML lang=pt><head><meta charset=utf-8><title> Título </title>"
        "<script>if (a < b && s == \"</div>\") x();</script><style>p > a { }</style></head>"
        "<body><div class=a><p>Um <b>dois</b> três</p><pre>\n  código\n</pre><br></div>"
        "<ul><li>1</li><li><span>a</span> <span>b</span></li></ul><p>a < b &nbsp;</p>"
        "<div><svg><rect/><circle /></svg></div></BODY></html>";
    CHECK(format(page, true,
                 "<!doctype html>\n<HTML lang=pt>\n  <head>\n    <meta charset=utf-8>\n    <title> Título </title>\n"
                 "    <script>if (a < b && s == \"</div>\") x();</script>\n    <style>p > a { }</style>\n  </head>\n"
                 "  <body>\n    <div class=a><p>Um <b>dois</b> três</p><pre>\n  código\n</pre><br></div>\n"
                 "    <ul>\n      <li>1</li>\n      <li><span>a</span> <span>b</span></li>\n    </ul>\n"
                 "    <p>a < b &nbsp;</p>\n    <div><svg><rect/><circle /></svg></div>\n  </BODY>\n</html>"));
    CHECK(format("<div><span>a</span> <span>b</span></div>\n", true, "<div><span>a</span> <span>b</span></div>\n"));
    CHECK(format("<div><!--[if IE]><p>x</p><![endif]--><section><p>x</p></section></div>", true,
                 "<div>\n  <!--[if IE]><p>x</p><![endif]-->\n  <section>\n    <p>x</p>\n  </section>\n</div>"));

    // Unsupported or malformed input is rejected and result left untouched.
    CHECK(rejects("<a><b></a>", false, "Linha 1: </a> não corresponde a <b>"));
    CHECK(rejects("<a>\n<b>", false, "Linha 2: o elemento <b> não foi fechado"));
    CHECK(rejects("</a>", false, "sem elemento aberto"));
    CHECK(rejects("<a><!-- x </a>", false, "comentário sem fechamento"));
    CHECK(rejects("<a>1 < 2</a>", false, "\"<\" solto"));
    CHECK(rejects("<a x=\"1></a>", false, "aspas"));
    CHECK(rejects("<a><![CDATA[x</a>", false, "CDATA"));
    CHECK(rejects("<!ELEMENT a ANY>", false, "não suportada"));
    CHECK(rejects("<ul><li>1<li>2</ul>", true, "omitidas"));
    CHECK(rejects("<div/>", true, "<div/> não fecha"));
    CHECK(rejects("<script>x", true, "<script> não foi fechado"));
    CHECK(rejects("<p></br></p>", true, "</br> não corresponde"));
    return 0;
}
