// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include "core/protocol.h"

#include <QObject>
#include <QTcpSocket>
#include <QTimer>

// --- Version ------------------------------------------------------------
// receiver.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The TCP link to the receiver. It reconnects on its own for as long as the program runs. Denon receivers want a short
// pause between commands, so outgoing commands are queued.
class Receiver : public QObject
{
    Q_OBJECT

public:
    static constexpr int standardPort = 23;
    static constexpr int sendGapMs = 60;       // the pause between two commands
    static int reconnectMs;                    // the tests make it shorter

    explicit Receiver(const QString &host = {}, int port = standardPort, QObject *parent = nullptr);
    ~Receiver() override;

    QString host() const { return m_host; }
    void setHost(const QString &host);
    bool isOnline() const { return m_online; }
    bool isConnecting() const { return m_socket.state() != QAbstractSocket::UnconnectedState; }
    QStringList waitingCommands() const { return m_queue; }

    void connectNow();
    void reconnect();
    void send(const QString &message);

    QString card;  // the receiver's network card address, for the direct question; empty when unknown

    // Whether the receiver's card is asked directly: during an attempt, when the card is known and the system has not
    // found the receiver itself. Only an IP address has an entry in the system's table.
    static bool shouldAskDirectly(bool online, const QString &card, QAbstractSocket::SocketState state,
                                  const QString &host, const QString &table);

signals:
    void linkChanged(bool online);
    void message(const QString &line);

private:
    void askDirectly();
    void sendNext();
    void onConnected();
    void onLost();
    void onRead();
    void onPoll();

    QString m_host;
    int m_port;
    bool m_online = false;
    int m_silentPolls = 0;
    LineParser m_parser;
    QStringList m_queue;
    QTcpSocket m_socket;
    QTimer m_retry;
    QTimer m_poll;
    QTimer m_pacer;
    QTimer m_ask;
};
