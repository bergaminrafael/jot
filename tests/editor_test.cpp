#include "editor.h"
#include "files.h"
#include "style.h"
#include "window.h"

#include <QLineEdit>
#include <QLabel>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTest>

class EditorTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { Style::apply(*qApp); }

    void text() {
        TabState tab;
        tab.content = "çã\r\nçã\r\nabc\r\n";
        Editor editor(tab, {});
        QCOMPARE(editor.data(), tab.content);
        QVERIFY(editor.search("çã"));
        QCOMPARE(editor.selectedText(), QString("çã"));
        editor.selectNext();
        QCOMPARE(editor.SendScintilla(Editor::SCI_GETSELECTIONS), 2);
        editor.SendScintilla(Editor::SCI_SETEMPTYSELECTION, 0);
        editor.transformLines(true);
        QCOMPARE(editor.data(), QByteArray("çã\r\nabc\r\n"));
        editor.transformLines(false);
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

    void json() {
        const QByteArray raw = "{\"z\":9007199254740993,\"a\":1.200,\"x\":[\"🥭\",\"a \\\" b\",{},[]],\"a\":2}";
        TabState state;
        state.content = raw;
        Editor editor(state, {});
        QString error;
        QVERIFY(editor.formatJson(false, error));
        QVERIFY(editor.data().startsWith("{\n  \"z\": 9007199254740993,\n  \"a\": 1.200,"));
        QVERIFY(editor.formatJson(true, error));
        QCOMPARE(editor.data(), raw);
        editor.undo();
        editor.undo();
        QCOMPARE(editor.data(), raw);
        editor.setText("antes [1,2] fim");
        editor.setSelection(0, 6, 0, 11);
        QVERIFY(editor.formatJson(false, error));
        QCOMPARE(editor.data(), QByteArray("antes [\n  1,\n  2\n] fim"));
        editor.setText("incompleto {");
        QVERIFY(!editor.formatJson(false, error));
        QCOMPARE(editor.data(), QByteArray("incompleto {"));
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

    void render() {
        QTemporaryDir dir;
        const auto path = dir.filePath("pedidos.json");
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
        window.open({path});
        window.current()->setCursorPosition(6, 17);
        capture("jot");
        QTest::keyClick(window.current(), Qt::Key_B, Qt::ControlModifier);
        capture("side");
    }
};

QTEST_MAIN(EditorTest)
#include "editor_test.moc"
