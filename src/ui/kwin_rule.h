// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QString>

// --- Version ------------------------------------------------------------
// kwin_rule.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// KDE Wayland: a program can't place its own window there, so a KWin window rule keeps the position.
namespace kwin_rule {

// The remote window's title, as a regular expression: not the About box, the update window or the address dialog.
inline const QString remoteTitle = QStringLiteral("^Denon Remote [0-9.]+$");
// KWin tells windows apart by title only. This invisible character ends the title of the address dialog, which reads
// the same as the remote window's.
inline constexpr QChar otherWindow(0x2060);

// Creates the rule for the remote window alone, or limits an earlier version's rule to it, and removes the rule of the
// old name (its position is kept). True when the rules changed.
bool ensure();
void storePosition(const QString &position);  // "x,y"

} // namespace kwin_rule
