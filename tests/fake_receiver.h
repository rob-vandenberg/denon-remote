// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QHash>
#include <QList>
#include <QSet>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>

// --- Version ------------------------------------------------------------
// fake_receiver.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// A simulated Denon receiver on this computer (control protocol and Deviceinfo.xml), so tests never touch a real one.
class FakeReceiver : public QObject
{
    Q_OBJECT

public:
    FakeReceiver();
    ~FakeReceiver() override;

    int port() const { return m_control.serverPort(); }
    int infoPort() const { return m_info.serverPort(); }
    static QStringList modeNames();
    void push(const QStringList &lines);  // the receiver reports something by itself
    void drop();                          // the link breaks
    bool hasClients() const { return !m_clients.isEmpty(); }
    QStringList modeCommands() const;     // the received commands that start with MS

    QHash<QString, QString> state;
    QStringList received;
    QSet<QString> refused;  // direct sound mode commands this firmware does not take

private:
    void onControl();
    void onInfo();
    void on(QTcpSocket *client, const QString &command);
    bool onMainZone(QTcpSocket *client, const QString &command);
    bool onZone2(QTcpSocket *client, const QString &command);
    bool onLists(QTcpSocket *client, const QString &command);
    void onMode(QTcpSocket *client, const QString &code);
    QStringList modeList() const;
    QStringList modeListAfterChange() const;
    static void reply(QTcpSocket *client, const QStringList &lines);

    QTcpServer m_control;
    QTcpServer m_info;
    QList<QTcpSocket *> m_clients;
    int m_mode = 2;         // Dolby Atmos/DSurr
    bool m_inGame = false;  // a game mode, which has its own short list
};
