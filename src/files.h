#pragma once

#include <QByteArray>
#include <QString>
#include <array>

struct DiskVersion {
    enum State { Unknown, Present, Missing, Unavailable };
    State state = Unknown;
    std::array<quint64, 7> stamp{};
    QByteArray hash;

    bool sameStamp(const DiskVersion &other) const {
        return state == other.state && stamp == other.stamp;
    }
};

// Stat first. Only hash the file again if the metadata changed.
DiskVersion checkDisk(const QString &path, const DiskVersion &previous);

struct FileData {
    QByteArray content;
    DiskVersion version;
    bool bom = false;
};

bool readFile(const QString &path, FileData &result, QString &error);

enum class WriteResult { Saved, Conflict, Error };

// Hashes cover the original bytes, including the BOM. An empty expected hash
// means the destination must not exist. Even a confirmed overwrite must match its version.
WriteResult writeFile(const QString &path, const QByteArray &content, bool bom,
                      const QByteArray &expectedHash, QByteArray &newHash, QString &error);
