// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include "core/releases.h"

#include <QStringList>

// --- Version ------------------------------------------------------------
// install_kind.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

inline constexpr char installedProgram[] = "/opt/denon-remote/denon-remote";  // where the .deb and .rpm put it

InstallKind installKind();

// The system's own package tool, started through pkexec, which asks for the password itself; empty when the system has
// none.
QStringList installCommand(InstallKind kind, const QString &path);
