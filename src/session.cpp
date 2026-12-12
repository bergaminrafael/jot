#include "session.h"

#include "digest.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QScopeGuard>
#include <QSet>
#include <utility>

namespace {
constexpr auto privateFile = QFile::ReadOwner | QFile::WriteOwner;

QString digest(const QByteArray &data)
{
    return QString::fromLatin1(sha256(data).toHex());
}

bool ensureDirectory(const QString &path, QString &error)
{
    if (QFileInfo(path).isSymLink() || !QDir().mkpath(path)
        || !QFile::setPermissions(path, privateFile | QFile::ExeOwner)) {
        error = "Não foi possível proteger a pasta da sessão em " + path;
        return false;
    }
    return true;
}

bool readFile(const QString &path, QByteArray &data, QString &error)
{
    QFileInfo info(path);
    if (info.isSymLink() || !info.isFile()) {
        error = "Arquivo de sessão ausente ou inválido em " + path;
        return false;
    }
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        data = file.readAll();
        if (file.error() == QFile::NoError)
            return true;
    }
    error = path + " — " + file.errorString();
    return false;
}

bool writeFile(const QString &path, const QByteArray &data, QString &error)
{
    QSaveFile file(path);
    if (!QFileInfo(path).isSymLink() && file.open(QIODevice::WriteOnly)
        && file.setPermissions(privateFile) && file.write(data) == data.size() && file.commit())
        return true;
    error = "Falha ao gravar " + path + " — " + file.errorString();
    return false;
}

bool valid(const Session &s)
{
    QSet<QString> ids;
    for (const auto &t : s.tabs) {
        if (t.id.isEmpty() || ids.contains(t.id) || t.cursor < 0 || t.anchor < 0
            || t.firstLine < 0 || t.xOffset < 0)
            return false;
        ids.insert(t.id);
    }
    return s.active >= 0 && (s.tabs.isEmpty() ? s.active == 0 : s.active < s.tabs.size())
        && s.nextNumber > 0 && s.fontSize > 0;
}

bool invalid(QString &error)
{
    error = "Dados da sessão inválidos ou incompatíveis.";
    return false;
}
}

SessionStore::SessionStore(QString directory)
    : directory(QDir(directory).filePath("session")) {}

bool SessionStore::load(Session &session, QString &error)
{
    error.clear();
    if (!ensureDirectory(directory, error))
        return false;
    const QString index = directory + "/session.json";
    if (!QFileInfo::exists(index) && !QFileInfo(index).isSymLink()) {
        session = {};
        snapshots.clear();
        return true;
    }

    QByteArray bytes;
    if (!readFile(index, bytes, error))
        return false;
    const auto root = QJsonDocument::fromJson(bytes).object();
    if (root["version"].toInt() != 1 || !root["tabs"].isArray()
        || !root["sidebar"].isBool() || !root["wrap"].isBool())
        return invalid(error);

    Session result;
    result.active = root["active"].toInt(-1);
    result.nextNumber = root["nextNumber"].toInt();
    result.fontSize = root["fontSize"].toInt();
    result.sidebar = root["sidebar"].toBool();
    result.sidebarWidth = qBound(160, root["sidebarWidth"].toInt(220), 2000);
    result.wrap = root["wrap"].toBool();
    QHash<QString, Snapshot> loaded;
    for (const auto value : root["tabs"].toArray()) {
        const auto obj = value.toObject();
        if (!obj["path"].isString() || !obj["title"].isString() || !obj["language"].isString()
            || !obj["modified"].isBool() || !obj["bom"].isBool() || !obj["diskHash"].isString())
            return invalid(error);
        TabState t;
        t.id = obj["id"].toString();
        t.path = obj["path"].toString();
        t.title = obj["title"].toString();
        t.language = obj["language"].toString();
        t.modified = obj["modified"].toBool();
        t.sidebar = obj["sidebar"].toBool(result.sidebar);
        const int indent = obj["indent"].toInt();
        if (indent == 2 || indent == 4) t.indent = indent;
        t.bom = obj["bom"].toBool();
        t.cursor = obj["cursor"].toInt(-1);
        t.anchor = obj["anchor"].toInt(-1);
        t.firstLine = obj["firstLine"].toInt(-1);
        t.xOffset = obj["xOffset"].toInt(-1);
        t.diskHash = QByteArray::fromHex(obj["diskHash"].toString().toLatin1());
        if (QString::fromLatin1(t.diskHash.toHex()) != obj["diskHash"].toString()
            || obj.contains("snapshot") != t.needsSnapshot())
            return invalid(error);

        if (t.needsSnapshot()) {
            const QString hash = obj["snapshot"].toString();
            if (hash.size() != 64 || QString::fromLatin1(QByteArray::fromHex(hash.toLatin1()).toHex()) != hash)
                return invalid(error);
            if (!readFile(directory + "/" + hash + ".utf8", t.content, error))
                return false;
            if (digest(t.content) != hash || !t.content.isValidUtf8()) {
                error = "Conteúdo da sessão danificado em " + t.title;
                return false;
            }
            loaded.insert(t.id, {hash, t.content});
        }
        result.tabs.append(std::move(t));
    }
    if (!valid(result))
        return invalid(error);
    session = std::move(result);
    snapshots = std::move(loaded);
    return true;
}

// Drop the shared bytes before the GUI takes a fresh copy. Keep the digest
// until the replacement index commits so rollback and cleanup still work.
void SessionStore::releaseContent(const QString &id)
{
    auto entry = snapshots.find(id);
    if (entry != snapshots.end()) entry->bytes.clear();
}

bool SessionStore::save(const Session &session, QString &error)
{
    error.clear();
    if (!valid(session))
        return invalid(error);
    if (!ensureDirectory(directory, error))
        return false;

    QJsonArray tabs;
    QHash<QString, Snapshot> pending;
    QSet<QString> obsolete;
    for (const auto &old : std::as_const(snapshots))
        obsolete.insert(old.digest);

    // A failed write must not leave new copies of discarded drafts behind.
    QSet<QString> written;
    QStringList created;
    auto rollback = qScopeGuard([&] {
        for (const auto &path : std::as_const(created))
            QFile::remove(path);
    });
    for (const auto &t : session.tabs) {
        QJsonObject obj{{"id", t.id}, {"path", t.path}, {"title", t.title},
                        {"sidebar", t.sidebar}, {"indent", t.indent},
                        {"language", t.language}, {"modified", t.modified}, {"bom", t.bom},
                        {"diskHash", QString::fromLatin1(t.diskHash.toHex())},
                        {"cursor", t.cursor}, {"anchor", t.anchor},
                        {"firstLine", t.firstLine}, {"xOffset", t.xOffset}};
        if (t.needsSnapshot()) {
            // QByteArray shares storage with the tab until its contents change.
            auto snapshot = snapshots.value(t.id);
            if (snapshot.bytes.isNull() || snapshot.bytes != t.content) {
                if (!t.content.isValidUtf8())
                    return invalid(error);
                snapshot = {digest(t.content), t.content};
            }
            const QString path = directory + "/" + snapshot.digest + ".utf8";
            const QFileInfo info(path);
            if (info.isSymLink() || (info.exists() && !info.isFile()))
                return invalid(error);
            const bool known = obsolete.contains(snapshot.digest) || written.contains(snapshot.digest);
            const bool exists = info.exists();
            if (!known || !exists || info.size() != t.content.size()) {
                if (!writeFile(path, t.content, error))
                    return false;
                if (!exists && !known)
                    created.append(path);
                written.insert(snapshot.digest);
            }
            pending.insert(t.id, snapshot);
            obj["snapshot"] = snapshot.digest;
        }
        tabs.append(obj);
    }

    // Publish the index last. Until commit, every old snapshot is still usable.
    const QJsonObject root{{"version", 1}, {"tabs", tabs}, {"active", session.active},
                           {"nextNumber", session.nextNumber}, {"fontSize", session.fontSize},
                           {"sidebarWidth", session.sidebarWidth}, {"sidebar", session.sidebar}, {"wrap", session.wrap}};
    if (!writeFile(directory + "/session.json", QJsonDocument(root).toJson(QJsonDocument::Compact), error))
        return false;

    // Only remove files referenced by a previously verified session.
    rollback.dismiss();
    for (const auto &snapshot : std::as_const(pending))
        obsolete.remove(snapshot.digest);
    for (const auto &hash : std::as_const(obsolete))
        QFile::remove(directory + "/" + hash + ".utf8");
    snapshots = std::move(pending);
    return true;
}
