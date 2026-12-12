#include "files.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <sys/stat.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) qFatal("line %d: %s (%s)", __LINE__, #expr, qPrintable(error)); } while (0)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    QString error;
    CHECK(dir.isValid());
    const QString path = dir.filePath("arquivo com acentuação");
    const QString link = dir.filePath("link");
    const QByteArray text("olá\r\nmundo\nsem quebra no fim");
    QByteArray hash;
    FileData file;
    using Result = WriteResult;

    CHECK(!readFile(path, file, error));
    CHECK(writeFile(path, text, true, {}, false, hash, error) == Result::Saved);
    CHECK(error.isEmpty());
    CHECK(hash == QCryptographicHash::hash("\xef\xbb\xbf" + text, QCryptographicHash::Sha256));
    CHECK(readFile(path, file, error));
    CHECK(file.content == text && file.bom && file.hash == hash);
    const auto original = hash;
    CHECK(writeFile(path, "novo", false, {}, false, hash, error) == Result::Conflict);
    CHECK(hash == original);
    CHECK(writeFile(path, "edição externa", false, hash, false, hash, error) == Result::Saved);
    CHECK(writeFile(path, "novo", false, original, false, hash, error) == Result::Conflict);
    CHECK(readFile(path, file, error) && file.content == "edição externa" && !file.bom);
    CHECK(writeFile(path, {}, false, original, true, hash, error) == Result::Saved);
    CHECK(readFile(path, file, error) && file.content.isEmpty() && file.hash == hash);

    CHECK(QFile::remove(path));
    CHECK(writeFile(path, text, false, hash, false, hash, error) == Result::Conflict);
    CHECK(!QFile::exists(path));
    CHECK(writeFile(path, text, false, hash, true, hash, error) == Result::Saved);

    CHECK(QFile::link(path, link));
    CHECK(writeFile(link, "teste", false, hash, false, hash, error) == Result::Saved);
    CHECK(QFileInfo(link).isSymLink());
    CHECK(readFile(path, file, error) && file.content == "teste");
    CHECK(QFile::remove(path));
    CHECK(writeFile(link, "erro", false, {}, true, hash, error) == Result::Error);
    CHECK(QFileInfo(link).isSymLink() && !QFileInfo::exists(path));
    CHECK(QFile::remove(link));
    CHECK(writeFile(path, text, false, {}, false, hash, error) == Result::Saved);
    CHECK(::link(QFile::encodeName(path), QFile::encodeName(link)) == 0);
    CHECK(writeFile(path, {}, false, hash, true, hash, error) == Result::Error);
    CHECK(readFile(link, file, error) && file.content == text);
    CHECK(QFile::remove(link));

    CHECK(::mkfifo(QFile::encodeName(link), 0600) == 0);
    CHECK(!readFile(link, file, error));
    CHECK(writeFile(link, {}, false, {}, true, hash, error) == Result::Error);
    CHECK(!readFile(dir.path(), file, error));
    CHECK(writeFile(dir.path(), {}, false, {}, true, hash, error) == Result::Error);

    QFile raw(path);
    for (const auto &bad : {QByteArray("a\0b", 3), QByteArray("\xc3"), QByteArray("\xc0\xaf")}) {
        CHECK(writeFile(path, bad, false, {}, true, hash, error) == Result::Error);
        CHECK(raw.open(QIODevice::WriteOnly));
        CHECK(raw.write(bad) == bad.size());
        raw.close();
        CHECK(!readFile(path, file, error));
        CHECK(file.content == text);
    }
    CHECK(raw.resize(256LL * 1024 * 1024 + 1));
    CHECK(!readFile(path, file, error));
    CHECK(error.contains("256 MiB"));
}
