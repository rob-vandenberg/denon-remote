// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/autostart.h"

#include "core/app_info.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>

// --- Version ------------------------------------------------------------
// autostart.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

namespace autostart {

QString windowsRunKey = u"Software\\Microsoft\\Windows\\CurrentVersion\\Run"_s;

namespace {

const QString runName = u"Denon Remote"_s;

QString folder()
{
    return app::configHome() + u"/autostart/"_s;
}

bool exists(const QString &path)
{
    return QFileInfo::exists(path);
}

bool hasOldEntry()
{
    const QStringList old = oldEntryPaths();
    return std::any_of(old.cbegin(), old.cend(), exists);
}

QSettings runKey()
{
    return QSettings(u"HKEY_CURRENT_USER\\"_s + windowsRunKey, QSettings::NativeFormat);
}

QString setOnWindows(bool on)
{
    QSettings key = runKey();
    if (on)
        key.setValue(runName, startCommand());
    else
        key.remove(runName);
    key.sync();
    return key.status() == QSettings::NoError ? QString() : u"Windows refused the change."_s;
}

QString removeEntries(const QStringList &paths)
{
    for (const QString &path : paths) {
        QFile file(path);
        if (file.exists() && !file.remove())
            return file.errorString();
    }
    return {};
}

// A copy of the menu entry, or a small one of its own when the program was started from a folder.
QByteArray entryText()
{
    const QString menuEntry = QStandardPaths::locate(QStandardPaths::ApplicationsLocation,
                                                     QLatin1StringView(app::id) + u".desktop"_s);
    QFile file(menuEntry);
    if (!menuEntry.isEmpty() && file.open(QIODevice::ReadOnly))
        return file.readAll();
    return u"[Desktop Entry]\nType=Application\nName=%1\nExec=%2\nIcon=%3\nTerminal=false\n"_s
        .arg(QLatin1StringView(app::name), startCommand(), QLatin1StringView(app::id)).toUtf8();
}

QString setOnLinux(bool on)
{
    if (!on)
        return removeEntries(QStringList{entryPath()} + oldEntryPaths());
    QDir().mkpath(folder());
    QFile file(entryPath());
    if (!file.open(QIODevice::WriteOnly) || file.write(entryText()) < 0 || !file.flush())
        return file.errorString();
    file.close();
    return removeEntries(oldEntryPaths());  // only now: one entry, so the program is never started twice
}

} // namespace

QString startCommand()
{
    return u'"' + QDir::toNativeSeparators(QCoreApplication::applicationFilePath()) + u'"';
}

QString entryPath()
{
    return folder() + QLatin1StringView(app::id) + u".desktop"_s;
}

QStringList oldEntryPaths()
{
    return {folder() + u"denonremote.desktop"_s, folder() + u"denremote.desktop"_s};
}

bool isEnabled()
{
    if (app::windows)
        return runKey().contains(runName);
    return exists(entryPath()) || hasOldEntry();
}

QString set(bool on)
{
    const QString error = app::windows ? setOnWindows(on) : setOnLinux(on);
    if (!error.isEmpty())
        app::warn(u"Could not change starting at login: "_s + error);
    return error;
}

void moveOldEntry()
{
    if (!app::windows && !exists(entryPath()) && hasOldEntry())
        set(true);
}

} // namespace autostart
