#include "window.h"
#include "style.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QMessageBox>
#include <QStandardPaths>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("jot");
    app.setApplicationDisplayName("Jot");
    app.setApplicationVersion(JOT_VERSION);
    app.setDesktopFileName("jot");
    Style::apply(app);
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("arquivos", "Arquivos de texto UTF-8", "[arquivos…]");
    parser.process(app);
    QStringList paths;
    for (const auto &path : parser.positionalArguments())
        paths << QFileInfo(path).absoluteFilePath();

#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    const auto root = QStandardPaths::writableLocation(QStandardPaths::StateLocation);
#else
    QString state = qEnvironmentVariable("XDG_STATE_HOME");
    if (!QDir::isAbsolutePath(state)) state = QDir::homePath() + "/.local/state";
    const auto root = QDir(state).filePath(app.applicationName());
#endif
    if (root.isEmpty() || !QDir().mkpath(root)) {
        QMessageBox::critical(nullptr, "Jot", "Não foi possível criar a pasta da sessão.");
        return 1;
    }
    QLockFile lock(root + "/jot.lock");
    lock.setStaleLockTime(0);
    const auto socketPath = root + "/jot.sock";
    if (!lock.tryLock()) {
        QLocalSocket client;
        client.connectToServer(socketPath);
        if (client.waitForConnected(1000)) {
            client.write(QJsonDocument(QJsonArray::fromStringList(paths)).toJson(QJsonDocument::Compact) + '\n');
            if (client.waitForBytesWritten(1000)) return 0;
        }
        QMessageBox::warning(nullptr, "Jot", "Não foi possível acessar a sessão em uso.");
        return 1;
    }
    Window window(root);
    if (!window.start(paths)) return 1;
    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(socketPath);
    QObject::connect(&server, &QLocalServer::newConnection, &window, [&] {
        auto *client = server.nextPendingConnection();
        QObject::connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
        auto receive = [client, &window] {
            if (!client->canReadLine()) return;
            const auto files = QJsonDocument::fromJson(client->readLine()).array();
            QStringList paths;
            for (const auto &path : files)
                if (path.isString()) paths << path.toString();
            if (window.isMinimized()) window.showNormal();
            window.open(paths);
            window.raise();
            window.activateWindow();
        };
        QObject::connect(client, &QLocalSocket::readyRead, &window, receive);
        receive();
    });
    if (!server.listen(socketPath)) qWarning() << server.errorString();
    window.show();
    return app.exec();
}
