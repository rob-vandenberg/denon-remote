// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/tray.h"

#include "core/app_info.h"
#include "core/autostart.h"
#include "core/receiver.h"
#include "core/state.h"
#include "ui/icons.h"
#include "ui/remote_window.h"
#include "ui/theme.h"

#include <QAction>
#include <QActionGroup>
#include <QGuiApplication>
#include <QMenu>
#include <QStyleHints>

// --- Version ------------------------------------------------------------
// tray.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

Tray::Tray(State &state, RemoteWindow &window, QObject *parent)
    : QObject(parent), m_state(state), m_window(window), m_menu(std::make_unique<QMenu>())
{
    connect(&m_icon, &QSystemTrayIcon::activated, this, &Tray::onActivated);
    buildMenu();
    m_icon.setContextMenu(m_menu.get());
    connect(&state, &State::changed, this, &Tray::refresh);
    connect(&state, &State::infoChanged, this, &Tray::rebuild);
    updateLook();
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &Tray::updateLook);
    connect(&m_taskbarTheme, &TaskbarTheme::changed, this, &Tray::updateLook);
    refresh();
    m_icon.show();
}

Tray::~Tray() = default;

void Tray::buildMenu()
{
    m_menu->addAction(u"Show remote"_s, &m_window, &RemoteWindow::toggle);
    m_menu->addSeparator();
    m_powerAction = m_menu->addAction(u"Power"_s);
    m_powerAction->setCheckable(true);
    connect(m_powerAction, &QAction::triggered, this, [this](bool on) { m_state.setPower(1, on); });
    m_muteAction = m_menu->addAction(u"Mute"_s);
    m_muteAction->setCheckable(true);
    connect(m_muteAction, &QAction::triggered, this, [this] { m_state.toggleMute(1); });
    m_inputMenu = m_menu->addMenu(u"Input"_s);
    m_inputActions = new QActionGroup(this);
    m_modeMenu = m_menu->addMenu(u"Sound mode"_s);
    connect(m_modeMenu, &QMenu::aboutToShow, this, &Tray::fillModeMenu);
    fillModeMenu();
    m_quickMenu = m_menu->addMenu(u"Quick Select"_s);
    for (int number = 1; number <= 4; ++number)
        m_quickMenu->addAction(u"Quick Select %1"_s.arg(number), this, [this, number] { m_state.quickSelect(number); });
    m_dimmerAction =
        m_menu->addAction(u"Display dimmer"_s, this, [this] { m_state.receiver().send(u"DIM SEL"_s); });
    m_menu->addSeparator();
    m_autostartAction = m_menu->addAction(u"Start at login"_s);
    m_autostartAction->setCheckable(true);
    connect(m_autostartAction, &QAction::triggered, this, &Tray::setAutostart);
    connect(m_menu.get(), &QMenu::aboutToShow, this, &Tray::showAutostart);  // it may change outside the program
    showAutostart();
    m_menu->addAction(u"Receiver address…"_s, this, &Tray::addressRequested);
    m_menu->addAction(u"About…"_s, this, &Tray::aboutRequested);
    m_menu->addAction(u"Quit"_s, &m_window, &RemoteWindow::quit);
}

// The receiver's own modes for the current input, the active one ticked, and the mode groups.
void Tray::fillModeMenu()
{
    m_modeMenu->clear();
    for (const QString &name : m_state.modeOptions()) {
        QAction *action = m_modeMenu->addAction(name, this, [this, name] { m_state.selectModeOption(name); });
        action->setCheckable(true);
        action->setChecked(name == m_state.modeLabel());
    }
    if (m_state.modeOptions().isEmpty())
        m_modeMenu->addAction(u"No modes reported yet"_s)->setEnabled(false);
    m_modeMenu->addSeparator();
    for (const NamedCode &mode : protocol::soundModes())
        m_modeMenu->addAction(mode.name, this, [this, code = mode.code] { m_state.setMode(code); });
}

void Tray::showAutostart()
{
    m_autostartAction->setChecked(autostart::isEnabled());
}

void Tray::setAutostart(bool on)
{
    const QString error = autostart::set(on);
    showAutostart();
    if (!error.isEmpty())
        m_icon.showMessage(QLatin1StringView(app::name), u"Could not change starting at login: "_s + error,
                           QSystemTrayIcon::Warning);
}

void Tray::rebuild()
{
    m_inputMenu->clear();
    const QList<QAction *> old = m_inputActions->actions();
    for (QAction *action : old) {
        m_inputActions->removeAction(action);
        action->deleteLater();
    }
    for (const Selector &selector : m_state.selectors()) {
        if (!(selector.zones & 1))
            continue;
        auto *action = new QAction(selector.name, this);
        action->setCheckable(true);
        action->setData(selector.id);
        connect(action, &QAction::triggered, this, [this, code = selector.id] { m_state.setSource(1, code); });
        m_inputActions->addAction(action);
        m_inputMenu->addAction(action);
    }
    refresh();
}

void Tray::onActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason == QSystemTrayIcon::Trigger)
        m_window.toggle();
    else if (reason == QSystemTrayIcon::MiddleClick)
        m_state.toggleMute(1);
}

QString Tray::stateText() const
{
    if (!m_state.isOnline())
        return u"Not connected"_s;
    if (!m_state.isOn(1))
        return (m_state.model().isEmpty() ? u"Receiver"_s : m_state.model()) + u": standby"_s;
    const QString volume = m_state.isMuted(1) ? u"muted"_s : m_state.formatVolume(m_state.volume(1));
    return u"%1\n%2 · %3\n%4"_s.arg(m_state.model(), m_state.sourceName(), volume, m_state.modeName());
}

void Tray::refresh()
{
    const bool online = m_state.isOnline();
    const bool on = online && m_state.isOn(1);
    m_icon.setToolTip(stateText());
    m_powerAction->setEnabled(online);
    m_powerAction->setChecked(on);
    for (QAction *action : {m_muteAction, m_inputMenu->menuAction(), m_modeMenu->menuAction(),
                            m_quickMenu->menuAction(), m_dimmerAction})
        action->setEnabled(on);
    m_muteAction->setChecked(m_state.isMuted(1));
    const QList<QAction *> inputs = m_inputActions->actions();
    for (QAction *action : inputs)
        action->setChecked(m_state.sameSource(1, action->data().toString()));
}

void Tray::updateLook()
{
    m_look = icons::trayIconFile(theme::isDesktopDark(true));
    m_icon.setIcon(icons::fromFile(m_look));
}
