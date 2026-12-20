"""Drives the real DenonRemote UI headless against the simulated Denon receiver.

Run from the project folder:  python3 -u tests/test_app.py
"""
import os
import sys
import tempfile
import time

os.environ["QT_QPA_PLATFORM"] = "offscreen"
os.environ["XDG_CONFIG_HOME"] = tempfile.mkdtemp()
os.environ["APPDATA"] = os.environ["XDG_CONFIG_HOME"]  # Windows keeps the settings here; never the real ones
sys.path.insert(0, ".")
sys.path.insert(0, "tests")
from PySide6.QtCore import QEventLoop, QPoint, QPointF, Qt, QTimer  # noqa: E402
from PySide6.QtGui import QWheelEvent  # noqa: E402
from PySide6.QtTest import QTest  # noqa: E402
from PySide6.QtWidgets import QApplication, QPushButton  # noqa: E402

import denon_remote as o  # noqa: E402
from fake_receiver import Fake  # noqa: E402

# --- Version ------------------------------------------------------------
__version__ = "test_app.py 1.0.47"

# --- Version history ----------------------------------------------------
# v1.0.47: A model without a photo shows the logo in the theme's dim text colour, in both themes
# v1.0.46: Tests finding the receiver photo by the model's number, and the photo in the window
# v1.0.45: The window shows art/denon-remote.svg, the application icon, in both themes (G-51)
# v0.0.33: Tests the theme button, the saved theme, following the desktop, and the icon files of both themes
# v0.0.32: Tests that the window and tray icons follow the dark or light theme
# v0.0.31: A second start brings the running copy's window forward
# v0.0.30: Runs on Windows too: the KWin rule and the autostart file on Linux only, the Run key on Windows;
#          Qt gets -nograb
# v0.0.29: After a size change no part of the window is hidden
# v0.0.28: Tests the interface size: the slider, applying on release, Left and Right, remembered
# v0.0.27: The names are denon-remote; tests taking over the settings, autostart entry and KWin rule of denonremote
# v0.0.26: The mode name checks read the app's mode name (the line above the list is gone)
# v0.0.25: The active mode is white with a dot
# v0.0.24: The sound modes are checked in the window's list instead of the drop-down
# v0.0.20: Tests "Start at login"
# v0.0.19: Tests that the app creates its KWin rule
# v0.0.18: PySide6; spin() waits in an event loop, which lets the fake receiver's thread run
# v0.0.17: Imports denon_remote

o.RECONNECT_MS = 200
app = QApplication([])
fails = []


def spin(ms=300):
    # Not QTest.qWait: under PySide6 it keeps Python's lock for the whole wait, which freezes the fake receiver.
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


# --- protocol helpers ---------------------------------------------------------
p = o.LineParser()
check("split lines across reads", p.feed(b"PWON\rMV5") == ["PWON"] and p.feed(b"05\r") == ["MV505"])
check("volume parse", o.parse_volume("50") == 100 and o.parse_volume("505") == 101 and o.parse_volume("x") is None)
check("volume command", o.volume_command(100) == "50" and o.volume_command(101) == "505" and o.volume_command(9) == "045")
check("device info", o.parse_device_info("<a><ModelName>AVC-X3900H</ModelName><MacAddress>00AA</MacAddress></a>")
      == {"model": "AVC-X3900H", "mac": "00AA"})
photos = o.Path(tempfile.mkdtemp())
for name in ("AVC-A10H", "AVC-A1H", "AVC-X3900H", "DRA-900H"):
    (photos / f"{name}.png").touch()
found = {name: (o.model_picture(name, photos) or o.Path("-")).stem
         for name in ("AVC-X3900H", "avc_x3900h", "AVR-X3900H", "X3900", "AVC-A1H", "AVC-A10H", "DRA-900", "AVC-X6800H", "")}
check(f"photo by model number ({found})", found == {"AVC-X3900H": "AVC-X3900H", "avc_x3900h": "AVC-X3900H",
      "AVR-X3900H": "AVC-X3900H", "X3900": "AVC-X3900H", "AVC-A1H": "AVC-A1H", "AVC-A10H": "AVC-A10H",
      "DRA-900": "DRA-900H", "AVC-X6800H": "-", "": "-"})
(photos / "AVR-X3900H.png").touch()
check("the prefix decides between photos of one number", o.model_picture("AVR-X3900H", photos).stem == "AVR-X3900H"
      and o.model_picture("AVC-X3900H", photos).stem == "AVC-X3900H")
o.shutil.rmtree(photos)

f = Fake()
o.INFO_PORT = f.http_port
a = o.App("127.0.0.1", f.port, True)
w, s = a.window, a.state

# --- startup ------------------------------------------------------------------
check("model from Deviceinfo.xml", until(lambda: s.info.model == "AVC-X3900H"))
check("reads state", until(lambda: s.volume.get(1) == 100 and s.source.get(1) == "SAT/CBL" and s.power.get(1)))
check("startup sends only queries", all(m.endswith("?") for m in f.commands))
gaps = [round(b - a_, 3) for (a_, _), (b, _) in zip(f.received, f.received[1:])]
check(f"commands are paced (smallest gap {min(gaps)}s)", min(gaps) >= 0.045)
check("inputs in use, with receiver's names", until(lambda: [x.name for x in s.info.selectors][:4]
                                                    == ["Blu-ray", "TV Audio", "SHIELD", "Media Player"]))
check("deleted input left out", "DVD" not in [x.id for x in s.info.selectors])
check("NET named HEOS Music", until(lambda: any(x.id == "NET" and x.name == "HEOS Music" for x in s.info.selectors)))
check("zone 2 found", [z.name for z in s.info.zones] == ["Main", "Zone 2"])
check("volume limit from receiver", w.slider.maximum() == 80 and w.slider.value() == 50)
check("volume label", w.volume_label.text() == "50")
check("top bar shows renamed input", w.source_label.text() == "SHIELD")
check("favorite tile uses receiver name", w.tiles["SAT/CBL"].text().strip() == "SHIELD")
check("mode label from receiver", until(lambda: w.active_mode() == "Dolby Atmos/DSurr"))
check("tooltip", "SHIELD" in a.tray.icon.toolTip() and "AVC-X3900H" in a.tray.icon.toolTip())
photo = w.model_photo.pixmap()
check("the window shows the receiver's photo", (o.MODELS / "AVC-X3900H.png").is_file() and not photo.isNull()
      and photo.height() / photo.devicePixelRatio() == w.model_photo.height())


def colours(pixmap):
    """The colours of the fully opaque pixels of a pixmap's middle row."""
    image = pixmap.toImage()
    return {image.pixelColor(x, image.height() // 2).name() for x in range(image.width())
            if image.pixelColor(x, image.height() // 2).alpha() == 255}


s.info.model = "AVC-X9999H"
w.rebuild()
logo = w.model_photo.pixmap()
check("a model without a photo shows the logo, as wide as its place", o.LOGO.is_file() and not logo.isNull()
      and logo.width() / logo.devicePixelRatio() == w.model_photo.width())
check(f"the logo is in the theme's dim text colour ({colours(logo)})", colours(logo) == {o.C["text_dim"]})
other = "#9aa1a7" if o.C["text_dim"] == "#6b7177" else "#6b7177"  # the other theme's dim text colour
check("the logo in the other theme's colour", colours(o.logo_pixmap(o.QSize(221, 67), other, 1)) == {other})
s.info.model = "AVC-X3900H"
w.rebuild()
check("mac remembered", until(lambda: o.load_config().get("mac") == "000678E95350"))
# --- inputs -------------------------------------------------------------------
w.tiles["BD"].click()
check("input change", until(lambda: f.state["SI"] == "BD" and s.source.get(1) == "BD"))
check("top bar follows", w.source_label.text() == "Blu-ray")
f.received.clear()
w.tiles["GAME1"].click()
check("GAME1 falls back to GAME", until(lambda: f.state["SI"] == "GAME", 4000)
      and f.commands.index("SIGAME1") < f.commands.index("SIGAME"))
w.show_page(1)
tiles = {b.text().strip(): b for b in w.input_group.buttons()}
check("Game highlighted although receiver says GAME", until(lambda: tiles["Game"].isChecked()))
check("all inputs on second page", list(tiles) == ["Blu-ray", "TV Audio", "SHIELD", "Media Player", "Game",
                                                     "AUX1", "CD", "AUX2", "Phono", "Tuner", "HEOS Music"])
w.grab().save(os.environ.get("PAGE_PNG", "/dev/null.png"))
w.show_page(0)
w.nav_shortcuts["SAT/CBL"].click()
check("top bar shortcut", until(lambda: f.state["SI"] == "SAT/CBL"))

# --- volume -------------------------------------------------------------------
w.open_volume()
f.received.clear()
for v in range(50, 60):
    w.slider.setValue(v)
    spin(20)
check("drag ends on final value", until(lambda: f.state["MV"] == "59"))
n = sum(m.startswith("MV") for m in f.commands)
check(f"drag throttled ({n} sends for 9 moves)", 1 <= n <= 6)
spin(o.VOLUME_HOLD_MS + 100)
f.push("MV505")
check("half step shown", until(lambda: w.volume_label.text() == "50.5"))


def notch(delta):
    w.slider.wheelEvent(QWheelEvent(QPointF(5, 5), QPointF(5, 5), QPoint(0, 0), QPoint(0, delta),
                                    Qt.MouseButton.NoButton, Qt.KeyboardModifier.NoModifier,
                                    Qt.ScrollPhase.NoScrollPhase, False))


notch(120)
check("wheel notch +1 whole step", until(lambda: f.state["MV"] == "51"))
spin(o.VOLUME_HOLD_MS + 100)
QTest.mouseClick(w.slider, Qt.MouseButton.LeftButton, pos=QPoint(w.slider.width() // 2, w.slider.height() // 2))
check("track click jumps", abs(w.slider.value() - 40) <= 2 and until(lambda: f.state["MV"] in ("38", "39", "40", "41", "42")))
spin(o.VOLUME_HOLD_MS + 100)
f.push("MV50")
until(lambda: w.slider.value() == 50)
w.mute_button.click()
check("mute", until(lambda: f.state["MU"] == "ON" and s.muted.get(1)))
check("tray shows muted", "muted" in a.tray.icon.toolTip())
a.tray._on_activated(o.QSystemTrayIcon.ActivationReason.MiddleClick)
check("middle click unmutes", until(lambda: f.state["MU"] == "OFF"))
QTest.keyClick(w, Qt.Key.Key_Escape)
check("esc closes flyout", not w.flyout.isVisible())

# --- relative (dB) volume display ---------------------------------------------
f.push("SSVCTZMADIS REL")
check("dB display when receiver uses it", until(lambda: s.format_volume(100) == "-30.0 dB"))
f.push("SSVCTZMADIS ABS")
until(lambda: not s.relative)

# --- sound modes, quick select, menu keys -------------------------------------
f.received.clear()
mode_buttons = {b.text(): b for b in w.main_only.findChildren(QPushButton) if b.text() in ("Movie", "Music", "Game", "Pure")}
mode_buttons["Music"].click()
check("Music mode", until(lambda: "MSMUSIC" in f.commands))
check("mode label updates", until(lambda: w.active_mode() == "Stereo"))
mode_buttons["Pure"].click()
check("Pure sends Pure Direct", until(lambda: "MSPURE DIRECT" in f.commands))
check("mode name without receiver description", until(lambda: s.mode_name() == "Pure Direct"))
mode_buttons["Game"].click()
check("mode label from OPSMLALL", until(lambda: s.mode_name() == "Game Surround"))
w.mode_tiles[6].click()
check("Multi Ch Stereo tile", until(lambda: "MSMCH STEREO" in f.commands))
w.quick_buttons[1].click()
check("quick select 2", until(lambda: f.state["QUICK"] == "2" and w.quick_buttons[1].isChecked()))
check("only one quick select lit", not w.quick_buttons[0].isChecked())
f.received.clear()
for b in w.main_only.findChildren(o.QToolButton):
    if b.objectName() == "pad":
        b.click()
for b in w.main_page.findChildren(QPushButton):
    if b.text() in ("Option", "Info"):
        b.click()
for b in w.main_only.findChildren(o.QToolButton):
    if b.toolTip() == "Back":
        b.click()
spin(600)
check("menu keys", {"MNCUP", "MNCDN", "MNCLT", "MNCRT", "MNENT", "MNOPT", "MNINF", "MNRTN"} <= set(f.commands))
[b for b in w.main_only.findChildren(o.QToolButton) if b.toolTip() == "Setup menu"][0].click()
check("setup menu opens", until(lambda: f.state["MNMEN"] == "ON" and s.menu_open))
[b for b in w.main_only.findChildren(o.QToolButton) if b.toolTip() == "Setup menu"][0].click()
check("setup menu closes", until(lambda: f.state["MNMEN"] == "OFF"))

# --- picking from the receiver's own sound mode list -----------------------------
mode_buttons["Movie"].click()
check("back to Dolby Atmos/DSurr", until(lambda: w.active_mode() == "Dolby Atmos/DSurr"))
check("receiver's mode list known", until(lambda: s.mode_options == [n for n, _ in __import__("fake_receiver").MODE_LIST]))
items = {w.mode_list.item(i).text(): w.mode_list.item(i) for i in range(w.mode_list.count())}
check("list shows the receiver's modes", list(items) == [n for n, _ in __import__("fake_receiver").MODE_LIST])
check("active mode in its colour with a dot", w.active_mode() == "Dolby Atmos/DSurr"
      and items["Dolby Atmos/DSurr"].foreground().color().name() == o.C["mode_active"]
      and not items["Dolby Atmos/DSurr"].icon().pixmap(10, 10).toImage().pixelColor(5, 5).alpha() == 0
      and items["Stereo"].icon().pixmap(10, 10).toImage().pixelColor(5, 5).alpha() == 0)
check("no drop-down left", not hasattr(w, "mode_label"))
w.mode_list.setFixedHeight(66)  # room for 3 lines: the lit line must still be in view after a change
s.mode_label = "Mono Movie"
w.refresh()
lit = w.mode_list.visualItemRect(items["Mono Movie"])
check("lit line scrolled into view", w.mode_list.viewport().rect().contains(lit))
options = s.mode_options
s.mode_options = list(reversed(options))  # a new list (another input) that holds the same mode elsewhere
w.refresh()
lit = w.mode_list.visualItemRect(w.mode_list.findItems("Mono Movie", Qt.MatchFlag.MatchExactly)[0])
check("lit line in view after a new list", w.mode_list.viewport().rect().contains(lit))
s.mode_options = options
w.refresh()
items = {w.mode_list.item(i).text(): w.mode_list.item(i) for i in range(w.mode_list.count())}
s.mode_label = "Dolby Atmos/DSurr"
w.mode_list.setFixedHeight(152)
w.mode_list.scrollToTop()
w.refresh()
f.received.clear()
spot = w.mode_list.visualItemRect(items["Dolby Audio - Dolby Digital Plus"]).center()
QTest.mouseClick(w.mode_list.viewport(), Qt.MouseButton.LeftButton, Qt.KeyboardModifier.NoModifier, spot)
check("Dolby variant reached by stepping", until(lambda: w.active_mode() == "Dolby Audio - Dolby Digital Plus" and s._mode_target is None, 8000))
check("one step left", [m for m in f.commands if m.startswith("MS")] == ["MSLEFT"])
f.received.clear()
s.select_mode_option("Mono Movie")
check("direct command for Mono Movie", until(lambda: w.active_mode() == "Mono Movie" and s._mode_target is None, 8000)
      and [m for m in f.commands if m.startswith("MS")] == ["MSMONO MOVIE"])
f.received.clear()
s.select_mode_option("Dolby Atmos/DSurr")
check("long way back by steps", until(lambda: w.active_mode() == "Dolby Atmos/DSurr" and s._mode_target is None, 12000)
      and [m for m in f.commands if m.startswith("MS")] == ["MSLEFT"] * 4)
f.ignore = {"AURO2DSURR"}
f.received.clear()
s.select_mode_option("AURO Surround")
check("falls back to steps when a direct command is refused", until(lambda: w.active_mode() == "AURO Surround" and s._mode_target is None, 15000)
      and [m for m in f.commands if m.startswith("MS")] == ["MSAURO2DSURR", "MSRIGHT", "MSRIGHT"])
f.ignore = set()
f.received.clear()
s.mode_options = options + ["Dolby Surround"]
s.select_mode_option("Dolby Surround")
check("direct command for Dolby Surround", until(lambda: "MSDOLBY DIGITAL" in f.commands)
      and [m for m in f.commands if m.startswith("MS")][0] == "MSDOLBY DIGITAL")
s._mode_target = None
s._mode_timer.stop()
s.mode_options = options
spin(o.LIST_QUERY_MS + 400)
s.select_mode_option("Nonexistent mode")
check("unknown entry ignored", s._mode_target is None)
mode_buttons["Movie"].click()
until(lambda: w.active_mode() == "Dolby Atmos/DSurr")
a.tray.mode_menu.aboutToShow.emit()
tray_modes = [x.text() for x in a.tray.mode_menu.actions() if x.text()]
check("tray menu has the list and the groups", tray_modes[:2] == ["Stereo", "Dolby Audio - Dolby Digital Plus"]
      and "Pure Direct" in tray_modes and "Auto" in tray_modes)
w.grab().save(os.environ.get("MAIN_PNG", "/dev/null.png"))

# --- zone 2 -------------------------------------------------------------------
w.set_zone(2)
names = [b.text().strip() for b in w.input_group.buttons()]
check("zone 2 offers Source", "Source" in names)
check("zone 2 label", w.zone_label.text() == "Zone 2")
check("zone 2 volume", w.slider.value() == 40)
f.received.clear()
w.slider.setValue(30)
check("zone 2 volume command", until(lambda: f.state["Z2MV"] == "30"))
spin(o.VOLUME_HOLD_MS + 100)
[b for b in w.input_group.buttons() if b.text().strip() == "CD"][0].click()
check("zone 2 input", until(lambda: f.state["Z2SI"] == "CD" and s.source.get(2) == "CD"))
w.zone_power[2].click()
check("zone 2 off", until(lambda: f.state["Z2"] == "OFF" and not s.power.get(2)))
check("main stays on", f.state["ZM"] == "ON")
check("zone 2 off disables slider", not w.slider.isEnabled())
w.zone_power[2].click()
until(lambda: s.power.get(2))
w.set_zone(1)
check("back on main", w.slider.value() == 50)

# --- tray ---------------------------------------------------------------------
[x for x in a.tray.input_menu.actions() if x.text() == "Phono"][0].trigger()
check("tray input", until(lambda: f.state["SI"] == "PHONO"))
[x for x in a.tray.quick_menu.actions() if x.text() == "Quick Select 3"][0].trigger()
check("tray quick select", until(lambda: f.state["QUICK"] == "3"))
a.tray.power_action.trigger()
check("tray power off main zone", until(lambda: f.state["ZM"] == "OFF" and not s.power.get(1)))
check("standby shown", w.source_label.text() == "Standby" and not w.tiles["BD"].isEnabled())
check("zone 2 keeps running", f.state["Z2"] == "ON")
a.tray.power_action.trigger()
until(lambda: s.power.get(1))

# --- link loss and recovery ---------------------------------------------------
f.drop()
check("notices lost link", until(lambda: not s.online) and "Not connected" in a.tray.icon.toolTip())
check("reconnects", until(lambda: s.online and f.clients))
check("state restored", until(lambda: s.volume.get(1) == 100))

# --- robustness ---------------------------------------------------------------
for junk in ("MV", "MVxx", "SSFUN", "SSSODGARBAGE", "OPSML x", "Z2", "Z2CVFL 50", "ÿÿ", "MSQUICKx"):
    s._on_message(junk)
check("survives odd messages", s.volume.get(1) == 100 and s.source.get(2) == "CD")

# --- X11 position -------------------------------------------------------------
saver = o.PositionSaver(None, a.store_position)
saver.places_itself, saver.enabled = True, False
saved = []
saver.capture(QPoint(12, 34), lambda: saved.append(1))
check("x11 and Windows store the position", saved == [1] and o.load_config().get("window") == [12, 34])

# --- KWin rule (KDE Wayland) --------------------------------------------------
if o.LINUX:
    rules_file = os.path.join(os.environ["XDG_CONFIG_HOME"], "kwinrulesrc")
    with open(rules_file, "w") as handle:
        handle.write("[General]\ncount=2\nrules=other-rule,denonremote-position\n\n[other-rule]\n"
                     "Description=Someone else's rule\n\n[denonremote-position]\nDescription=DenonRemote window position\n"
                     "position=10,20\npositionrule=4\ntypes=1\nwmclass=denonremote\nwmclassmatch=1\n")
    created = o.ensure_kwin_rule()
    again = o.ensure_kwin_rule()
    text = open(rules_file).read()
    check("kwin rule created", created and "[denon-remote-position]" in text and "wmclass=denon-remote" in text
          and "positionrule=4" in text)
    check("kwin rule keeps other rules", "rules=other-rule,denon-remote-position" in text and "count=2" in text
          and "[other-rule]" in text)
    check("kwin rule made only once", not again and text.count("[denon-remote-position]") == 1)
    check("old kwin rule removed, its position kept", "denonremote" not in text and "position=10,20" in text)

# --- Start at login -------------------------------------------------------------
login = next(x for x in a.tray.menu.actions() if x.text() == "Start at login")
if not o.WINDOWS:
    check("start at login off by default", not login.isChecked() and not o.AUTOSTART_PATH.exists())
    login.trigger()
    check("start at login on", login.isChecked() and "Exec=" in o.AUTOSTART_PATH.read_text())
    login.trigger()
    check("start at login off again", not login.isChecked() and not o.AUTOSTART_PATH.exists())
    old_auto = o.OLD_AUTOSTART_PATHS[0]
    old_auto.parent.mkdir(parents=True, exist_ok=True)
    old_auto.write_text("[Desktop Entry]\n")
    a.tray._show_autostart()
    check("old autostart entry counts as on", login.isChecked())
    login.trigger()
    check("unticking removes the old entry too", not login.isChecked() and not old_auto.exists())
    old_auto.write_text("[Desktop Entry]\n")
    o.move_old_autostart()
    check("old autostart entry renamed", o.AUTOSTART_PATH.exists() and not old_auto.exists())
    o.set_autostart(False)
    os.chmod(o.AUTOSTART_PATH.parent, 0o500)  # a folder the app cannot write to
    login.trigger()
    os.chmod(o.AUTOSTART_PATH.parent, 0o700)
    check("failed write leaves the tick off", not login.isChecked() and not o.AUTOSTART_PATH.exists())
else:
    import winreg
    o.RUN_KEY = r"Software\denon-remote-test\Run"  # never the real Run key
    a.tray._show_autostart()
    check("start at login off by default", not login.isChecked() and not o.autostart_enabled())
    login.trigger()
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, o.RUN_KEY) as key:
        command = winreg.QueryValueEx(key, o.RUN_NAME)[0]
    check("start at login on", login.isChecked() and command == o.start_command())
    login.trigger()
    check("start at login off again", not login.isChecked() and not o.autostart_enabled())
    winreg.DeleteKey(winreg.HKEY_CURRENT_USER, o.RUN_KEY)
    winreg.DeleteKey(winreg.HKEY_CURRENT_USER, r"Software\denon-remote-test")

# --- Settings of the old name ---------------------------------------------------
saved_config = o.CONFIG_PATH.read_bytes()
o.CONFIG_PATH.unlink()
o.OLD_CONFIG_PATHS[0].parent.mkdir(parents=True, exist_ok=True)
o.OLD_CONFIG_PATHS[0].write_text('{"host": "old-name-host"}')
check("settings of denonremote read", o.load_config().get("host") == "old-name-host")
o.CONFIG_PATH.write_bytes(saved_config)

# --- Interface size ---------------------------------------------------------------
win = a.window


def parts_shown() -> bool:
    return all(not part.isHidden() for part in win.findChildren(
        o.QWidget, options=Qt.FindChildOption.FindDirectChildrenOnly) if not part.isWindow())


win.show()
check("design size at 100%", (win.width(), win.height()) == (680, 688))
win.open_size()
size_slider = win.size_flyout.slider
check("size slider 50% to 200% in 5% steps", win.size_flyout.isVisible() and (size_slider.minimum() * 5,
      size_slider.maximum() * 5) == (50, 200) and win.size_flyout.label.text() == "100%")
size_slider.setSliderDown(True)
size_slider.setValue(30)
until(lambda: False, 100)
check("dragging only shows the percentage", win.size_flyout.label.text() == "150%" and win.width() == 680)
size_slider.setSliderDown(False)  # the mouse button is released
check("release applies the size", until(lambda: (win.width(), win.height()) == (1020, 1032))
      and o.load_config().get("size") == 150 and win.size_flyout.isVisible() and parts_shown())
QTest.keyClick(win, Qt.Key.Key_Right)
check("Right adds 5%", until(lambda: win.width() == o.px(680) == 1054) and o.load_config().get("size") == 155)
QTest.keyClick(win, Qt.Key.Key_Left)
check("Left takes 5% off", until(lambda: win.width() == 1020) and o.load_config().get("size") == 150)
QTest.keyClick(win, Qt.Key.Key_Escape)
check("Esc closes the size flyout", not win.size_flyout.isVisible())
check("size read at start", o.valid_size(o.load_config().get("size")) == 150)
check("bad saved size gives 100%", [o.valid_size(v) for v in (None, "150", 300, 20, True)] == [100] * 5
      and o.valid_size(72) == 70)
win.open_size()
win.size_flyout.slider.setValue(20)  # a wheel notch or a click on the track applies at once
check("back to 100%", until(lambda: (win.width(), win.height()) == (680, 688)) and o.load_config().get("size") == 100
      and parts_shown())
win.close_size()

# --- A second start brings the running copy forward ------------------------------
name = f"denon-remote-test-{os.getpid()}"  # never the name of a real running copy
server = o.listen_for_show(win, name)
win.hide()
check("second start brings the window forward", o.ask_running_copy(name) and until(lambda: win.isVisible()))
server.close()
check("no running copy: the request goes nowhere", not o.ask_running_copy(name))

# --- Icons follow the theme ---------------------------------------------------------
def same_image(icon, path):
    return icon.pixmap(22, 22).toImage() == o.app_icon(path).pixmap(22, 22).toImage()


check("icon files by theme", [o.icon_path(k, d).name for k in ("icon", "tray") for d in (True, False)]
      == ["denon-remote.svg", "denon-remote.svg",
          "denon-remote-tray-dark.svg", "denon-remote-tray-light.svg"])
real_dark_theme = o.dark_theme
looks = []
for dark in (True, False):
    o.dark_theme = lambda tray=False, dark=dark: dark
    a.tray.update_look()
    looks.append(same_image(a.tray.icon.icon(), o.icon_path("tray", dark)))
o.dark_theme = real_dark_theme
check("tray takes the icon of the desktop's theme", looks == [True, True]
      and not same_image(o.app_icon(o.icon_path("tray", True)), o.icon_path("tray", False)))

# --- Dark and light theme ------------------------------------------------------------
used = set(o.SOURCE_ICONS.values()) | {"auxiliary"}  # the icon of every input without one of its own
real_icon_file = o.icon_file
o.icon_file = lambda name: (used.add(name), real_icon_file(name))[1]
start_dark = o._dark
win.theme_button.click()  # the other theme: every icon of the window is drawn again
switched = o._dark != start_dark
win.theme_button.click()
o.icon_file = real_icon_file
missing = [f"{shade}/{name}" for shade in ("icons-dark", "icons-light") for name in sorted(used)
           if not (o.ART / shade / f"{name}.svg").is_file()]
check(f"every icon in both folders (missing: {missing})", switched and "theme" in used and not missing)

o.set_theme(True)
win.theme_choice = "dark"
win._use_theme(True)
win.theme_button.click()
tray_look = a.tray.look
check("theme button: light at once", not o._dark and o.C == o.LIGHT and o.LIGHT["window"] in win.styleSheet()
      and same_image(win.windowIcon(), o.icon_path("icon", False)) and win.theme_button.toolTip() == "Dark theme")
check("light icons drawn in the light colour",
      win.theme_button.icon().pixmap(24, 24).toImage() == o.svg_icon("theme").pixmap(24, 24).toImage()
      and o.icon_file("theme").parent.name == "icons-light")
check("the tray keeps the desktop's theme", a.tray.look == tray_look)
check("theme choice saved", o.load_config().get("theme") == "light")
check("saved theme read at start", [o.valid_theme(v) for v in ("light", "dark", None, "blue", 1)]
      == ["light", "dark", "", "", ""])
win.theme_button.click()
check("theme button: dark again", o._dark and o.C == o.DARK and o.load_config().get("theme") == "dark"
      and same_image(win.windowIcon(), o.icon_path("icon", True)))

o.dark_theme = lambda tray=False: False
win._on_desktop_theme()
check("a chosen theme ignores the desktop", o._dark)
win.theme_choice = ""
win._on_desktop_theme()
check("without a choice the window follows the desktop", not o._dark and o.C == o.LIGHT)
o.dark_theme = lambda tray=False: True
win._on_desktop_theme()
check("and back", o._dark and o.C == o.DARK)
o.dark_theme = real_dark_theme

# --- Qt gets -nograb (L-10) -------------------------------------------------------
check("qt gets -nograb", "-nograb" in o.qt_arguments() and o.qt_arguments()[0] == sys.argv[0])

print("FAILED" if fails else "ALL PASSED", fails)
os._exit(1 if fails else 0)
