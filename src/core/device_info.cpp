// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "core/device_info.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>

// --- Version ------------------------------------------------------------
// device_info.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;

int deviceInfoPort = 8080;

DeviceDetails parseDeviceInfo(const QString &xml)
{
    const auto field = [&xml](const QString &tag) {
        const QRegularExpression pattern(u"<%1>\\s*([^<]*?)\\s*</%1>"_s.arg(tag));
        return pattern.match(xml).captured(1);
    };
    return {field(u"ModelName"_s), field(u"MacAddress"_s), field(u"DeviceZones"_s)};
}

void fetchDeviceInfo(QNetworkAccessManager &network, const QString &host, QObject *context,
                     std::function<void(const DeviceDetails &)> done)
{
    QUrl address;
    address.setScheme(u"http"_s);
    address.setHost(host);
    address.setPort(deviceInfoPort);
    address.setPath(u"/goform/Deviceinfo.xml"_s);
    QNetworkRequest request(address);
    request.setTransferTimeout(4000);
    QNetworkReply *reply = network.get(request);
    QObject::connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    QObject::connect(reply, &QNetworkReply::finished, context, [reply, done = std::move(done)] {
        const bool answered = reply->error() == QNetworkReply::NoError;
        done(answered ? parseDeviceInfo(QString::fromUtf8(reply->readAll())) : DeviceDetails());
    });
}
