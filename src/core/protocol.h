// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

// --- Version ------------------------------------------------------------
// protocol.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The words of the Denon control protocol. A volume is kept in half steps ("raw"), so 0.5 is never lost.

struct Zone {
    int id;
    QString name;
    int maximumVolume;  // in whole steps
};

struct Selector {
    QString id;
    QString name;
    int zones = 0b11;   // 1 main, 2 zone 2
};

struct NamedCode {
    QString name;
    QString code;
};

// Splits the receiver's byte stream into messages, which end with a carriage return.
class LineParser
{
public:
    QStringList feed(const QByteArray &data);

private:
    QByteArray m_buffer;
};

namespace protocol {

// The buttons of the second page and the groups in the tray menu.
const QList<NamedCode> &soundModes();

// Some models report GAME where the input list says GAME1; both are the same input.
QString canonicalSource(const QString &code);
// The name of an input the receiver does not rename.
QString defaultSourceName(const QString &code);
// "50" is 100, "505" is 101; nothing for anything else.
std::optional<int> parseVolume(const QString &digits);
// 100 is "50", 101 is "505".
QString volumeCommand(int raw);
// A zone 2 message that is not an input: ON, MUON, SLP and so on.
bool isZoneSetting(const QString &value);
// The direct command of an entry of the receiver's sound mode list; empty when it has none.
QString modeCommand(const QString &modeName);
// The name of a sound mode as the receiver reports it (MS...).
QString modeName(const QString &reported);
// "PURE DIRECT" is "Pure Direct".
QString titleCase(const QString &text);
bool isDigits(const QString &text);  // 0 to 9 only, and not empty

} // namespace protocol
