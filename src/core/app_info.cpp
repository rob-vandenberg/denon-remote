// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/app_info.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>

#include <cstdio>

// --- Version ------------------------------------------------------------
// app_info.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

namespace app {

QString version()
{
    return QStringLiteral(DENON_REMOTE_VERSION);
}

QString title()
{
    return u"Denon Remote "_s + version();
}

QString programFolder()
{
    return QCoreApplication::applicationDirPath();
}

QString artFile(const QString &fileName)
{
    return programFolder() + u"/art/"_s + fileName;
}

QString modelsFolder()
{
    return artFile(u"models"_s);
}

QString logoFile()
{
    return modelsFolder() + u"/denon.svg"_s;
}

QString licenceText()
{
    QFile file(programFolder() + u"/LICENSE"_s);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(file.readAll());
}

QString configHome()
{
    const QString folder = qEnvironmentVariable(windows ? "APPDATA" : "XDG_CONFIG_HOME");
    if (!folder.isEmpty())
        return QDir::fromNativeSeparators(folder);
    return QDir::homePath() + (windows ? u"/AppData/Roaming"_s : u"/.config"_s);
}

void warn(const QString &text)
{
    std::fprintf(stderr, "%s\n", qPrintable(text));
}

} // namespace app
