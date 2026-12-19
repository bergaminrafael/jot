#include "editor.h"
#include "comparison.h"
#include <QDialog>
#include <QScrollBar>
#include "files.h"
#include "style.h"
#include "window.h"

#include <QClipboard>
#include <QMenu>
#include <QMessageBox>
#include <QSaveFile>
#include <QPushButton>
#include <QSplitter>
#include <QStandardPaths>
#include <QProcess>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QFileSystemModel>
#include <QLabel>
#include <QTabBar>
#include <QTextEdit>
#include <QToolButton>
#include <QTemporaryDir>
#include <QTest>
#include <QSignalSpy>

class EditorTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { Style::apply(*qApp); }

    void editorTheme() {
        QVERIFY(!qApp->styleSheet().contains('@'));
        QCOMPARE(qApp->palette().color(QPalette::Base), Theme::base);
        QCOMPARE(qApp->palette().color(QPalette::Highlight), Theme::highlightMed);

        Editor editor({}, {});
        auto color = [&editor](unsigned message, int style = 0) {
            const auto bgr = editor.SendScintilla(message, style);
            return QColor(bgr & 255, (bgr >> 8) & 255, (bgr >> 16) & 255);
        };
        for (const auto &language : Editor::languages()) {
            editor.setLanguage(language);
            QCOMPARE(color(Editor::SCI_STYLEGETBACK, Editor::STYLE_DEFAULT), Theme::base);
            QCOMPARE(color(Editor::SCI_GETCARETLINEBACK), Theme::highlightLow);
            QCOMPARE(color(Editor::SCI_GETCARETFORE), Theme::rose);
            QCOMPARE(color(Editor::SCI_GETADDITIONALCARETFORE), Theme::rose);
        }

        editor.setLanguage("JSON");
        const QByteArray json = R"({"key":"value","n":42,"ok":true})";
        editor.setText(json);
        editor.SendScintilla(Editor::SCI_COLOURISE, 0UL, -1L);
        auto token = [&](const char *word) {
            const auto style = editor.SendScintilla(Editor::SCI_GETSTYLEAT, int(json.indexOf(word)));
            return color(Editor::SCI_STYLEGETFORE, style);
        };
        QCOMPARE(token("key"), Theme::iris);
        QCOMPARE(token("value"), Theme::gold);
        QCOMPARE(token("42"), Theme::rose);
        QCOMPARE(token("true"), Theme::foam);
    }

    void text() {
        TabState tab;
        tab.content = "çã\r\nçã\r\nabc\r\n";
        Editor editor(tab, {});
        QCOMPARE(editor.data(), tab.content);
        QString error;
        QCOMPARE(editor.search({"çã"}, SearchAction::Next, error), 1);
        QCOMPARE(editor.selectedText(), QString("çã"));
        editor.selectNext();
        QCOMPARE(editor.SendScintilla(Editor::SCI_GETSELECTIONS), 2);
        editor.SendScintilla(Editor::SCI_SETEMPTYSELECTION, 0);
        QVERIFY(editor.transformLines(LineOp::Unique, error));
        QCOMPARE(editor.data(), QByteArray("çã\r\nabc\r\n"));
        QVERIFY(editor.transformLines(LineOp::Sort, error));
        QCOMPARE(editor.data(), QByteArray("abc\r\nçã\r\n"));
        editor.undo();
        QCOMPARE(editor.data(), QByteArray("çã\r\nabc\r\n"));
        editor.undo();
        QCOMPARE(editor.data(), tab.content);
        editor.setLanguage("JSON");
        editor.setLanguage("SQL");
        editor.setLanguage("Texto simples");
        QCOMPARE(editor.data(), tab.content);
    }

    void searchReplace() {
        Editor e({}, {});
        QString error;
        e.setText("á 🍊 Nº42\r\nnº01 Nº15");
        e.setCursorPosition(0, 0);
        const Search regex{R"(nº(\d+))", true};
        QCOMPARE(e.search(regex, SearchAction::Next, error), 1);
        QCOMPARE(e.selectedText(), QString("Nº42"));
        QCOMPARE(e.search(regex, SearchAction::Previous, error), 1);
        QCOMPARE(e.selectedText(), QString("Nº15"));
        QCOMPARE(e.search(regex, SearchAction::Previous, error), 1);
        QCOMPARE(e.selectedText(), QString("nº01"));
        QCOMPARE(e.search(regex, SearchAction::Replace, error, "[$1]"), 1);
        QCOMPARE(e.text(), QString("á 🍊 Nº42\r\n[01] Nº15"));
        QCOMPARE(e.selectedText(), QString("Nº15"));
        e.undo();
        QCOMPARE(e.search(regex, SearchAction::ReplaceAll, error, "$1!"), 3);
        QCOMPARE(e.text(), QString("á 🍊 42!\r\n01! 15!"));
        e.undo();
        QCOMPARE(e.search({"Nº", false, true}, SearchAction::ReplaceAll, error, "$1"), 2);
        QCOMPARE(e.text(), QString("á 🍊 $142\r\nnº01 $115"));
        e.undo();
        QCOMPARE(e.search({"[", true}, SearchAction::ReplaceAll, error, "x"), -1);
        QVERIFY(!error.isEmpty());
        QCOMPARE(e.search(regex, SearchAction::ReplaceAll, error, "$9"), -1);
        QCOMPARE(e.text(), QString("á 🍊 Nº42\r\nnº01 Nº15"));
        e.setCursorPosition(0, 0);
        const Search anchor{"^", true};
        QCOMPARE(e.search(anchor, SearchAction::Next, error), 1);
        QCOMPARE(e.SendScintilla(Editor::SCI_GETCURRENTPOS), 0);
        QCOMPARE(e.search(anchor, SearchAction::Next, error), 1);
        QCOMPARE(e.SendScintilla(Editor::SCI_GETCURRENTPOS), QByteArray("á 🍊 Nº42\r\n").size());
        QCOMPARE(e.search(anchor, SearchAction::ReplaceAll, error, "> "), 2);
        QCOMPARE(e.text(), QString("> á 🍊 Nº42\r\n> nº01 Nº15"));
        e.setText("água");
        e.setCursorPosition(0, 0);
        QCOMPARE(e.search({"água"}, SearchAction::Next, error), 1);
        QCOMPARE(e.search({"água"}, SearchAction::Replace, error, QString(5000, 'a')), 1);
        QCOMPARE(e.length(), 5000);
        e.undo();
        QCOMPARE(e.text(), QString("água"));
    }

    void replacementLimits() {
        Editor e({}, {});
        QString error;
        e.setText(QString(5000, 'a'));
        e.setCursorPosition(0, 0);
        QCOMPARE(e.search({"(a|b)+", true}, SearchAction::Next, error), 1);
        QCOMPARE(e.selectedText().size(), 5000);
        e.setText("prefixo ação — 🍎 fim");
        e.setCursorPosition(0, 17);
        const auto caret = e.SendScintilla(Editor::SCI_GETCURRENTPOS);
        QCOMPARE(e.search({"ação"}, SearchAction::ReplaceAll, error, "açúcar"), 1);
        QCOMPARE(e.text(), QString("prefixo açúcar — 🍎 fim"));
        QCOMPARE(e.SendScintilla(Editor::SCI_GETCURRENTPOS), caret + 2);
        e.undo();
        QCOMPARE(e.text(), QString("prefixo ação — 🍎 fim"));
        QCOMPARE(e.search({"🍎"}, SearchAction::ReplaceAll, error, "🍏"), 1);
        QCOMPARE(e.text(), QString("prefixo ação — 🍏 fim"));
        e.undo();
        QCOMPARE(e.text(), QString("prefixo ação — 🍎 fim"));
    }

    void replaceUi() {
        QTemporaryDir dir;
        Window window(dir.path());
        QVERIFY(window.start());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto *e = window.current();
        e->setText("a a");
        e->setCursorPosition(0, 0);
        QTest::keyClick(e, Qt::Key_H, Qt::ControlModifier);
        auto *query = window.findChild<QLineEdit *>("query");
        auto *into = window.findChild<QLineEdit *>("replacement");
        QVERIFY(query->isVisible() && into->isVisible());
        QTest::keyClicks(query, "a");
        QTest::keyClick(query, Qt::Key_Return);
        QCOMPARE(e->selectedText(), QString("a"));
        QTest::keyClick(query, Qt::Key_Tab);
        QCOMPARE(QApplication::focusWidget(), into);
        QTest::keyClicks(into, "teste");
        QTest::keyClick(into, Qt::Key_Return);
        QCOMPARE(e->text(), QString("teste a"));
        QCOMPARE(e->selectedText(), QString("a"));
        into->setText("fruta");
        auto *all = window.findChild<QToolButton *>("replaceAll");
        QVERIFY(all);
        QTest::mouseClick(all, Qt::LeftButton);
        QCOMPARE(e->text(), QString("teste fruta"));
        e->undo();
        QCOMPARE(e->text(), QString("teste a"));
        QTest::keyClick(into, Qt::Key_Escape);
        QVERIFY(!query->isVisible());
    }

    void compare() {
        auto same = compareText("abc", "abc");
        QVERIFY2(same.error.isEmpty(), qPrintable(same.error));
        QVERIFY(same.changes.isEmpty());
        QCOMPARE(same.left.text, QByteArray("abc"));
        auto result = compareText("um\ndois\ntrês\nquatro\n", "zero\num\nII\nIII\nquatro\nfim\n");
        QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
        QCOMPARE(result.changes, QVector<int>({0, 2, 5}));
        QCOMPARE(result.fullRows, QVector<int>({0, 5}));
        QCOMPARE(result.left.text, QByteArray("\num\ndois\ntrês\nquatro\n"));
        QCOMPARE(result.right.text, QByteArray("zero\num\nII\nIII\nquatro\nfim"));
        QCOMPARE(result.left.numbers, QVector<int>({0, 1, 2, 3, 4, 0}));
        auto removed = compareText("a\nb", "");
        QCOMPARE(removed.right.numbers, QVector<int>({0, 0}));
        QCOMPARE(removed.left.text, QByteArray("a\nb"));
        QVERIFY(!compareText("a\n", "a").changes.isEmpty());
        QVERIFY(!compareText("a\r\n", "a\n").changes.isEmpty());
    }

    void inlineDiff() {
        const auto d = compareText("á 123 e 🍎 fim\n", "á 143 e 🍏 fim\n");
        QVERIFY(d.fullRows.isEmpty());
        for (auto *side : {&d.left, &d.right}) {
            QCOMPARE(side->highlights.size(), 2);
            QCOMPARE(side->highlights[0].start, QByteArray("á 1").size());
            QCOMPARE(side->highlights[0].length, 1);
            QCOMPARE(side->highlights[1].start, QByteArray("á 123 e ").size());
            QCOMPARE(side->highlights[1].length, 4);
        }
        const auto inserted = compareText("um fim", "um novo fim");
        QVERIFY(inserted.left.highlights.isEmpty());
        QCOMPARE(inserted.right.highlights.size(), 1);
        auto span = inserted.right.highlights.first();
        QCOMPARE(inserted.right.text.mid(span.start, span.length), QByteArray("novo "));
        const auto large = compareText(QByteArray(50000, 'a') + "fim", QByteArray(50000, 'b') + "fim");
        QCOMPARE(large.left.highlights.size(), 1);
        QCOMPARE(large.left.highlights.first().length, 50000);
    }

    void compareUi() {
        QWidget parent;
        parent.resize(930, 540);
        TabState left, right;
        left.title = "pedidos.csv";
        right.title = "Rascunho 1";
        left.content = "produto,valor\ncaderno,69.90\ncaneta,24.50\nlápis,6.50\n";
        right.content = "produto,valor\ncaderno,64.90\ncaneta,24.50\nborracha,3.00\nlápis,6.50\n";
        for (int i = 0; i < 50; ++i) {
            left.content += QByteArray::number(i) + ",0\n";
            right.content += QByteArray::number(i) + ",0\n";
        }
        Editor a(left, {}), b(right, {});
        showComparison(&parent, a, b, 15);
        auto *dialog = parent.findChild<QDialog *>();
        QVERIFY(dialog);
        auto *status = dialog->findChild<QLabel *>("compareStatus");
        QTRY_COMPARE(status->text(), QString("Alteração 1 de 2"));
        const auto panes = dialog->findChildren<QsciScintilla *>();
        QCOMPARE(panes.size(), 2);
        QVERIFY(panes[0]->isReadOnly() && panes[1]->isReadOnly());
        const int digit = left.content.indexOf("69.90") + 1;
        for (auto *pane : panes) {
            QCOMPARE(pane->SendScintilla(Editor::SCI_INDICATORVALUEAT, 8, digit), 1);
            QCOMPARE(pane->SendScintilla(Editor::SCI_INDICATORVALUEAT, 8, digit - 1), 0);
            QCOMPARE(pane->SendScintilla(Editor::SCI_INDICATORVALUEAT, 8, digit + 1), 0);
        }
        QTest::keyClick(dialog, Qt::Key_F7);
        QCOMPARE(status->text(), QString("Alteração 2 de 2"));
        auto dest = qEnvironmentVariable("JOT_SCREENSHOTS");
        if (!dest.isEmpty()) QVERIFY(dialog->grab().save(dest + "/diff.png"));
        panes[0]->setFirstVisibleLine(10);
        QTRY_COMPARE(panes[1]->firstVisibleLine(), 10);
        panes[1]->setFirstVisibleLine(20);
        QTRY_COMPARE(panes[0]->firstVisibleLine(), 20);
        dialog->close();
    }

    void compareEmpty() {
        QWidget parent;
        Editor a({}, {}), b({}, {});
        showComparison(&parent, a, b, 15);
        auto *dialog = parent.findChild<QDialog *>();
        QVERIFY(dialog);
        auto *status = dialog->findChild<QLabel *>("compareStatus");
        QVERIFY(status);
        QTRY_COMPARE(status->text(), QString("Os textos são idênticos."));
        int visible = 0;
        for (auto *button : dialog->findChildren<QToolButton *>())
            if (button->isVisible()) ++visible;
        QCOMPARE(visible, 1);
        dialog->close();
    }

    void lineCommands() {
        QTemporaryDir dir;
        Window window(dir.path());
        QVERIFY(window.start());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto *e = window.current();
        e->setText("antes\r\nb\r\na\r\ndepois");
        e->setSelection(1, 0, 3, 0);
        QString error;
        QVERIFY(e->transformLines(LineOp::Sort, error));
        QCOMPARE(e->data(), QByteArray("antes\r\na\r\nb\r\ndepois"));
        QCOMPARE(e->selectedText(), QString("a\r\nb\r\n"));
        e->undo();
        QCOMPARE(e->data(), QByteArray("antes\r\nb\r\na\r\ndepois"));
        e->setText("a\nb\nc");
        e->setCursorPosition(1, 0);
        QTest::keyClick(e, Qt::Key_Up, Qt::AltModifier);
        QCOMPARE(e->data(), QByteArray("b\na\nc"));
        QTest::keyClick(e, Qt::Key_Down, Qt::AltModifier);
        QCOMPARE(e->data(), QByteArray("a\nb\nc"));
        QTest::keyClick(e, Qt::Key_D, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(e->data(), QByteArray("a\nb\nb\nc"));
    }

    void surroundSelection() {
        Editor editor({}, {});
        for (auto pair : QStringList{"\"\"", "''", "[]", "()", "{}", "``"}) {
            editor.setText("já café ☕");
            editor.setSelection(0, 7, 0, 3);
            QTest::keyClicks(&editor, pair.first(1));
            QCOMPARE(editor.text(), QString("já ") + pair[0] + QString("café") + pair[1] + " ☕");
            QCOMPARE(editor.selectedText(), QString("café"));
            QCOMPARE(editor.SendScintilla(Editor::SCI_GETCURRENTPOS), 5);
            editor.undo();
            QCOMPARE(editor.text(), QString("já café ☕"));
        }
        editor.setText("um\r\ndois");
        editor.selectAll();
        QInputMethodEvent commit;
        commit.setCommitString("'");
        QApplication::sendEvent(&editor, &commit);
        QCOMPARE(editor.data(), QByteArray("'um\r\ndois'"));
        QTest::keyClicks(&editor, "(");
        QCOMPARE(editor.data(), QByteArray("'(um\r\ndois)'"));
        editor.setText("");
        QTest::keyClicks(&editor, "['");
        QCOMPARE(editor.data(), QByteArray("['"));
    }

    void mixedSelections() {
        Editor editor({}, {});
        editor.setText("um dois");
        editor.setSelection(0, 0, 0, 2);
        editor.SendScintilla(Editor::SCI_ADDSELECTION, 7, 7);
        QTest::keyClicks(&editor, "[");
        QCOMPARE(editor.text(), QString("[um] dois["));
        QTest::keyClicks(&editor, "x");
        QCOMPARE(editor.text(), QString("[x] dois[x"));
        editor.undo();
        editor.undo();
        QCOMPARE(editor.text(), QString("um dois"));
    }

    void wordSelection() {
        Editor editor({}, {});
        editor.setText("ação   verde\tazul");
        editor.setCursorPosition(0, 0);
        const auto word = Qt::ControlModifier | Qt::ShiftModifier;
        QTest::keyClick(&editor, Qt::Key_Right, word);
        QCOMPARE(editor.selectedText(), QString("ação"));
        QTest::keyClick(&editor, Qt::Key_Right, word);
        QCOMPARE(editor.selectedText(), QString("ação   verde"));
        editor.setCursorPosition(0, 12);
        QTest::keyClick(&editor, Qt::Key_Left, word);
        QCOMPARE(editor.selectedText(), QString("verde"));
        editor.setCursorPosition(0, 0);
        QTest::keyClick(&editor, Qt::Key_Right, Qt::ControlModifier);
        QCOMPARE(editor.SendScintilla(Editor::SCI_GETCURRENTPOS), QByteArray("ação   ").size());
    }

    void columnEditing() {
        Editor editor({}, {});
        editor.resize(600, 400);
        editor.show();
        QVERIFY(QTest::qWaitForWindowActive(&editor));
        editor.setText("um A\ndois B\ntrês C");
        editor.setCursorPosition(0, 0);
        for (int i = 0; i < 2; ++i)
            QTest::keyClick(&editor, Qt::Key_Down, Qt::AltModifier | Qt::ShiftModifier);
        QCOMPARE(editor.SendScintilla(Editor::SCI_GETSELECTIONS), 3);
        QTest::keyClick(&editor, Qt::Key_Right, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(editor.SendScintilla(Editor::SCI_GETSELECTIONS), 3);
        QTest::keyClicks(&editor, "[");
        QCOMPARE(editor.text(), QString("[um] A\n[dois] B\n[três] C"));
        QTest::keyClicks(&editor, "x");
        QCOMPARE(editor.text(), QString("[x] A\n[x] B\n[x] C"));
        QTest::keyClick(&editor, Qt::Key_Left, Qt::ShiftModifier);
        QTest::keyClick(&editor, Qt::Key_Delete);
        QCOMPARE(editor.text(), QString("[] A\n[] B\n[] C"));
        QTest::keyClick(&editor, Qt::Key_End);
        QTest::keyClick(&editor, Qt::Key_Backspace);
        QCOMPARE(editor.text(), QString("[] \n[] \n[] "));
        QTest::keyClick(&editor, Qt::Key_Escape);
        QCOMPARE(editor.SendScintilla(Editor::SCI_GETSELECTIONS), 1);
    }

    void mouseCursors() {
        Editor editor({}, {});
        editor.resize(600, 400);
        editor.show();
        QVERIFY(QTest::qWaitForWindowActive(&editor));
        editor.setText("a b\nc d\ne f");
        const auto point = [&](int pos) {
            return QPoint(editor.SendScintilla(Editor::SCI_POINTXFROMPOSITION, 0, pos),
                          editor.SendScintilla(Editor::SCI_POINTYFROMPOSITION, 0, pos) + 5);
        };
        auto *view = editor.viewport();
        QTest::mouseClick(view, Qt::LeftButton, Qt::NoModifier, point(8));
        for (int pos : {2, 4, 4})
            QTest::mouseClick(view, Qt::LeftButton, Qt::ControlModifier, point(pos));
        QCOMPARE(editor.SendScintilla(Editor::SCI_GETSELECTIONS), 2);
        QTest::keyClick(&editor, Qt::Key_Right, Qt::ShiftModifier);
        QTest::keyClicks(&editor, "\"");
        QCOMPARE(editor.text(), QString("a \"b\"\nc d\n\"e\" f"));
        QCOMPARE(editor.SendScintilla(Editor::SCI_GETCURRENTPOS), 4);
        editor.undo();
        QCOMPARE(editor.text(), QString("a b\nc d\ne f"));
        for (auto mod : {Qt::ControlModifier, Qt::AltModifier}) {
            editor.setText("a b\nc d\ne f");
            QTest::mousePress(view, Qt::LeftButton, mod, point(0));
            QMouseEvent move(QEvent::MouseMove, point(8), view->mapToGlobal(point(8)),
                             Qt::NoButton, Qt::LeftButton, mod);
            QApplication::sendEvent(view, &move);
            QTest::mouseRelease(view, Qt::LeftButton, mod, point(8));
            QCOMPARE(editor.SendScintilla(Editor::SCI_GETSELECTIONS), 3);
            QTest::keyClicks(&editor, "!");
            QTest::keyClick(&editor, Qt::Key_Right, Qt::ShiftModifier);
            QTest::keyClicks(&editor, "z");
            QCOMPARE(editor.text(), QString("!z b\n!z d\n!z f"));
        }
    }

    void multipleOccurrences() {
        Editor editor({}, {});
        editor.setText("abc abc");
        editor.setCursorPosition(0, 0);
        for (int i = 0; i < 2; ++i)
            QTest::keyClick(&editor, Qt::Key_D, Qt::ControlModifier);
        QTest::keyClicks(&editor, "(");
        QCOMPARE(editor.text(), QString("(abc) (abc)"));
        QTest::keyClick(&editor, Qt::Key_Left);
        QTest::keyClick(&editor, Qt::Key_D, Qt::ControlModifier);
        QTest::keyClicks(&editor, "xyz");
        QCOMPARE(editor.text(), QString("(xyz) (xyz)"));
    }

    void markup() {
        Editor editor({}, {});
        QString error;
        editor.setText("<html><body><p>Olá <b>mundo</b></p></body></html>");
        QVERIFY(editor.format({}, false, error));
        QCOMPARE(editor.text(), QString("<html>\n  <body>\n    <p>Olá <b>mundo</b></p>\n  </body>\n</html>"));
        editor.undo();
        QCOMPARE(editor.text(), QString("<html><body><p>Olá <b>mundo</b></p></body></html>"));
        editor.setLanguage("XML");
        editor.setText("á <a><b/></a> fim");
        editor.setSelection(0, 2, 0, 13);
        QVERIFY(editor.format({}, false, error));
        QCOMPARE(editor.text(), QString("á <a>\n  <b/>\n</a> fim"));
        QCOMPARE(editor.selectedText(), QString("<a>\n  <b/>\n</a>"));
        editor.setText("<a><b></a>");
        QVERIFY(!editor.format({}, false, error));
        QCOMPARE(editor.text(), QString("<a><b></a>"));
    }

    void json() {
        const QByteArray raw = "{\"z\":9007199254740993,\"a\":1.200,\"x\":[\"🥭\",\"a \\\" b\",{},[]],\"a\":2}";
        TabState state;
        state.content = raw;
        Editor editor(state, {});
        QString error;
        QVERIFY(editor.format("JSON", false, error));
        QVERIFY(editor.data().startsWith("{\n  \"z\": 9007199254740993,\n  \"a\": 1.200,"));
        QVERIFY(editor.format("JSON", true, error));
        QCOMPARE(editor.data(), raw);
        editor.undo();
        editor.undo();
        QCOMPARE(editor.data(), raw);
        editor.setText("antes [1,2] fim");
        editor.setSelection(0, 6, 0, 11);
        QVERIFY(editor.format("JSON", false, error));
        QCOMPARE(editor.data(), QByteArray("antes [\n  1,\n  2\n] fim"));
        editor.setText("incompleto {");
        QVERIFY(!editor.format("JSON", false, error));
        QCOMPARE(editor.data(), QByteArray("incompleto {"));
    }

    void ruff() {
        if (QStandardPaths::findExecutable("ruff").isEmpty() &&
            QStandardPaths::findExecutable("ruff", {QDir::home().filePath(".local/bin")}).isEmpty()) {
            Editor editor({}, {});
            editor.setText("x=1");
            QString error;
            editor.formatPython([&](const QString &message) { error = message; });
            QVERIFY(error.contains("Ruff não encontrado"));
            QCOMPARE(editor.data(), QByteArray("x=1"));
            return;
        }
        QTemporaryDir dir;
        QFile config(dir.filePath("ruff.toml"));
        QVERIFY(config.open(QIODevice::WriteOnly));
        config.write("[format]\nquote-style = 'single'\n");
        config.close();
        QFile source(dir.filePath("meu arquivo.py"));
        const QByteArray raw = "def teste(a,b):\n  return \"olá\",a+b\n";
        QVERIFY(source.open(QIODevice::WriteOnly));
        source.write(raw);
        source.close();
        Window window(dir.path());
        QVERIFY(window.start({source.fileName()}));
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto *e = window.current();
        QCOMPARE(e->tab.language, QString("Python"));
        QTest::keyClick(e, Qt::Key_F, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_COMPARE(e->data(), QByteArray("def teste(a, b):\n    return 'olá', a + b\n"));
        QVERIFY(source.open(QIODevice::ReadOnly));
        QCOMPARE(source.readAll(), raw);
        e->undo();
        QCOMPARE(e->data(), raw);
        e->setSpaces(2);
        QString error;
        auto report = [&error](const QString &message) { error = message; };
        e->formatPython(report);
        QTRY_VERIFY(e->findChildren<QProcess *>().isEmpty());
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(e->data(), QByteArray("def teste(a, b):\n  return 'olá', a + b\n"));

        Editor draft({}, {});
        draft.setText("á =   1\r\nb=   2\r\n");
        draft.setSelection(1, 0, 1, 6);
        draft.formatPython(report);
        QTRY_VERIFY(draft.findChildren<QProcess *>().isEmpty());
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(draft.data(), QByteArray("á =   1\r\nb = 2\r\n"));
        draft.setText("def (");
        draft.formatPython(report);
        QTRY_VERIFY(!error.isEmpty());
        QCOMPARE(draft.data(), QByteArray("def ("));
        error.clear();
        draft.setText("abc= 1");
        draft.formatPython(report);
        draft.setText("abc= 12");
        QTRY_VERIFY(error.contains("mudou"));
        QCOMPARE(draft.data(), QByteArray("abc= 12"));
    }

    void longLinePositions() {
        TabState state;
        state.content = QByteArray("AbX 5.,9").repeated(2048) + "á😀";
        Editor editor(state, {});
        editor.resize(680, 350);
        editor.show();
        QVERIFY(QTest::qWaitForWindowActive(&editor));
        for (int pos : {0, 99, 15555, 16384, 16386, 16390}) {
            editor.SendScintilla(Editor::SCI_GOTOPOS, pos);
            qApp->processEvents();
            const int x = editor.SendScintilla(Editor::SCI_POINTXFROMPOSITION, 0, pos);
            const int y = editor.SendScintilla(Editor::SCI_POINTYFROMPOSITION, 0, pos);
            QCOMPARE(editor.SendScintilla(Editor::SCI_POSITIONFROMPOINT, x, y + 4), pos);
        }
    }

    void copyLine() {
        TabState state;
        state.content = "olá\r\n  maçã 🍎\r\nfim";
        Editor editor(state, {});
        editor.setCursorPosition(1, 4);
        QTest::keyClick(&editor, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(qApp->clipboard()->text(), QString("  maçã 🍎\r\n"));
        QVERIFY(!editor.hasSelectedText());
        int line, column;
        editor.getCursorPosition(&line, &column);
        QCOMPARE(line, 1);
        QCOMPARE(column, 4);
        editor.setSelection(1, 2, 1, 6);
        QTest::keyClick(&editor, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(qApp->clipboard()->text(), QString("maçã"));
        editor.setCursorPosition(2, 2);
        QTest::keyClick(&editor, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(qApp->clipboard()->text(), QString("fim\r\n"));
        QVERIFY(!editor.dirty);
    }

    void palette() {
        QTemporaryDir dir;
        Window window(dir.path());
        QVERIFY(window.start());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto *e = window.current();
        auto *input = window.findChild<QLineEdit *>("commandQuery");
        auto *list = window.findChild<QListWidget *>("commandResults");
        auto *tabs = window.findChild<QTabBar *>();
        QVERIFY(input && list && tabs);
        e->setText("gato gato");
        e->setSelection(0, 0, 0, 4);
        e->selectNext();
        const auto shortcut = Qt::ControlModifier | Qt::ShiftModifier;
        QTest::keyClick(e, Qt::Key_P, shortcut);
        QVERIFY(input->isVisible() && input->hasFocus());
        QCOMPARE(list->currentRow(), 0);
        QTest::keyClick(input, Qt::Key_Up);
        QCOMPARE(list->currentRow(), list->count() - 1);
        QTest::keyClick(input, Qt::Key_Down);
        QCOMPARE(list->currentRow(), 0);
        QTest::keyClick(input, Qt::Key_PageDown);
        QVERIFY(list->currentRow() > 0);
        QTest::keyClicks(input, "proxima OCOR");
        QCOMPARE(list->count(), 2);
        QCOMPARE(list->currentRow(), 0);
        QTest::keyClick(input, Qt::Key_Tab);
        QCOMPARE(list->currentRow(), 1);
        QTest::keyClick(input, Qt::Key_Backtab);
        QCOMPARE(list->currentRow(), 0);
        input->setText("sem-resultados");
        QCOMPARE(list->count(), 0);
        QTest::keyClick(input, Qt::Key_Return);
        QTest::keyClick(input, Qt::Key_N, Qt::ControlModifier);
        QCOMPARE(tabs->count(), 1);
        QVERIFY(input->hasFocus());
        QTest::keyClick(input, Qt::Key_Escape);
        QVERIFY(!input->isVisible() && e->hasFocus());
        QCOMPARE(e->SendScintilla(Editor::SCI_GETSELECTIONS), 2);
        QCOMPARE(e->text(), QString("gato gato"));

        QTest::keyClick(e, Qt::Key_F, Qt::ControlModifier);
        auto *query = window.findChild<QLineEdit *>("query");
        QVERIFY(query->hasFocus());
        QTest::keyClick(query, Qt::Key_P, shortcut);
        QVERIFY(input->hasFocus() && input->text().isEmpty());
        QTest::keyClick(input, Qt::Key_Escape);
        QVERIFY(query->hasFocus());
        QCOMPARE(query->text(), QString("gato"));
        QTest::keyClick(query, Qt::Key_P, shortcut);
        QTest::keyClick(input, Qt::Key_P, shortcut);
        QVERIFY(query->hasFocus());
        QTest::keyClick(query, Qt::Key_Escape);
        QTest::keyClick(e, Qt::Key_P, shortcut);
        window.resize(620, 340);
        auto *panel = window.findChild<QWidget *>("commandPanel");
        QVERIFY(panel && window.rect().contains(panel->geometry()));
        auto *overlay = window.findChild<QWidget *>("commandPalette");
        QTest::mouseClick(overlay, Qt::LeftButton, {}, QPoint(10, 100));
        QVERIFY(!input->isVisible() && e->hasFocus());
    }

    void paletteCommands() {
        QTemporaryDir dir;
        Window window(dir.path());
        QVERIFY(window.start());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto *input = window.findChild<QLineEdit *>("commandQuery");
        auto *list = window.findChild<QListWidget *>("commandResults");
        auto *e = window.current();
        auto open = [&](const QString &text) {
            QTest::keyClick(window.current(), Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
            QVERIFY(input->hasFocus());
            input->setText(text);
        };
        e->setText("b\na\na\na");
        e->setSelection(1, 0, 3, 0);
        open("duplicadas linhas");
        QCOMPARE(list->count(), 1);
        QTest::keyClick(input, Qt::Key_Return);
        QCOMPARE(e->text(), QString("b\na\na"));
        e->undo();
        QCOMPARE(e->text(), QString("b\na\na\na"));
        open("json formatar");
        QCOMPARE(list->count(), 1);
        QTest::keyClick(input, Qt::Key_Escape);
        e->setText("{\"a\": [1]}");
        e->setCursorPosition(0, 0);
        open("formatar json");
        QTest::keyClick(input, Qt::Key_Return);
        QVERIFY(e->text().contains('\n'));
        open("linguagem python");
        QTest::keyClick(input, Qt::Key_Return);
        QCOMPARE(e->tab.language, QString("Python"));
        open("2 espacos");
        QTest::keyClick(input, Qt::Key_Return);
        QCOMPARE(e->indentationWidth(), 2);
        open("diff");
        QCOMPARE(list->count(), 0);
        input->setText("Ctrl+N");
        QCOMPARE(list->count(), 1);
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualItemRect(list->currentItem()).center());
        QVERIFY(window.current() != e);
        open("diff");
        QCOMPARE(list->count(), 1);
        QVERIFY(list->currentItem()->text().contains("Rascunho 1"));
        input->setText("aba anterior");
        QTest::keyClick(input, Qt::Key_Return);
        QCOMPARE(window.current(), e);
        open("ir linha");
        QTest::keyClick(input, Qt::Key_Return);
        QVERIFY(window.findChild<QLineEdit *>("lineNumber")->hasFocus());
    }

    void paletteContext() {
        QTemporaryDir dir;
        QFile file(dir.filePath("a&b.json"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{}");
        file.close();
        Window window(dir.path());
        QVERIFY(window.start());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto *draft = window.current();
        auto *input = window.findChild<QLineEdit *>("commandQuery");
        auto *list = window.findChild<QListWidget *>("commandResults");
        auto byKey = [&](const QString &key) -> QAction * {
            for (auto *action : window.actions())
                if (action->shortcut() == QKeySequence(key)) return action;
            return nullptr;
        };
        auto *palette = byKey("Ctrl+Shift+P");
        auto *folder = byKey("Ctrl+B");
        QVERIFY(palette && folder);
        bool inMenu = false;
        for (auto *menu : window.findChildren<QMenu *>())
            if (menu->actions().contains(palette)) inMenu = true;
        QVERIFY(inMenu);
        palette->trigger();
        input->setText("renomear");
        QCOMPARE(list->count(), 1);
        // Opening a file through a second instance invalidates the action targets.
        window.open({file.fileName()});
        QVERIFY(!input->isVisible());
        palette->trigger();
        input->setText("renomear");
        QCOMPARE(list->count(), 0);
        input->setText("ctrl+=");
        QCOMPARE(list->count(), 1);
        input->setText("barra lateral");
        QCOMPARE(list->count(), 1);
        QSignalSpy triggered(folder, &QAction::triggered);
        QTest::keyClick(input, Qt::Key_Return);
        QCOMPARE(triggered.size(), 1);
        QVERIFY(folder->isChecked());
        QVERIFY(window.findChild<QWidget *>("sidebar")->isVisible());
        QTest::keyClick(window.current(), Qt::Key_B, Qt::ControlModifier);
        QCOMPARE(triggered.size(), 2);
        QVERIFY(!folder->isChecked());
        QTest::keyClick(window.current(), Qt::Key_Tab, Qt::ControlModifier);
        QCOMPARE(window.current(), draft);
        palette->trigger();
        input->setText("diff");
        QCOMPARE(list->count(), 1);
        QVERIFY(list->currentItem()->text().endsWith("a&b.json"));
        QTest::keyClick(input, Qt::Key_Return);
        auto *dialog = window.findChild<QDialog *>();
        QVERIFY(dialog && dialog->isVisible());
        QTRY_COMPARE(dialog->findChildren<QsciScintilla *>().size(), 2);
        dialog->close();
    }

    void goToLine() {
        QTemporaryDir dir;
        Window window(dir.path());
        QVERIFY(window.start());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto *e = window.current();
        e->setText("um\ndois\ntrês");
        e->setCursorPosition(1, 2);
        auto *input = window.findChild<QLineEdit *>("lineNumber");
        QTest::keyClick(e, Qt::Key_G, Qt::ControlModifier);
        QVERIFY(input->isVisible());
        QCOMPARE(input->selectedText(), QString("2"));
        QTest::keyClicks(input, "4");
        QTest::keyClick(input, Qt::Key_Return);
        QVERIFY(input->isVisible());
        QTest::keyClick(input, Qt::Key_Escape);
        QVERIFY(!input->isVisible());
        QCOMPARE(e->SendScintilla(Editor::SCI_GETCURRENTPOS), 5);
        QTest::keyClick(e, Qt::Key_G, Qt::ControlModifier);
        QTest::keyClicks(input, "3");
        QTest::keyClick(input, Qt::Key_Return);
        QVERIFY(!input->isVisible());
        QCOMPARE(e->SendScintilla(Editor::SCI_GETCURRENTPOS), 8);
        QVERIFY(e->hasFocus());
    }

    void indentation() {
        Editor editor({}, {});
        editor.setLanguage("Python");
        QCOMPARE(editor.indentationWidth(), 4);
        editor.setSpaces(2);
        QTest::keyClick(&editor, Qt::Key_Tab);
        QCOMPARE(editor.data(), QByteArray("  "));
        editor.setSpaces(4);
        editor.setText("<a><b/></a>");
        QString error;
        QVERIFY(editor.format("XML", false, error));
        QCOMPARE(editor.data(), QByteArray("<a>\n    <b/>\n</a>"));
        editor.setText("[1]");
        QVERIFY(editor.format("JSON", false, error));
        QCOMPARE(editor.data(), QByteArray("[\n    1\n]"));
        editor.setSpaces(2);
        QCOMPARE(editor.data(), QByteArray("[\n    1\n]"));
        QVERIFY(editor.format("JSON", false, error));
        QCOMPARE(editor.data(), QByteArray("[\n  1\n]"));
    }

    void sidebarState() {
        QTemporaryDir dir;
        const auto a = dir.filePath("a.txt"), b = dir.filePath("b.txt");
        for (const auto &path : {a, b}) {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
        int width;
        {
            Window window(dir.path());
            QVERIFY(window.start());
            window.show();
            QVERIFY(QTest::qWaitForWindowActive(&window));
            window.open({a});
            auto *sidebar = window.findChild<QWidget *>("sidebar");
            QTest::keyClick(window.current(), Qt::Key_B, Qt::ControlModifier);
            QVERIFY(sidebar->isVisible());
            auto *splitter = window.findChild<QSplitter *>();
            auto *handle = splitter->handle(1);
            QCoreApplication::processEvents();
            const auto point = handle->rect().center();
            const auto target = point + QPoint(72, 0);
            QTest::mousePress(handle, Qt::LeftButton, {}, point);
            QMouseEvent drag(QEvent::MouseMove, target, handle->mapToGlobal(target),
                             Qt::NoButton, Qt::LeftButton, {});
            QApplication::sendEvent(handle, &drag);
            QTest::mouseRelease(handle, Qt::LeftButton, {}, point);
            width = sidebar->width();
            QVERIFY(width > 270);
            auto *button = window.findChild<QToolButton *>("indent");
            button->menu()->actions().last()->trigger();
            QCOMPARE(window.current()->indentationWidth(), 4);
            QVERIFY(window.checkpoint());
            {
                Window visible(dir.path());
                QVERIFY(visible.start());
                visible.show();
                QVERIFY(QTest::qWaitForWindowActive(&visible));
                auto *panel = visible.findChild<QWidget *>("sidebar");
                QVERIFY(panel->isVisible());
                QCOMPARE(panel->width(), width);
            }
            window.activateWindow();
            QVERIFY(QTest::qWaitForWindowActive(&window));
            window.open({b});
            QCOMPARE(window.current()->indentationWidth(), 2);
            QVERIFY(sidebar->isVisible());
            QTest::keyClick(window.current(), Qt::Key_B, Qt::ControlModifier);
            QVERIFY(!sidebar->isVisible());
            QVERIFY(window.close());
        }
        Window restored(dir.path());
        QVERIFY(restored.start());
        restored.show();
        QVERIFY(QTest::qWaitForWindowActive(&restored));
        auto *sidebar = restored.findChild<QWidget *>("sidebar");
        QCOMPARE(restored.current()->tab.path, b);
        QVERIFY(!sidebar->isVisible());
        QTest::keyClick(restored.current(), Qt::Key_W, Qt::ControlModifier);
        QCOMPARE(restored.current()->tab.path, a);
        QVERIFY(sidebar->isVisible());
        QCOMPARE(sidebar->width(), width);
        QCOMPARE(restored.current()->indentationWidth(), 4);
        QTest::keyClick(restored.current(), Qt::Key_B, Qt::ControlModifier);
        restored.open({b});
        QTest::keyClick(restored.current(), Qt::Key_B, Qt::ControlModifier);
        QVERIFY(sidebar->isVisible());
        QTest::keyClick(restored.current(), Qt::Key_W, Qt::ControlModifier);
        QCOMPARE(restored.current()->tab.path, a);
        QVERIFY(!sidebar->isVisible());
        QTest::keyClick(restored.current(), Qt::Key_B, Qt::ControlModifier);
        QTest::keyClick(restored.current(), Qt::Key_W, Qt::ControlModifier);
        QVERIFY(restored.current()->tab.path.isEmpty());
        QVERIFY(!sidebar->isVisible());
    }

    void folder() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkdir("sub"));
        const auto first = dir.filePath("um.txt"), second = dir.filePath("sub/dois.txt");
        for (const auto &path : {first, second}) {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
        Window window(dir.filePath("state"));
        QVERIFY(window.start());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        QTest::keyClick(window.current(), Qt::Key_B, Qt::ControlModifier);
        auto *view = window.findChild<QListView *>();
        QVERIFY(view->isVisible());
        QVERIFY(!view->isEnabled());
        window.open({first});
        auto *model = qobject_cast<QFileSystemModel *>(view->model());
        QVERIFY(model);
        QTRY_COMPARE(model->filePath(view->currentIndex()), first);
        const auto sub = model->index(dir.filePath("sub"));
        QTRY_VERIFY(!view->visualRect(sub).isEmpty());
        QTest::mouseClick(view->viewport(), Qt::LeftButton, {}, view->visualRect(sub).center());
        QTRY_COMPARE(model->rootPath(), dir.filePath("sub"));
        QTRY_COMPARE(model->rowCount(view->rootIndex()), 1);
        view->setCurrentIndex(model->index(second));
        QTest::keyClick(view, Qt::Key_Return);
        QCOMPARE(window.current()->tab.path, second);
        auto *tabs = window.findChild<QTabBar *>();
        tabs->setCurrentIndex(0);
        QCOMPARE(model->rootPath(), dir.filePath("sub"));
        QVERIFY(!view->currentIndex().isValid());
        tabs->setCurrentIndex(1);
        QCOMPARE(model->rootPath(), dir.path());
        QCOMPARE(model->filePath(view->currentIndex()), first);
        window.open({second});
        QCOMPARE(tabs->count(), 3);
        QCOMPARE(model->rootPath(), dir.filePath("sub"));
        view->setFocus();
        QTest::keyClick(view, Qt::Key_Backspace);
        QCOMPARE(model->rootPath(), dir.path());
    }

    void externalChanges() {
        QTemporaryDir dir;
        const auto path = dir.filePath("texto.txt");
        auto external = [&](const QByteArray &bytes) {
            QSaveFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(bytes), bytes.size());
            QVERIFY(file.commit());
        };
        external("inicial\n");
        Window window(dir.path());
        QVERIFY(window.start({path}));
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto *editor = window.current();
        auto *notice = window.findChild<QLabel *>("diskNotice");
        auto *reload = window.findChild<QToolButton *>("reloadDisk");
        auto *keep = window.findChild<QToolButton *>("keepLocal");
        external("externa\n");
        QTRY_VERIFY(notice->isVisible());
        QCOMPARE(editor->data(), QByteArray("inicial\n"));
        const auto dest = qEnvironmentVariable("JOT_SCREENSHOTS");
        if (!dest.isEmpty()) QVERIFY(window.grab().save(dest + "/disk.png"));
        QTest::mouseClick(reload, Qt::LeftButton);
        QCOMPARE(editor->data(), QByteArray("externa\n"));
        QVERIFY(!notice->isVisible());
        QVERIFY(!editor->isUndoAvailable());
        QVERIFY(!editor->tab.modified);
        editor->setText("minha edição");
        external("segunda versão");
        QTRY_VERIFY(notice->isVisible());
        auto reply = [&](const QString &button) {
            QTimer::singleShot(0, &window, [button] {
                auto *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(box);
                box->findChild<QPushButton *>(button)->click();
            });
        };
        reply("cancel");
        reload->click();
        QCOMPARE(editor->data(), QByteArray("minha edição"));
        QVERIFY(notice->isVisible());
        keep->click();
        QVERIFY(!notice->isVisible());
        QVERIFY(editor->tab.modified);
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        reply("cancel");
        QTest::keyClick(editor, Qt::Key_S, Qt::ControlModifier);
        FileData disk;
        QString error;
        QVERIFY(readFile(path, disk, error));
        QCOMPARE(disk.content, QByteArray("segunda versão"));
        QCOMPARE(editor->data(), QByteArray("minha edição"));
        QVERIFY(QFile::remove(path));
        QTRY_VERIFY(notice->isVisible());
        QVERIFY(notice->text().contains("removido"));
        QVERIFY(reload->text().contains("Salvar como"));
        external("\xef\xbb\xbf" "olá\r\nlinha\r\n");
        QTRY_COMPARE(reload->text(), QString("Recarregar"));
        reply("primary");
        reload->click();
        QVERIFY(!notice->isVisible());
        QCOMPARE(editor->data(), QByteArray("olá\r\nlinha\r\n"));
        QCOMPARE(editor->eolMode(), Editor::EolWindows);
        QVERIFY(editor->tab.bom);
        QVERIFY(!editor->tab.modified);
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        QTest::keyClicks(editor, "abc");
        QTest::keyClick(editor, Qt::Key_S, Qt::ControlModifier);
        QTRY_COMPARE(editor->tab.observed.state, DiskVersion::Present);
        QVERIFY(!notice->isVisible());
        QVERIFY(!editor->tab.modified);
        external(QByteArray("a\0b", 3));
        QTRY_VERIFY(notice->isVisible());
        const auto local = editor->data();
        reply("primary");
        reload->click();
        QCOMPARE(editor->data(), local);
        QVERIFY(notice->isVisible());
        keep->click();
        QVERIFY(window.close());
        Window recovered(dir.path());
        QVERIFY(recovered.start());
        QCOMPARE(recovered.current()->data(), local);
    }

    void changeDuringSavePrompt() {
        QTemporaryDir dir;
        QFile file(dir.filePath("teste.txt"));
        auto write = [&](const QByteArray &text) {
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(text), text.size());
            file.close();
        };
        write("original");
        Window window(dir.path());
        QVERIFY(window.start({file.fileName()}));
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto *e = window.current();
        e->setText("local");
        write("externo");
        QTimer::singleShot(0, &window, [&] {
            auto *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(box && box->findChild<QPushButton *>("primary"));
            write("nova versão");
            box->findChild<QPushButton *>("primary")->click();
            QTimer::singleShot(0, &window, [] {
                auto *warning = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(warning);
                warning->accept();
            });
        });
        QTest::keyClick(e, Qt::Key_S, Qt::ControlModifier);
        QVERIFY(e->tab.modified);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("nova versão"));
        QCOMPARE(e->data(), QByteArray("local"));
    }

    void externalWhileInactive() {
        QTemporaryDir dir;
        const auto path = dir.filePath("arquivo.txt");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("original");
        file.close();
        {
            Window window(dir.path());
            QVERIFY(window.start({path}));
            window.show();
            QVERIFY(QTest::qWaitForWindowActive(&window));
            auto *e = window.current();
            QTest::keyClick(e, Qt::Key_N, Qt::ControlModifier);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("alterado");
            file.close();
            QTRY_VERIFY(e->tab.diskChanged());
            auto *notice = window.findChild<QLabel *>("diskNotice");
            QVERIFY(!notice->isVisible());
            window.findChild<QTabBar *>()->setCurrentIndex(0);
            QVERIFY(notice->isVisible());
            QVERIFY(window.checkpoint());
            QVERIFY(window.close());
        }
        Window recovered(dir.path());
        QVERIFY(recovered.start());
        QCOMPARE(recovered.current()->data(), QByteArray("original"));
        QVERIFY(recovered.current()->tab.modified);
        recovered.show();
        QTRY_VERIFY(recovered.findChild<QLabel *>("diskNotice")->isVisible());
    }

    void removedJustBeforeClose() {
        QTemporaryDir dir;
        QFile file(dir.filePath("sumiu.txt"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("última cópia");
        file.close();
        {
            Window window(dir.path());
            QVERIFY(window.start({file.fileName()}));
            window.show();
            QVERIFY(file.remove());
            QVERIFY(window.close());
        }
        Window restored(dir.path());
        QVERIFY(restored.start());
        QCOMPARE(restored.current()->data(), QByteArray("última cópia"));
        QVERIFY(restored.current()->tab.modified);
    }

    void skippedTabOnRestore() {
        QTemporaryDir dir;
        Session session;
        TabState missing, active, last;
        missing.id = "a";
        missing.path = dir.filePath("ausente");
        active.id = "b";
        active.content = "ativa";
        last.id = "c";
        last.content = "última";
        session.tabs = {missing, active, last};
        session.active = 1;
        QString error;
        QVERIFY(SessionStore(dir.path()).save(session, error));
        Window restored(dir.path());
        QTimer::singleShot(0, &restored, [] {
            auto *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(box);
            box->accept();
        });
        QVERIFY(restored.start());
        QCOMPARE(restored.current()->data(), QByteArray("ativa"));
    }

    void session() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("base.sql");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("select * from tabela;\n");
        file.close();
        {
            Window window(dir.path());
            QVERIFY(window.start());
            window.show();
            QVERIFY(QTest::qWaitForWindowActive(&window));
            QTest::keyClicks(window.current(), "gato gato");
            QTest::keyClick(window.current(), Qt::Key_Home);
            QTest::keyClick(window.current(), Qt::Key_D, Qt::ControlModifier);
            QTest::keyClick(window.current(), Qt::Key_D, Qt::ControlModifier);
            QCOMPARE(window.current()->SendScintilla(Editor::SCI_GETSELECTIONS), 2);
            QTest::keyClick(window.current(), Qt::Key_F, Qt::ControlModifier);
            QCOMPARE(window.findChild<QLineEdit *>()->text(), QString("gato"));
            QTest::keyClick(window.findChild<QLineEdit *>(), Qt::Key_Escape);
            QTest::keyClicks(window.current(), "lua");
            QCOMPARE(window.current()->data(), QByteArray("lua lua"));
            QTest::keyClick(window.current(), Qt::Key_N, Qt::ControlModifier);
            QCOMPARE(window.findChild<QTabBar *>()->count(), 2);
            QTest::keyClicks(window.current(), "segunda");
            QTest::keyClick(window.current(), Qt::Key_F, Qt::ControlModifier);
            QVERIFY(window.findChild<QLineEdit *>()->isVisible());
            QTest::keyClick(window.findChild<QLineEdit *>(), Qt::Key_Escape);
            window.open({path});
            QCOMPARE(window.current()->tab.language, QString("SQL"));
            window.current()->insert("/* teste */ ");
            window.current()->setSelection(0, 3, 0, 8);
            QVERIFY(window.close());
        }
        {
            Window restored(dir.path());
            QVERIFY(restored.start());
            auto *tabs = restored.findChild<QTabBar *>();
            QCOMPARE(tabs->count(), 3);
            QCOMPARE(tabs->currentIndex(), 2);
            QCOMPARE(restored.current()->selectedText(), QString("teste"));
            QVERIFY(restored.current()->tab.modified);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QCOMPARE(file.readAll(), QByteArray("select * from tabela;\n"));
            file.close();
            restored.show();
            QVERIFY(QTest::qWaitForWindowActive(&restored));
            QTest::keyClick(restored.current(), Qt::Key_S, Qt::ControlModifier);
            QVERIFY(!restored.current()->tab.modified);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QCOMPARE(file.readAll(), QByteArray("/* teste */ select * from tabela;\n"));
            tabs->setCurrentIndex(0);
            QCOMPARE(restored.current()->data(), QByteArray("lua lua"));
            tabs->setCurrentIndex(1);
            QCOMPARE(restored.current()->data(), QByteArray("segunda"));
            QTest::keyClicks(restored.current(), "!");
            QTRY_VERIFY_WITH_TIMEOUT(!restored.current()->dirty, 3000);
            QTRY_VERIFY_WITH_TIMEOUT(!restored.findChild<QLabel *>("saveStatus")->text().contains("Guardando"), 3000);
            // Read a checkpoint without sending a close event.
            Window recovered(dir.path());
            QVERIFY(recovered.start());
            QCOMPARE(recovered.current()->data(), QByteArray("segunda!"));
        }
    }

    void draftUi() {
        QTemporaryDir dir;
        Window window(dir.path());
        QVERIFY(window.start());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto *draft = window.current();
        auto *hints = window.findChild<QWidget *>("draftHints");
        auto *name = window.findChild<QLineEdit *>("draftName");
        QVERIFY(hints && hints->isVisible());
        auto *shortcut = hints->findChildren<QToolButton *>().last();
        QTest::mouseClick(shortcut, Qt::LeftButton);
        auto *query = window.findChild<QLineEdit *>("commandQuery");
        QVERIFY(query->hasFocus());
        QTest::keyClick(query, Qt::Key_Escape);
        QTest::keyClicks(draft, "abc");
        QVERIFY(!hints->isVisible());
        draft->setSelection(0, 0, 0, 2);
        QTest::keyClick(draft, Qt::Key_F2);
        QVERIFY(name && name->hasFocus());
        QCOMPARE(name->selectedText(), draft->tab.title);
        name->setText("   ");
        QTest::keyClick(name, Qt::Key_Return);
        QVERIFY(name->isVisible());
        QTest::keyClick(name, Qt::Key_Escape);
        QCOMPARE(draft->tab.title, QString("Rascunho 1"));
        QTest::keyClick(draft, Qt::Key_F2);
        name->setText("  Café & leite  ");
        QTest::keyClick(name, Qt::Key_Return);
        QCOMPARE(draft->tab.title, QString("Café & leite"));
        QCOMPARE(draft->selectedText(), QString("ab"));
        QVERIFY(draft->hasFocus());
        QTest::keyClick(draft, Qt::Key_F2);
        name->setText("descartar");
        QTest::keyClick(name, Qt::Key_N, Qt::ControlModifier);
        QVERIFY(!name->isVisible());
        QCOMPARE(draft->tab.title, QString("Café & leite"));
        QVERIFY(hints->isVisible());
        QTest::keyClick(window.current(), Qt::Key_W, Qt::ControlModifier);
        QCOMPARE(window.current(), draft);
        QVERIFY(!hints->isVisible());

        const auto dest = qEnvironmentVariable("JOT_SCREENSHOTS");
        QTimer::singleShot(0, &window, [dest] {
            auto *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(box);
            if (!dest.isEmpty()) box->grab().save(dest + "/close-draft.png");
            QTest::keyClick(box, Qt::Key_Escape);
            QVERIFY(box->findChild<QPushButton *>("cancel")->isDefault());
            QCOMPARE(box->findChild<QPushButton *>("discard")->text(), QString("Descartar"));
            QVERIFY(box->findChild<QTextEdit *>()->toPlainText().startsWith("Café & leite\n"));
        });
        QTest::keyClick(draft, Qt::Key_W, Qt::ControlModifier);
        QCOMPARE(window.current(), draft);
        QCOMPARE(draft->text(), QString("abc"));
        QVERIFY(window.close());
        Window restored(dir.path());
        QVERIFY(restored.start());
        QCOMPARE(restored.current()->tab.title, QString("Café & leite"));
    }

    void confirmationUi() {
        const QString name = "relatorio_processamento_vendas.py";
        const auto dest = qEnvironmentVariable("JOT_SCREENSHOTS");
        auto inspect = [&](const QString &file, const QString &action) {
            QTimer::singleShot(0, qApp, [=] {
                auto *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(box);
                auto *title = box->findChild<QLabel *>("messageTitle");
                auto *body = box->findChild<QTextEdit *>("messageBody");
                auto *discard = box->findChild<QPushButton *>("discard");
                auto *cancel = box->findChild<QPushButton *>("cancel");
                auto *save = box->findChild<QPushButton *>("primary");
                if (!dest.isEmpty())
                    box->grab().save(dest + (file == name ? "/close-file.png" : "/close-long.png"));
                if (action.isEmpty()) QTest::keyClick(box, Qt::Key_Return);
                else if (auto *button = box->findChild<QPushButton *>(action)) button->click();
                else box->reject();
                QVERIFY(title && body && discard && cancel && save);
                QVERIFY(title->fontMetrics().horizontalAdvance(title->text()) <= title->contentsRect().width());
                QVERIFY(body->toPlainText().startsWith(file + "\n"));
                QVERIFY(body->document()->idealWidth() <= body->viewport()->width() + 1);
                QCOMPARE(body->verticalScrollBar()->maximum(), 0);
                QVERIFY(discard->icon().isNull() && cancel->icon().isNull() && save->icon().isNull());
                QVERIFY(discard->geometry().right() < cancel->x());
                QVERIFY(cancel->geometry().right() < save->x());
            });
            return Style::confirmClose(nullptr, file, false);
        };
        QCOMPARE(inspect(name, {}), QMessageBox::Cancel);
        QCOMPARE(inspect(name, "primary"), QMessageBox::Save);
        QCOMPARE(inspect(QString(220, 'x') + "_<&>.txt", "discard"), QMessageBox::Discard);
    }

    void platformFonts() {
        // Platform themes such as gtk3 assign their own fonts per widget class.
        QTemporaryDir dir;
        Window window(dir.path());
        QVERIFY(window.start());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto base = QApplication::font();
        QCOMPARE(base.pixelSize(), 13);
        for (const char *name : {"QMenu", "QMenuBar", "QLabel", "QPushButton", "QToolButton", "QCheckBox",
                                 "QAbstractItemView", "QListView", "QHeaderView", "QStatusBar", "QTipLabel",
                                 "QMessageBox", "QComboLineEdit", "QComboMenuItem", "QRadioButton"}) {
            const auto font = QApplication::font(name);
            QVERIFY2(font.pixelSize() == base.pixelSize() && font.families() == base.families(), name);
        }
        auto *keep = window.findChild<QToolButton *>("keepLocal");
        auto *menu = window.findChild<QMenu *>("mainMenu");
        QVERIFY(keep && menu);
        QCOMPARE(keep->font().pixelSize(), base.pixelSize());
        QCOMPARE(menu->font().pixelSize(), base.pixelSize());
    }

    void menuAccess() {
        QTemporaryDir dir;
        Window window(dir.path());
        QVERIFY(window.start());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto *menu = window.findChild<QMenu *>("mainMenu");
        auto *list = window.findChild<QListWidget *>("commandResults");
        QVERIFY(menu && list);
        QTest::keyClick(window.current(), Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
        for (auto *act : window.actions()) {
            if (act->shortcut().isEmpty() || menu->actions().contains(act)) continue;
            const auto results = list->findItems(act->text(), Qt::MatchEndsWith);
            QVERIFY2(!results.isEmpty(), qPrintable(act->text()));
        }
        QTest::keyClick(window.findChild<QLineEdit *>("commandQuery"), Qt::Key_Escape);
        auto *first = window.current();
        QTest::keyClick(first, Qt::Key_N, Qt::ControlModifier);
        auto *tabs = window.findChild<QTabBar *>();
        QVERIFY(window.current() != first);
        QList<QKeySequence> keys;
        QTimer::singleShot(0, &window, [&keys] {
            auto *context = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            QVERIFY(context);
            for (auto *act : context->actions()) keys.append(act->shortcut());
            context->close();
        });
        tabs->customContextMenuRequested(tabs->tabRect(0).center());
        QCOMPARE(window.current(), first);
        QVERIFY(keys.contains(QKeySequence("F2")));
        QVERIFY(keys.contains(QKeySequence("Ctrl+W")));
    }

    void emptyFolder() {
        QTemporaryDir dir;
        const auto path = dir.filePath("a.txt");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        QTemporaryDir session;
        Window window(session.path());
        QVERIFY(window.start());
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        QTest::keyClick(window.current(), Qt::Key_B, Qt::ControlModifier);
        auto *hint = window.findChild<QLabel *>("folderHint");
        QVERIFY(hint && hint->isVisible());
        window.open({path});
        QTRY_VERIFY(!hint->isVisible());
        auto *hints = window.findChild<QWidget *>("draftHints");
        QVERIFY(!hints->isVisible());
        QVERIFY(file.remove());
        QTRY_VERIFY(hint->isVisible());
        QVERIFY(hint->text().contains("vazia"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        QTRY_VERIFY(!hint->isVisible());
    }

    void render() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkdir("Loja"));
        QVERIFY(QDir(dir.path()).mkdir("Loja/relatórios"));
        for (const auto name : {"clientes.sql", "entregas.csv", "estoque.json", "leia-me.md", "loja.html"}) {
            QFile sample(dir.filePath(QString("Loja/") + name));
            QVERIFY(sample.open(QIODevice::WriteOnly));
        }
        const auto path = dir.filePath("Loja/pedidos.json");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({
  "loja": "Estúdio Aurora",
  "moeda": "BRL",
  "pedidos": [
    {
      "id": 1048,
      "produto": "Caderno pontilhado",
      "valor": 69.90,
      "pago": true
    },
    {
      "id": 1049,
      "produto": "Caneta pigmentada",
      "valor": 24.50,
      "pago": false
    }
  ]
}
)");
        file.close();
        Window window(dir.path());
        QVERIFY(window.start());
        window.resize(950, 610);
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        auto capture = [&](QString name) {
            QTest::qWait(80);
            const auto dest = qEnvironmentVariable("JOT_SCREENSHOTS");
            if (!dest.isEmpty()) QVERIFY(window.grab().save(dest + "/" + name + ".png"));
        };
        capture("blank");
        QTest::keyClick(window.current(), Qt::Key_F2);
        capture("rename");
        QTest::keyClick(window.findChild<QLineEdit *>("draftName"), Qt::Key_Escape);
        QTest::keyClick(window.current(), Qt::Key_B, Qt::ControlModifier);
        capture("no-folder");
        QTest::keyClick(window.current(), Qt::Key_B, Qt::ControlModifier);
        if (const auto dest = qEnvironmentVariable("JOT_SCREENSHOTS"); !dest.isEmpty()) {
            auto *menu = window.findChild<QMenu *>("mainMenu");
            menu->popup(window.mapToGlobal(QPoint(300, 48)));
            QTest::qWait(40);
            QVERIFY(menu->grab().save(dest + "/menu.png"));
            menu->hide();
        }
        window.open({path});
        window.current()->setCursorPosition(6, 17);
        capture("jot");
        QTest::keyClick(window.current(), Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
        auto *palette = window.findChild<QLineEdit *>("commandQuery");
        capture("palette");
        palette->setText("formatar");
        capture("palette-format");
        QVERIFY(!window.findChild<QListWidget *>("commandResults")->verticalScrollBar()->isVisible());
        QTest::keyClick(palette, Qt::Key_Escape);
        QTest::keyClick(window.current(), Qt::Key_B, Qt::ControlModifier);
        capture("side");
        QTest::keyClick(window.current(), Qt::Key_H, Qt::ControlModifier);
        window.findChild<QLineEdit *>("query")->setText("produto");
        capture("replace");
        QTest::keyClick(window.current(), Qt::Key_G, Qt::ControlModifier);
        capture("goto");
    }
};

QTEST_MAIN(EditorTest)
#include "editor_test.moc"
