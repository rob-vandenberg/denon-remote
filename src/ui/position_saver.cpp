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

#include <algorithm>

#ifndef Q_OS_WIN
#include <QDBusConnection>
#include <QDBusMessage>
#endif

// --- Version ------------------------------------------------------------
// position_saver.cpp 2.0.54

// --- Version history ----------------------------------------------------
// v2.0.54: KWin is asked to move the window onto the screen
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
        const g = {x: w.frameGeometry.x, y: w.frameGeometry.y,
                   width: w.frameGeometry.width, height: w.frameGeometry.height};
        const area = workspace.clientArea(KWin.MaximizeArea, w);
        callDBus("org.denon_remote.App", "/Position", "org.denon_remote.Position", "setRoom",
                 Math.floor(area.width - g.width + w.clientGeometry.width) + ","
                 + Math.floor(area.height - g.height + w.clientGeometry.height));
        let seen = 0;
        for (const screen of workspace.screens) {
            const free = workspace.clientArea(KWin.MaximizeArea, screen, workspace.currentDesktop);
            seen += Math.max(0, Math.min(g.x + g.width, free.x + free.width) - Math.max(g.x, free.x))
                    * Math.max(0, Math.min(g.y + g.height, free.y + free.height) - Math.max(g.y, free.y));
        }
        if (%2 && seen < g.width * g.height - 1) {
            g.x = Math.max(area.x, Math.min(g.x, area.x + area.width - g.width));
            g.y = Math.max(area.y, Math.min(g.y, area.y + area.height - g.height));
            w.frameGeometry = g;
        }
        callDBus("org.denon_remote.App", "/Position", "org.denon_remote.Position", "setPosition",
                 Math.round(g.x) + "," + Math.round(g.y));
    }
}
)"_s;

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

bool PositionSaver::place(QWidget *window) const
{
    if (!placesItself || !m_stored)
        return false;
    const QRect spot(*m_stored, window->size());  // its corner can be just off the screen
    const QList<QScreen *> screens = QGuiApplication::screens();
    const bool seen = std::any_of(screens.begin(), screens.end(),
                                  [&spot](const QScreen *screen) { return screen->geometry().intersects(spot); });
    if (seen)
        window->move(*m_stored);
    return seen;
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
        if (!m_timeout.isActive())  // else KWin is asked already
            ask();
        return;
    }
#endif
    if (done)
        done();
}

void PositionSaver::askToShowWhole()
{
    if (!asksKWin)
        return;
    m_showWhole = true;
    if (!m_timeout.isActive())  // else finish() asks
        ask();
}

void PositionSaver::ask()
{
#ifndef Q_OS_WIN
    m_timeout.start();
    const QString code = script.arg(kwin_rule::remoteTitle, std::exchange(m_showWhole, false) ? u"true"_s : u"false"_s);
    QFile file(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/denon-remote-position.js"_s);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(code.toUtf8());
        file.close();
    }
    const QVariantList loaded =
        callKWin(u"/Scripting"_s, u"org.kde.kwin.Scripting"_s, u"loadScript"_s, {file.fileName(), plugin});
    if (!loaded.isEmpty() && loaded.first().toInt() >= 0)
        callKWin(u"/Scripting/Script%1"_s.arg(loaded.first().toInt()), u"org.kde.kwin.Script"_s, u"run"_s);
    else
        finish();
#endif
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
    if (m_showWhole && !m_timeout.isActive())
        ask();
}
