// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#pragma once

#include <QDialog>

// --- Version ------------------------------------------------------------
// update_window.h 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

class QDialogButtonBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSpacerItem;
class QVBoxLayout;
class Updater;

// Update available: the version, the release notes, Download, Skip this update and Cancel; then the download, Install,
// and Restart or Close.
class UpdateWindow : public QDialog
{
    Q_OBJECT

public:
    explicit UpdateWindow(Updater &updater, QWidget *parent = nullptr);

    void restyle();      // the theme and interface size of the moment
    void showQuietly();  // without taking the keyboard from someone who is typing
    void reject() override;

    QLabel *message;
    QLabel *notes;
    QLabel *folder;
    QLabel *problem;
    QProgressBar *progress;
    QPushButton *skipButton;
    QPushButton *downloadButton;
    QPushButton *stopButton;
    QPushButton *installButton;
    QPushButton *restartButton;
    QPushButton *closeButton;

private:
    void showState();
    void showTexts();
    void showButtons();

    Updater &m_updater;
    QDialogButtonBox *m_buttons;
    QVBoxLayout *m_layout;
    QSpacerItem *m_room;
};
