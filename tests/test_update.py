"""The About box and the update: F1 and the tray open the About box; the newest fitting release is offered; a
download is kept only when GitHub's fingerprint matches; nothing is ever written outside a temporary folder.

Run from the project folder:  python3 -u tests/test_update.py
"""
import hashlib
import json
import os
import sys
import tempfile
import time
from pathlib import Path

os.environ["QT_QPA_PLATFORM"] = "offscreen"
os.environ["XDG_CONFIG_HOME"] = tempfile.mkdtemp()
os.environ["APPDATA"] = os.environ["XDG_CONFIG_HOME"]  # Windows keeps the settings here; never the real ones
sys.path.insert(0, ".")
from PySide6.QtCore import QEventLoop, QStandardPaths, Qt, QTimer, QUrl  # noqa: E402
from PySide6.QtTest import QTest  # noqa: E402
from PySide6.QtWidgets import QApplication  # noqa: E402

import denon_remote as o  # noqa: E402

# --- Version ------------------------------------------------------------
__version__ = "test_update.py 1.0.48"

# --- Version history ----------------------------------------------------
# v1.0.48: Every part of the dialogs takes our theme's colours, also when Qt's follow the other theme
# v1.0.44: The licence keeps the indents of the original text
# v1.0.43: Noto Sans is the app's font
# v1.0.42: The About box's specs (APPLICATION-REQUIREMENTS 6.1)
# v1.0.41: Only the text of LICENSE; 16 pixels around the icon's row
# v1.0.40: The receiver address dialog: its own window in chrono's look, readable
# v1.0.39: 12 pixels between the icon and the licence
# v1.0.38: The lines beside the About box icon are as tall as the icon
# v1.0.37: Restart ends the app with exit(), which no window can refuse
# v1.0.36: The About box in chrono's look: Fusion and chrono's colours
# v1.0.35: The package names use hyphens
# v1.0.34: Initial: the About box (F1, the tray), the choice of the release, the download and its fingerprint

app = QApplication([])
fails = []
DOWNLOADS = tempfile.mkdtemp()


class Paths:
    """QStandardPaths with the Downloads folder in a temporary folder: a test never writes in the real one."""
    StandardLocation = QStandardPaths.StandardLocation

    @staticmethod
    def writableLocation(location):
        return DOWNLOADS if location == QStandardPaths.StandardLocation.DownloadLocation \
            else QStandardPaths.writableLocation(location)


o.QStandardPaths = Paths


def spin(ms=50):
    loop = QEventLoop()
    QTimer.singleShot(ms, loop.quit)
    loop.exec()


def until(condition, ms=3000):
    end = time.time() + ms / 1000
    while time.time() < end:
        if condition():
            return True
        spin(20)
    return False


def check(name, ok):
    print(("ok   " if ok else "FAIL ") + name)
    if not ok:
        fails.append(name)


def asset(name, digest="sha256:" + "a" * 64, size=10):
    return {"name": name, "browser_download_url": f"https://github.com/x/{name}", "size": size, "digest": digest}


def release(tag, *names, draft=False, prerelease=False):
    return {"tag_name": tag, "draft": draft, "prerelease": prerelease,
            "html_url": f"{o.REPOSITORY_PAGE}/releases/tag/{tag}", "assets": [asset(n) for n in names]}


# --- the choice of the release ------------------------------------------------------
RELEASES = [release("1.0.40", "denon-remote-1.0.40-amd64.deb", draft=True),
            release("1.0.39", "denon-remote-1.0.39-amd64.deb", prerelease=True),
            release("1.0.38", "denon-remote-1.0.38-x86_64.rpm"),
            release("1.0.37", "denon-remote-1.0.37-amd64.deb", "denon-remote-1.0.37-x64-setup.exe"),
            release("1.0.9", "denon-remote-1.0.9-amd64.deb"),
            release("not-a-version", "denon-remote-9.9.9-amd64.deb")]
running = (1, 0, 34)
offer = o.newest_update(RELEASES, "deb", running)
check("newest release with the .deb; drafts and pre-releases left out",
      offer and offer["version"] == (1, 0, 37) and offer["name"] == "denon-remote-1.0.37-amd64.deb"
      and offer["page"].endswith("/releases/tag/1.0.37") and offer["sha256"] == "a" * 64)
check("the .rpm install gets the .rpm", o.newest_update(RELEASES, "rpm", running)["version"] == (1, 0, 38))
check("the Windows setup gets the setup", o.newest_update(RELEASES, "setup", running)["name"].endswith("-x64-setup.exe"))
check("compared number by number: 1.0.9 is below 1.0.34", o.newest_update(RELEASES[4:], "deb", running) is None)
check("a skipped version is left out", o.newest_update(RELEASES, "deb", running, (1, 0, 37)) is None)
check("and every version below it", o.newest_update(RELEASES, "rpm", running, (1, 0, 39)) is None)
check("no install kind, no update", o.newest_update(RELEASES, "", running) is None)
check("a file without GitHub's fingerprint is never offered",
      o.newest_update([{"tag_name": "2.0.0", "assets": [asset("denon-remote-2.0.0-amd64.deb", digest="")]}],
                      "deb", running) is None)
check("a file name with a folder in it is never offered",
      o.newest_update([{"tag_name": "2.0.0", "assets": [asset("../denon-remote-2.0.0-amd64.deb")]}], "deb", running)
      is None)
check("versions read as x.y.z only", [o.version_numbers(v) for v in ("1.0.34", "v1.0.34", "1.0", None)]
      == [(1, 0, 34), None, None, None])
check("run from the source: not installed by an installer", o.install_kind() == "")

# --- the updater's answers ------------------------------------------------------------
config, saved = {}, []
updater = o.Updater(config, lambda: saved.append(dict(config)), kind="")
updater.check(True)
check("a copy not installed from a package says so", updater.state == "not_installed"
      and "not installed from a package" in updater.message)

updater = o.Updater(config, lambda: saved.append(dict(config)), kind="deb")
offers = []
updater.offered.connect(offers.append)
updater.answer([release("99.0.0", "denon-remote-99.0.0-amd64.deb")], True)
check("an update found by hand is offered", updater.state == "available" and offers == [True]
      and updater.message == f"Denon Remote 99.0.0 is available. You have version {o.project_version()}."
      and isinstance(config.get("update_checked"), float) and saved)
updater.skip()
check("Skip this update remembers the version", config.get("update_skipped") == "99.0.0" and updater.state == "idle")
updater.answer([release("99.0.0", "denon-remote-99.0.0-amd64.deb")], False)
check("the automatic check leaves the skipped version out", updater.state == "idle" and updater.offer is None)
updater.answer([release("99.0.0", "denon-remote-99.0.0-amd64.deb")], True)
check("by hand it is offered all the same", updater.state == "available")
updater.put_aside()
updater.answer([], True)
check("up to date", updater.state == "current" and updater.message.startswith("You have the newest version"))
config["update_checked"] = time.time()
check("the automatic check waits a day", not updater._due())
config["update_checked"] = time.time() - o.CHECK_EVERY_S - 1
check("after a day it is due", updater._due())

# --- the download and GitHub's fingerprint ---------------------------------------------
source = Path(tempfile.mkdtemp()) / "denon-remote-99.0.0-amd64.deb"
source.write_bytes(b"package" * 1000)
right = hashlib.sha256(source.read_bytes()).hexdigest()


def offer_file(sha256):
    updater.offer = {"version": (99, 0, 0), "page": "", "name": source.name, "url": QUrl.fromLocalFile(str(source))
                     .toString(), "size": source.stat().st_size, "sha256": sha256}
    updater._set("available", updater._available_text())


offer_file("b" * 64)
updater.download()
until(lambda: updater.state != "downloading")
check("a file that does not match the fingerprint is thrown away",
      updater.state == "available" and "does not match GitHub's fingerprint" in updater.problem
      and os.listdir(DOWNLOADS) == [])
offer_file(right)
updater.download()
until(lambda: updater.state != "downloading")
kept = Path(DOWNLOADS) / source.name
check("a matching file is kept in the Downloads folder", updater.state == "downloaded" and kept.exists()
      and os.listdir(DOWNLOADS) == [source.name] and updater.progress == 1.0)
kept.write_bytes(b"changed")
updater.install()
check("a file changed after the check is never installed", updater.state == "available"
      and "has changed since it was checked" in updater.problem)
kept.unlink()

window = o.UpdateWindow(updater)
offer_file(right)
window.show_state()
check("the offer: Download, Skip this update and Cancel", window.download_button.isVisibleTo(window)
      and window.skip_button.isVisibleTo(window) and window.close_button.text() == "Cancel"
      and not window.install_button.isVisibleTo(window) and window.windowTitle() == "Update available")
updater._set("installed", "done")
window.show_state()
check("after the install: Restart (Linux; on Windows the setup restarts it) and Close",
      window.restart_button.isVisibleTo(window) != o.WINDOWS
      and window.close_button.text() == "Close" and window.windowTitle() == "Denon Remote was updated")
updater._set("idle")

# --- the About box --------------------------------------------------------------------
a = o.App("127.0.0.1", 1, True)
win = a.window
win.activateWindow()
until(lambda: win.isActiveWindow(), 1000)
QTest.keyClick(win, Qt.Key.Key_F1)
about = a.about
check("F1 opens the About box", about is not None and about.isVisible() and about.windowTitle() == "About Denon Remote")
texts = [label.text() for label in about.findChildren(o.QLabel)]
check("the name and version, the copyright and the link",
      f"Denon Remote {o.project_version()}" in texts and "Copyright © 2026 Rob Vandenberg" in texts
      and any(o.REPOSITORY_PAGE in text for text in texts) and not about.icon.pixmap().isNull())
licence = about.licence.toPlainText()
check("only the text of LICENSE, read only", about.licence.isReadOnly()
      and licence == Path("LICENSE").read_text(encoding="utf-8")
      and [line.strip() for line in licence.splitlines()[:2]]
      == ["GNU AFFERO GENERAL PUBLIC LICENSE", "Version 3, 19 November 2007"])
check("LICENSE has no line breaks inside a paragraph", "\nsoftware and other kinds of works" not in licence)
win.activateWindow()
until(lambda: win.isActiveWindow(), 1000)
QTest.keyClick(win, Qt.Key.Key_F1)
check("a second F1 brings the same box forward", a.about is about and len(
      [w for w in QApplication.topLevelWidgets() if isinstance(w, o.AboutBox)]) == 1)
check("the tray menu has About…", "About…" in [action.text() for action in a.tray.menu.actions()])
about.check_button.click()
check("Check for update answers in the box", "not installed from a package" in about.answer.text())
QTest.keyClick(about, Qt.Key.Key_Escape)
check("Esc closes it and its place is saved", not about.isVisible() and isinstance(a.config.get("about"), str)
      and json.loads(o.CONFIG_PATH.read_text()).get("about") == a.config["about"])
before = o._dark
win.theme_button.click()
check("the About box follows the theme, in its own colours", o._dark != before
      and about.palette().color(o.QPalette.ColorRole.Window).name()
      == (o.ABOUT_DARK if o._dark else o.ABOUT_LIGHT)["window"].lower())
check("its own Fusion style, the name bold", about.findChild(o.QStyle, "fusion") is not None
      and about.name.font().bold())

# --- the three lines beside the icon are exactly as tall as the icon ------------------------------
def lines_fit_icon(box):
    box.show()
    spin(50)
    def in_box(widget):  # its place in the window, wherever it sits inside
        return widget.geometry().translated(widget.parentWidget().mapTo(box, o.QPoint(0, 0)))
    icon, name, page = in_box(box.icon), in_box(box.name), in_box(box.page)
    fits = name.top() == icon.top() and page.bottom() == icon.bottom()
    if not fits:
        print(f"     icon {icon.top()}-{icon.bottom()}, name top {name.top()}, link bottom {page.bottom()}, "
              f"window {box.width()}x{box.height()}")
    return fits


def gaps(box):
    """The room between the icon and its lines, and between the icon's row and the licence, in the window."""
    def in_box(widget):
        return widget.geometry().translated(widget.parentWidget().mapTo(box, o.QPoint(0, 0)))
    icon, words, licence = in_box(box.icon), in_box(box.words), in_box(box.licence)
    found = words.left() - icon.right() - 1, licence.top() - icon.bottom() - 1
    if found != (o.px(18), o.px(18)):
        print(f"     gaps {found}, window {box.width()}x{box.height()}")
    return found


check("the three lines are exactly as tall as the icon at 100%", lines_fit_icon(about))
check("18 pixels right of the icon and below its row, at 100%", gaps(about) == (18, 18))
check("the specs at 100%: margin 18, icon 80, field 629 x 302, scroll bar outside, buttons, window 689 x 496",
      about.icon.geometry().topLeft() == o.QPoint(18, 18) and about.icon.width() == 80
      and about.licence.size() == o.QSize(629, 302) and about.scroll.isVisibleTo(about) and about.scroll.width() == 18
      and about.scroll.x() - about.licence.geometry().right() - 1 == 6
      and about.check_button.size() == o.QSize(150, 36) and about.close_button.size() == o.QSize(100, 36)
      and about.answer.width() == 360 and about.minimumSize() == o.QSize(689, 496)
      and about.close_button.isDefault() and not about.check_button.isDefault()
      and about.name.font().pointSizeF() == 11 * 1.4 and about.copyright.font().pointSizeF() == 11)
o.set_size(200)
about.restyle()
check("and at 200%: the lines fit the icon", lines_fit_icon(about))
about.resize(o.px(o.ABOUT_SIZE[0]), o.px(o.ABOUT_SIZE[1]))  # the size a box opened at 200% has
check("36 pixels at 200%", gaps(about) == (36, 36))
o.set_size(100)
about.restyle()
second = o.AboutBox(a.updater, {}, lambda: None)
del second
spin(50)
third = o.AboutBox(a.updater, {}, lambda: None)
check("a new About box after another was deleted works (each owns its style)", lines_fit_icon(third))
third.close()

# --- the receiver address dialog: readable, in the About box's look, both themes ---------------------------
def address_seen():
    """Opens the address dialog as the tray does, notes what it shows, and cancels it."""
    seen = {}

    def look():
        dialog = QApplication.activeModalWidget()
        if isinstance(dialog, o.QInputDialog):
            label = dialog.findChild(o.QLabel)
            seen.update(own=dialog.parent() is None, fusion=dialog.style().name().lower() == "fusion",
                        window=dialog.palette().color(o.QPalette.ColorRole.Window).name(),
                        text=label.palette().color(label.foregroundRole()).name(),
                        question=label.text(), value=dialog.textValue(), icon=not dialog.windowIcon().isNull())
            dialog.reject()
    QTimer.singleShot(200, look)
    a.ask_address()
    return seen


win.show()
for _ in range(2):
    seen = address_seen()
    colours = o.CHRONO_DARK if o._dark else o.CHRONO_LIGHT
    check(f"the address dialog ({'dark' if o._dark else 'light'}): its own window, Fusion, chrono's colours, "
          "the question readable, the app's icon", seen.get("own") and seen.get("fusion") and seen.get("window") == colours["Window"]
          and seen.get("text") == colours["WindowText"] and seen.get("text") != seen.get("window")
          and seen.get("question") == "Receiver IP address or hostname:" and seen.get("value") == "127.0.0.1"
          and seen.get("icon"))
    win.theme_button.click()
check("Cancel keeps the receiver's address", a.receiver.host == "127.0.0.1")

# --- Noto Sans, from the program's fonts folder, is the font of the whole app ---------------------------------
o.use_noto_sans(app)
check("Noto Sans is the app's font, regular and bold", app.font().family() == "Noto Sans"
      and all((o.FONTS / name).is_file() for name in ("NotoSans-Regular.ttf", "NotoSans-Bold.ttf", "OFL.txt")))
box = o.AboutBox(a.updater, {}, lambda: None)
check("the About box writes in Noto Sans, 11 pt", box.copyright.font().family() == "Noto Sans"
      and box.copyright.font().pointSizeF() == 11)
box.close()

# --- Every part of the dialogs takes our theme's colours, never Qt's (which follow the desktop) -------------------
from PySide6.QtGui import QPalette  # noqa: E402
from PySide6.QtWidgets import QWidget  # noqa: E402

TEXT_ROLES = (QPalette.ColorRole.WindowText, QPalette.ColorRole.Text, QPalette.ColorRole.ButtonText)


def wrong_colours(window, text, background, every_background=True):
    """The parts of a window whose text or background is not ours, by class name. The About box's style sheet gives
    some parts their own background (the licence field, the buttons' gradient): there only the box's is checked."""
    return sorted({type(w).__name__ for w in (window, *window.findChildren(QWidget))
                   if any(w.palette().color(role).name().lower() != text.lower() for role in TEXT_ROLES)
                   or (every_background or w is window)
                   and w.palette().color(QPalette.ColorRole.Window).name().lower() != background.lower()})


real_palette, real_dark = app.palette(), o._dark
for dark in (True, False):
    app.setPalette(o.chrono_palette(not dark))  # Qt in the other theme, as on a desktop of the other theme
    o.set_theme(dark)
    theme = "dark" if dark else "light"
    about, chrono = (o.ABOUT_DARK, o.CHRONO_DARK) if dark else (o.ABOUT_LIGHT, o.CHRONO_LIGHT)
    box = o.AboutBox(a.updater, {}, lambda: None)
    box.answer.setText("You have the newest version.")
    box.show()
    spin(50)
    wrong = wrong_colours(box, about["text"], about["window"], every_background=False)
    image = box.grab().toImage()
    corner = box.answer.mapTo(box, box.answer.rect().topLeft())
    drawn = {image.pixelColor(x, y).name().lower() for x in range(corner.x(), corner.x() + box.answer.width())
             for y in range(corner.y(), corner.y() + box.answer.height())}
    check(f"{theme}: every part of the About box in our colours ({wrong})", not wrong)
    check(f"{theme}: the About box's answer is drawn in our text colour", about["text"].lower() in drawn)
    box.close()
    window = o.UpdateWindow(a.updater)
    wrong = wrong_colours(window, chrono["WindowText"], chrono["Window"])
    check(f"{theme}: every part of the update window in our colours ({wrong})", not wrong)
    window.deleteLater()
    dialog = a.address_dialog()
    dialog.show()
    spin(50)
    wrong = wrong_colours(dialog, chrono["WindowText"], chrono["Window"])
    check(f"{theme}: every part of the address dialog in our colours ({wrong})", not wrong)
    check(f"{theme}: no desktop icons on the address dialog's buttons",
          all(button.icon().isNull() for button in dialog.findChildren(o.QPushButton)))
    dialog.reject()
    dialog.deleteLater()
app.setPalette(real_palette)
o.set_theme(real_dark)

# --- Restart and Quit end the app, also with the remote window and a dialog open --------------------
ended = []
real_exit, real_quit = QApplication.exit, QApplication.quit
QApplication.exit = staticmethod(lambda code=0: ended.append(("exit", code)))
QApplication.quit = staticmethod(lambda: ended.append(("quit",)))
win.show()
updater = a.updater
updater.offer = {"version": (99, 0, 0), "page": "", "name": "x", "url": "", "size": 1, "sha256": ""}
updater._set("installed", "updated")
a.update_window = o.UpdateWindow(updater)
a.update_window.show()
updater.quit_requested.connect(lambda: None)
updater.restart_after_quit = False
a.updater.quit_requested.emit()
until(lambda: ended, 2000)
QApplication.exit, QApplication.quit = real_exit, real_quit
check("Restart ends the app without asking the windows (exit, never quit)", ended == [("exit", 0)])

print("FAILED" if fails else "ALL PASSED", fails)
os._exit(1 if fails else 0)
