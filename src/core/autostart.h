// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QString>
#include <QStringList>

// --- Version ------------------------------------------------------------
// autostart.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// "Start at login". Linux: an entry in the autostart folder, a copy of the menu entry. Windows: the user's Run key.
namespace autostart {

QString startCommand();        // the command that starts this same copy
QString entryPath();           // Linux
QStringList oldEntryPaths();   // Linux: made under the old names
extern QString windowsRunKey;  // under HKEY_CURRENT_USER; the tests use a key of their own

bool isEnabled();
// Returns what went wrong; empty when it worked.
QString set(bool on);
// An entry of an old name becomes one of the current name, so it names the current menu entry.
void moveOldEntry();

} // namespace autostart
