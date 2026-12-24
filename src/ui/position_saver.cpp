// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/position_saver.h"

#include "core/app_info.h"
#include "ui/kwin_rule.h"

#include <QFile>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QScreen>
#include <QStandardPaths>
#include <QWidget>

#ifndef Q_OS_WIN
#include <QDBusConnection>
#include <QDBusMessage>
#endif

// --- Version ------------------------------------------------------------
// position_saver.cpp 2.0.53

// --- Version history ----------------------------------------------------
// v2.0.53: KWin also tells how much room the screen has
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

#ifndef Q_OS_WIN
namespace {

const QString service = u"org.denon_remote.App"_s;  // D-Bus names allow no "-"
const QString plugin = u"denon-remote-position-report"_s;
const QString script = uR"(
for (const w of workspace.windowList()) {
    if (w.resourceClass == "denon-remote" && w.normalWindow && /%1/.test(w.caption)) {
        const g = w.frameGeometry;
        const area = workspace.clientArea(KWin.MaximizeArea, w);
        callDBus("org.denon_remote.App", "/Position", "org.denon_remote.Position", "setRoom",
                 Math.floor(area.width - g.width + w.clientGeometry.width) + ","
                 + Math.floor(area.height - g.height + w.clientGeometry.height));
        callDBus("org.denon_remote.App", "/Position", "org.denon_remote.Position", "setPosition",
                 Math.round(g.x) + "," + Math.round(g.y));
    }
}
)"_s.arg(kwin_rule::remoteTitle);

QVariantList callKWin(const QString &path, const QString &interface, const QString &method,
                      const QVariantList &arguments = {})
{
    QDBusMessage call = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, path, interface, method);
    call.setArguments(arguments);
    const QDBusMessage reply = QDBusConnection::sessionBus().call(call);
    return reply.type() == QDBusMessage::ReplyMessage ? reply.arguments() : QVariantList();
}

} // namespace
#endif

PositionSaver::PositionSaver(std::optional<QPoint> stored, Store store, QObject *parent)
    : QObject(parent), m_stored(stored), m_store(std::move(store))
{
    const QString platform = QGuiApplication::platformName();
    placesItself = platform == "xcb"_L1 || platform == "windows"_L1;
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(300);
    connect(&m_timeout, &QTimer::timeout, this, &PositionSaver::finish);
#ifndef Q_OS_WIN
    QDBusConnection bus = QDBusConnection::sessionBus();
    asksKWin = platform.startsWith("wayland"_L1) && bus.isConnected() && bus.registerService(service)
               && bus.registerObject(u"/Position"_s, this, QDBusConnection::ExportAllSlots);
    if (asksKWin && kwin_rule::ensure())
        callKWin(u"/KWin"_s, u"org.kde.KWin"_s, u"reconfigure"_s);  // KWin reads the new rule now
#endif
}

void PositionSaver::place(QWidget *window) const
{
    if (placesItself && m_stored && QGuiApplication::screenAt(*m_stored))
        window->move(*m_stored);
}

void PositionSaver::capture(const QPoint &position, std::function<void()> done)
{
    if (placesItself && m_stored != position) {
        m_stored = position;
        if (m_store)
            m_store(position);
    }
#ifndef Q_OS_WIN
    if (asksKWin) {
        if (done && m_done) {  // an earlier question still waits for its answer: both are served by it
            m_done = [first = std::move(m_done), second = std::move(done)] {
                first();
                second();
            };
        } else if (done) {
            m_done = std::move(done);
        }
        if (m_timeout.isActive())
            return;  // KWin is asked already
        m_timeout.start();
        QFile file(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/denon-remote-position.js"_s);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(script.toUtf8());
            file.close();
        }
        const QVariantList loaded =
            callKWin(u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"loadScript"_s, {file.fileName(), plugin});
        if (!loaded.isEmpty() && loaded.first().toInt() >= 0)
            callKWin(u"/Scripting/Script%1"_s.arg(loaded.first().toInt()), u"org.kde.kwin.Script"_s, u"run"_s);
        else
            finish();
        return;
    }
#endif
    if (done)
        done();
}

void PositionSaver::setPosition(const QString &value)
{
    static const QRegularExpression position(u"\\A-?[0-9]+,-?[0-9]+\\z"_s);
    if (value != m_told && position.match(value).hasMatch()) {
        kwin_rule::storePosition(value);
        m_told = value;
    }
    finish();
}

void PositionSaver::setRoom(const QString &value)
{
    static const QRegularExpression room(u"\\A([0-9]{1,6}),([0-9]{1,6})\\z"_s);
    if (const QRegularExpressionMatch match = room.match(value); match.hasMatch())
        emit roomKnown({match.captured(1).toInt(), match.captured(2).toInt()});
}

void PositionSaver::finish()
{
    m_timeout.stop();
#ifndef Q_OS_WIN
    callKWin(u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"unloadScript"_s, {plugin});
#endif
    if (const std::function<void()> done = std::exchange(m_done, nullptr))
        done();
}
