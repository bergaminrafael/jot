#include "lines.h"

#include <QCoreApplication>

#define CHECK(expr) do { if (!(expr)) qFatal("line %d: %s", __LINE__, #expr); } while (0)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto run = transformTextLines;
    const auto all = {LineOp::Sort, LineOp::SortDescending, LineOp::Unique,
                      LineOp::RemoveBlank, LineOp::TrimEnd, LineOp::Reverse};

    for (auto op : all) {
        CHECK(run({}, op).isEmpty());
        CHECK(run("único", op) == "único");
        CHECK(run("único\n", op) == "único\n");
        CHECK(run("único\r\n", op) == "único\r\n");
    }

    // Code point order, independent of the locale; prefixes come first.
    CHECK(run("é\nab\nz\na\nB\n10\n2", LineOp::Sort) == "10\n2\nB\na\nab\nz\né");
    CHECK(run("é\nab\nz\na\nB\n10\n2", LineOp::SortDescending) == "é\nz\nab\na\nB\n2\n10");
    CHECK(run("b\r\n\r\na\r\n", LineOp::Sort) == "\r\na\r\nb\r\n");
    CHECK(run("b\r\na", LineOp::Sort) == "a\r\nb");
    CHECK(run("b\n\n", LineOp::Sort) == "\nb\n");

    CHECK(run("b\na\nb\nA\na \na\n", LineOp::Unique) == "b\na\nA\na \n");
    CHECK(run("é\r\ne\xcc\x81\r\né", LineOp::Unique) == "é\r\ne\xcc\x81");
    CHECK(run("a\r\na\n", LineOp::Unique) == "a\r\n");
    CHECK(run("\n\n\n", LineOp::Unique) == "\n");

    CHECK(run("\n a \n \t\n\v\f\nb\n\n", LineOp::RemoveBlank) == " a \nb\n");
    CHECK(run("a\r\n  \r\nb", LineOp::RemoveBlank) == "a\r\nb");
    CHECK(run("a\n  ", LineOp::RemoveBlank) == "a");
    CHECK(run(" \r\n\t\r\n", LineOp::RemoveBlank).isEmpty());
    CHECK(run("   ", LineOp::RemoveBlank).isEmpty());
    CHECK(run("\n", LineOp::RemoveBlank).isEmpty());
    CHECK(run(" \n", LineOp::RemoveBlank) == " \n");

    CHECK(run("  olá \t\n  \nfim  ", LineOp::TrimEnd) == "  olá\n\nfim ");
    CHECK(run("a \r\nb\t\r\n", LineOp::TrimEnd) == "a\r\nb\r\n");
    CHECK(run("   ", LineOp::TrimEnd).isEmpty());
    CHECK(run("  \n", LineOp::TrimEnd) == "\n");

    CHECK(run("1\n2\n3", LineOp::Reverse) == "3\n2\n1");
    CHECK(run("1\r\n2\r\n\r\n", LineOp::Reverse) == "\r\n2\r\n1\r\n");
    CHECK(run("\na", LineOp::Reverse) == "a\n");

    // A CR without LF is content, not a line ending.
    CHECK(run("b\rc\na", LineOp::Sort) == "a\nb\rc");
}
