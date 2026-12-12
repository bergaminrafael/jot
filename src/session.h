#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QVector>

struct TabState {
    QString id, path, title, language;
    QByteArray content, diskHash;
    bool modified = false, bom = false, sidebar = false;
    int indent = 0; // 0 uses the language default.
    int cursor = 0, anchor = 0, firstLine = 0, xOffset = 0;

    bool needsSnapshot() const { return path.isEmpty() || modified; }
};

struct Session {
    QVector<TabState> tabs;
    int active = 0, nextNumber = 1;
    bool sidebar = false, wrap = false;
    int fontSize = 15, sidebarWidth = 220;
};

class SessionStore {
public:
    explicit SessionStore(QString directory);
    bool load(Session &session, QString &error);
    bool save(const Session &session, QString &error);
    void releaseContent(const QString &id);

private:
    struct Snapshot {
        QString digest;
        QByteArray bytes;
    };
    QString directory;
    QHash<QString, Snapshot> snapshots;
};
