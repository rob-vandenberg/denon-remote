// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include "core/device_info.h"
#include "core/protocol.h"

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QQueue>
#include <QTimer>

#include <optional>

// --- Version ------------------------------------------------------------
// state.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

class Receiver;

// What the receiver last told us, plus the commands that act on it.
class State : public QObject
{
    Q_OBJECT

public:
    static constexpr int listQueryMs = 800;  // after a mode change, wait this long before asking for the mode list

    explicit State(Receiver &receiver, QObject *parent = nullptr);

    Receiver &receiver() const { return m_receiver; }
    QNetworkAccessManager &network() { return m_network; }
    bool isOnline() const;

    // What the receiver has.
    const QString &model() const { return m_model; }
    void setModel(const QString &model) { m_model = model; }
    const QList<Zone> &zones() const { return m_zones; }
    const Zone *zone(int zoneId) const;
    const QList<Selector> &selectors() const { return m_selectors; }

    // What it is doing. Zone 1 is the main zone.
    bool isOn(int zoneId) const { return m_power.value(zoneId, false); }
    bool isMuted(int zoneId) const { return m_muted.value(zoneId, false); }
    std::optional<int> volume(int zoneId) const;  // in half steps
    QString source(int zoneId) const { return m_source.value(zoneId); }
    int quickSelect() const { return m_quick; }
    bool isMenuOpen() const { return m_menuOpen; }
    bool showsDecibels() const { return m_relative; }

    QString sourceLabel(const QString &code) const;  // the receiver's own name of an input, else ours
    QString sourceName(int zoneId = 1) const;        // of the current input
    bool sameSource(int zoneId, const QString &code) const;
    QString modeName() const;
    QString formatVolume(std::optional<int> raw) const;

    // The receiver's list of sound modes for the current input, and the active one in the receiver's own words.
    const QStringList &modeOptions() const { return m_modeOptions; }
    const QString &modeLabel() const { return m_modeLabel; }
    bool isChangingMode() const { return m_modeTarget.has_value(); }

    // Commands.
    void requery();
    void setPower(int zoneId, bool on);
    void setVolume(int zoneId, int raw);
    void toggleMute(int zoneId = 1);
    void setSource(int zoneId, const QString &code);
    void setMode(const QString &code);
    void selectModeOption(const QString &name);  // an entry of modeOptions()
    void quickSelect(int number);
    void toggleSetupMenu();

    void onMessage(const QString &line);  // a message of the receiver

signals:
    void changed();
    void infoChanged();  // the model, the zones or the inputs
    void deviceInfo(const DeviceDetails &details);

private:
    friend class StateProbe;  // the tests set a mode list the stand-in receiver does not have

    void onLink(bool online);
    void onDeviceInfo(const DeviceDetails &details);
    void updateZones();
    void updateSelectors();

    // One function per kind of message; false when nothing changed that anyone shows.
    bool parse(const QString &line);
    bool parseMainZone(const QString &line);
    bool parseModeList(const QString &body);
    bool parseInputNames(const QString &body);
    bool parseInputsInUse(const QString &body);
    void parseZone2(const QString &value);
    void parseMode(const QString &mode);

    void askModeList();
    void stepTowardTarget();
    void continueModeChange();
    void onModeTimeout();

    Receiver &m_receiver;
    QNetworkAccessManager m_network;
    QString m_model;
    QList<Zone> m_zones;
    QList<Selector> m_selectors;
    QHash<int, bool> m_power;
    QHash<int, int> m_volume;
    QHash<int, bool> m_muted;
    QHash<int, QString> m_source;
    int m_maximumVolume = 98;
    bool m_relative = false;  // the receiver shows its volume in dB
    QString m_mode;           // MS..., as the receiver sent it
    QString m_modeLabel;      // the receiver's own description, when it sent one
    int m_quick = 0;
    bool m_menuOpen = false;
    bool m_hasZone2 = false;

    QList<NamedCode> m_renames;  // in the receiver's order
    QList<NamedCode> m_renamesPending;
    QStringList m_inUse;
    QStringList m_inUsePending;

    QStringList m_modeOptions;
    QStringList m_optionsPending;
    std::optional<QString> m_modeGroup;   // MOV, MUS, GAM or PUR: which group's mode list applies
    std::optional<QString> m_modeTarget;  // the mode being reached
    int m_stepsLeft = 0;
    int m_checksLeft = 0;
    int m_step = 0;            // counts the mode commands sent
    QQueue<int> m_listAsked;   // for each "OPSML ?" in flight: the step it followed
    QTimer m_modeTimer;
    QTimer m_listQuery;
};
