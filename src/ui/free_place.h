// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QRect>

// --- Version ------------------------------------------------------------
// free_place.h 2.0.54

// --- Version history ----------------------------------------------------
// v2.0.54: Initial release: the part of a screen the desktop's own bars leave free

class QScreen;

// Without the taskbar and other panels. On Wayland a program is not told where they are, so they count as free there.
QRect freePlace(const QScreen *screen);
