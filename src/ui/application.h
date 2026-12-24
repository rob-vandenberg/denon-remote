// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include "core/config.h"
#include "core/discovery.h"
#include "core/receiver.h"
#include "core/state.h"
#include "core/updater.h"
#include "ui/position_saver.h"
#include "ui/remote_window.h"
#include "ui/tray.h"

#include <QObject>
#include <QTimer>

#include <memory>

// --- Version ------------------------------------------------------------
// application.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

class AboutBox;
class QInputDialog;
class UpdateWindow;

// The running program: the receiver, its state, the remote window, the tray icon and the dialogs, with the settings.
class Application : public QObject
{
    Q_OBJECT

public:
    Application(Config config, const QString &host, int port, bool show, InstallKind kind);
    ~Application() override;

    // The parts are destroyed in the opposite order: the windows before what they show.
    Config config;
    Receiver receiver;
    State state;
    Updater updater;
    RemoteWindow window;
    PositionSaver saver;
    Tray tray;

    AboutBox *about() const { return m_about.get(); }
    UpdateWindow *updateWindow() const { return m_updateWindow.get(); }

    void showAbout();   // one at a time, brought forward when it is open already
    void askAddress();
    std::unique_ptr<QInputDialog> addressDialog();
    void useAddress(const QString &host);  // a manual choice, which replaces the remembered receiver
    void onFound(const QString &host);     // a receiver answered the network search

private:
    void useHost(const QString &host);
    void rememberDevice(const DeviceDetails &details);
    void offerUpdate(bool byHand);
    void offerWaitingUpdate();
    void centre(QWidget *window);  // on the remote window, or on the screen
    QRect frameToCentreOn() const;
    void restyle();

    Discovery m_discovery;
    QTimer m_scan;
    std::unique_ptr<AboutBox> m_about;
    std::unique_ptr<UpdateWindow> m_updateWindow;
    bool m_updateWaiting = false;
};
