// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QString>

#include <functional>

// --- Version ------------------------------------------------------------
// running_copy.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

class QLocalServer;
class QObject;

// Only one copy runs at a time: the running copy listens, a second start asks it to come forward and quits.
namespace running_copy {

QString lockFilePath();
QString serverName();  // one name per user

// The running copy: calls show whenever a second start asks. The server belongs to parent.
QLocalServer *listen(QObject *parent, const QString &name, std::function<void()> show);
// A second start: true when the request went out.
bool ask(const QString &name);

} // namespace running_copy
