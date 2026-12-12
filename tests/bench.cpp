#include "editor.h"
#include "style.h"
#include "window.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QTest>
#include <QTemporaryDir>
#include <cstdio>
#include <sys/resource.h>

static long peakMiB() {
    rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    return usage.ru_maxrss / 1024; // Linux reports KiB.
}

int main(int argc, char **argv) {
    QElapsedTimer clock;
    clock.start();
    QApplication app(argc, argv);
    const QByteArray mode = argc > 1 ? argv[1] : "log";
    if (mode != "log" && mode != "long" && mode != "tabs") return 2;
    const int count = mode == "tabs" ? 4 : 1;
    const int mib = mode == "long" ? 8 : 100 / count;
    constexpr int MiB = 1024 * 1024;
    const int width = mode == "long" ? MiB : 128;
    Style::apply(app);
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    Window window(temp.path());
    if (!window.start()) return 1;
    window.show();
    app.processEvents();
    if (window.grab().isNull()) return 1;
    const auto startup = clock.elapsed();
    const auto initial = peakMiB();
    QStringList paths;
    for (int i = 0; i < count; ++i) {
        paths << temp.filePath(QString("teste-%1.log").arg(i));
        QFile file(paths.last());
        if (!file.open(QIODevice::WriteOnly)) return 1;
        const auto row = QByteArray("INFO request=" + QByteArray::number(i) + " status=200 time=4ms").leftJustified(width - 1) + '\n';
        const auto block = row.repeated(MiB / width);
        for (int j = 0; j < mib; ++j)
            if (file.write(block) != MiB) return 1;
    }
    clock.restart();
    window.open(paths);
    app.processEvents();
    if (window.grab().isNull()) return 1;
    const auto opened = clock.elapsed();
    const auto afterOpen = peakMiB();

    clock.restart();
    for (const auto &path : paths) {
        if (count > 1) window.open({path});
        auto *editor = window.current();
        if (!editor || editor->length() != mib * MiB) return 1;
        editor->SendScintilla(Editor::SCI_GOTOPOS, editor->length() - 1);
        QTest::keyClicks(editor, "ok");
        if (editor->length() != mib * MiB + 2) return 1;
    }
    app.processEvents();
    if (window.grab().isNull()) return 1;
    const auto edit = clock.elapsed();
    const auto afterEdit = peakMiB();
    clock.restart();
    if (!window.checkpoint()) return 1;
    const auto saved = clock.elapsed();
    const auto afterSave = peakMiB();
    QTest::keyClicks(window.current(), "!");
    clock.restart();
    if (!window.checkpoint()) return 1;
    printf("%s (%d x %d MiB, %d B/line): startup %lld ms, open %lld ms, edit %lld ms, "
           "checkpoint %lld ms, re-save %lld ms. Peak RSS (MiB): %ld / %ld / %ld / %ld / %ld\n",
           mode.constData(), count, mib, width, startup, opened, edit, saved, clock.elapsed(),
           initial, afterOpen, afterEdit, afterSave, peakMiB());
}
