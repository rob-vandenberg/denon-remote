// SPDX-License-Identifier: AGPL-3.0-only
// Denon Remote, a system tray remote control for Denon AV receivers.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>

#include "ui/about_box.h"

#include "core/app_info.h"
#include "core/config.h"
#include "core/updater.h"
#include "ui/dialog_look.h"
#include "ui/icons.h"
#include "ui/theme.h"

#include <QApplication>
#include <QFile>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QTextDocument>

#include <algorithm>

// --- Version ------------------------------------------------------------
// about_box.cpp 2.0.52

// --- Version history ----------------------------------------------------
// v2.0.52: Initial release in C++, converted from the Python version 1.0.51

using namespace Qt::StringLiterals;
using theme::px;

namespace {

constexpr int boxWidth = 689;  // the first and smallest size at 100%
constexpr int boxHeight = 496;
constexpr double fontSize = 11;

const theme::Colours &boxColours()
{
    static const theme::Colours dark{
        {u"window"_s, u"#2B2D30"_s},     {u"text"_s, u"#E8E8E8"_s},          {u"field"_s, u"#1F2124"_s},
        {u"border"_s, u"#222427"_s},     {u"handle"_s, u"#707173"_s},        {u"button_top"_s, u"#4B4E52"_s},
        {u"button_bottom"_s, u"#404347"_s}, {u"link"_s, u"#5A88B5"_s},       {u"outline"_s, u"#212224"_s},
        {u"selection"_s, u"#3D81C9"_s},  {u"selected"_s, u"#FFFFFF"_s}};
    static const theme::Colours light{
        {u"window"_s, u"#EFEFEF"_s},     {u"text"_s, u"#1C1C1C"_s},          {u"field"_s, u"#FFFFFF"_s},
        {u"border"_s, u"#B8B8B8"_s},     {u"handle"_s, u"#A4A4A4"_s},        {u"button_top"_s, u"#FEFEFE"_s},
        {u"button_bottom"_s, u"#E4E4E4"_s}, {u"link"_s, u"#5E8ABE"_s},       {u"outline"_s, u"#AFAFAF"_s},
        {u"selection"_s, u"#2D6FB8"_s},  {u"selected"_s, u"#FFFFFF"_s}};
    return theme::isDark() ? dark : light;
}

// A small arrow for the scroll bar, written to a temporary folder (a style sheet needs a file).
QString arrowFile(bool up, const QString &colour)
{
    static const QTemporaryDir folder;
    const QString path = folder.filePath((up ? u"up-"_s : u"down-"_s) + colour.mid(1) + u".svg"_s);
    QFile file(path);
    if (!file.exists() && file.open(QIODevice::WriteOnly))
        file.write(u"<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 10 10\"><polygon points=\"%1\" "
                   "fill=\"%2\"/></svg>"_s.arg(up ? u"1,7 5,3 9,7"_s : u"1,3 5,7 9,3"_s, colour).toUtf8());
    return path;
}

// The licence text: read only; Home and End go to the start and the end of the whole text.
class LicenceView : public QPlainTextEdit
{
public:
    using QPlainTextEdit::QPlainTextEdit;

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Home)
            moveCursor(QTextCursor::Start);
        else if (event->key() == Qt::Key_End)  // through the cursor: the text is laid out down to its end first
            moveCursor(QTextCursor::End);
        else
            QPlainTextEdit::keyPressEvent(event);
    }
};

} // namespace

AboutBox::AboutBox(Updater &updater, Config &config, QWidget *parent)
    : QDialog(parent), m_updater(updater), m_config(config)
{
    // A window with its own frame buttons, as every resizable window.
    setWindowFlags(Qt::Window | Qt::WindowTitleHint | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint);
    setWindowTitle(u"About Denon Remote"_s);
    buildTop();
    buildLicence();
    buildButtons();
    m_layout = new QVBoxLayout(this);
    m_layout->addLayout(m_top);
    m_layout->addLayout(m_field, 1);
    m_room = new QSpacerItem(0, 0);
    m_layout->addSpacerItem(m_room);
    m_layout->addLayout(m_buttons);
    connect(&updater, &Updater::stateChanged, this, &AboutBox::showAnswer);
    restyle();
    resize(px(boxWidth), px(boxHeight));
    const QByteArray place = config.values["about"_L1].toString().toLatin1();
    m_placed = !place.isEmpty() && restoreGeometry(QByteArray::fromBase64(place));
    showAnswer();
}

void AboutBox::buildTop()
{
    icon = new QLabel;
    name = new QLabel(app::title());
    copyright = new QLabel(u"Copyright © 2026 Rob Vandenberg"_s);
    page = new QLabel;
    page->setTextFormat(Qt::RichText);
    page->setOpenExternalLinks(true);
    // The three lines stand exactly as tall as the icon: the name level with its top, the link with its bottom. The
    // gaps between them share whatever the icon's height leaves.
    m_words = new QWidget;
    auto *words = new QVBoxLayout(m_words);
    words->setContentsMargins(0, 0, 0, 0);
    words->setSpacing(0);
    words->addWidget(name);
    words->addStretch(1);
    words->addWidget(copyright);
    words->addStretch(1);
    words->addWidget(page);
    m_top = new QHBoxLayout;
    m_top->addWidget(icon, 0, Qt::AlignTop);
    m_top->addWidget(m_words, 1, Qt::AlignTop);
}

void AboutBox::buildLicence()
{
    licence = new LicenceView(app::licenceText());
    licence->setReadOnly(true);
    licence->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    licence->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // The scroll bar stands outside the text box, always shown, and moves with the text.
    scroll = new QScrollBar(Qt::Vertical);
    QScrollBar *inner = licence->verticalScrollBar();
    connect(inner, &QScrollBar::rangeChanged, scroll, [this, inner](int low, int high) {
        scroll->setRange(low, high);
        scroll->setPageStep(inner->pageStep());
    });
    connect(inner, &QScrollBar::valueChanged, scroll, &QScrollBar::setValue);
    connect(scroll, &QScrollBar::valueChanged, inner, &QScrollBar::setValue);
    m_field = new QHBoxLayout;
    m_field->addWidget(licence, 1);
    m_field->addWidget(scroll);
}

void AboutBox::buildButtons()
{
    checkButton = new QPushButton(u"Check for update"_s);
    connect(checkButton, &QPushButton::clicked, this, [this] { m_updater.check(true); });  // always checks
    answer = new QLabel;
    answer->setTextFormat(Qt::PlainText);
    answer->setWordWrap(true);
    closeButton = new QPushButton(u"Close"_s);
    connect(closeButton, &QPushButton::clicked, this, &AboutBox::accept);
    checkButton->setAutoDefault(false);
    closeButton->setDefault(true);
    m_buttons = new QHBoxLayout;
    m_buttons->addWidget(checkButton);
    m_buttons->addWidget(answer);
    m_buttons->addStretch(1);
    m_buttons->addWidget(closeButton);
}

void AboutBox::restyle()
{
    dialog_look::apply(this);
    setColours();
    setFonts();
    setSizes();
}

void AboutBox::setColours()
{
    static const QString sheet = uR"(
QPushButton { color: $text; border: 1px solid $outline; border-radius: $3px;
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 $button_top, stop:1 $button_bottom); }
QPushButton:pressed {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 $button_bottom, stop:1 $button_top); }
QPushButton:disabled { color: $handle; }
QPlainTextEdit { background: $field; color: $text; border: 1px solid $border;
    selection-background-color: $selection; selection-color: $selected; }
QScrollBar:vertical { background: $field; border: 1px solid $border; width: $18px; margin: $18px 0 $18px 0; }
QScrollBar::handle:vertical { background: $handle; min-height: $24px; margin: $3px; }
QScrollBar::sub-line:vertical { subcontrol-origin: margin; subcontrol-position: top; height: $18px;
    background: $field; border: 1px solid $border; }
QScrollBar::add-line:vertical { subcontrol-origin: margin; subcontrol-position: bottom; height: $18px;
    background: $field; border: 1px solid $border; }
QScrollBar::up-arrow:vertical { image: url("$up_arrow"); width: $10px; height: $10px; }
QScrollBar::down-arrow:vertical { image: url("$down_arrow"); width: $10px; height: $10px; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }
)"_s;
    theme::Colours fields = boxColours();
    const auto colour = [&fields](const QString &name) { return QColor(fields.value(name)); };
    fields[u"up_arrow"_s] = arrowFile(true, fields.value(u"text"_s));
    fields[u"down_arrow"_s] = arrowFile(false, fields.value(u"text"_s));
    setStyleSheet(theme::fillStyleSheet(sheet, fields));
    // After the style sheet: setting a style sheet again brings back the palette and font of its first polish.
    QPalette palette = this->palette();
    palette.setColor(QPalette::Window, colour(u"window"_s));
    palette.setColor(QPalette::WindowText, colour(u"text"_s));
    palette.setColor(QPalette::Base, colour(u"field"_s));
    palette.setColor(QPalette::Text, colour(u"text"_s));
    palette.setColor(QPalette::ButtonText, colour(u"text"_s));
    palette.setColor(QPalette::Highlight, colour(u"selection"_s));
    palette.setColor(QPalette::HighlightedText, colour(u"selected"_s));
    palette.setColor(QPalette::Link, colour(u"link"_s));
    dialog_look::setColours(this, palette);
    const QString address = QLatin1StringView(app::repositoryPage);
    page->setText(u"<a href=\"%1\" style=\"color: %2;\">%1</a>"_s.arg(address, fields.value(u"link"_s)));
}

void AboutBox::setFonts()
{
    QFont font = QApplication::font();
    font.setPointSizeF(fontSize * theme::scale());
    setFont(font);
    const QList<QWidget *> parts = findChildren<QWidget *>();
    for (QWidget *part : parts)  // each part: a polished part keeps its old font
        part->setFont(font);
    font.setBold(true);
    font.setPointSizeF(fontSize * 1.4 * theme::scale());
    name->setFont(font);
}

void AboutBox::setSizes()
{
    licence->document()->setDocumentMargin(px(12) - 1);  // with the frame's own pixel: 12 inside the border
    checkButton->setFixedSize(px(150), px(36));
    closeButton->setFixedSize(px(100), px(36));
    answer->setFixedWidth(px(360));
    m_buttons->setSpacing(px(16));
    licence->setMinimumSize(px(629), px(302));
    scroll->setFixedWidth(px(18));
    m_field->setSpacing(px(6));
    m_top->setSpacing(px(18));     // between the icon and its lines
    m_layout->setSpacing(px(18));  // between the icon's row and the licence; the buttons keep 24 above
    dialog_look::setSpacing(m_layout, m_room);
    m_layout->setContentsMargins(px(18), px(18), px(18), px(18));
    setMinimumSize(px(boxWidth), px(boxHeight));
    // The icon is 80 pixels at the interface size, or as tall as the three lines when they need more.
    const int lines = name->sizeHint().height() + copyright->sizeHint().height() + page->sizeHint().height();
    const int side = std::max(px(80), lines);
    m_words->setFixedHeight(side);
    icon->setFixedSize(side, side);
    const QIcon appIcon = icons::fromFile(icons::applicationIconFile());
    icon->setPixmap(appIcon.pixmap(side, side));
    setWindowIcon(appIcon);
}

void AboutBox::showAnswer()
{
    using State = Updater::State;
    const State state = m_updater.state();
    checkButton->setEnabled(state != State::Checking);
    // A found update is offered in its own window; the box shows the other answers itself.
    const bool own = state == State::Checking || state == State::Current || state == State::Unreachable
                     || state == State::NotInstalled;
    answer->setText(own ? m_updater.message() : QString());
}

void AboutBox::done(int result)
{
    m_config.store(u"about"_s, QString::fromLatin1(saveGeometry().toBase64()));
    QDialog::done(result);
}
