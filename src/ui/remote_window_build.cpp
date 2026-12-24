// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/remote_window.h"

#include "core/protocol.h"
#include "core/receiver.h"
#include "core/state.h"
#include "ui/flyouts.h"
#include "ui/icons.h"
#include "ui/theme.h"

#include <QButtonGroup>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// remote_window_build.cpp 2.0.53

// --- Version history ----------------------------------------------------
// v2.0.53: The window's measures stand in remote_window.h
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

// Building the parts of the remote window.

using namespace Qt::StringLiterals;
using theme::px;

namespace {

constexpr int windowWidth = RemoteWindow::designWidth;
constexpr int windowHeight = RemoteWindow::designHeight;
constexpr int navHeight = 44;
constexpr int barHeight = 48;
constexpr int bodyHeight = windowHeight - navHeight - barHeight;
constexpr int mainOnlyTop = 300;

// The favourite tiles: the input, its label until the receiver sends its own names, and its icon.
struct Favourite {
    QString code;
    QString label;
    QString icon;
};

const QList<Favourite> &favourites()
{
    static const QList<Favourite> all{
        {u"BD"_s, u"Blu-ray"_s, u"disc"_s},        {u"SAT/CBL"_s, u"CBL/SAT"_s, u"cable"_s},
        {u"GAME1"_s, u"Game"_s, u"game"_s},        {u"MPLAY"_s, u"Media Player"_s, u"stream"_s},
        {u"TV"_s, u"TV Audio"_s, u"tv"_s},         {u"NET"_s, u"HEOS Music"_s, u"globe"_s},
        {u"TUNER"_s, u"Tuner"_s, u"antenna"_s}};
    return all;
}

QRect scaled(const QRect &place)
{
    return {px(place.x()), px(place.y()), px(place.width()), px(place.height())};
}

// A place measured in the window, for a part of a page (which starts below the top bar).
QRect onPage(const QRect &place)
{
    return scaled(place.translated(0, -navHeight));
}

QRect onMainOnly(const QRect &place)
{
    return scaled(place.translated(0, -mainOnlyTop));
}

} // namespace

void RemoteWindow::build()
{
    setFixedSize(px(windowWidth), px(windowHeight));
    setStyleSheet(theme::remoteWindowStyleSheet());
    m = Parts();
    buildNav();
    m.pages = new QStackedWidget(this);
    m.pages->setGeometry(0, px(navHeight), px(windowWidth), px(bodyHeight));
    m.mainPage = new QWidget;
    m.inputsPage = new QWidget;
    m.pages->addWidget(m.mainPage);
    m.pages->addWidget(m.inputsPage);
    buildMainPage();
    buildInputsPage();
    buildVolumeFlyout();
    buildSizeFlyout();
    buildBottomBar();
}

QLabel *RemoteWindow::label(QWidget *parent, const QString &text, const QRect &place, int size, int weight)
{
    auto *label = new QLabel(text, parent);
    label->setGeometry(onPage(place));
    label->setStyleSheet(u"font-size: %1px; font-weight: %2;"_s.arg(px(size)).arg(weight));
    return label;
}

QPushButton *RemoteWindow::button(QWidget *parent, const QString &text, const QRect &place, const Action &action)
{
    auto *button = new QPushButton(text, parent);
    button->setGeometry(onPage(place));
    connect(button, &QPushButton::clicked, this, action);
    return button;
}

QToolButton *RemoteWindow::iconButton(QWidget *parent, const QString &icon, const QPoint &centre, int size,
                                      const Action &action, const QString &tip, const QString &colour)
{
    auto *button = new QToolButton(parent);
    button->setGeometry(scaled(QRect(centre.x() - size / 2, centre.y() - size / 2, size, size)));
    button->setIcon(icons::icon(icon, colour));
    button->setIconSize(theme::square(24));
    button->setToolTip(tip);
    if (action)
        connect(button, &QToolButton::clicked, this, action);
    return button;
}

QPushButton *RemoteWindow::tile(const QString &text, const QString &icon, int index, int top, const Action &action)
{
    const QRect place(16 + (index % 4) * 152, top + (index / 4) * 52, 140, 44);
    QPushButton *tile = button(m.inputsPage, u"  "_s + text, place, action);
    tile->setObjectName(u"tile"_s);
    tile->setIcon(icons::icon(icon, {}, theme::colour(u"on_accent"_s)));
    tile->setIconSize(theme::square(22));
    tile->show();
    return tile;
}

void RemoteWindow::buildNav()
{
    auto *nav = new QWidget(this);
    nav->setObjectName(u"nav"_s);
    nav->setAttribute(Qt::WA_StyledBackground);
    nav->setGeometry(0, 0, px(windowWidth), px(navHeight));
    const QString colour = theme::colour(u"nav_icon"_s);
    const auto add = [&](const QString &icon, int x, const Action &action, const QString &tip) {
        return iconButton(nav, icon, {x, 22}, 44, action, tip, colour);
    };
    m.pageButtons.append(add(u"home"_s, 37, [this] { showPage(0); }, u"Home"_s));
    m.pageButtons.append(add(u"grid"_s, 104, [this] { showPage(1); }, u"Zones and sources"_s));
    m.speakerButton = add(u"speaker"_s, 173, [this] { openVolume(); }, u"Volume"_s);
    auto *line = new QWidget(nav);
    line->setObjectName(u"separator"_s);
    line->setAttribute(Qt::WA_StyledBackground);
    line->setGeometry(px(223), px(11), px(1), px(22));
    const auto shortcut = [&](const QString &icon, int x, const QString &code) {
        m.navShortcuts[code] = add(icon, x, [this, code] { m_state.setSource(m_zoneId, code); }, {});
    };
    shortcut(u"disc"_s, 273, u"BD"_s);
    shortcut(u"cable"_s, 340, u"SAT/CBL"_s);
    shortcut(u"game"_s, 409, u"GAME1"_s);
    m.sourceLabel = new QLabel(nav);
    m.sourceLabel->setGeometry(px(440), 0, px(180), px(navHeight));
    m.sourceLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m.navMore = add(u"more"_s, 656, [this] { popupMore(m.navMore); }, u"More"_s);
}

void RemoteWindow::buildMainPage()
{
    QWidget *page = m.mainPage;
    m.powerButton = new QToolButton(page);
    m.powerButton->setObjectName(u"plain"_s);
    m.powerButton->setCheckable(true);
    m.powerButton->setGeometry(onPage({26, 72, 46, 46}));
    m.powerButton->setIcon(icons::icon(u"power"_s, {}, theme::colour(u"accent_light"_s)));
    m.powerButton->setIconSize(theme::square(42));
    m.powerButton->setToolTip(u"Power"_s);
    connect(m.powerButton, &QToolButton::clicked, this, [this](bool on) { m_state.setPower(m_zoneId, on); });
    m.title = label(page, {}, {88, 62, 420, 34}, 24);
    m.zoneLabel = label(page, u"Main"_s, {88, 96, 420, 26}, 18, 500);
    button(page, u"Option"_s, {532, 66, 120, 32}, [this] { send(u"MNOPT"_s); });
    button(page, u"Info"_s, {532, 106, 120, 32}, [this] { send(u"MNINF"_s); });
    m.modelPhoto = new QLabel(page);  // the receiver's front, between the model name and Option and Info
    m.modelPhoto->setGeometry(onPage({266, 69, 221, 67}));
    m.modelPhoto->setAlignment(Qt::AlignCenter);
    buildFavourites();
    buildMainOnly();
}

void RemoteWindow::buildFavourites()
{
    label(m.mainPage, u"Favorites"_s, {38, 155, 200, 22}, 14);
    int index = 0;
    for (const Favourite &favourite : favourites()) {
        const QRect place(44 + (index % 4) * 152, 186 + (index / 4) * 56, 140, 44);
        QPushButton *tile = button(m.mainPage, u"  "_s + favourite.label, place,
                                   [this, code = favourite.code] { m_state.setSource(m_zoneId, code); });
        tile->setObjectName(u"tile"_s);
        tile->setIcon(icons::icon(favourite.icon));
        tile->setIconSize(theme::square(22));
        m.tiles[favourite.code] = tile;
        ++index;
    }
}

void RemoteWindow::buildMainOnly()
{
    m.mainOnly = new QWidget(m.mainPage);
    m.mainOnly->setGeometry(onPage({0, mainOnlyTop, windowWidth, windowHeight - barHeight - mainOnlyTop}));
    auto *heading = new QLabel(u"Sound Mode"_s, m.mainOnly);
    heading->setGeometry(onMainOnly({86, 315, 200, 22}));
    heading->setStyleSheet(u"font-size: %1px;"_s.arg(px(14)));

    const QList<NamedCode> modes{{u"Movie"_s, u"MOVIE"_s}, {u"Music"_s, u"MUSIC"_s}, {u"Game"_s, u"GAME"_s},
                                 {u"Pure"_s, u"PURE DIRECT"_s}};
    int x = 90;
    for (const NamedCode &mode : modes) {
        auto *button = new QPushButton(mode.name, m.mainOnly);
        button->setGeometry(onMainOnly({x, 344, 120, 32}));
        connect(button, &QPushButton::clicked, this, [this, code = mode.code] { m_state.setMode(code); });
        x += 128;
    }

    // Every mode the receiver offers for this input, one per line; a click selects it, the active one is lit.
    m.modeList = new QListWidget(m.mainOnly);
    m.modeList->setObjectName(u"modelist"_s);
    m.modeList->setGeometry(onMainOnly({235, 459, 285, 152}));
    m.modeList->setIconSize(theme::square(10));
    m.modeList->setSelectionMode(QAbstractItemView::NoSelection);
    m.modeList->setFocusPolicy(Qt::NoFocus);
    m.modeList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m.modeList->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);  // the wheel scrolls it
    connect(m.modeList, &QListWidget::itemClicked, this,
            [this](const QListWidgetItem *item) { m_state.selectModeOption(item->text()); });

    buildMenuKeys();

    for (int number = 1; number <= 4; ++number) {
        auto *button = new QPushButton(u"Quick Select %1"_s.arg(number), m.mainOnly);
        button->setGeometry(onMainOnly({532, 466 + (number - 1) * 40, 120, 32}));
        button->setCheckable(true);
        button->setStyleSheet(u"font-size: %1px;"_s.arg(px(14)));
        connect(button, &QPushButton::clicked, this, [this, number] { m_state.quickSelect(number); });
        m.quickButtons.append(button);
    }
}

void RemoteWindow::buildMenuKeys()
{
    struct Key {
        QString icon;
        QString command;
        QString tip;
        int column;
        int row;
    };
    const QList<Key> keys{{u"up"_s, u"MNCUP"_s, {}, 1, 0},
                          {u"left"_s, u"MNCLT"_s, {}, 0, 1},
                          {u"square"_s, u"MNENT"_s, u"Enter"_s, 1, 1},
                          {u"right"_s, u"MNCRT"_s, {}, 2, 1},
                          {u"down"_s, u"MNCDN"_s, {}, 1, 2}};
    const QString colour = theme::colour(u"text"_s);
    for (const Key &key : keys) {
        auto *button = new QToolButton(m.mainOnly);
        button->setObjectName(u"pad"_s);
        button->setGeometry(onMainOnly({35 + key.column * 44, 476 + key.row * 44, 45, 45}));
        button->setIcon(icons::icon(key.icon, colour));
        button->setIconSize(theme::square(22));
        button->setToolTip(key.tip);
        connect(button, &QToolButton::clicked, this, [this, command = key.command] { send(command); });
    }
    const auto plain = [&](const QString &icon, const QPoint &centre, const QString &tip, const Action &action) {
        iconButton(m.mainOnly, icon, centre - QPoint(0, mainOnlyTop), 30, action, tip, colour)
            ->setObjectName(u"plain"_s);
    };
    plain(u"repeat"_s, {35, 472}, u"Refresh status"_s, [this] { m_state.requery(); });
    plain(u"gear"_s, {167, 473}, u"Setup menu"_s, [this] { m_state.toggleSetupMenu(); });
    plain(u"back"_s, {167, 612}, u"Back"_s, [this] { send(u"MNRTN"_s); });
}

void RemoteWindow::buildInputsPage()
{
    m.inputGroup = new QButtonGroup(this);
    label(m.inputsPage, u"Zones"_s, {10, 56, 200, 22}, 15);
    label(m.inputsPage, u"Sources"_s, {10, 133, 200, 22}, 15);
    label(m.inputsPage, u"Sound Mode"_s, {10, 331, 200, 22}, 15);
    m.inputArea = new QScrollArea(m.inputsPage);
    m.inputArea->setObjectName(u"inputarea"_s);
    m.inputArea->setGeometry(onPage({0, 156, windowWidth, 168}));  // the top of a fourth row shows that there is more
    m.inputArea->setFrameShape(QFrame::NoFrame);
    m.inputArea->setFocusPolicy(Qt::NoFocus);
    m.inputArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m.inputArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m.inputArea->viewport()->setAutoFillBackground(false);
    auto *inputs = new QWidget;
    m.inputArea->setWidget(inputs);
    inputs->setAutoFillBackground(false);  // setWidget() switches it on
    int index = 0;
    for (const NamedCode &mode : protocol::soundModes())
        m.modeTiles.append(tile(mode.name, u"speaker"_s, index++, 356,
                                [this, code = mode.code] { m_state.setMode(code); }));
}

void RemoteWindow::buildBottomBar()
{
    m.bar = new QWidget(this);
    m.bar->setObjectName(u"bar"_s);
    m.bar->setAttribute(Qt::WA_StyledBackground);
    m.bar->setGeometry(0, px(windowHeight - barHeight), px(windowWidth), px(barHeight));
    const auto add = [this](const QString &icon, int x, const QString &tip, const Action &action) {
        return iconButton(m.bar, icon, {x, 24}, 44, action, tip);
    };
    m.themeButton = add(u"theme"_s, 270, theme::isDark() ? u"Light theme"_s : u"Dark theme"_s,
                        [this] { toggleTheme(); });
    m.sizeButton = add(u"size"_s, 332, u"Interface size"_s, [this] { openSize(); });
    add(u"receiver"_s, 394, u"Reconnect to the receiver"_s, [this] { m_state.receiver().reconnect(); });
    m.zoneMenuButton = add(u"tower"_s, 462, u"Zone"_s, [this] { popupZones(); });
    add(u"cast"_s, 530, u"HEOS Music"_s, [this] { m_state.setSource(m_zoneId, u"NET"_s); });
    add(u"gear"_s, 598, u"Receiver address"_s, [this] { emit addressRequested(); });
    m.barMore = add(u"more"_s, 656, u"More"_s, [this] { popupMore(m.barMore); });
}
