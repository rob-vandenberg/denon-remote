// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/protocol.h"

#include <QHash>

#include <algorithm>

// --- Version ------------------------------------------------------------
// protocol.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

QStringList LineParser::feed(const QByteArray &data)
{
    m_buffer += data;
    QStringList lines;
    for (;;) {
        const qsizetype end = m_buffer.indexOf('\r');
        if (end < 0) {
            if (m_buffer.size() > 1 << 16)
                m_buffer.clear();  // never a real message; drop it
            return lines;
        }
        qsizetype first = 0;
        qsizetype last = end;
        const auto isPadding = [this](qsizetype at) { return m_buffer[at] == '\n' || m_buffer[at] == ' '; };
        while (first < last && isPadding(first))
            ++first;
        while (last > first && isPadding(last - 1))
            --last;
        if (last > first)
            lines.append(QString::fromUtf8(m_buffer.constData() + first, last - first));
        m_buffer.remove(0, end + 1);
    }
}

namespace protocol {

const QList<NamedCode> &soundModes()
{
    static const QList<NamedCode> modes{
        {u"Movie"_s, u"MOVIE"_s}, {u"Music"_s, u"MUSIC"_s}, {u"Game"_s, u"GAME"_s}, {u"Direct"_s, u"DIRECT"_s},
        {u"Pure Direct"_s, u"PURE DIRECT"_s}, {u"Stereo"_s, u"STEREO"_s}, {u"Multi Ch Stereo"_s, u"MCH STEREO"_s},
        {u"Auto"_s, u"AUTO"_s}};
    return modes;
}

QString canonicalSource(const QString &code)
{
    return code == "GAME1"_L1 ? u"GAME"_s : code;
}

QString defaultSourceName(const QString &code)
{
    static const QHash<QString, QString> names{
        {u"NET"_s, u"HEOS Music"_s}, {u"BT"_s, u"Bluetooth"_s}, {u"USB/IPOD"_s, u"iPod/USB"_s}, {u"USB"_s, u"USB"_s},
        {u"TUNER"_s, u"Tuner"_s}, {u"PHONO"_s, u"Phono"_s}, {u"CD"_s, u"CD"_s}, {u"BD"_s, u"Blu-ray"_s},
        {u"DVD"_s, u"DVD"_s}, {u"TV"_s, u"TV Audio"_s}, {u"SAT/CBL"_s, u"CBL/SAT"_s},
        {u"MPLAY"_s, u"Media Player"_s}, {u"GAME"_s, u"Game"_s}, {u"GAME1"_s, u"Game"_s}, {u"GAME2"_s, u"Game 2"_s},
        {u"AUX1"_s, u"AUX1"_s}, {u"AUX2"_s, u"AUX2"_s}, {u"SOURCE"_s, u"Source"_s}};
    const auto found = names.constFind(code);
    return found == names.cend() ? titleCase(code) : *found;
}

bool isDigits(const QString &text)
{
    return !text.isEmpty()
           && std::all_of(text.cbegin(), text.cend(), [](QChar c) { return c >= u'0' && c <= u'9'; });
}

std::optional<int> parseVolume(const QString &digits)
{
    if (!isDigits(digits) || (digits.size() != 2 && digits.size() != 3))
        return std::nullopt;
    const int half = digits.size() == 3 && digits[2] == u'5' ? 1 : 0;
    return digits.left(2).toInt() * 2 + half;
}

QString volumeCommand(int raw)
{
    const int value = std::max(raw, 0);
    return u"%1"_s.arg(value / 2, 2, 10, QChar(u'0')) + (value % 2 ? u"5"_s : QString());
}

bool isZoneSetting(const QString &value)
{
    static const QStringList settings{u"ON"_s, u"OFF"_s, u"MU"_s, u"CS"_s, u"CV"_s, u"HPF"_s, u"PS"_s, u"QUICK"_s,
                                      u"SMART"_s, u"SLP"_s, u"STBY"_s, u"HDA"_s, u"SS"_s};
    return std::any_of(settings.cbegin(), settings.cend(),
                       [&value](const QString &setting) { return value.startsWith(setting); });
}

QString modeCommand(const QString &modeName)
{
    // Tested on an AVC-X3900H (Dolby Surround with a stereo signal). Everything else, such as DTS Virtual:X and the
    // other Dolby variants, is reached by stepping through the list with MSLEFT and MSRIGHT, which is also the way out
    // when a direct command lands elsewhere.
    static const QHash<QString, QString> commands{
        {u"Stereo"_s, u"STEREO"_s}, {u"Dolby Surround"_s, u"DOLBY DIGITAL"_s},
        {u"Multi Ch Stereo"_s, u"MCH STEREO"_s}, {u"Mono Movie"_s, u"MONO MOVIE"_s},
        {u"AURO Surround"_s, u"AURO2DSURR"_s}, {u"DTS Neural:X"_s, u"DTS SURROUND"_s}, {u"Direct"_s, u"DIRECT"_s},
        {u"Pure Direct"_s, u"PURE DIRECT"_s}};
    return commands.value(modeName);
}

QString modeName(const QString &reported)
{
    static const QHash<QString, QString> names{
        {u"DOLBY AUDIO-DSUR"_s, u"Dolby Surround"_s}, {u"DOLBY ATMOS"_s, u"Dolby Atmos"_s},
        {u"DOLBY DIGITAL"_s, u"Dolby Digital"_s}, {u"DOLBY AUDIO-DD+"_s, u"Dolby Digital Plus"_s},
        {u"DOLBY AUDIO-TRUEHD"_s, u"Dolby TrueHD"_s}, {u"DTS SURROUND"_s, u"DTS Surround"_s},
        {u"DTS NEURAL:X"_s, u"DTS Neural:X"_s}, {u"NEURAL:X"_s, u"DTS Neural:X"_s},
        {u"MCH STEREO"_s, u"Multi Ch Stereo"_s}, {u"PURE DIRECT"_s, u"Pure Direct"_s},
        {u"MULTI CH IN"_s, u"Multi Ch In"_s}, {u"M CH IN+DSUR"_s, u"Multi Ch In + Dolby Surround"_s}};
    const auto found = names.constFind(reported);
    return found == names.cend() ? titleCase(reported) : *found;
}

QString titleCase(const QString &text)
{
    QString result = text;
    bool afterLetter = false;
    for (QChar &c : result) {
        c = afterLetter ? c.toLower() : c.toUpper();
        afterLetter = c.isLetter();
    }
    return result;
}

} // namespace protocol
