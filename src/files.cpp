#include "files.h"

#include "digest.h"
#include <QFileInfo>
#include <QSaveFile>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
constexpr qint64 MaxBytes = 256LL * 1024 * 1024;
constexpr QByteArrayView Bom("\xef\xbb\xbf", 3);
const auto TooLarge = QStringLiteral("O arquivo ultrapassa o limite de 256 MiB.");

bool validateText(const QByteArray &bytes, QString &error, bool bom = false)
{
    if (bytes.size() + (bom ? Bom.size() : 0) > MaxBytes)
        error = TooLarge;
    else if (bytes.contains('\0') || !bytes.isValidUtf8())
        error = "O Jot aceita apenas texto UTF-8 sem bytes nulos.";
    return error.isEmpty();
}

// Never block on a FIFO, even if the path changed since we inspected it.
bool openRegular(const QString &path, QFile &file, QString &error)
{
    if (!QFileInfo(path).isFile()) {
        error = "Escolha um arquivo de texto regular.";
        return false;
    }
    const int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOCTTY);
    if (fd == -1 || !file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        if (fd != -1)
            ::close(fd);
        error = "Não foi possível abrir o arquivo para leitura.";
        return false;
    }
    struct stat statbuf {};
    if (::fstat(fd, &statbuf) != 0 || !S_ISREG(statbuf.st_mode))
        error = "Não foi possível verificar o tipo de arquivo.";
    else if (statbuf.st_size > MaxBytes)
        error = TooLarge;
    return error.isEmpty();
}

// Atomic replacement must preserve symlinks and must never split hard links.
QString destination(const QString &path, struct stat &st, QString &error)
{
    const QFileInfo info(path);
    if (!info.exists() && !info.isSymLink())
        return info.absoluteFilePath();

    const auto target = info.canonicalFilePath();
    if (target.isEmpty() || ::stat(QFile::encodeName(target).constData(), &st) != 0 || !S_ISREG(st.st_mode))
        error = "Destino inválido. Escolha um arquivo regular.";
    else if (st.st_size > MaxBytes)
        error = TooLarge;
    else if (st.st_nlink > 1)
        error = "A gravação desfaria um link físico. Salve em outro arquivo.";
    else if (st.st_uid != ::geteuid() || (st.st_mode & (S_ISUID | S_ISGID)))
        error = "A gravação alteraria o proprietário ou permissões especiais. Salve em outro arquivo.";
    return target;
}
}

bool readFile(const QString &path, FileData &result, QString &error)
{
    error.clear();
    QFile file;
    if (!openRegular(path, file, error))
        return false;
    const auto size = qMin(file.size(), MaxBytes);
    auto bytes = file.read(size + 1);
    if (file.error() != QFileDevice::NoError || bytes.size() != size) {
        error = "Não foi possível ler o arquivo inteiro. Tente novamente.";
        return false;
    }
    if (!validateText(bytes, error))
        return false;
    const auto hash = sha256(bytes);
    const bool bom = bytes.startsWith(Bom);
    if (bom)
        bytes.remove(0, Bom.size());
    result = {std::move(bytes), hash, bom};
    return true;
}

WriteResult writeFile(const QString &path, const QByteArray &content, bool bom,
                      const QByteArray &expectedHash, bool force, QByteArray &newHash, QString &error)
{
    error.clear();
    if (!validateText(content, error, bom))
        return WriteResult::Error;
    struct stat before {};
    const auto target = destination(path, before, error);
    if (!error.isEmpty())
        return WriteResult::Error;
    const bool existed = before.st_nlink != 0;
    const bool expected = !expectedHash.isEmpty();
    if (!force && existed != expected) {
        error = existed ? "O arquivo já existe." : "O arquivo foi removido.";
        return WriteResult::Conflict;
    }

    QSaveFile output(target);
    if (!output.open(QIODevice::WriteOnly)
        || (bom && output.write(Bom.data(), Bom.size()) != Bom.size())
        || output.write(content) != content.size()) {
        error = "Não foi possível gravar o arquivo. " + output.errorString();
        return WriteResult::Error;
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (bom)
        hash.addData(Bom);
    hash.addData(content);

    // Check the disk version just before commit, after staging the new bytes.
    if (!force && expected) {
        QFile original;
        if (!openRegular(target, original, error))
            return WriteResult::Error;
        QCryptographicHash current(QCryptographicHash::Sha256);
        if (!current.addData(&original) || original.error() != QFileDevice::NoError) {
            error = "Não foi possível conferir o conteúdo original.";
            return WriteResult::Error;
        }
        if (current.result() != expectedHash) {
            error = "O arquivo foi alterado por outro aplicativo.";
            return WriteResult::Conflict;
        }
    }
    struct stat after {};
    const auto currentTarget = destination(path, after, error);
    if (!error.isEmpty())
        return WriteResult::Error;
    if (currentTarget != target || before.st_dev != after.st_dev || before.st_ino != after.st_ino
        || before.st_ctim.tv_sec != after.st_ctim.tv_sec || before.st_ctim.tv_nsec != after.st_ctim.tv_nsec) {
        error = "O destino mudou durante a gravação.";
        return WriteResult::Conflict;
    }

    if (!output.commit()) {
        error = "Não foi possível concluir a gravação. " + output.errorString();
        return WriteResult::Error;
    }
    newHash = hash.result();
    return WriteResult::Saved;
}
