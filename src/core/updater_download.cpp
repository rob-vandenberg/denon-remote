// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/updater.h"

#include <QDir>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>

#include <filesystem>

// --- Version ------------------------------------------------------------
// updater_download.cpp 2.0.58

// --- Version history ----------------------------------------------------
// v2.0.58: The texts name the offered program
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// The download: a file is kept only when it is complete and matches GitHub's fingerprint.

using namespace Qt::StringLiterals;

QString Updater::downloadFolder() const
{
    return m_downloadedPath.isEmpty() ? QString()
                                      : QDir::toNativeSeparators(QFileInfo(m_downloadedPath).path());
}

QString Updater::downloadedText() const
{
    return u"The update to %1 %2 was downloaded and checked: it is complete and unchanged."_s
        .arg(newProgram(), newVersion());
}

void Updater::setProgress(double progress)
{
    m_progress = progress;
    emit progressChanged();
}

void Updater::download()
{
    if (!m_offer || (m_state != State::Available && m_state != State::Downloaded))
        return;
    QString folder = saveIn.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) : saveIn;
    if (folder.isEmpty())
        folder = QDir::homePath();
    QDir().mkpath(folder);
    m_downloadedPath = QDir(folder).filePath(m_offer->name);
    m_part = std::make_unique<QFile>(m_downloadedPath + u".part"_s);
    if (!m_part->open(QIODevice::WriteOnly)) {
        m_part.reset();
        m_downloadedPath.clear();
        set(State::Available, m_message, u"The update could not be saved in %1. Choose Download to try again."_s
                                             .arg(QDir::toNativeSeparators(folder)));
        return;
    }
    m_hasher.reset();
    m_broken = false;
    m_stopped = false;
    setProgress(0);
    set(State::Downloading, u"Downloading %1 %2…"_s.arg(newProgram(), newVersion()));
    QNetworkReply *reply = m_network.get(request(m_offer->url));
    m_reply = reply;
    connect(reply, &QNetworkReply::readyRead, this, [this, reply] { onChunk(reply); });
    connect(reply, &QNetworkReply::finished, this, [this, reply] { onDownloadFinished(reply); });
}

void Updater::onChunk(QNetworkReply *reply)
{
    if (!m_offer || !m_part || m_broken)
        return;  // put aside (Cancel) while the download ran
    const QByteArray data = reply->readAll();
    // Larger than GitHub said, or a full disk, which shows here and not only at the end.
    if (m_part->pos() + data.size() > m_offer->size || m_part->write(data) != data.size() || !m_part->flush()) {
        m_broken = true;
        reply->abort();
        return;
    }
    m_hasher.addData(data);
    setProgress(double(m_part->pos()) / double(m_offer->size));
}

void Updater::stopDownload()
{
    if (m_reply && m_state == State::Downloading) {
        m_stopped = true;
        m_reply->abort();
    }
}

QString Updater::downloadProblem(QNetworkReply *reply, qint64 received)
{
    if (m_broken)
        return u"The download did not complete: the update could not be written, so check the free space in your "
               "Downloads folder. Nothing was installed. Choose Download to try again."_s;
    if (m_stopped)
        return u"The download was stopped. Nothing was installed."_s;
    if (reply->error() != QNetworkReply::NoError || received != m_offer->size)
        return u"The download did not complete. Nothing was installed. Choose Download to try again."_s;
    if (QString::fromLatin1(m_hasher.result().toHex()) != m_offer->sha256)
        return u"The downloaded file does not match GitHub's fingerprint, so it was not kept and nothing was "
               "installed. Choose Download to try again."_s;
    return {};
}

void Updater::dropDownload(const QString &problem)
{
    m_downloadedPath.clear();
    set(State::Available, availableText(), problem);
}

void Updater::onDownloadFinished(QNetworkReply *reply)
{
    reply->deleteLater();
    if (!m_part)
        return;
    const std::unique_ptr<QFile> part = std::move(m_part);
    const qint64 received = part->pos();
    part->close();
    if (part->error() != QFileDevice::NoError)
        m_broken = true;
    if (!m_offer) {
        part->remove();
        return;
    }
    const QString problem = downloadProblem(reply, received);
    if (!problem.isEmpty()) {
        part->remove();
        dropDownload(problem);
        return;
    }
    // Takes the place of an earlier download of the same version, in one step.
    std::error_code failed;
    std::filesystem::rename(part->filesystemFileName(), QFileInfo(m_downloadedPath).filesystemFilePath(), failed);
    if (failed) {
        part->remove();
        dropDownload(u"The update could not be saved. Nothing was installed. Choose Download to try again."_s);
        return;
    }
    setProgress(1);
    set(State::Downloaded, downloadedText());
}
