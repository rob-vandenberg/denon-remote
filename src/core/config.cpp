// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/config.h"

#include "core/app_info.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

// --- Version ------------------------------------------------------------
// config.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

QString Config::filePath()
{
    return app::configHome() + u'/' + QLatin1StringView(app::id) + u"/config.json"_s;
}

QStringList Config::oldFilePaths()
{
    return {app::configHome() + u"/denonremote/config.json"_s, app::configHome() + u"/denremote/config.json"_s};
}

Config Config::load()
{
    Config config;
    const QStringList paths = QStringList{filePath()} + oldFilePaths();
    for (const QString &path : paths) {
        if (!QFileInfo::exists(path))
            continue;
        QFile file(path);
        if (file.open(QIODevice::ReadOnly))
            config.values = QJsonDocument::fromJson(file.readAll()).object();
        break;
    }
    return config;
}

Config Config::inMemory()
{
    Config config;
    config.m_onDisk = false;
    return config;
}

bool Config::save() const
{
    if (!m_onDisk)
        return true;
    QDir().mkpath(QFileInfo(filePath()).path());
    QSaveFile file(filePath());  // a full disk leaves the settings there were
    if (file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(values).toJson()) >= 0 && file.commit())
        return true;
    app::warn(u"Could not save the settings: "_s + file.errorString());
    return false;
}

void Config::store(const QString &key, const QJsonValue &value)
{
    if (value.isNull())
        values.remove(key);
    else
        values[key] = value;
    save();
}
