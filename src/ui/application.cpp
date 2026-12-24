// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/application.h"

#include "core/app_info.h"
#include "core/arp_question.h"
#include "ui/about_box.h"
#include "ui/theme.h"
#include "ui/update_window.h"

#include <QJsonArray>

// --- Version ------------------------------------------------------------
// application.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The start of the program, and which receiver it follows.

using namespace Qt::StringLiterals;

namespace {

std::optional<QPoint> storedPosition(const QJsonValue &saved)
{
    const QJsonArray position = saved.toArray();
    if (position.size() != 2)
        return std::nullopt;
    return QPoint(position[0].toInt(), position[1].toInt());
}

// The size comes first: the remote window is built at it.
QString themeAfterSize(const Config &config)
{
    theme::setSize(theme::validSize(config.values["size"_L1]));
    return theme::validTheme(config.values["theme"_L1]);
}

} // namespace

Application::Application(Config settings, const QString &host, int port, bool show, InstallKind kind)
    : config(std::move(settings)),
      receiver(host.isEmpty() ? config.values["host"_L1].toString() : host, port),
      state(receiver),
      updater(config, kind),
      window(state, themeAfterSize(config)),
      saver(storedPosition(config.values["window"_L1]),
            [this](const QPoint &position) {
                config.store(u"window"_s, QJsonArray{position.x(), position.y()});
            }),
      tray(state, window)
{
    receiver.card = config.values["card"_L1].toString();
    connect(&state, &State::deviceInfo, this, &Application::rememberDevice);
    window.setSaver(&saver);
    window.setMoreMenu(tray.menu());
    connect(&window, &RemoteWindow::sizeChanged, this, [this](int percent) { config.store(u"size"_s, percent); });
    connect(&window, &RemoteWindow::themeChanged, this,
            [this](const QString &theme) { config.store(u"theme"_s, theme); });
    connect(&window, &RemoteWindow::addressRequested, this, &Application::askAddress);
    connect(&window, &RemoteWindow::aboutRequested, this, &Application::showAbout);
    connect(&window, &RemoteWindow::restyled, this, &Application::restyle);
    connect(&tray, &Tray::addressRequested, this, &Application::askAddress);
    connect(&tray, &Tray::aboutRequested, this, &Application::showAbout);
    connect(&updater, &Updater::offered, this, &Application::offerUpdate);
    connect(&updater, &Updater::quitRequested, &window, &RemoteWindow::quit);
    updater.startAutomaticChecks();

    // Keep looking while offline, so a new address of the receiver is picked up by itself.
    connect(&m_discovery, &Discovery::found, this, &Application::onFound);
    m_scan.setInterval(Receiver::reconnectMs * 2);
    connect(&m_scan, &QTimer::timeout, this, [this] {
        if (!receiver.isOnline())
            m_discovery.probe();
    });
    if (host.isEmpty()) {
        m_scan.start();
        m_discovery.probe();
    }
    receiver.connectNow();
    if (show)
        window.show();
}

Application::~Application() = default;

void Application::onFound(const QString &host)
{
    if (receiver.isOnline() || (host == receiver.host() && receiver.isConnecting()))
        return;
    const QString savedMac = config.values["mac"_L1].toString();
    if (savedMac.isEmpty()) {
        useHost(host);
        return;
    }
    // Only follow the receiver we already know.
    fetchDeviceInfo(state.network(), host, this, [this, host, savedMac](const DeviceDetails &details) {
        if (details.mac.compare(savedMac, Qt::CaseInsensitive) == 0 && !receiver.isOnline())
            useHost(host);
    });
}

void Application::useHost(const QString &host)
{
    config.store(u"host"_s, host);
    receiver.setHost(host);
}

void Application::useAddress(const QString &host)
{
    if (host != receiver.host() || !receiver.isOnline()) {  // OK on the address in use changes nothing
        for (const QString &key : {u"mac"_s, u"model"_s, u"card"_s})
            config.values.remove(key);
        receiver.card.clear();
    }
    useHost(host);
}

void Application::rememberDevice(const DeviceDetails &details)
{
    bool changed = false;
    const auto remember = [this, &changed](const QString &key, const QString &value) {
        if (!value.isEmpty() && config.values[key].toString() != value) {
            config.values[key] = value;
            changed = true;
        }
    };
    remember(u"model"_s, details.model);
    remember(u"mac"_s, details.mac);
    remember(u"host"_s, receiver.host());
    // The card the receiver answers from (the info page's MAC address can be another card of the receiver).
    const QString card = app::onLinux ? arp::cardAddress(receiver.host(), arp::readTable()) : QString();
    remember(u"card"_s, card);
    if (!card.isEmpty())
        receiver.card = card;
    if (changed)
        config.save();
}
