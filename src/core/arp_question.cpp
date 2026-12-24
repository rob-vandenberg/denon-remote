// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/arp_question.h"

#include <QFile>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QStringList>
#include <QtEndian>

#ifdef Q_OS_LINUX
#include <linux/capability.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

// --- Version ------------------------------------------------------------
// arp_question.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

namespace arp {

namespace {

constexpr int completeEntry = 0x2;  // the flag of an entry whose card address is known

QByteArray cardBytes(const QString &card)
{
    return QByteArray::fromHex(card.toLatin1().replace(':', ""));
}

QByteArray addressBytes(const QString &ip)
{
    QByteArray bytes(4, '\0');
    qToBigEndian(QHostAddress(ip).toIPv4Address(), bytes.data());
    return bytes;
}

} // namespace

QString cardAddress(const QString &host, const QString &table)
{
    const QStringList lines = table.split(u'\n');
    for (qsizetype i = 1; i < lines.size(); ++i) {  // the first line holds the headings
        const QStringList parts = lines[i].simplified().split(u' ');
        if (parts.size() < 4 || parts[0] != host)
            continue;
        const int flags = parts[2].toInt(nullptr, 16);
        if ((flags & completeEntry) && parts[3] != "00:00:00:00:00:00"_L1)
            return parts[3].toUpper();
    }
    return {};
}

QString readTable()
{
    QFile file(u"/proc/net/arp"_s);
    return file.open(QIODevice::ReadOnly) ? QString::fromLatin1(file.readAll()) : QString();
}

QByteArray request(const QString &ownCard, const QString &ownIp, const QString &card, const QString &ip)
{
    const QByteArray own = cardBytes(ownCard);
    return cardBytes(card) + own + QByteArray::fromHex("0806")       // to the card itself, not to everyone; type ARP
           + QByteArray::fromHex("0001" "0800" "06" "04" "0001")     // Ethernet, IPv4, address sizes, request
           + own + addressBytes(ownIp) + QByteArray(6, '\0') + addressBytes(ip);
}

#ifdef Q_OS_LINUX

bool switchOnNetworkRight()
{
    __user_cap_header_struct header{_LINUX_CAPABILITY_VERSION_3, 0};
    __user_cap_data_struct data[_LINUX_CAPABILITY_U32S_3]{};
    constexpr quint32 right = 1U << CAP_NET_RAW;
    if (syscall(SYS_capget, &header, data) != 0 || !(data[0].permitted & right))
        return false;
    data[0].effective |= right;
    return syscall(SYS_capset, &header, data) == 0;
}

namespace {

bool sendFrame(const QString &interfaceName, const QByteArray &frame)
{
    const int raw = ::socket(AF_PACKET, SOCK_RAW | SOCK_CLOEXEC, 0);
    if (raw < 0)
        return false;  // no network right: a copy not installed from a package
    sockaddr_ll place{};
    place.sll_family = AF_PACKET;
    place.sll_ifindex = int(::if_nametoindex(interfaceName.toLocal8Bit().constData()));
    const bool sent = place.sll_ifindex != 0
                      && ::bind(raw, reinterpret_cast<const sockaddr *>(&place), sizeof place) == 0
                      && ::send(raw, frame.constData(), size_t(frame.size()), 0) == frame.size();
    ::close(raw);
    return sent;
}

} // namespace

bool askDirectly(const QString &ip, const QString &card)
{
    if (cardBytes(card).size() != 6)
        return false;
    switchOnNetworkRight();
    const QHostAddress target(ip);
    const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &interface : interfaces) {
        const QString ownCard = interface.hardwareAddress();
        const QList<QNetworkAddressEntry> entries = interface.addressEntries();
        for (const QNetworkAddressEntry &entry : entries) {
            const QHostAddress own = entry.ip();
            if (own.protocol() == QAbstractSocket::IPv4Protocol && ownCard.size() == 17
                && target.isInSubnet(own, entry.prefixLength()))
                return sendFrame(interface.name(), request(ownCard, own.toString(), card, ip));
        }
    }
    return false;
}

#else

bool switchOnNetworkRight()
{
    return false;
}

bool askDirectly(const QString &, const QString &)
{
    return false;
}

#endif

} // namespace arp
