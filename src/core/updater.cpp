// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/updater.h"

#include "core/app_info.h"
#include "core/config.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>

// --- Version ------------------------------------------------------------
// updater.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The check: which version is the newest, and what the user is told.

using namespace Qt::StringLiterals;

namespace {
const QString releasesAddress = u"https://api.github.com/repos/rob-vandenberg/denon-remote/releases?per_page=100"_s;
constexpr qint64 checkEverySeconds = 24 * 60 * 60;
constexpr int firstCheckMs = 10'000;     // the first automatic check, after the start
constexpr int hourMs = 60 * 60 * 1000;   // and after that it looks every hour whether a day has passed
constexpr qint64 largestAnswer = 4 * 1024 * 1024;
} // namespace

Updater::Updater(Config &config, InstallKind kind, QObject *parent) : QObject(parent), m_config(config), m_kind(kind)
{
    m_hourly.setInterval(hourMs);
    connect(&m_hourly, &QTimer::timeout, this, [this] { check(false); });
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, &Updater::afterQuit);
}

void Updater::startAutomaticChecks()
{
    QTimer::singleShot(firstCheckMs, this, [this] { check(false); });
    m_hourly.start();
}

QString Updater::newVersion() const
{
    return m_offer ? versionText(m_offer->version) : QString();
}

QString Updater::availableText() const
{
    return u"Denon Remote %1 is available. You have version %2."_s.arg(newVersion(), app::version());
}

void Updater::set(State state, const QString &message, const QString &problem)
{
    // The texts may be the members themselves.
    const QString newMessage = message;
    const QString newProblem = problem;
    m_state = state;
    m_message = newMessage;
    m_problem = newProblem;
    emit stateChanged();
}

QNetworkRequest Updater::request(const QString &address) const
{
    QNetworkRequest request{QUrl(address)};
    // Nothing about the person: the program's name and version only.
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Denon-Remote/"_s + app::version());
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setRawHeader("Accept-Language", "en");  // otherwise Qt sends the language of the person's system
    request.setTransferTimeout(waitMs);
    return request;
}

bool Updater::isCheckDue() const
{
    const QJsonValue last = m_config.values["update_checked"_L1];
    if (!last.isDouble())
        return true;
    const double passed = double(QDateTime::currentSecsSinceEpoch()) - last.toDouble();
    return passed >= double(checkEverySeconds) || passed < -1;  // a clock set back never stops the check
}

void Updater::check(bool byHand)
{
    const QString looking = u"Looking for a newer version…"_s;
    if (m_state == State::Checking) {
        if (byHand && !m_byHand) {  // an automatic check runs: its answer is shown as one by hand
            m_byHand = true;
            set(State::Checking, looking);
        }
        return;
    }
    if (isOffering()) {
        if (byHand)  // an update found earlier waits: it comes forward again
            emit offered(true);
        return;
    }
    if (m_kind == InstallKind::None) {
        if (byHand)
            set(State::NotInstalled, u"This copy of Denon Remote was not installed from a package, so it cannot "
                                     "update itself. It is version %1."_s.arg(app::version()));
        return;
    }
    if (!byHand && !isCheckDue())
        return;
    m_byHand = byHand;
    set(State::Checking, byHand ? looking : QString());
    QNetworkReply *reply = m_network.get(request(releasesAddress));
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] { onAnswer(reply); });
}

void Updater::onAnswer(QNetworkReply *reply)
{
    reply->deleteLater();
    const bool asked = m_byHand;
    const QByteArray body = reply->read(largestAnswer + 1);
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QJsonDocument answered = QJsonDocument::fromJson(body);
    if (reply->error() == QNetworkReply::NoError && body.size() <= largestAnswer && answered.isArray()) {
        answer(answered.array(), asked);
        return;
    }
    if (!asked) {  // an automatic check says nothing and is tried again later
        set(State::Idle);
        return;
    }
    if (status >= 400)
        set(State::Unreachable, u"GitHub did not answer the question (error %1). Try again later."_s.arg(status));
    else if (status != 0)
        set(State::Unreachable, u"GitHub could not be reached: the answer was not GitHub's. Try again later."_s);
    else
        set(State::Unreachable, u"GitHub could not be reached. Is this computer connected to the internet?"_s);
}

void Updater::answer(const QJsonArray &releases, bool byHand)
{
    m_config.store(u"update_checked"_s, double(QDateTime::currentMSecsSinceEpoch()) / 1000);
    const VersionNumbers running = versionNumbers(app::version()).value_or(VersionNumbers{});
    // A skipped version is only kept from the automatic check.
    const std::optional<VersionNumbers> skipped =
        byHand ? std::nullopt : versionNumbers(m_config.values["update_skipped"_L1].toString());
    m_offer = newestUpdate(releases, m_kind, running, skipped);
    if (m_offer) {
        set(State::Available, availableText());
        emit offered(byHand);
    } else if (byHand) {
        set(State::Current, u"You have the newest version, %1."_s.arg(app::version()));
    } else {
        set(State::Idle);
    }
}

void Updater::present(const UpdateOffer &offer, State state)
{
    m_offer = offer;
    set(state, availableText());
}

void Updater::skip()
{
    if (m_offer)
        m_config.store(u"update_skipped"_s, newVersion());
    putAside();
}

void Updater::putAside()
{
    if (m_state == State::Installing || m_state == State::Installed)
        return;
    stopDownload();
    m_offer.reset();
    set(State::Idle);
}
