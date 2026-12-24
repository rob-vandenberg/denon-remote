// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/state.h"

#include "core/receiver.h"

// --- Version ------------------------------------------------------------
// state.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

namespace {
constexpr int modeCheckMs = 3000;  // the time a sound mode change may take before asking where it ended up
} // namespace

State::State(Receiver &receiver, QObject *parent) : QObject(parent), m_receiver(receiver)
{
    m_modeTimer.setSingleShot(true);
    m_modeTimer.setInterval(modeCheckMs);
    connect(&m_modeTimer, &QTimer::timeout, this, &State::onModeTimeout);
    m_listQuery.setSingleShot(true);
    m_listQuery.setInterval(listQueryMs);
    connect(&m_listQuery, &QTimer::timeout, this, &State::askModeList);
    connect(&receiver, &Receiver::message, this, &State::onMessage);
    connect(&receiver, &Receiver::linkChanged, this, &State::onLink);
    updateZones();
}

bool State::isOnline() const
{
    return m_receiver.isOnline();
}

const Zone *State::zone(int zoneId) const
{
    for (const Zone &zone : m_zones) {
        if (zone.id == zoneId)
            return &zone;
    }
    return nullptr;
}

std::optional<int> State::volume(int zoneId) const
{
    const auto found = m_volume.constFind(zoneId);
    return found == m_volume.cend() ? std::nullopt : std::optional<int>(*found);
}

QString State::sourceLabel(const QString &code) const
{
    for (const NamedCode &rename : m_renames) {
        if (rename.code == code && !rename.name.isEmpty())
            return rename.name;
    }
    return protocol::defaultSourceName(code);
}

QString State::sourceName(int zoneId) const
{
    const QString code = source(zoneId);
    for (const Selector &selector : m_selectors) {
        if (protocol::canonicalSource(selector.id) == protocol::canonicalSource(code))
            return selector.name;
    }
    return sourceLabel(code);
}

bool State::sameSource(int zoneId, const QString &code) const
{
    return protocol::canonicalSource(source(zoneId)) == protocol::canonicalSource(code);
}

QString State::modeName() const
{
    return m_modeLabel.isEmpty() ? protocol::modeName(m_mode) : m_modeLabel;
}

QString State::formatVolume(std::optional<int> raw) const
{
    if (!raw)
        return u"--"_s;
    const double value = *raw / 2.0;
    return m_relative ? QString::number(value - 80, 'f', 1) + u" dB"_s : QString::number(value);
}

void State::onLink(bool online)
{
    if (online) {
        requery();
        fetchDeviceInfo(m_network, m_receiver.host(), this,
                        [this](const DeviceDetails &details) { onDeviceInfo(details); });
    }
    emit changed();
}

void State::onDeviceInfo(const DeviceDetails &details)
{
    if (!details.model.isEmpty())
        m_model = details.model;
    if (protocol::isDigits(details.zones) && details.zones.toInt() >= 2) {
        m_hasZone2 = true;
        updateZones();
    }
    emit deviceInfo(details);
    emit infoChanged();
    emit changed();
}

void State::updateZones()
{
    m_zones = {Zone{1, u"Main"_s, m_maximumVolume}};
    if (m_hasZone2)
        m_zones.append(Zone{2, u"Zone 2"_s, m_maximumVolume});
}

void State::updateSelectors()
{
    QStringList codes = m_inUse;
    if (codes.isEmpty()) {
        for (const NamedCode &rename : std::as_const(m_renames))
            codes.append(rename.code);
    }
    m_selectors.clear();
    for (const QString &code : std::as_const(codes))
        m_selectors.append(Selector{code, sourceLabel(code)});
    if (m_hasZone2)
        m_selectors.append(Selector{u"SOURCE"_s, u"Source"_s, 0b10});
}
