#include "session.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QJsonDocument>
#include <QJsonValue>
#include <QTemporaryDir>
#include <csignal>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { qCritical() << __LINE__ << #expr << error; return 1; } } while (false)

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QString error;
    QTemporaryDir temp;
    CHECK(temp.isValid());
    QDir dir(temp.filePath("session"));
    SessionStore store(temp.path());
    Session session;
    CHECK(store.load(session, error) && session.tabs.isEmpty());
    CHECK(!(QFile::permissions(dir.path()) & (QFile::ReadOther | QFile::ReadGroup)));

    TabState empty;
    empty.id = "empty";
    session.tabs = {empty};
    CHECK(store.save(session, error));
    CHECK(store.load(session, error) && session.tabs.size() == 1 && session.tabs[0].content.isEmpty());
    session.tabs.append(empty);
    CHECK(!store.save(session, error));

    TabState draft, file, dirty;
    draft.id = "a";
    draft.title = "Anotações";
    draft.language = "JSON";
    draft.content = "Café\r\n☕";
    draft.cursor = 5;
    draft.anchor = 2;
    draft.xOffset = 12;
    file.id = "b";
    file.path = "/tmp/test.json";
    file.content = "Clean file contents must not be cached.";
    file.diskHash = QByteArray("\0\xff", 2);
    file.firstLine = 15;
    dirty = file;
    dirty.id = "c";
    dirty.path = "/tmp/changed.txt";
    dirty.modified = dirty.bom = true;
    dirty.content = draft.content;
    session.tabs = {draft, file, dirty};
    session.active = 2;
    session.nextNumber = 12;
    session.fontSize = 18;
    session.sidebar = session.wrap = true;
    CHECK(store.save(session, error));
    const auto snapshots = [&dir] { return dir.entryList({"*.utf8"}, QDir::Files); };
    CHECK(snapshots().size() == 1);
    QFile shared(dir.filePath(snapshots().first()));
    CHECK(!(shared.permissions() & (QFile::ReadOther | QFile::ReadGroup)));
    CHECK(shared.open(QIODevice::ReadWrite));
    CHECK(shared.readAll() == draft.content);
    const QDateTime marker = QDateTime::fromSecsSinceEpoch(1234567890);
    CHECK(shared.setFileTime(marker, QFileDevice::FileModificationTime));
    shared.close();

    SessionStore restarted(temp.path());
    Session loaded;
    CHECK(restarted.load(loaded, error));
    CHECK(loaded.active == 2 && loaded.nextNumber == 12 && loaded.fontSize == 18);
    CHECK(loaded.sidebar && loaded.wrap && loaded.tabs.size() == 3);
    CHECK(loaded.tabs[0].title == draft.title && loaded.tabs[0].language == draft.language);
    CHECK(loaded.tabs[0].content == draft.content && loaded.tabs[0].cursor == 5);
    CHECK(loaded.tabs[0].anchor == 2 && loaded.tabs[0].xOffset == 12);
    CHECK(loaded.tabs[1].firstLine == 15 && loaded.tabs[1].content.isEmpty());
    CHECK(loaded.tabs[2].path == dirty.path && loaded.tabs[2].modified && loaded.tabs[2].bom);
    CHECK(loaded.tabs[2].diskHash == dirty.diskHash && loaded.tabs[2].content == dirty.content);
    loaded.tabs[0].cursor++;
    CHECK(restarted.save(loaded, error));
    CHECK(QFileInfo(shared).lastModified() == marker);

    // A failed update cannot invalidate the previous session.
    Session bad = loaded;
    bad.tabs[0].content = "new text";
    bad.tabs[2].content = QByteArray(1, char(0xff));
    CHECK(!restarted.save(bad, error) && !error.isEmpty());
    CHECK(snapshots().size() == 1);
    CHECK(restarted.load(loaded, error) && loaded.tabs[0].content == draft.content);
    QFile unrelated(dir.filePath("unrelated.utf8"));
    CHECK(unrelated.open(QIODevice::WriteOnly));
    unrelated.close();
    loaded.tabs[0].content = "new text";
    CHECK(restarted.save(loaded, error) && shared.exists());
    loaded.tabs[2].modified = false;
    CHECK(restarted.save(loaded, error) && !shared.exists() && unrelated.exists());

    // Interrupt a real save during the second blob and, separately, during
    // the index write. Limit only the child and require the expected signal.
    for (bool interruptIndex : {false, true}) {
        const auto pid = fork();
        CHECK(pid >= 0);
        if (pid == 0) {
            Session pending = loaded;
            pending.tabs[0].content = "replacement";
            pending.tabs[1].modified = true;
            pending.tabs[1].content = interruptIndex ? QByteArray("another") : QByteArray(8192, 'x');
            const rlimit limit{512, 512};
            const rlimit noCore{0, 0};
            std::signal(SIGXFSZ, SIG_DFL);
            if (setrlimit(RLIMIT_CORE, &noCore) || setrlimit(RLIMIT_FSIZE, &limit)) _exit(2);
            restarted.save(pending, error);
            _exit(3);
        }
        int status = 0;
        CHECK(waitpid(pid, &status, 0) == pid);
        CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGXFSZ);
        SessionStore recovery(temp.path());
        Session previous;
        CHECK(recovery.load(previous, error));
        CHECK(previous.tabs.size() == 3 && previous.active == loaded.active);
        CHECK(previous.tabs[0].content == "new text" && !previous.tabs[1].modified);
        CHECK(recovery.save(previous, error));
    }
    // Releasing a cached buffer must not mistake an edit to empty for a
    // cache hit and restore old text.
    restarted.releaseContent("a");
    loaded.tabs[0].content.clear();
    CHECK(restarted.save(loaded, error));
    CHECK(restarted.load(loaded, error) && loaded.tabs[0].content.isEmpty());
    loaded.tabs[0].content = "new text";
    CHECK(restarted.save(loaded, error));

    QFile damaged(dir.filePath("session.json"));
    CHECK(damaged.open(QIODevice::ReadOnly));
    auto manifest = damaged.readAll();
    damaged.close();
    CHECK(!manifest.contains(file.content));
    const QString hash = QJsonDocument::fromJson(manifest)["tabs"][0]["snapshot"].toString();
    QFile blob(dir.filePath(hash + ".utf8"));
    CHECK(blob.exists() && blob.open(QIODevice::WriteOnly));
    CHECK(blob.write("corrupt") == 7);
    blob.close();
    CHECK(!restarted.load(loaded, error) && !error.isEmpty());
    CHECK(loaded.tabs[0].content == "new text");
    CHECK(damaged.open(QIODevice::WriteOnly));
    CHECK(damaged.write("{") == 1);
    damaged.close();
    CHECK(!restarted.load(loaded, error) && !error.isEmpty());
    CHECK(loaded.tabs[0].content == "new text");
    return 0;
}
