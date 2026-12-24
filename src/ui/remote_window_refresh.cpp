// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/remote_window.h"

#include "core/app_info.h"
#include "core/model_picture.h"
#include "core/state.h"
#include "ui/flyouts.h"
#include "ui/icons.h"
#include "ui/theme.h"

#include <QButtonGroup>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// remote_window_refresh.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// What the remote window shows of the receiver.

using namespace Qt::StringLiterals;

namespace {

constexpr int activeRole = Qt::UserRole;

QString sourceIcon(const QString &code)
{
    static const QHash<QString, QString> names{
        {u"BD"_s, u"disc"_s},        {u"SAT/CBL"_s, u"cable"_s},  {u"GAME1"_s, u"game"_s},
        {u"MPLAY"_s, u"stream"_s},   {u"TV"_s, u"tv"_s},          {u"NET"_s, u"globe"_s},
        {u"TUNER"_s, u"antenna"_s},  {u"GAME"_s, u"game"_s},      {u"DVD"_s, u"disc"_s},
        {u"CD"_s, u"disc"_s},        {u"PHONO"_s, u"phono"_s},    {u"BT"_s, u"bluetooth"_s},
        {u"USB/IPOD"_s, u"pc"_s},    {u"USB"_s, u"pc"_s},         {u"SOURCE"_s, u"receiver"_s}};
    return names.value(code, u"auxiliary"_s);
}

QString titleText(const QString &model)
{
    return model.isEmpty() ? u"Searching for receiver…"_s : model;
}

} // namespace

void RemoteWindow::showPage(int index)
{
    m.pages->setCurrentIndex(index);
    m.bar->setVisible(index == 0);  // the design has no bottom bar on the second page
}

void RemoteWindow::setZone(int zoneId)
{
    m_zoneId = zoneId;
    m_pendingVolume.reset();
    m_volumeTimer.stop();
    m_volumeHold.stop();
    rebuildInputs();
    refresh();
}

void RemoteWindow::rebuild()
{
    m.title->setText(titleText(m_state.model()));
    showModelPhoto(m_state.model());
    if (!m_state.zone(m_zoneId))
        m_zoneId = 1;
    // The favourite tiles and shortcuts carry the receiver's own input names.
    for (auto tile = m.tiles.cbegin(); tile != m.tiles.cend(); ++tile)
        tile.value()->setText(u"  "_s + m_state.sourceLabel(tile.key()));
    for (auto button = m.navShortcuts.cbegin(); button != m.navShortcuts.cend(); ++button)
        button.value()->setToolTip(m_state.sourceLabel(button.key()));
    rebuildZones();
    rebuildInputs();
    refresh();
}

// The photo of the model, as high as its place and centred in it; the logo in the theme's dim text colour for a model
// without a photo; empty while there is no model.
void RemoteWindow::showModelPhoto(const QString &model)
{
    QPixmap photo;
    if (!model.isEmpty()) {
        const QSize place = m.modelPhoto->size();
        const double ratio = m.modelPhoto->devicePixelRatioF();  // sharp on HiDPI screens
        const QString path = modelPicture(model, app::modelsFolder());
        if (path.isEmpty()) {
            photo = icons::logo(place, theme::colour(u"text_dim"_s), ratio);
        } else if (photo.load(path)) {
            photo = photo.scaled(place * ratio, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            photo.setDevicePixelRatio(ratio);
        }
    }
    m.modelPhoto->setPixmap(photo);
}

void RemoteWindow::rebuildZones()
{
    QList<QWidget *> old(m.zoneRow.cbegin(), m.zoneRow.cend());
    for (QToolButton *power : std::as_const(m.zonePower))
        old.append(power);
    removeLater(old);
    m.zoneRow.clear();
    m.zonePower.clear();
    int x = 16;
    for (const Zone &zone : m_state.zones()) {
        const int id = zone.id;
        QPushButton *choose = button(m.inputsPage, zone.name, {x, 82, 120, 32}, [this, id] { setZone(id); });
        choose->setCheckable(true);
        choose->setProperty("zone", id);
        choose->show();
        m.zoneRow.append(choose);
        QToolButton *power = iconButton(m.inputsPage, u"power"_s, {x + 140, 54}, 34, {}, zone.name + u" power"_s);
        power->setObjectName(u"plain"_s);
        power->setCheckable(true);
        power->setIcon(icons::icon(u"power"_s, theme::colour(u"text_dim"_s), theme::colour(u"accent_light"_s)));
        connect(power, &QToolButton::clicked, this, [this, id](bool on) { m_state.setPower(id, on); });
        power->show();
        m.zonePower[id] = power;
        x += 172;
    }
}

void RemoteWindow::rebuildInputs()
{
    const QList<QAbstractButton *> old = m.inputGroup->buttons();
    for (QAbstractButton *button : old)
        m.inputGroup->removeButton(button);
    removeLater(QList<QWidget *>(old.cbegin(), old.cend()));
    int index = 0;
    int height = 0;
    for (const Selector &selector : m_state.selectors()) {
        if (!(selector.zones & (1 << (m_zoneId - 1))))
            continue;
        QPushButton *button = tile(selector.name, sourceIcon(selector.id), index++, 156,
                                   [this, code = selector.id] { m_state.setSource(m_zoneId, code); });
        button->setCheckable(true);
        button->setProperty("selector", selector.id);
        m.inputGroup->addButton(button);
        const QPoint place = button->pos() - m.inputArea->pos();
        button->setParent(m.inputArea->widget());
        button->move(place);
        button->show();
        height = button->geometry().bottom() + 1;
    }
    m.inputArea->widget()->resize(m.inputArea->width(), height);
    m.inputArea->verticalScrollBar()->setSingleStep(theme::px(18));  // a wheel notch is about one row
}

void RemoteWindow::refresh()
{
    const bool online = m_state.isOnline();
    const bool on = online && m_state.isOn(m_zoneId);
    refreshTexts(online, on);
    refreshVolume(on);
    refreshButtons(online, on);
    fillModeList();
}

void RemoteWindow::refreshTexts(bool online, bool on)
{
    const Zone *zone = m_state.zone(m_zoneId);
    m.zoneLabel->setText(zone ? zone->name : u"Main"_s);
    if (!online)
        m.title->setText(titleText(m_state.model()));
    m.sourceLabel->setText(!online ? u"Not connected"_s : !on ? u"Standby"_s : m_state.sourceName(m_zoneId));
}

void RemoteWindow::refreshVolume(bool on)
{
    const std::optional<int> raw = m_state.volume(m_zoneId);
    VolumeSlider *slider = m.volumeFlyout->slider;
    QToolButton *mute = m.volumeFlyout->muteButton;
    const bool muted = m_state.isMuted(m_zoneId);
    slider->setEnabled(on && raw);
    mute->setEnabled(on);
    mute->setChecked(muted);
    mute->setIcon(icons::icon(muted ? u"mute"_s : u"speaker"_s));

    const QSignalBlocker quiet(slider);  // what the receiver says is not a choice of the user
    const Zone *zone = m_state.zone(m_zoneId);
    if (zone && zone->maximumVolume > 0)
        slider->setMaximum(zone->maximumVolume);
    const bool busy = slider->isSliderDown() || m_volumeHold.isActive() || m_pendingVolume;
    if (!raw) {
        m.volumeFlyout->label->setText(u"--"_s);
    } else if (!busy) {
        slider->setValue(*raw / 2);
        m.volumeFlyout->label->setText(m_state.formatVolume(raw));
    }
}

void RemoteWindow::refreshButtons(bool online, bool on)
{
    const bool mainOn = online && m_state.isOn(1);
    m.powerButton->setEnabled(online);
    m.powerButton->setChecked(on);

    QSet<QString> inUse;
    for (const Selector &selector : m_state.selectors())
        inUse.insert(protocol::canonicalSource(selector.id));
    for (auto tile = m.tiles.cbegin(); tile != m.tiles.cend(); ++tile)
        tile.value()->setEnabled(on && inUse.contains(protocol::canonicalSource(tile.key())));
    for (QToolButton *button : std::as_const(m.navShortcuts))
        button->setEnabled(on);

    for (QPushButton *button : std::as_const(m.zoneRow))
        button->setChecked(button->property("zone").toInt() == m_zoneId);
    const QList<QAbstractButton *> inputs = m.inputGroup->buttons();
    for (QAbstractButton *button : inputs) {
        button->setEnabled(on);
        button->setChecked(m_state.sameSource(m_zoneId, button->property("selector").toString()));
    }
    for (auto power = m.zonePower.cbegin(); power != m.zonePower.cend(); ++power) {
        power.value()->setEnabled(online);
        power.value()->setChecked(online && m_state.isOn(power.key()));
    }
    for (QPushButton *button : std::as_const(m.modeTiles))
        button->setEnabled(m_zoneId == 1 && mainOn);
    int number = 1;
    for (QPushButton *button : std::as_const(m.quickButtons))
        button->setChecked(m_state.quickSelect() == number++);
    m.mainOnly->setEnabled(m_zoneId == 1 && mainOn);
}

void RemoteWindow::fillModeList()
{
    QListWidget *list = m.modeList;
    const QString litBefore = activeMode();
    QStringList shown;
    for (int i = 0; i < list->count(); ++i)
        shown.append(list->item(i)->text());
    const bool rebuilt = shown != m_state.modeOptions();
    if (rebuilt) {  // a new list starts at the top
        list->clear();
        list->addItems(m_state.modeOptions());
    }
    for (int i = 0; i < list->count(); ++i) {
        QListWidgetItem *item = list->item(i);
        const bool active = item->text() == m_state.modeLabel();
        if (rebuilt)
            item->setSizeHint({0, theme::px(22)});
        item->setData(activeRole, active);
        // Only the active line has its own colour and the dot; the others follow the style (grey, hover, disabled).
        // Every line has room for the dot, so the names stay in line.
        item->setData(Qt::ForegroundRole, active ? QVariant(QColor(theme::colour(u"mode_active"_s))) : QVariant());
        item->setIcon(icons::modeDot(active));
        if (active && (rebuilt || item->text() != litBefore))  // only then: it never fights the user's scrolling
            list->scrollToItem(item);
    }
}

QString RemoteWindow::activeMode() const
{
    for (int i = 0; i < m.modeList->count(); ++i) {
        if (m.modeList->item(i)->data(activeRole).toBool())
            return m.modeList->item(i)->text();
    }
    return {};
}
