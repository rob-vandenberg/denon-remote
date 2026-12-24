// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/discovery.h"

#include <QHostAddress>
#include <QNetworkDatagram>
#include <QRegularExpression>

// --- Version ------------------------------------------------------------
// discovery.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

namespace {
const QHostAddress searchGroup(u"239.255.255.250"_s);
constexpr quint16 searchPort = 1900;
const QByteArray searchText = "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\n"
                              "MX: 2\r\nST: urn:schemas-denon-com:device:ACT-Denon:1\r\n\r\n";
} // namespace

Discovery::Discovery(QObject *parent) : QObject(parent)
{
    m_socket.bind(QHostAddress(QHostAddress::AnyIPv4), 0);
    connect(&m_socket, &QUdpSocket::readyRead, this, &Discovery::read);
}

void Discovery::probe()
{
    m_socket.writeDatagram(searchText, searchGroup, searchPort);
}

void Discovery::read()
{
    static const QRegularExpression denon(u"^st:\\s*urn:schemas-denon-com:device:ACT-Denon"_s,
                                          QRegularExpression::CaseInsensitiveOption
                                              | QRegularExpression::MultilineOption);
    while (m_socket.hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_socket.receiveDatagram();
        if (!denon.match(QString::fromUtf8(datagram.data())).hasMatch())
            continue;
        QString host = datagram.senderAddress().toString();
        if (host.startsWith("::ffff:"_L1))
            host.remove(0, 7);
        emit found(host);
    }
}
