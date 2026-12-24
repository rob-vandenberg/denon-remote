// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/running_copy.h"

#include "core/app_info.h"

#include <QDir>
#include <QEventLoop>
#include <QLocalServer>
#include <QLocalSocket>
#include <QStandardPaths>
#include <QTimer>

#ifdef Q_OS_UNIX
#include <pwd.h>
#include <unistd.h>
#endif

// --- Version ------------------------------------------------------------
// running_copy.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

namespace running_copy {

namespace {

const QByteArray showMessage = "show";

QString userName()
{
    for (const char *variable : {"LOGNAME", "USER", "LNAME", "USERNAME"}) {
        const QString name = qEnvironmentVariable(variable);
        if (!name.isEmpty())
            return name;
    }
#ifdef Q_OS_UNIX
    if (const passwd *entry = ::getpwuid(::getuid()))
        return QString::fromLocal8Bit(entry->pw_name);
#endif
    return {};
}

} // namespace

QString lockFilePath()
{
    // Qt's runtime folder on Linux; on Windows the temp folder, because there Qt names the home folder.
    QString folder = app::windows ? QString() : QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (folder.isEmpty())
        folder = QDir::tempPath();
    return folder + u'/' + QLatin1StringView(app::id) + u".lock"_s;
}

QString serverName()
{
    return QLatin1StringView(app::id) + u'-' + userName();
}

QLocalServer *listen(QObject *parent, const QString &name, std::function<void()> show)
{
    auto *server = new QLocalServer(parent);
    QLocalServer::removeServer(name);  // left behind by a copy that crashed; ours, since we hold the lock
    QObject::connect(server, &QLocalServer::newConnection, server, [server, show = std::move(show)] {
        while (QLocalSocket *connection = server->nextPendingConnection()) {
            const auto read = [connection, show] {
                if (connection->readAll().contains(showMessage))
                    show();
            };
            QObject::connect(connection, &QLocalSocket::readyRead, connection, read);
            QObject::connect(connection, &QLocalSocket::disconnected, connection, &QObject::deleteLater);
            read();  // the message may have arrived before the connection was taken
        }
    });
    if (!server->listen(name))
        app::warn(u"A second start cannot reach this one: "_s + server->errorString());
    return server;
}

bool ask(const QString &name)
{
    QLocalSocket socket;
    socket.connectToServer(name);
    if (!socket.waitForConnected(1000))
        return false;
    socket.write(showMessage);
    if (socket.bytesToWrite() > 0) {  // Windows writes in the background: let it go out before quitting
        QEventLoop loop;
        QObject::connect(&socket, &QLocalSocket::bytesWritten, &loop, &QEventLoop::quit);
        QTimer::singleShot(1000, &loop, &QEventLoop::quit);
        loop.exec();
    }
    const bool sent = socket.bytesToWrite() == 0;
    socket.disconnectFromServer();
    return sent;
}

} // namespace running_copy
