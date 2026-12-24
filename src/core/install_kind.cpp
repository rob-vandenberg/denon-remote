// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/install_kind.h"

#include "core/app_info.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

// --- Version ------------------------------------------------------------
// install_kind.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

InstallKind installKind()
{
    const QFileInfo program(QCoreApplication::applicationFilePath());
    if (app::windows)
        return QFileInfo::exists(program.path() + u"/unins000.exe"_s) ? InstallKind::Setup : InstallKind::None;
    if (program.canonicalFilePath() != QLatin1StringView(installedProgram))
        return InstallKind::None;
    if (QFileInfo::exists(u"/var/lib/dpkg/info/denon-remote.list"_s))
        return InstallKind::Deb;
    QProcess query;
    query.start(u"rpm"_s, {u"-q"_s, u"--quiet"_s, QLatin1StringView(app::id)});
    const bool known = query.waitForFinished(5000) && query.exitStatus() == QProcess::NormalExit
                       && query.exitCode() == 0;
    return known ? InstallKind::Rpm : InstallKind::None;
}

QStringList installCommand(InstallKind kind, const QString &path)
{
    QList<QStringList> tools;
    if (kind == InstallKind::Deb)
        tools = {{u"apt-get"_s, u"install"_s, u"-y"_s, path}};
    else if (kind == InstallKind::Rpm)
        tools = {{u"dnf"_s, u"install"_s, u"-y"_s, path},
                 // The package is not signed; the download was checked against GitHub's fingerprint.
                 {u"zypper"_s, u"--non-interactive"_s, u"install"_s, u"--allow-unsigned-rpm"_s, path},
                 {u"rpm"_s, u"-U"_s, path}};
    const QString pkexec = QStandardPaths::findExecutable(u"pkexec"_s);
    for (QStringList &tool : tools) {
        const QString found = QStandardPaths::findExecutable(tool.first());
        if (!pkexec.isEmpty() && !found.isEmpty()) {
            tool.first() = found;
            return QStringList{pkexec} + tool;
        }
    }
    return {};
}
