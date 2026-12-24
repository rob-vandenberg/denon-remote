// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/receiver.h"

#include "core/app_info.h"
#include "core/arp_question.h"

#include <QHostAddress>
#include <QRegularExpression>

// --- Version ------------------------------------------------------------
// receiver.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

int Receiver::reconnectMs = 5000;

namespace {
constexpr int askDirectlyMs = 300;    // after an attempt starts
constexpr int pollMs = 30000;         // the receiver pushes changes; this only proves the link is alive
constexpr int silenceLimitPolls = 3;  // polls without any reply before the link is declared dead
} // namespace

Receiver::Receiver(const QString &host, int port, QObject *parent) : QObject(parent), m_host(host), m_port(port)
{
    connect(&m_socket, &QTcpSocket::connected, this, &Receiver::onConnected);
    connect(&m_socket, &QTcpSocket::disconnected, this, &Receiver::onLost);
    connect(&m_socket, &QTcpSocket::errorOccurred, this, &Receiver::onLost);
    connect(&m_socket, &QTcpSocket::readyRead, this, &Receiver::onRead);
    m_retry.setSingleShot(true);
    m_retry.setInterval(reconnectMs);
    connect(&m_retry, &QTimer::timeout, this, &Receiver::connectNow);
    m_poll.setInterval(pollMs);
    connect(&m_poll, &QTimer::timeout, this, &Receiver::onPoll);
    m_pacer.setSingleShot(true);
    m_pacer.setInterval(sendGapMs);
    connect(&m_pacer, &QTimer::timeout, this, &Receiver::sendNext);
    // The system answers an attempt's lookup only from an open entry, which the attempt itself opens, so the direct
    // question follows the start of the attempt.
    m_ask.setSingleShot(true);
    m_ask.setInterval(askDirectlyMs);
    connect(&m_ask, &QTimer::timeout, this, &Receiver::askDirectly);
}

Receiver::~Receiver()
{
    m_socket.disconnect(this);  // closing the link would call back into timers that are gone already
}

bool Receiver::shouldAskDirectly(bool online, const QString &card, QAbstractSocket::SocketState state,
                                 const QString &host, const QString &table)
{
    return !online && !card.isEmpty() && state == QAbstractSocket::ConnectingState
           && QHostAddress(host).protocol() == QAbstractSocket::IPv4Protocol && arp::cardAddress(host, table).isEmpty();
}

void Receiver::askDirectly()
{
    if (shouldAskDirectly(m_online, card, m_socket.state(), m_host, arp::readTable()))
        arp::askDirectly(m_host, card);
}

void Receiver::setHost(const QString &host)
{
    if (host == m_host && m_online)
        return;
    m_host = host;
    m_socket.abort();
    connectNow();
}

void Receiver::connectNow()
{
    m_retry.stop();
    if (m_host.isEmpty() || m_socket.state() != QAbstractSocket::UnconnectedState)
        return;
    m_parser = LineParser();
    m_socket.connectToHost(m_host, quint16(m_port));
    if (app::onLinux && !card.isEmpty())
        m_ask.start();
}

void Receiver::reconnect()
{
    m_socket.abort();
    connectNow();
}

void Receiver::send(const QString &message)
{
    if (!m_online)
        return;
    // A newer volume command replaces one still waiting, so drags never lag behind.
    static const QRegularExpression volume(u"\\A(?:MV|Z2)(?=[0-9])"_s);
    const QString prefix = volume.match(message).captured();
    if (!prefix.isEmpty()) {
        m_queue.removeIf([&prefix](const QString &waiting) {
            return waiting.startsWith(prefix) && volume.match(waiting).hasMatch();
        });
    }
    m_queue.append(message);
    if (!m_pacer.isActive())
        sendNext();
}

void Receiver::sendNext()
{
    if (m_queue.isEmpty() || !m_online)
        return;
    m_socket.write((m_queue.takeFirst() + u'\r').toUtf8());
    m_socket.flush();  // send now, so the pause is measured from the real send
    m_pacer.start();
}

void Receiver::onConnected()
{
    m_online = true;
    m_silentPolls = 0;
    m_queue.clear();
    m_poll.start();
    emit linkChanged(true);
}

void Receiver::onLost()
{
    m_poll.stop();
    m_pacer.stop();
    m_queue.clear();
    if (m_online) {
        m_online = false;
        emit linkChanged(false);
    }
    if (m_socket.state() != QAbstractSocket::UnconnectedState)
        m_socket.abort();
    m_retry.start();
}

void Receiver::onRead()
{
    m_silentPolls = 0;
    const QStringList lines = m_parser.feed(m_socket.readAll());
    for (const QString &line : lines)
        emit message(line);
}

void Receiver::onPoll()
{
    ++m_silentPolls;
    if (m_silentPolls > silenceLimitPolls)
        onLost();
    else
        send(u"PW?"_s);
}
