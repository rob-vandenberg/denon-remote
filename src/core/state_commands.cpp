// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/state.h"

#include "core/receiver.h"

// --- Version ------------------------------------------------------------
// state_commands.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The commands that act on the receiver.

using namespace Qt::StringLiterals;

namespace {
constexpr int sourceCheckMs = 1500;  // time to wait before trying an input's other code
constexpr int modeChecks = 3;        // times to ask before giving up on a sound mode change

const QStringList &queries()
{
    static const QStringList all{u"PW?"_s, u"ZM?"_s, u"MV?"_s, u"MU?"_s, u"SI?"_s, u"MS?"_s, u"MSQUICK ?"_s,
                                 u"SSVCTZMA ?"_s, u"SSFUN ?"_s, u"SSSOD ?"_s, u"Z2?"_s, u"Z2MU?"_s, u"MNMEN?"_s};
    return all;
}
} // namespace

void State::requery()
{
    m_listAsked.clear();
    for (const QString &query : queries())
        m_receiver.send(query);
    askModeList();
}

void State::askModeList()
{
    m_listAsked.enqueue(m_step);
    m_receiver.send(u"OPSML ?"_s);
}

void State::setPower(int zoneId, bool on)
{
    m_receiver.send((zoneId == 1 ? u"ZM"_s : u"Z2"_s) + (on ? u"ON"_s : u"OFF"_s));
}

void State::setVolume(int zoneId, int raw)
{
    if (zoneId == 1)
        m_receiver.send(u"MV"_s + protocol::volumeCommand(raw));
    else
        m_receiver.send(u"Z2"_s + protocol::volumeCommand(raw - raw % 2));  // zone 2 has whole steps only
}

void State::toggleMute(int zoneId)
{
    m_receiver.send((zoneId == 1 ? u"MU"_s : u"Z2MU"_s) + (isMuted(zoneId) ? u"OFF"_s : u"ON"_s));
}

void State::setSource(int zoneId, const QString &code)
{
    const QString prefix = zoneId == 1 ? u"SI"_s : u"Z2"_s;
    m_receiver.send(prefix + code);
    if (code != "GAME1"_L1)
        return;
    // The input list says GAME1, but some firmware only accepts GAME.
    QTimer::singleShot(sourceCheckMs, this, [this, zoneId, code, prefix] {
        if (!sameSource(zoneId, code))
            m_receiver.send(prefix + u"GAME"_s);
    });
}

void State::setMode(const QString &code)
{
    m_modeTarget.reset();
    ++m_step;
    m_receiver.send(u"MS"_s + code);
    m_listQuery.start();  // Movie, Music and Game can switch the mode group without changing the mode
}

void State::selectModeOption(const QString &name)
{
    if (!m_modeOptions.contains(name) || name == m_modeLabel)
        return;
    m_modeTarget = name;
    m_stepsLeft = int(m_modeOptions.size());
    m_checksLeft = modeChecks;
    const QString command = protocol::modeCommand(name);
    if (command.isEmpty()) {
        stepTowardTarget();
        return;
    }
    ++m_step;
    m_receiver.send(u"MS"_s + command);
    m_modeTimer.start();
}

void State::stepTowardTarget()
{
    const qsizetype target = m_modeTarget ? m_modeOptions.indexOf(*m_modeTarget) : -1;
    const qsizetype current = m_modeOptions.indexOf(m_modeLabel);
    if (target < 0 || current < 0 || target == current || m_stepsLeft <= 0) {
        m_modeTarget.reset();
        return;
    }
    --m_stepsLeft;
    m_checksLeft = modeChecks;
    ++m_step;
    m_receiver.send(target > current ? u"MSRIGHT"_s : u"MSLEFT"_s);
    m_modeTimer.start();
}

// The receiver confirmed its current mode: done, or take the next step.
void State::continueModeChange()
{
    if (!m_modeTarget)
        return;
    m_modeTimer.stop();
    if (m_modeLabel == *m_modeTarget)
        m_modeTarget.reset();
    else
        stepTowardTarget();
}

// No confirmed answer yet (the mode did not change, or slowly): ask where it is.
void State::onModeTimeout()
{
    if (!m_modeTarget)
        return;
    if (--m_checksLeft <= 0) {
        m_modeTarget.reset();
        return;
    }
    askModeList();
    m_modeTimer.start();
}

void State::quickSelect(int number)
{
    m_receiver.send(u"MSQUICK%1"_s.arg(number));
}

void State::toggleSetupMenu()
{
    m_receiver.send(u"MNMEN "_s + (m_menuOpen ? u"OFF"_s : u"ON"_s));
}
