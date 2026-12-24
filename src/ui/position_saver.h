// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QObject>
#include <QPoint>
#include <QTimer>

#include <functional>
#include <optional>

// --- Version ------------------------------------------------------------
// position_saver.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

class QWidget;

// Remembers the position of the remote window across hides and logins.
// X11 and Windows: the program reads and restores the position itself; it is in the settings.
// KDE Wayland: a program can do neither, and KWin does not save positions to disk, so a one-shot KWin script reports
// the position and it is stored in the KWin rule.
class PositionSaver : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.denon_remote.Position")

public:
    using Store = std::function<void(const QPoint &)>;

    PositionSaver(std::optional<QPoint> stored, Store store, QObject *parent = nullptr);

    void place(QWidget *window) const;  // puts the window back, unless that spot is no longer on a screen
    // Stores the position; done runs whether or not it worked.
    void capture(const QPoint &position, std::function<void()> done = {});

    bool placesItself;    // X11 and Windows
    bool asksKWin = false;

public slots:
    void setPosition(const QString &value);  // called by the KWin script

private:
    void finish();

    std::optional<QPoint> m_stored;
    Store m_store;
    std::function<void()> m_done;
    QString m_told;  // what KWin told last
    QTimer m_timeout;
};
