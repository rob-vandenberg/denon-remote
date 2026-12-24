// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QSize>
#include <QTimer>
#include <QWidget>

#include <functional>
#include <optional>

// --- Version ------------------------------------------------------------
// remote_window.h 2.0.55

// --- Version history ----------------------------------------------------
// v2.0.55: Ctrl and +, - or 0 change the interface size
// v2.0.54: The window is moved onto the screen
// v2.0.53: The interface size is limited to what fits on the screen
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

class PositionSaver;
class QButtonGroup;
class QLabel;
class QListWidget;
class QMenu;
class QPushButton;
class QScreen;
class QScrollArea;
class QStackedWidget;
class QToolButton;
class SizeFlyout;
class State;
class VolumeFlyout;

// The remote: a home page, a second page with all zones and inputs, and the bars above and below them. Every part is
// built at the interface size and in the theme of the moment, and built again when one of them changes.
class RemoteWindow : public QWidget
{
    Q_OBJECT

public:
    // The parts of the window, which the rest of the program and the tests may use.
    struct Parts {
        QStackedWidget *pages = nullptr;
        QWidget *mainPage = nullptr;
        QWidget *inputsPage = nullptr;
        QWidget *mainOnly = nullptr;  // the part of the home page that belongs to the main zone alone
        QWidget *bar = nullptr;
        QList<QToolButton *> pageButtons;
        QToolButton *speakerButton = nullptr;
        QToolButton *navMore = nullptr;
        QToolButton *themeButton = nullptr;
        QToolButton *sizeButton = nullptr;
        QToolButton *zoneMenuButton = nullptr;
        QToolButton *barMore = nullptr;
        QToolButton *powerButton = nullptr;
        QLabel *sourceLabel = nullptr;
        QLabel *title = nullptr;
        QLabel *zoneLabel = nullptr;
        QLabel *modelPhoto = nullptr;
        QHash<QString, QToolButton *> navShortcuts;  // by input code
        QHash<QString, QPushButton *> tiles;         // the favourites, by input code
        QListWidget *modeList = nullptr;
        QList<QPushButton *> quickButtons;
        QList<QPushButton *> modeTiles;
        QButtonGroup *inputGroup = nullptr;
        QScrollArea *inputArea = nullptr;  // three rows of inputs; the wheel scrolls to further ones
        QList<QPushButton *> zoneRow;
        QHash<int, QToolButton *> zonePower;         // by zone
        VolumeFlyout *volumeFlyout = nullptr;
        SizeFlyout *sizeFlyout = nullptr;
    };

    static constexpr int designWidth = 680;   // at 100%
    static constexpr int designHeight = 688;
    static constexpr int afterShowMs = 300;   // by then the desktop has given the window its place and title bar
    static constexpr int resizedMs = 150;     // by then KWin knows the new size of the window
    static std::optional<QSize> roomForTests;
    static constexpr int volumeHoldMs = 600;  // echoes are ignored this long after the user moved the slider

    // theme: "dark", "light", or empty to follow the desktop.
    RemoteWindow(State &state, const QString &theme, QWidget *parent = nullptr);
    ~RemoteWindow() override;

    const Parts &parts() const { return m; }
    void setSaver(PositionSaver *saver);
    void setMoreMenu(QMenu *menu) { m_moreMenu = menu; }

    void setVisible(bool visible) override;
    void toggle();        // the tray icon's click
    void bringForward();  // whether it was hidden in the tray, minimised or behind other windows
    void quit();          // ends the program

    void showPage(int index);
    void setZone(int zoneId);
    void openVolume();    // or closes it when it is open
    void closeVolume();
    void openSize();
    void closeSize();
    void toggleTheme();
    void chooseTheme(const QString &theme);  // "dark", "light", or empty to follow the desktop
    void onDesktopTheme();

    void rebuild();       // everything that depends on what the receiver has
    void refresh();       // everything that depends on what it is doing
    QString activeMode() const;  // the lit line of the sound mode list; empty when none is

signals:
    void addressRequested();
    void aboutRequested();
    void sizeChanged(int percent);
    void themeChanged(const QString &theme);
    void restyled();      // built again in another theme or size: the other windows follow

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void changeEvent(QEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private:
    using Action = std::function<void()>;

    // Building (remote_window_build.cpp). The coordinates are pixels of the design, measured in the window.
    void build();
    void buildNav();
    void buildMainPage();
    void buildFavourites();
    void buildMainOnly();
    void buildMenuKeys();
    void buildInputsPage();
    void buildBottomBar();
    QLabel *label(QWidget *parent, const QString &text, const QRect &place, int size, int weight = 400);
    QPushButton *button(QWidget *parent, const QString &text, const QRect &place, const Action &action);
    QToolButton *iconButton(QWidget *parent, const QString &icon, const QPoint &centre, int size, const Action &action,
                            const QString &tip = {}, const QString &colour = {});
    QPushButton *tile(const QString &text, const QString &icon, int index, int top, const Action &action);
    void buildAgain();
    // The interface size (remote_window_size.cpp): never larger than what fits on the screen.
    QSize room() const;      // the place on the screen for the window without its title bar
    int largestFit() const;  // in percent
    void fitSize();          // the size the person chose, or the largest that fits
    void afterShow();
    void onRoom(const QSize &room);
    void limitSizeSlider();
    void applySize();
    void chooseSize(int percent);
    void buildSizeKeys();
    QScreen *ownScreen() const;
    QRect wholeFrame() const;
    QRect seenFrame() const;  // the window with its title bar, as a person sees it
    void showWhole();        // moves the window just far enough to be completely visible
    void placeSizeFlyout();
    void useTheme(bool dark);
    void updateIcon();
    static void removeLater(const QList<QWidget *> &widgets);

    // The flyouts and menus (remote_window_flyouts.cpp).
    void buildVolumeFlyout();
    void buildSizeFlyout();
    void showSizeValue(int value);
    void onSizeSlider(int value);
    bool filterSizeFlyout(QObject *watched, QEvent *event);
    bool filterVolumeFlyout(QObject *watched, QEvent *event);
    void popupMore(QToolButton *anchor);
    void popupZones();
    void onVolumeSlider(int value);
    void flushVolume();

    // What the window shows (remote_window_refresh.cpp).
    void rebuildZones();
    void rebuildInputs();
    void showModelPhoto(const QString &model);
    void refreshTexts(bool online, bool on);
    void refreshVolume(bool on);
    void refreshButtons(bool online, bool on);
    void fillModeList();

    void send(const QString &message);
    void leave(const Action &then);  // runs then once the position is safely stored

    State &m_state;
    Parts m;
    QString m_themeChoice;
    int m_zoneId = 1;
    std::optional<int> m_pendingVolume;
    QMenu *m_moreMenu = nullptr;
    PositionSaver *m_saver = nullptr;
    int m_chosenSize;            // in percent; the window is smaller when this does not fit
    QSize m_room;                // as KWin told it; invalid when it did not
    bool m_ending = false;  // the program quits: closing is no longer hiding
    QElapsedTimer m_inactiveSince;  // started when the window stops being the active one
    QTimer m_volumeTimer;
    QTimer m_volumeHold;
    QTimer m_sizeTimer;
    QTimer m_wholeTimer;
};
