// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include "ui/taskbar_theme.h"

#include <QObject>
#include <QSystemTrayIcon>

#include <memory>

// --- Version ------------------------------------------------------------
// tray.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

class QAction;
class QActionGroup;
class QMenu;
class RemoteWindow;
class State;

// The tray icon and its quick menu, which is also the menu behind the "More" buttons of the remote window.
class Tray : public QObject
{
    Q_OBJECT

public:
    Tray(State &state, RemoteWindow &window, QObject *parent = nullptr);
    ~Tray() override;

    QMenu *menu() const { return m_menu.get(); }
    QMenu *inputMenu() const { return m_inputMenu; }
    QMenu *modeMenu() const { return m_modeMenu; }
    QMenu *quickMenu() const { return m_quickMenu; }
    QAction *powerAction() const { return m_powerAction; }
    QAction *autostartAction() const { return m_autostartAction; }
    const QSystemTrayIcon &icon() const { return m_icon; }
    const QString &look() const { return m_look; }  // the file of the icon shown

    void updateLook();     // the icon of the desktop's theme (on Windows: the taskbar's)
    void showAutostart();  // the tick always shows what is really set
    void onActivated(QSystemTrayIcon::ActivationReason reason);

signals:
    void addressRequested();
    void aboutRequested();

private:
    void buildMenu();
    void fillModeMenu();
    void setAutostart(bool on);
    void rebuild();
    void refresh();
    QString stateText() const;

    State &m_state;
    RemoteWindow &m_window;
    QString m_look;
    TaskbarTheme m_taskbarTheme;
    std::unique_ptr<QMenu> m_menu;
    QSystemTrayIcon m_icon;
    QActionGroup *m_inputActions = nullptr;
    QMenu *m_inputMenu = nullptr;
    QMenu *m_modeMenu = nullptr;
    QMenu *m_quickMenu = nullptr;
    QAction *m_powerAction = nullptr;
    QAction *m_muteAction = nullptr;
    QAction *m_dimmerAction = nullptr;
    QAction *m_autostartAction = nullptr;
};
