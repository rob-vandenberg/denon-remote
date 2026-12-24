// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/state.h"

#include <QRegularExpression>

// --- Version ------------------------------------------------------------
// state_messages.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// What the receiver's messages mean.

using namespace Qt::StringLiterals;

void State::onMessage(const QString &line)
{
    const bool hadZone2 = m_hasZone2;
    if (!parse(line))
        return;
    if (m_hasZone2 != hadZone2) {
        updateZones();
        updateSelectors();
        emit infoChanged();
    }
    emit changed();
}

bool State::parse(const QString &line)
{
    if (line == "PWON"_L1 || line == "PWSTANDBY"_L1)
        return false;  // the whole unit's power; the zones report their own state
    const auto body = [&line](qsizetype prefix) { return line.mid(prefix).trimmed(); };
    if (line.startsWith("OPSML"_L1))
        return parseModeList(body(5));
    if (line.startsWith("SSFUN"_L1))
        return parseInputNames(body(5));
    if (line.startsWith("SSSOD"_L1))
        return parseInputsInUse(body(5));
    if (line.startsWith("SSSMG"_L1)) {
        const QString group = body(5);
        if (m_modeGroup && group != *m_modeGroup)
            m_listQuery.start();
        m_modeGroup = group;
        return false;
    }
    if (line.startsWith("SSVCTZMADIS"_L1)) {
        m_relative = body(11) == "REL"_L1;
        return true;
    }
    if (line.startsWith("MNMEN"_L1)) {
        m_menuOpen = body(5) == "ON"_L1;
        return true;
    }
    if (line.startsWith("Z2"_L1)) {
        parseZone2(line.mid(2));
        return true;
    }
    return parseMainZone(line);
}

bool State::parseMainZone(const QString &line)
{
    if (line == "ZMON"_L1 || line == "ZMOFF"_L1) {
        m_power[1] = line == "ZMON"_L1;
    } else if (line.startsWith("MVMAX"_L1)) {
        if (const std::optional<int> raw = protocol::parseVolume(line.mid(5).trimmed())) {
            m_maximumVolume = *raw / 2;
            updateZones();
            emit infoChanged();
        }
    } else if (line.startsWith("MV"_L1)) {
        const std::optional<int> raw = protocol::parseVolume(line.mid(2));
        if (!raw)
            return false;
        m_volume[1] = *raw;
    } else if (line == "MUON"_L1 || line == "MUOFF"_L1) {
        m_muted[1] = line == "MUON"_L1;
    } else if (line.startsWith("SI"_L1)) {
        m_source[1] = line.mid(2).trimmed();
    } else if (line.startsWith("MSQUICK"_L1)) {
        m_quick = protocol::isDigits(line.mid(7)) ? line.mid(7).toInt() : 0;
    } else if (line.startsWith("MS"_L1)) {
        parseMode(line.mid(2).trimmed());
    } else {
        return false;
    }
    return true;
}

void State::parseMode(const QString &mode)
{
    if (mode != m_mode) {
        m_modeLabel.clear();  // the receiver sends a fresh description after a change
        m_listQuery.start();  // and the list of modes may differ now
    }
    m_mode = mode;
}

bool State::parseModeList(const QString &body)
{
    // "OPSML 031Dolby Atmos/DSurr": the answer to "OPSML ?", the current input's list in order, ending with
    // "OPSML END". After a change the receiver also sends lines like "OPSMLALL MOV031Dolby Atmos/DSurr"; those can mix
    // groups, so they only update the active mode, never the list. Format: number, chosen flag, name.
    static const QRegularExpression pattern(u"\\A(ALL [A-Z]{3})?([0-9]{2})([01])(.+)\\z"_s);
    const QRegularExpressionMatch entry = pattern.match(body);
    if (entry.hasMatch()) {
        const QString name = entry.captured(4).trimmed();
        if (entry.captured(1).isEmpty())
            m_optionsPending.append(name);
        if (entry.captured(3) == "1"_L1)
            m_modeLabel = name;
        return true;
    }
    if (body != "END"_L1)
        return false;
    // A complete answer. A mode change only moves on when the question was asked after its latest command; an older
    // answer describes the mode before it.
    m_modeOptions = m_optionsPending;
    m_optionsPending.clear();
    const int askedAfter = m_listAsked.isEmpty() ? -1 : m_listAsked.dequeue();
    if (askedAfter == m_step)
        continueModeChange();
    return true;
}

bool State::parseInputNames(const QString &body)
{
    if (body == "END"_L1) {
        m_renames = m_renamesPending;
        m_renamesPending.clear();
        updateSelectors();
        emit infoChanged();
        return true;
    }
    const qsizetype space = body.indexOf(u' ');
    if (space < 0)
        return true;
    const QString code = body.left(space);
    const QString name = body.mid(space + 1).trimmed();
    for (NamedCode &known : m_renamesPending) {
        if (known.code == code) {
            known.name = name;
            return false;
        }
    }
    m_renamesPending.append(NamedCode{name, code});
    return false;
}

bool State::parseInputsInUse(const QString &body)
{
    if (body == "END"_L1) {
        m_inUse = m_inUsePending;
        m_inUsePending.clear();
        updateSelectors();
        emit infoChanged();
        return true;
    }
    if (body.endsWith(" USE"_L1))
        m_inUsePending.append(body.chopped(4).trimmed());
    return false;
}

void State::parseZone2(const QString &value)
{
    m_hasZone2 = true;
    if (value == "ON"_L1 || value == "OFF"_L1) {
        m_power[2] = value == "ON"_L1;
    } else if (value == "MUON"_L1 || value == "MUOFF"_L1) {
        m_muted[2] = value == "MUON"_L1;
    } else if (protocol::isDigits(value)) {
        if (const std::optional<int> raw = protocol::parseVolume(value))
            m_volume[2] = *raw;
        else
            m_volume.remove(2);
    } else if (!value.isEmpty() && !protocol::isZoneSetting(value)) {
        m_source[2] = value.trimmed();
    }
}
