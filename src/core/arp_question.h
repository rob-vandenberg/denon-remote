// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QByteArray>
#include <QString>

// --- Version ------------------------------------------------------------
// arp_question.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// Linux: the direct question to the receiver's network card (decision D-001). Some receivers ignore the system's
// broadcast lookup, so after a restart no connection gets through until the receiver happens to contact this computer.
// Their answer to a question sent straight to their card fills the system's table at once.
namespace arp {

// The card address the system's table (the text of /proc/net/arp) holds for host, as "02:00:00:00:00:51"; empty when
// the table has no complete entry for it.
QString cardAddress(const QString &host, const QString &table);
QString readTable();  // empty where the system has no such table

// An Ethernet frame that asks the card directly: who has ip? Tell ownIp at ownCard.
QByteArray request(const QString &ownCard, const QString &ownIp, const QString &card, const QString &ip);

// Makes the network right CAP_NET_RAW effective when the program holds it as permitted. The packages give it as
// permitted only: with an effective right Linux refuses to start the program wherever that right is not available.
bool switchOnNetworkRight();

// Sends the question on the network card whose network holds ip. Without the network right nothing is sent.
bool askDirectly(const QString &ip, const QString &card);

} // namespace arp
