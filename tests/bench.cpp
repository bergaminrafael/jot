#include "editor.h"
#include "style.h"
#include "window.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QTest>
#include <QTemporaryDir>
#include <cstdio>

int main(int argc, char **argv) {
    QElapsedTimer clock;
    clock.start();
    QApplication app(argc, argv);
    Style::apply(app);
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    Window window(temp.path());
    if (!window.start()) return 1;
    window.show();
    app.processEvents();
    if (window.grab().isNull()) return 1;
    const auto startup = clock.elapsed();
    const auto path = temp.filePath("teste.log");
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return 1;
    constexpr int MiB = 1024 * 1024;
    const auto row = QByteArray("2026-12-11T16:42:10Z INFO request=8374 status=200 duration=4ms").leftJustified(127) + '\n';
    const QByteArray block = row.repeated(MiB / row.size());
    for (int i = 0; i < 100; ++i)
        if (file.write(block) != MiB) return 1;
    file.close();

    clock.restart();
    window.open({path});
    app.processEvents();
    if (window.grab().isNull()) return 1;
    const auto elapsed = clock.elapsed();
    auto *editor = window.current();
    if (!editor || editor->length() != 100 * MiB) return 1;

    clock.restart();
    editor->setCursorPosition(editor->lines() - 1, 0);
    QTest::keyClicks(editor, "ok");
    if (editor->length() != 100 * MiB + 2) return 1;
    app.processEvents();
    if (window.grab().isNull()) return 1;
    const auto edit = clock.elapsed();
    clock.restart();
    if (!window.checkpoint()) return 1;
    const auto snapshot = clock.elapsed();
    printf("UI %lld ms, abrir 100 MiB %lld ms, ir ao fim e editar %lld ms, guardar sessão %lld ms\n",
           startup, elapsed, edit, snapshot);
    return 0;
}
