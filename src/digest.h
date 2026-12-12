#pragma once
#include <QByteArray>
#include <QCryptographicHash>
#include <openssl/sha.h>

// Use the CPU-accelerated implementation when hashing entire large buffers.
inline QByteArray sha256(const QByteArray &data) {
    QByteArray result(SHA256_DIGEST_LENGTH, Qt::Uninitialized);
    if (!SHA256(reinterpret_cast<const unsigned char *>(data.constData()), data.size(),
                reinterpret_cast<unsigned char *>(result.data())))
        return QCryptographicHash::hash(data, QCryptographicHash::Sha256);
    return result;
}
