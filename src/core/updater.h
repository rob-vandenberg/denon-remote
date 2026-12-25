// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include "core/releases.h"

#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <memory>

// --- Version ------------------------------------------------------------
// updater.h 2.0.58

// --- Version history ----------------------------------------------------
// v2.0.58: Offers Chrono Remote for Denon when there is no newer Denon Remote
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

class Config;
class QNetworkReply;
class QNetworkRequest;
class QProcess;

// Finds a newer version on GitHub, downloads it, checks its fingerprint and installs it.
class Updater : public QObject
{
    Q_OBJECT

public:
    enum class State {
        Idle,
        Checking,
        Current,       // up to date
        Unreachable,
        NotInstalled,  // this copy did not come from an installer
        // An update is offered from here on.
        Available,
        Downloading,
        Downloaded,
        Installing,
        Installed,
    };

    Updater(Config &config, InstallKind kind, QObject *parent = nullptr);

    State state() const { return m_state; }
    bool isOffering() const { return m_state >= State::Available; }
    const QString &message() const { return m_message; }
    const QString &problem() const { return m_problem; }
    const std::optional<UpdateOffer> &offer() const { return m_offer; }
    QString newVersion() const;
    QString newProgram() const;  // the name of the offered program
    QString downloadFolder() const;  // where the downloaded update is; empty when there is none
    double progress() const { return m_progress; }

    void startAutomaticChecks();
    bool isCheckDue() const;               // the automatic check: once a day
    void check(bool byHand);
    // GitHub's answers: first the releases of Denon Remote, then, when none is newer, those of its successor.
    void answer(const QJsonArray &releases, bool byHand);
    void answerSuccessor(const QJsonArray &releases, bool byHand);
    void present(const UpdateOffer &offer, State state = State::Available);
    void skip();
    void putAside();
    void download();
    void stopDownload();
    void install();
    void restart();

    int waitMs = 30'000;  // a request that hears nothing for this long has failed
    QString releasesAddress;   // GitHub's, unless a test sets them
    QString successorAddress;
    QString saveIn;  // the folder of the download; the user's Downloads folder unless a test sets it

signals:
    void stateChanged();
    void progressChanged();
    void offered(bool byHand);
    void quitRequested();  // the program must close: Restart, or the Windows setup takes over

private:
    void set(State state, const QString &message = {}, const QString &problem = {});
    void setProgress(double progress);
    QString availableText() const;
    QString downloadedText() const;
    QNetworkRequest request(const QString &address) const;
    using Answer = void (Updater::*)(const QJsonArray &releases, bool byHand);
    void ask(const QString &address, Answer then);
    void onAnswer(QNetworkReply *reply, Answer then);
    bool offerNewest(const QJsonArray &releases, bool byHand, bool successor);
    void onChunk(QNetworkReply *reply);
    void onDownloadFinished(QNetworkReply *reply);
    QString downloadProblem(QNetworkReply *reply, qint64 received);  // empty when the file is complete and right
    void dropDownload(const QString &problem);
    void installOnWindows();
    void installOnLinux();
    void onInstalled(bool succeeded, int exitCode, const QByteArray &errors);
    void afterQuit();

    Config &m_config;
    InstallKind m_kind;
    State m_state = State::Idle;
    QString m_message;
    QString m_problem;
    std::optional<UpdateOffer> m_offer;
    bool m_byHand = false;
    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    std::unique_ptr<QFile> m_part;
    QCryptographicHash m_hasher{QCryptographicHash::Sha256};
    bool m_broken = false;   // the download could not be written
    bool m_stopped = false;  // the person stopped it; Qt gives a lost connection the same error
    double m_progress = 0;
    QString m_downloadedPath;
    bool m_restartAfterQuit = false;
    QTimer m_hourly;
};
