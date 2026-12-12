#pragma once

#include <QByteArray>
#include <QString>

struct FileData {
    QByteArray content, hash;
    bool bom = false;
};

bool readFile(const QString &path, FileData &result, QString &error);

enum class WriteResult { Saved, Conflict, Error };

// Hashes cover the original bytes, including the BOM. An empty expected hash
// means the destination must not exist. Force only bypasses version checks.
WriteResult writeFile(const QString &path, const QByteArray &content, bool bom,
                      const QByteArray &expectedHash, bool force, QByteArray &newHash, QString &error);
