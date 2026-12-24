// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "fake_receiver.h"

#include "core/protocol.h"

#include <QRegularExpression>

#include <algorithm>

// --- Version ------------------------------------------------------------
// fake_receiver.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

namespace {

// The sound mode list a real AVC-X3900H offers for a Dolby Digital Plus signal, with the code it reports for each.
const QList<NamedCode> modes{{u"Stereo"_s, u"STEREO"_s},
                             {u"Dolby Audio - Dolby Digital Plus"_s, u"DOLBY AUDIO-DD+"_s},
                             {u"Dolby Atmos/DSurr"_s, u"DOLBY AUDIO-DSUR"_s},
                             {u"DTS Neural:X"_s, u"NEURAL:X"_s},
                             {u"AURO Surround"_s, u"AURO2DSURR"_s},
                             {u"Multi Ch Stereo"_s, u"MCH STEREO"_s},
                             {u"Mono Movie"_s, u"MONO MOVIE"_s}};
// The direct commands that select an entry of it.
const QHash<QString, int> directModes{{u"STEREO"_s, 0},     {u"MCH STEREO"_s, 5},   {u"MONO MOVIE"_s, 6},
                                      {u"AURO2DSURR"_s, 4}, {u"DTS SURROUND"_s, 3}, {u"MOVIE"_s, 2},
                                      {u"MUSIC"_s, 0}};
const QStringList inputs{u"BD"_s,  u"TV"_s,   u"SAT/CBL"_s, u"MPLAY"_s, u"GAME1"_s, u"AUX1"_s,
                         u"CD"_s,  u"AUX2"_s, u"PHONO"_s,   u"TUNER"_s, u"NET"_s};
const QList<NamedCode> renames{{u"Blu-ray"_s, u"BD"_s}, {u"TV Audio"_s, u"TV"_s},        {u"SHIELD"_s, u"SAT/CBL"_s},
                               {u"Media Player"_s, u"MPLAY"_s}, {u"Game"_s, u"GAME1"_s}, {u"AUX1"_s, u"AUX1"_s},
                               {u"CD"_s, u"CD"_s},      {u"AUX2"_s, u"AUX2"_s},          {u"Phono"_s, u"PHONO"_s},
                               {u"Tuner"_s, u"TUNER"_s}};
const QByteArray deviceInfo = "<?xml version='1.0'?><Device_Info><ModelName>AVC-X3900H</ModelName>"
                              "<DeviceZones>2</DeviceZones><MacAddress>000678E95350</MacAddress></Device_Info>";

} // namespace

FakeReceiver::FakeReceiver()
    : state{{u"ZM"_s, u"ON"_s},     {u"MV"_s, u"50"_s},   {u"MU"_s, u"OFF"_s}, {u"SI"_s, u"SAT/CBL"_s},
            {u"MS"_s, u"DOLBY AUDIO-DSUR"_s}, {u"QUICK"_s, u"0"_s}, {u"Z2"_s, u"ON"_s}, {u"Z2SI"_s, u"SOURCE"_s},
            {u"Z2MV"_s, u"40"_s},   {u"Z2MU"_s, u"OFF"_s}, {u"MNMEN"_s, u"OFF"_s}}
{
    connect(&m_control, &QTcpServer::newConnection, this, &FakeReceiver::onControl);
    connect(&m_info, &QTcpServer::newConnection, this, &FakeReceiver::onInfo);
    m_control.listen(QHostAddress::LocalHost);
    m_info.listen(QHostAddress::LocalHost);
}

FakeReceiver::~FakeReceiver()
{
    for (QTcpSocket *client : std::as_const(m_clients))
        client->disconnect(this);  // closing them would call back into parts that are gone already
}

QStringList FakeReceiver::modeNames()
{
    QStringList names;
    for (const NamedCode &mode : modes)
        names.append(mode.name);
    return names;
}

QStringList FakeReceiver::modeCommands() const
{
    return received.filter(QRegularExpression(u"^MS"_s));
}

void FakeReceiver::onControl()
{
    while (QTcpSocket *client = m_control.nextPendingConnection()) {
        m_clients.append(client);
        connect(client, &QTcpSocket::disconnected, this, [this, client] {
            m_clients.removeAll(client);
            client->deleteLater();
        });
        connect(client, &QTcpSocket::readyRead, this, [this, client, parser = LineParser()]() mutable {
            const QStringList commands = parser.feed(client->readAll());
            for (const QString &command : commands)
                on(client, command);
        });
    }
}

void FakeReceiver::onInfo()
{
    while (QTcpSocket *client = m_info.nextPendingConnection()) {
        connect(client, &QTcpSocket::disconnected, client, &QObject::deleteLater);
        connect(client, &QTcpSocket::readyRead, client, [client] {
            const bool known = client->readAll().startsWith("GET /goform/Deviceinfo.xml ");
            client->write((known ? "HTTP/1.0 200 OK\r\n\r\n" + deviceInfo : QByteArray("HTTP/1.0 404 No\r\n\r\n")));
            client->disconnectFromHost();
        });
    }
}

void FakeReceiver::reply(QTcpSocket *client, const QStringList &lines)
{
    const QByteArray data = (lines.join(u'\r') + u'\r').toUtf8();
    client->write(data.first(3));  // every reply in two writes, so the program meets partial reads
    client->flush();
    client->write(data.sliced(3));
    client->flush();
}

void FakeReceiver::push(const QStringList &lines)
{
    for (QTcpSocket *client : std::as_const(m_clients))
        reply(client, lines);
}

void FakeReceiver::drop()
{
    const QList<QTcpSocket *> clients = m_clients;
    for (QTcpSocket *client : clients)
        client->abort();
}

QStringList FakeReceiver::modeList() const
{
    if (m_inGame)
        return {u"OPSML 010Stereo"_s, u"OPSML 021Game Surround"_s, u"OPSML END"_s};
    QStringList lines;
    for (int i = 0; i < modes.size(); ++i)
        lines.append(u"OPSML %1%2%3"_s.arg(i + 1, 2, 10, QChar(u'0')).arg(i == m_mode ? 1 : 0).arg(modes[i].name));
    return lines << u"OPSML END"_s;
}

// Like the real one: lines tagged with their group, which also carry other groups' entries.
QStringList FakeReceiver::modeListAfterChange() const
{
    QStringList lines = modeList();
    lines.removeLast();
    for (QString &line : lines)
        line.replace("OPSML "_L1, "OPSMLALL MOV"_L1);
    return lines << u"OPSMLALL MUS080Stereo"_s << u"OPSMLALL MUS090Rock Arena"_s;
}

void FakeReceiver::on(QTcpSocket *client, const QString &command)
{
    received.append(command);
    if (command == "PW?"_L1)
        reply(client, {u"PWON"_s});
    else if (!onLists(client, command) && !onZone2(client, command))
        onMainZone(client, command);
}

bool FakeReceiver::onLists(QTcpSocket *client, const QString &command)
{
    QStringList lines;
    if (command == "OPSML ?"_L1) {
        lines = modeList();
    } else if (command == "SSVCTZMA ?"_L1) {
        lines = {u"SSVCTZMADIS ABS"_s, u"SSVCTZMALIM 80"_s};
    } else if (command == "SSFUN ?"_L1) {
        for (const NamedCode &rename : renames)
            lines.append(u"SSFUN"_s + rename.code + u' ' + rename.name.leftJustified(16));
        lines.append(u"SSFUN END"_s);
    } else if (command == "SSSOD ?"_L1) {
        for (const QString &input : inputs)
            lines.append(u"SSSOD"_s + input + u" USE"_s);
        lines << u"SSSODDVD DEL"_s << u"SSSOD END"_s;
    } else {
        return false;
    }
    reply(client, lines);
    return true;
}

bool FakeReceiver::onZone2(QTcpSocket *client, const QString &command)
{
    if (!command.startsWith("Z2"_L1))
        return false;
    const QString value = command.mid(2);
    if (value == "?"_L1) {
        reply(client, {u"Z2"_s + state[u"Z2"_s], u"Z2"_s + state[u"Z2SI"_s], u"Z2"_s + state[u"Z2MV"_s]});
    } else if (value.startsWith("MU"_L1)) {
        if (value != "MU?"_L1)
            state[u"Z2MU"_s] = value.mid(2);
        reply(client, {u"Z2MU"_s + state[u"Z2MU"_s]});
    } else {
        const bool power = value == "ON"_L1 || value == "OFF"_L1;
        state[power ? u"Z2"_s : protocol::isDigits(value) ? u"Z2MV"_s : u"Z2SI"_s] = value;
        reply(client, {command});
    }
    return true;
}

bool FakeReceiver::onMainZone(QTcpSocket *client, const QString &command)
{
    if (command.startsWith("MNMEN"_L1)) {
        if (command != "MNMEN?"_L1)
            state[u"MNMEN"_s] = command.mid(6);
        reply(client, {u"MNMEN "_s + state[u"MNMEN"_s]});
        return true;
    }
    if (command.startsWith("MSQUICK"_L1)) {
        if (command != "MSQUICK ?"_L1)
            state[u"QUICK"_s] = command.mid(7);
        reply(client, {u"MSQUICK"_s + state[u"QUICK"_s]});
        return true;
    }
    const QString key = command.left(2);
    const QString value = command.mid(2);
    if (!state.contains(key))
        return false;  // a menu key, which the receiver does not answer
    if (value != "?"_L1) {
        if (key == "MS"_L1) {
            onMode(client, value);
            return true;
        }
        // Like real firmware: GAME1 is listed, but only GAME works.
        if (key == "SI"_L1 && (value == "GAME1"_L1 || (value != "GAME"_L1 && !inputs.contains(value))))
            return true;
        state[key] = value;
    }
    QStringList lines{key + state[key]};
    if (command == "MV?"_L1)
        lines.append(u"MVMAX 80"_s);
    reply(client, lines);
    return true;
}

void FakeReceiver::onMode(QTcpSocket *client, const QString &code)
{
    // Like the real one with this signal: its Dolby entries are reached by steps only.
    if (refused.contains(code) || code.startsWith("DOLBY"_L1))
        return;
    m_inGame = code == "GAME"_L1;
    if (m_inGame) {
        state[u"MS"_s] = code;
        reply(client, {u"MSGAME"_s, u"OPSMLALL GAM010Stereo"_s, u"OPSMLALL GAM021Game Surround"_s});
        return;
    }
    if (code == "LEFT"_L1 || code == "RIGHT"_L1) {
        m_mode = std::clamp(m_mode + (code == "RIGHT"_L1 ? 1 : -1), 0, int(modes.size()) - 1);
    } else if (directModes.contains(code)) {
        m_mode = directModes[code];
    } else {  // such as PURE DIRECT: reported, but not part of this list
        state[u"MS"_s] = code;
        reply(client, {u"MS"_s + code});
        return;
    }
    state[u"MS"_s] = modes[m_mode].code;
    reply(client, QStringList{u"MS"_s + state[u"MS"_s]} + modeListAfterChange());
}
