// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QJsonObject>
#include <QString>

// --- Version ------------------------------------------------------------
// config.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The user's settings: config.json in the configuration folder, the same file as the Python version's.
class Config
{
public:
    static QString filePath();
    static QStringList oldFilePaths();  // read when filePath() is missing, newest name first
    static Config load();
    static Config inMemory();           // for the tests: save() writes nothing

    QJsonObject values;

    bool save() const;  // false, with a line on the error output, when it could not be written
    // Sets the value (a null value removes it) and saves.
    void store(const QString &key, const QJsonValue &value);

private:
    bool m_onDisk = true;
};
