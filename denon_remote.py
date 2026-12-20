#!/usr/bin/env python3
"""DenonRemote: a system tray remote for Denon AV receivers (Denon control protocol over TCP).

Left click: show/hide the remote.  Middle click: mute.  Right click: quick menu.
Inputs, their names, zones and the volume limit come from the receiver itself.
"""
import argparse
import atexit
import ctypes
import getpass
import hashlib
import json
import os
import re
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time
import tomllib
from collections import deque
from dataclasses import dataclass, field
from pathlib import Path

from PySide6.QtCore import (QByteArray, QCoreApplication, QDir, QEvent, QEventLoop, QLockFile, QObject, QPoint,
                          QProcess, QRectF, QSize, QStandardPaths, Qt, QTimer, QUrl, ClassInfo, Signal, Slot)
from PySide6.QtGui import (QAction, QActionGroup, QColor, QDesktopServices, QFont, QFontDatabase, QGuiApplication,
                         QIcon, QKeySequence, QPainter, QPalette, QPixmap, QRegion, QShortcut, QTextCursor)
from PySide6.QtNetwork import (QAbstractSocket, QHostAddress, QLocalServer, QLocalSocket, QNetworkAccessManager,
                             QNetworkInterface, QNetworkReply, QNetworkRequest, QTcpSocket, QUdpSocket)
from PySide6.QtSvg import QSvgRenderer
LINUX = sys.platform.startswith("linux")
WINDOWS = sys.platform == "win32"
if LINUX:  # D-Bus, and KWin behind it, exist on Linux only
    from PySide6.QtDBus import QDBusConnection, QDBusInterface
if WINDOWS:
    import winreg
from PySide6.QtWidgets import (QAbstractItemView, QApplication, QButtonGroup, QDialog, QDialogButtonBox,
                             QHBoxLayout, QInputDialog, QLabel, QListWidget, QMenu, QPlainTextEdit, QProgressBar,
                             QPushButton, QScrollBar, QSizePolicy, QSlider, QStackedWidget, QStyle, QStyleFactory,
                             QStyleOptionSlider, QSystemTrayIcon, QToolButton, QVBoxLayout, QWidget)

# --- Version ------------------------------------------------------------
__version__ = "denon_remote.py 1.0.51"

# --- Version history ----------------------------------------------------
# v1.0.51: Dolby Surround is selected with its direct command (MSDOLBY DIGITAL) instead of by stepping
# v1.0.50: The packages give the network right as permitted only, so Linux starts the program also where the right
#          is not available; the app switches it on itself just before it asks the receiver directly
# v1.0.49: Linux: the app remembers the receiver's network card address and, when the system has not found the
#          receiver yet, asks it directly at that address (receivers that ignore the system's broadcast lookup are
#          reachable at once after a restart); needs the network right the packages give the program
# v1.0.48: Every part of the About box, the update window and the address dialog takes our theme's colours, never
#          Qt's (Qt follows the desktop: a light desktop drew black text in the dark About box); no desktop icons
#          on their buttons
# v1.0.47: The DENON logo (art/models/denon.svg) in the theme's dim text colour when the model has no photo
# v1.0.46: A photo of the recognised receiver from art/models/ beside the model name, found by the model's number
# v1.0.45: The application icon is art/denon-remote.svg (G-51), also in the window and the About box; the tray keeps its theme icons
# v1.0.43: Noto Sans from the fonts folder is the font of the whole app
# v1.0.42: The About box follows APPLICATION-REQUIREMENTS 6.1 (sizes, fonts, colours, scroll bar, Close default)
# v1.0.41: The About box shows LICENSE as it is; 16 pixels around the icon's row
# v1.0.40: The receiver address dialog has the About box's look and is readable on Windows
# v1.0.39: 12 pixels between the About box's icon row and the licence, as in Chrono Vault
# v1.0.38: The three lines beside the About box icon are exactly as tall as the icon
# v1.0.37: Quit and Restart always end the app, also with the remote window and a dialog open
# v1.0.36: The About box and the update window look as Chrono IP Scanner's: dialogs in Qt's Fusion style with its
#          dark and light colours and the system font; no window title gets the app's name added by Qt
# v1.0.35: The update looks for the package names with hyphens (denon-remote-<version>-amd64.deb)
# v1.0.34: The About box (F1, and About… in the tray menu) with the licence and Check for update; the app finds,
#          downloads, checks and installs a newer version from GitHub, and looks for one daily by itself
# v0.0.33: A dark and a light theme: a button in the bottom bar switches them, the choice is remembered (without one
#          the window follows the desktop); the icons are SVG files in art/icons-dark/ and art/icons-light/
# v0.0.32: The window and tray icons follow the dark or light theme: art/denon-remote-icon-dark.svg and -light.svg
#          in the app, art/denon-remote-tray-dark.svg and -light.svg in the tray; they change when the theme does
# v0.0.31: A second start brings the running copy's window to the front and quits
# v0.0.30: The buttons of the address dialog have room again; runs on Windows 10 and 11: settings in %APPDATA%, the window places itself, "Start at login" in the
#          Run key, D-Bus and KWin on Linux only; Qt gets -nograb (L-10)
# v0.0.29: After a size change the window shows all its parts (Qt hides parts made in a visible window)
# v0.0.28: Interface size from 50% to 200%: an icon in the bottom bar opens a slider; the whole window takes the
#          size when the mouse button is released (or at a click on the track, a wheel notch, Left or Right)
# v0.0.27: The app id, menu entry, icon, window class and settings folder are named denon-remote; the settings,
#          autostart entry and KWin rule of the old name denonremote are taken over
# v0.0.26: The sound mode list sits as in the owner's mockup (dot at x 241, top level with Quick Select 1); the line
#          above it that named the current mode is gone
# v0.0.25: The sound mode list starts further left; other modes light grey, the active one white with a white dot
# v0.0.24: The sound modes are a clickable list right of the arrow cross, no longer a drop-down; the current mode
#          stays named as plain text under Movie, Music, Game and Pure
# v0.0.23: The window title is "Denon Remote <version>", the version read from pyproject.toml
# v0.0.20: "Start at login" in the tray menu
# v0.0.19: On KDE Wayland the app creates its own KWin window rule when it is missing
# v0.0.18: Moved from PyQt6 to PySide6
# v0.0.17: Renamed to denon_remote.py; icons now loaded from art/

APP_NAME = "DenonRemote"
APP_ID = "denon-remote"  # matches denon-remote.desktop, the icon name and the window class


def project_version() -> str:
    """The version lives in pyproject.toml, which lies next to this file (also in the packages and install.sh's copy)."""
    try:
        with open(Path(__file__).resolve().with_name("pyproject.toml"), "rb") as handle:
            return tomllib.load(handle)["project"]["version"]
    except (OSError, KeyError, tomllib.TOMLDecodeError):
        return ""


TITLE = f"Denon Remote {project_version()}".strip()  # the title bar of the remote window
PORT = 23               # Denon control protocol (telnet)
INFO_PORT = 8080        # web interface; Deviceinfo.xml has the model and MAC address
CONFIG_HOME = (Path(os.environ.get("APPDATA", Path.home() / "AppData" / "Roaming")) if WINDOWS
               else Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config")))
CONFIG_PATH = CONFIG_HOME / APP_ID / "config.json"
# Read when CONFIG_PATH is missing, newest first: the old names denonremote and DenRemote.
OLD_CONFIG_PATHS = (CONFIG_HOME / "denonremote" / "config.json", CONFIG_HOME / "denremote" / "config.json")
AUTOSTART_PATH = CONFIG_HOME / "autostart" / f"{APP_ID}.desktop"  # the same file install.sh makes
OLD_AUTOSTART_PATHS = (CONFIG_HOME / "autostart" / "denonremote.desktop",  # made under the old names
                       CONFIG_HOME / "autostart" / "denremote.desktop")
RUN_KEY = r"Software\Microsoft\Windows\CurrentVersion\Run"  # Windows: the user's programs started at login
RUN_NAME = "Denon Remote"
FONTS = Path(__file__).resolve().parent / "fonts"  # Noto Sans, the font of every chrono program
ART = Path(__file__).resolve().parent / "art"  # the start menu icon (denon-remote.svg) is the packages' business
MODELS = ART / "models"  # a front photo per receiver model, named after the model (not in git)
LOGO = MODELS / "denon.svg"  # shown when the receiver's model has no photo
# Windows: the taskbar, and the tray on it, has its own theme ("Windows mode"), apart from the apps' ("app mode").
PERSONALIZE_KEY = r"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize"

RECONNECT_MS = 5000
ASK_DIRECTLY_MS = 300    # after an attempt starts: ask the receiver's card directly when the system has not found it
POLL_MS = 30000          # the receiver pushes changes; this only proves the link is alive
SILENCE_LIMIT_POLLS = 3  # polls without any reply before the link is declared dead
SEND_GAP_MS = 60         # Denon wants a pause between commands
VOLUME_SEND_MS = 120     # slider drags are throttled to this interval
VOLUME_HOLD_MS = 600     # ignore echoes this long after the user moved the slider
SOURCE_CHECK_MS = 1500   # time to wait before trying an input's alternative code
MODE_CHECK_MS = 3000     # time a sound mode change may take before asking where it ended up
MODE_CHECKS = 3          # times to ask before giving up on a sound mode change
LIST_QUERY_MS = 800      # after a mode change, wait this long before asking for the mode list

# Names for inputs the receiver does not rename (SSFUN only lists renameable ones).
DEFAULT_SOURCE_NAMES = {
    "NET": "HEOS Music", "BT": "Bluetooth", "USB/IPOD": "iPod/USB", "USB": "USB",
    "TUNER": "Tuner", "PHONO": "Phono", "CD": "CD", "BD": "Blu-ray", "DVD": "DVD",
    "TV": "TV Audio", "SAT/CBL": "CBL/SAT", "MPLAY": "Media Player", "GAME": "Game",
    "GAME1": "Game", "GAME2": "Game 2", "AUX1": "AUX1", "AUX2": "AUX2", "SOURCE": "Source",
}
# Zone 2 messages that are not an input: Z2ON, Z2MUON, Z2CS..., Z2SLP... and so on.
ZONE_NON_SOURCE = ("ON", "OFF", "MU", "CS", "CV", "HPF", "PS", "QUICK", "SMART", "SLP", "STBY", "HDA", "SS")

# Sound mode commands (MS...). The receiver reports the active mode in its own words.
SOUND_MODES = [("Movie", "MOVIE"), ("Music", "MUSIC"), ("Game", "GAME"), ("Direct", "DIRECT"),
               ("Pure Direct", "PURE DIRECT"), ("Stereo", "STEREO"), ("Multi Ch Stereo", "MCH STEREO"),
               ("Auto", "AUTO")]
# Entries of the receiver's own sound mode list that have a direct command (tested on an
# AVC-X3900H; Dolby Surround with a stereo signal). Everything else, such as DTS Virtual:X and the
# other Dolby variants, is reached by stepping through the list with MSLEFT/MSRIGHT, which is also
# the fallback when a direct command lands elsewhere.
MODE_COMMANDS = {
    "Stereo": "STEREO", "Dolby Surround": "DOLBY DIGITAL", "Multi Ch Stereo": "MCH STEREO", "Mono Movie": "MONO MOVIE",
    "AURO Surround": "AURO2DSURR", "DTS Neural:X": "DTS SURROUND", "Direct": "DIRECT",
    "Pure Direct": "PURE DIRECT",
}
MODE_NAMES = {
    "DOLBY AUDIO-DSUR": "Dolby Surround", "DOLBY ATMOS": "Dolby Atmos", "DOLBY DIGITAL": "Dolby Digital",
    "DOLBY AUDIO-DD+": "Dolby Digital Plus", "DOLBY AUDIO-TRUEHD": "Dolby TrueHD", "DTS SURROUND": "DTS Surround",
    "DTS NEURAL:X": "DTS Neural:X", "NEURAL:X": "DTS Neural:X", "MCH STEREO": "Multi Ch Stereo",
    "PURE DIRECT": "Pure Direct", "MULTI CH IN": "Multi Ch In", "M CH IN+DSUR": "Multi Ch In + Dolby Surround",
}


def canonical_source(code: str) -> str:
    """Some models report GAME where the input list says GAME1; treat them as one."""
    return "GAME" if code in ("GAME", "GAME1") else code


def parse_volume(digits: str) -> int | None:
    """'50' -> 100, '505' -> 101: volume in half steps, so 0.5 is never lost."""
    if not digits.isdigit() or len(digits) not in (2, 3):
        return None
    raw = int(digits[:2]) * 2
    if len(digits) == 3 and digits[2] == "5":
        raw += 1
    return raw


def volume_command(raw: int) -> str:
    """100 -> '50', 101 -> '505'."""
    whole, half = divmod(max(raw, 0), 2)
    return f"{whole:02d}" + ("5" if half else "")


def parse_device_info(xml_text: str) -> dict:
    """Pick the few fields we need from Deviceinfo.xml without trusting its structure."""
    info = {}
    for tag, key in (("ModelName", "model"), ("MacAddress", "mac"), ("DeviceZones", "zones")):
        match = re.search(rf"<{tag}>\s*([^<]*?)\s*</{tag}>", xml_text)
        if match:
            info[key] = match.group(1)
    return info


def model_key(name: str) -> tuple[str, str] | None:
    """A model name as (prefix, number): "AVC-X3900H" is ("AVC", "X3900"), "x3900" is ("", "X3900").

    Case and punctuation do not count; the three letters in front are the prefix; the letters after the number
    (the region letter H, and extras like DAB) do not count. None when the name has no model number."""
    match = re.fullmatch(r"(?:([A-Z]{3})(?=[A-Z]?\d))?([A-Z]?\d+)[A-Z]*", re.sub(r"[^A-Z0-9]", "", name.upper()))
    return (match.group(1) or "", match.group(2)) if match else None


def model_picture(model: str, folder: Path = MODELS) -> Path | None:
    """The photo in folder for a reported model: the same number; the prefix decides only between photos of the
    same number (then the one with the receiver's prefix, else the first by name). None when there is none."""
    key = model_key(model)
    if not key:
        return None
    same = [path for path in sorted(folder.glob("*.png")) if (model_key(path.stem) or ("", ""))[1] == key[1]]
    return next((path for path in same if model_key(path.stem)[0] == key[0]), same[0] if same else None)


# --- protocol -----------------------------------------------------------------

class LineParser:
    """Splits the receiver's byte stream into messages, which end with a carriage return."""

    def __init__(self):
        self.buffer = bytearray()

    def feed(self, data: bytes) -> list[str]:
        self.buffer += data
        lines = []
        while True:
            end = self.buffer.find(b"\r")
            if end < 0:
                if len(self.buffer) > 1 << 16:
                    self.buffer.clear()  # never a real message; drop it
                return lines
            line = bytes(self.buffer[:end]).decode("utf-8", "replace").strip("\n ")
            del self.buffer[:end + 1]
            if line:
                lines.append(line)


@dataclass
class Zone:
    id: int
    name: str
    vol_max: int            # in display units
    half_steps: bool = True  # raw value is display * 2 (Denon has 0.5 steps)


@dataclass
class Selector:
    id: str
    name: str
    zones: int = 0b11  # bitmask: 1 main, 2 zone 2


@dataclass
class DeviceInfo:
    model: str = ""
    zones: list[Zone] = field(default_factory=list)
    selectors: list[Selector] = field(default_factory=list)


# --- connection ---------------------------------------------------------------

class Discovery(QObject):
    """Sends an SSDP search for Denon receivers and reports each one that answers."""
    found = Signal(str)  # host

    SEARCH = ("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\n"
              "MX: 2\r\nST: urn:schemas-denon-com:device:ACT-Denon:1\r\n\r\n").encode()

    def __init__(self, parent=None):
        super().__init__(parent)
        self.socket = QUdpSocket(self)
        self.socket.bind(QHostAddress(QHostAddress.SpecialAddress.AnyIPv4), 0)
        self.socket.readyRead.connect(self._read)

    def probe(self):
        self.socket.writeDatagram(self.SEARCH, QHostAddress("239.255.255.250"), 1900)

    def _read(self):
        while self.socket.hasPendingDatagrams():
            datagram = self.socket.receiveDatagram()
            text = bytes(datagram.data()).decode("utf-8", "replace")
            if re.search(r"(?im)^st:\s*urn:schemas-denon-com:device:ACT-Denon", text):
                self.found.emit(datagram.senderAddress().toString().removeprefix("::ffff:"))


def fetch_device_info(network: QNetworkAccessManager, host: str, done):
    """Calls done(dict) with model/mac/zones from the receiver's web interface ({} on failure)."""
    request = QNetworkRequest(QUrl(f"http://{host}:{INFO_PORT}/goform/Deviceinfo.xml"))
    request.setTransferTimeout(4000)
    reply = network.get(request)

    def finished():
        ok = reply.error() == QNetworkReply.NetworkError.NoError
        data = bytes(reply.readAll()).decode("utf-8", "replace") if ok else ""
        reply.deleteLater()
        done(parse_device_info(data) if ok else {})

    reply.finished.connect(finished)


ARP_TABLE = Path("/proc/net/arp")
ARP_COMPLETE = 0x2  # the flag of an entry whose card address is known


def card_address(host: str, table: str) -> str:
    """The card address the system's table (the text of /proc/net/arp) holds for host, as "02:00:00:00:00:51";
    "" when the table has no complete entry for it."""
    for line in table.splitlines()[1:]:
        parts = line.split()
        if len(parts) >= 4 and parts[0] == host:
            try:
                complete = int(parts[2], 16) & ARP_COMPLETE
            except ValueError:
                continue
            if complete and parts[3] != "00:00:00:00:00:00":
                return parts[3].upper()
    return ""


def read_arp_table() -> str:
    try:
        return ARP_TABLE.read_text()
    except OSError:
        return ""


def arp_request(own_card: str, own_ip: str, card: str, ip: str) -> bytes:
    """An Ethernet frame that asks the card `card` directly: who has `ip`? Tell `own_ip` at `own_card`."""
    own, target = bytes.fromhex(own_card.replace(":", "")), bytes.fromhex(card.replace(":", ""))
    return (target + own + b"\x08\x06"                       # to the card itself, not to everyone; type ARP
            + bytes.fromhex("0001" "0800" "06" "04" "0001")  # Ethernet, IPv4, address sizes, request
            + own + socket.inet_aton(own_ip) + bytes(6) + socket.inet_aton(ip))


CAP_NET_RAW = 13


class _CapHeader(ctypes.Structure):
    _fields_ = [("version", ctypes.c_uint32), ("pid", ctypes.c_int)]


class _CapData(ctypes.Structure):
    _fields_ = [("effective", ctypes.c_uint32), ("permitted", ctypes.c_uint32), ("inheritable", ctypes.c_uint32)]


def switch_on_network_right() -> bool:
    """Linux: make the network right CAP_NET_RAW effective when the program holds it as permitted.

    The packages give it as permitted only (setcap cap_net_raw+p): with an effective right Linux refuses to start the
    program wherever that right is not available, with a permitted one it always starts it."""
    try:
        libc = ctypes.CDLL(None, use_errno=True)
        header, data = _CapHeader(0x20080522, 0), (_CapData * 2)()  # version 3 of the kernel's capability calls
        if libc.capget(ctypes.byref(header), data) != 0 or not data[0].permitted & (1 << CAP_NET_RAW):
            return False
        data[0].effective |= 1 << CAP_NET_RAW
        return libc.capset(ctypes.byref(header), data) == 0
    except (OSError, AttributeError):
        return False


def ask_directly(ip: str, card: str) -> bool:
    """Linux: send the direct question to the receiver's card, on the network card whose network holds ip.

    Some receivers ignore the system's broadcast lookup, so after a restart no connection gets through until the
    receiver happens to contact this computer; their answer to the direct question fills the system's table at
    once. Needs the network right CAP_NET_RAW, which the packages give the program; without it nothing is sent."""
    if not LINUX or not card:
        return False
    switch_on_network_right()
    target = QHostAddress(ip)
    for interface in QNetworkInterface.allInterfaces():
        own_card = interface.hardwareAddress()
        for entry in interface.addressEntries():
            own = entry.ip()
            if (own.protocol() == QAbstractSocket.NetworkLayerProtocol.IPv4Protocol and len(own_card) == 17
                    and target.isInSubnet(own, entry.prefixLength())):
                try:
                    with socket.socket(socket.AF_PACKET, socket.SOCK_RAW) as raw:
                        raw.bind((interface.name(), 0))
                        raw.send(arp_request(own_card, own.toString(), card, ip))
                    return True
                except (OSError, ValueError):
                    return False  # no network right (a copy not installed from a package), or no such card
    return False


class Receiver(QObject):
    """TCP link to the receiver. Reconnects on its own for as long as the app runs.

    Denon receivers want a short pause between commands, so outgoing commands are queued.
    """
    link_changed = Signal(bool)
    message = Signal(str)

    def __init__(self, host: str = "", port: int = PORT, parent=None):
        super().__init__(parent)
        self.host, self.port = host, port
        self.card = ""  # the receiver's network card address, for the direct question (ask_directly)
        self.online = False
        self.silent_polls = 0
        self.parser = LineParser()
        self.queue: list[str] = []
        self.socket = QTcpSocket(self)
        self.socket.connected.connect(self._on_connected)
        self.socket.disconnected.connect(self._on_lost)
        self.socket.errorOccurred.connect(lambda _e: self._on_lost())
        self.socket.readyRead.connect(self._on_read)
        self.retry = QTimer(self, singleShot=True, interval=RECONNECT_MS)
        self.retry.timeout.connect(self.connect_now)
        self.poll = QTimer(self, interval=POLL_MS)
        self.poll.timeout.connect(self._on_poll)
        self.pacer = QTimer(self, singleShot=True, interval=SEND_GAP_MS)
        self.pacer.timeout.connect(self._send_next)
        # The system answers an attempt's lookup only from an open entry, which the attempt itself opens, so the
        # direct question follows the start of the attempt.
        self.ask = QTimer(self, singleShot=True, interval=ASK_DIRECTLY_MS)
        self.ask.timeout.connect(self._ask_directly)

    def _ask_directly(self) -> bool:
        """Ask the receiver's card directly when the system has not found the receiver (only for an IP address)."""
        if (self.online or not self.card or self.socket.state() != QAbstractSocket.SocketState.ConnectingState
                or QHostAddress(self.host).protocol() != QAbstractSocket.NetworkLayerProtocol.IPv4Protocol
                or card_address(self.host, read_arp_table())):
            return False
        return ask_directly(self.host, self.card)

    def set_host(self, host: str):
        if host == self.host and self.online:
            return
        self.host = host
        self.socket.abort()
        self.connect_now()

    def connect_now(self):
        self.retry.stop()
        if self.host and self.socket.state() == QAbstractSocket.SocketState.UnconnectedState:
            self.parser = LineParser()
            self.socket.connectToHost(self.host, self.port)
            if LINUX and self.card:
                self.ask.start()

    def reconnect(self):
        self.socket.abort()
        self.connect_now()

    def send(self, message: str):
        if not self.online:
            return
        # A newer volume command replaces one still waiting, so drags never lag behind.
        prefix = re.match(r"(MV|Z2)(?=\d)", message)
        if prefix:
            self.queue = [m for m in self.queue if not re.match(prefix.group(1) + r"\d", m)]
        self.queue.append(message)
        if not self.pacer.isActive():
            self._send_next()

    def _send_next(self):
        if self.queue and self.online:
            self.socket.write((self.queue.pop(0) + "\r").encode())
            self.socket.flush()  # send now, so the pause is measured from the real send
            self.pacer.start()

    def _on_connected(self):
        self.online, self.silent_polls = True, 0
        self.queue.clear()
        self.poll.start()
        self.link_changed.emit(True)

    def _on_lost(self):
        self.poll.stop()
        self.pacer.stop()
        self.queue.clear()
        if self.online:
            self.online = False
            self.link_changed.emit(False)
        if self.socket.state() != QAbstractSocket.SocketState.UnconnectedState:
            self.socket.abort()
        self.retry.start()

    def _on_read(self):
        self.silent_polls = 0
        for line in self.parser.feed(bytes(self.socket.readAll())):
            self.message.emit(line)

    def _on_poll(self):
        self.silent_polls += 1
        if self.silent_polls > SILENCE_LIMIT_POLLS:
            self._on_lost()
        else:
            self.send("PW?")


# --- state --------------------------------------------------------------------

class State(QObject):
    """What the receiver last told us, plus the commands that act on it."""
    changed = Signal()
    info_changed = Signal()
    device_info = Signal(dict)

    QUERIES = ["PW?", "ZM?", "MV?", "MU?", "SI?", "MS?", "MSQUICK ?", "SSVCTZMA ?",
               "SSFUN ?", "SSSOD ?", "Z2?", "Z2MU?", "MNMEN?"]

    def __init__(self, receiver: Receiver, parent=None):
        super().__init__(parent)
        self.receiver = receiver
        self.network = QNetworkAccessManager(self)
        self.info = DeviceInfo()
        self.power: dict[int, bool] = {}
        self.volume: dict[int, int | None] = {}
        self.muted: dict[int, bool] = {}
        self.source: dict[int, str] = {}
        self.vol_max = 98
        self.relative = False   # True when the receiver shows volume in dB
        self.mode = ""          # MS... as sent by the receiver
        self.mode_label = ""    # the receiver's own description, when it sends one
        self.quick = 0
        self.menu_open = False
        self.has_zone2 = False
        self.renames: dict[str, str] = {}
        self.in_use: list[str] = []
        self._renames_pending: dict[str, str] = {}
        self._in_use_pending: list[str] = []
        self.mode_options: list[str] = []  # the receiver's list of modes for the current input
        self._options_pending: list[str] = []
        self._mode_target: str | None = None
        self._steps_left = 0
        self._checks_left = 0
        self._step = 0                    # counts mode commands sent
        self._list_asked: deque[int] = deque()  # for each "OPSML ?" in flight: the step it followed
        self._mode_timer = QTimer(self, singleShot=True, interval=MODE_CHECK_MS)
        self._mode_timer.timeout.connect(self._on_mode_timeout)
        self._list_query = QTimer(self, singleShot=True, interval=LIST_QUERY_MS)
        self._list_query.timeout.connect(self._ask_mode_list)
        receiver.message.connect(self._on_message)
        receiver.link_changed.connect(self._on_link)
        self._update_zones()

    @property
    def online(self) -> bool:
        return self.receiver.online

    def zone(self, zone_id: int) -> Zone | None:
        return next((z for z in self.info.zones if z.id == zone_id), None)

    def source_label(self, code: str) -> str:
        return self.renames.get(code) or DEFAULT_SOURCE_NAMES.get(code, code.title())

    def source_name(self, zone_id: int = 1) -> str:
        code = self.source.get(zone_id, "")
        match = next((s for s in self.info.selectors if canonical_source(s.id) == canonical_source(code)), None)
        return match.name if match else self.source_label(code)

    def same_source(self, zone_id: int, code: str) -> bool:
        return canonical_source(self.source.get(zone_id, "")) == canonical_source(code)

    def mode_name(self) -> str:
        if self.mode_label:
            return self.mode_label
        return MODE_NAMES.get(self.mode, self.mode.title())

    def format_volume(self, raw: int | None) -> str:
        if raw is None:
            return "--"
        value = raw / 2
        if self.relative:
            return f"{value - 80:.1f} dB"
        return f"{value:g}"

    def _on_link(self, online: bool):
        if online:
            self.requery()
            fetch_device_info(self.network, self.receiver.host, self._on_device_info)
        self.changed.emit()

    def requery(self):
        self._list_asked.clear()
        for query in self.QUERIES:
            self.receiver.send(query)
        self._ask_mode_list()

    def _ask_mode_list(self):
        self._list_asked.append(self._step)
        self.receiver.send("OPSML ?")

    def _on_device_info(self, info: dict):
        if info.get("model"):
            self.info.model = info["model"]
        if info.get("zones", "").isdigit() and int(info["zones"]) >= 2:
            self.has_zone2 = True
            self._update_zones()
        self.device_info.emit(info)
        self.info_changed.emit()
        self.changed.emit()

    def _update_zones(self):
        zones = [Zone(1, "Main", self.vol_max)]
        if self.has_zone2:
            zones.append(Zone(2, "Zone 2", self.vol_max))
        self.info.zones = zones

    def _update_selectors(self):
        codes = self.in_use or list(self.renames)
        selectors = [Selector(code, self.source_label(code)) for code in codes]
        if self.has_zone2:
            selectors.append(Selector("SOURCE", "Source", zones=0b10))
        self.info.selectors = selectors

    def _on_message(self, line: str):
        before_zones = self.has_zone2
        if self._parse(line) is False:
            return
        if self.has_zone2 != before_zones:
            self._update_zones()
            self._update_selectors()
            self.info_changed.emit()
        self.changed.emit()

    def _parse(self, line: str):  # noqa: C901 - one branch per message type
        if line in ("PWON", "PWSTANDBY"):
            return False  # whole-unit power; the zones report their own state
        if line in ("ZMON", "ZMOFF"):
            self.power[1] = line == "ZMON"
        elif line.startswith("MVMAX"):
            raw = parse_volume(line[5:].strip())
            if raw is not None:
                self.vol_max = raw // 2
                self._update_zones()
                self.info_changed.emit()
        elif line.startswith("MV"):
            raw = parse_volume(line[2:])
            if raw is None:
                return False
            self.volume[1] = raw
        elif line in ("MUON", "MUOFF"):
            self.muted[1] = line == "MUON"
        elif line.startswith("SI"):
            self.source[1] = line[2:].strip()
        elif line.startswith("MSQUICK"):
            self.quick = int(line[7:]) if line[7:].isdigit() else 0
        elif line.startswith("MS"):
            mode = line[2:].strip()
            if mode != self.mode:
                self.mode_label = ""  # the receiver sends a fresh description after a change
                self._list_query.start()  # and the list of modes may differ now
            self.mode = mode
        elif line.startswith("OPSML"):
            # "OPSML 031Dolby Atmos/DSurr": the answer to "OPSML ?", the current input's list in
            # order, ending with "OPSML END". After a change the receiver also sends lines like
            # "OPSMLALL MOV031Dolby Atmos/DSurr"; those can mix groups, so they only update the
            # active mode, never the list. Format: number, chosen flag, name.
            body = line[5:].strip()
            entry = re.fullmatch(r"(ALL [A-Z]{3})?(\d{2})([01])(.+)", body)
            if entry:
                chosen, name = entry.group(3) == "1", entry.group(4).strip()
                if not entry.group(1):
                    self._options_pending.append(name)
                if chosen:
                    self.mode_label = name
            elif body == "END":
                # A complete answer. A mode change only moves on when the question was asked
                # after its latest command; an older answer describes the mode before it.
                self.mode_options = self._options_pending
                self._options_pending = []
                asked_after = self._list_asked.popleft() if self._list_asked else -1
                if asked_after == self._step:
                    self._continue_mode_change()
            else:
                return False
        elif line.startswith("SSFUN"):
            body = line[5:].strip()
            if body == "END":
                self.renames = self._renames_pending
                self._renames_pending = {}
                self._update_selectors()
                self.info_changed.emit()
            elif " " in body:
                code, name = body.split(" ", 1)
                self._renames_pending[code] = name.strip()
                return False
        elif line.startswith("SSSOD"):
            body = line[5:].strip()
            if body == "END":
                self.in_use = self._in_use_pending
                self._in_use_pending = []
                self._update_selectors()
                self.info_changed.emit()
            elif body.endswith(" USE"):
                self._in_use_pending.append(body[:-4].strip())
                return False
            else:
                return False
        elif line.startswith("SSSMG"):
            group = line[5:].strip()  # MOV, MUS, GAM or PUR: which group's mode list applies
            if group != getattr(self, "_mode_group", group):
                self._list_query.start()
            self._mode_group = group
            return False
        elif line.startswith("SSVCTZMADIS"):
            self.relative = line[11:].strip() == "REL"
        elif line.startswith("MNMEN"):
            self.menu_open = line[5:].strip() == "ON"
        elif line.startswith("Z2"):
            return self._parse_zone2(line[2:])
        else:
            return False

    def _parse_zone2(self, value: str):
        self.has_zone2 = True
        if value in ("ON", "OFF"):
            self.power[2] = value == "ON"
        elif value in ("MUON", "MUOFF"):
            self.muted[2] = value == "MUON"
        elif value.isdigit():
            self.volume[2] = parse_volume(value)
        elif value and not value.startswith(ZONE_NON_SOURCE):
            self.source[2] = value.strip()
        else:
            return None  # zone 2 exists; nothing else to record
        return None

    # Commands --------------------------------------------------------------

    def set_power(self, zone_id: int, on: bool):
        self.receiver.send(("ZM" if zone_id == 1 else "Z2") + ("ON" if on else "OFF"))

    def set_volume(self, zone_id: int, raw: int):
        if zone_id == 1:
            self.receiver.send("MV" + volume_command(raw))
        else:
            self.receiver.send("Z2" + volume_command(raw - raw % 2))  # zone 2 has whole steps only

    def toggle_mute(self, zone_id: int = 1):
        state = "OFF" if self.muted.get(zone_id) else "ON"
        self.receiver.send(("MU" if zone_id == 1 else "Z2MU") + state)

    def set_source(self, zone_id: int, code: str):
        prefix = "SI" if zone_id == 1 else "Z2"
        self.receiver.send(prefix + code)
        if code == "GAME1":
            # The input list says GAME1, but some firmware only accepts GAME.
            def retry():
                if not self.same_source(zone_id, code) and self.source.get(zone_id) != code:
                    self.receiver.send(prefix + "GAME")
            QTimer.singleShot(SOURCE_CHECK_MS, retry)

    def set_mode(self, code: str):
        self._mode_target = None
        self._step += 1
        self.receiver.send("MS" + code)
        self._list_query.start()  # Movie/Music/Game can switch the mode group without changing the mode

    def select_mode_option(self, name: str):
        """Pick an entry of the receiver's own sound mode list."""
        if name not in self.mode_options or name == self.mode_label:
            return
        self._mode_target = name
        self._steps_left = len(self.mode_options)
        self._checks_left = MODE_CHECKS
        command = MODE_COMMANDS.get(name)
        if command:
            self._step += 1
            self.receiver.send("MS" + command)
            self._mode_timer.start()
        else:
            self._step_toward_target()

    def _step_toward_target(self):
        target, current = self._mode_target, self.mode_label
        if (target is None or target == current or self._steps_left <= 0
                or target not in self.mode_options or current not in self.mode_options):
            self._mode_target = None
            return
        self._steps_left -= 1
        self._checks_left = MODE_CHECKS
        forward = self.mode_options.index(target) > self.mode_options.index(current)
        self._step += 1
        self.receiver.send("MSRIGHT" if forward else "MSLEFT")
        self._mode_timer.start()

    def _continue_mode_change(self):
        """The receiver confirmed its current mode: done, or take the next step."""
        if self._mode_target is None:
            return
        self._mode_timer.stop()
        if self.mode_label == self._mode_target:
            self._mode_target = None
        else:
            self._step_toward_target()

    def _on_mode_timeout(self):
        """No confirmed answer yet (the mode did not change, or slowly): ask where it is."""
        if self._mode_target is None:
            return
        self._checks_left -= 1
        if self._checks_left <= 0:
            self._mode_target = None
            return
        self._ask_mode_list()
        self._mode_timer.start()

    def quick_select(self, number: int):
        self.receiver.send(f"MSQUICK{number}")

    def toggle_setup_menu(self):
        self.receiver.send("MNMEN " + ("OFF" if self.menu_open else "ON"))


# --- window position ----------------------------------------------------------

KWIN_RULE = f"{APP_ID}-position"  # the same rule install.sh makes
OLD_KWIN_RULE = "denonremote-position"  # matched the old window class denonremote; removed
RULE_KEYS = ("Description", "wmclass", "wmclassmatch", "types", "positionrule")


def ensure_kwin_rule() -> bool:
    """KDE Wayland: create the window rule that keeps the position, unless it exists, and remove the rule of the old
    name. True when the rules changed."""
    def config(*args: str) -> str:
        return subprocess.run(args, capture_output=True, text=True, timeout=2, check=False).stdout.strip()

    try:
        rules = [r for r in config("kreadconfig6", "--file", "kwinrulesrc", "--group", "General",
                                   "--key", "rules").split(",") if r]
        if KWIN_RULE in rules and OLD_KWIN_RULE not in rules:
            return False
        position = ""
        if OLD_KWIN_RULE in rules:
            position = config("kreadconfig6", "--file", "kwinrulesrc", "--group", OLD_KWIN_RULE, "--key", "position")
            for key in RULE_KEYS + ("position",):  # an empty group is dropped from the file
                config("kwriteconfig6", "--file", "kwinrulesrc", "--group", OLD_KWIN_RULE, "--key", key, "--delete")
            rules.remove(OLD_KWIN_RULE)
        if KWIN_RULE not in rules:
            values = (f"{APP_NAME} window position", APP_ID, "1", "1", "4")
            for key, value in zip(RULE_KEYS + ("position",), values + (position,)):
                if value:  # the window keeps the position the old rule held
                    config("kwriteconfig6", "--file", "kwinrulesrc", "--group", KWIN_RULE, "--key", key, value)
            rules.append(KWIN_RULE)
        config("kwriteconfig6", "--file", "kwinrulesrc", "--group", "General", "--key", "rules", ",".join(rules))
        config("kwriteconfig6", "--file", "kwinrulesrc", "--group", "General", "--key", "count", str(len(rules)))
    except (OSError, subprocess.SubprocessError) as error:
        print(f"Could not create the KWin window rule: {error}", file=sys.stderr)
        return False
    return True


@ClassInfo({"D-Bus Interface": "org.denon_remote.Position"})
class PositionSaver(QObject):
    """Remembers the window position across hides and logins.

    X11: the app reads and restores its position itself, stored in its config.
    Wayland: an app can do neither, and KWin does not save positions to disk, so a
    one-shot KWin script reports the position and it is stored in the KWin rule.
    """
    SERVICE = "org.denon_remote.App"  # D-Bus names allow no "-"
    PLUGIN = f"{APP_ID}-position-report"
    SCRIPT = f"""
for (const w of workspace.windowList()) {{
    if (w.resourceClass == "{APP_ID}" && w.normalWindow) {{
        const g = w.frameGeometry;
        callDBus("{SERVICE}", "/Position", "org.denon_remote.Position", "setPosition",
                 Math.round(g.x) + "," + Math.round(g.y));
    }}
}}
"""

    def __init__(self, stored=None, store=None, parent=None):
        super().__init__(parent)
        # X11 and Windows let an app place its own window; Wayland does not.
        self.places_itself = QGuiApplication.platformName() in ("xcb", "windows")
        self.stored, self.store = stored, store
        self.bus = QDBusConnection.sessionBus() if LINUX else None
        self.enabled = (LINUX and QGuiApplication.platformName().startswith("wayland")
                        and self.bus.isConnected() and self.bus.registerService(self.SERVICE)
                        and self.bus.registerObject("/Position", self,
                                                    QDBusConnection.RegisterOption.ExportAllSlots))
        self.done = None
        self.timeout = QTimer(self, singleShot=True, interval=300)
        self.timeout.timeout.connect(self._finish)
        runtime = QStandardPaths.writableLocation(QStandardPaths.StandardLocation.RuntimeLocation)
        self.script_path = Path(runtime) / f"{APP_ID}-position.js"
        if self.enabled and ensure_kwin_rule():
            self._kwin("/KWin", "org.kde.KWin").call("reconfigure")  # KWin reads the new rule now

    def _kwin(self, path: str, interface: str) -> "QDBusInterface":
        return QDBusInterface("org.kde.KWin", path, interface, self.bus)

    def place(self, window: QWidget):
        """X11 and Windows: put the window back, unless that spot is no longer on a screen."""
        if self.places_itself and self.stored:
            point = QPoint(*self.stored)
            if QGuiApplication.screenAt(point):
                window.move(point)

    def capture(self, position: QPoint, done):
        """Save the position, then call done() whether or not that worked."""
        if self.places_itself:
            self.stored = [position.x(), position.y()]
            if self.store:
                self.store(self.stored)
        if not self.enabled:
            done()
            return
        self.done = done
        self.timeout.start()
        self.script_path.write_text(self.SCRIPT)
        reply = self._kwin("/Scripting", "org.kde.kwin.Scripting").call(
            "loadScript", str(self.script_path), self.PLUGIN)
        values = reply.arguments()
        if values and isinstance(values[0], int) and values[0] >= 0:
            self._kwin(f"/Scripting/Script{values[0]}", "org.kde.kwin.Script").call("run")
        else:
            self._finish()

    @Slot(str)
    def setPosition(self, value: str):
        if re.fullmatch(r"-?\d+,-?\d+", value):
            try:
                subprocess.run(["kwriteconfig6", "--file", "kwinrulesrc", "--group", KWIN_RULE,
                                "--key", "position", value], check=False, timeout=2)
            except (OSError, subprocess.SubprocessError) as error:
                print(f"Could not save window position: {error}", file=sys.stderr)
        self._finish()

    def _finish(self):
        self.timeout.stop()
        self._kwin("/Scripting", "org.kde.kwin.Scripting").call("unloadScript", self.PLUGIN)
        done, self.done = self.done, None
        if done:
            done()


# --- remote window ------------------------------------------------------------

WINDOW_W, WINDOW_H = 680, 688
NAV_H, BAR_H = 44, 48
BODY_H = WINDOW_H - NAV_H - BAR_H

# Interface size: every design pixel of the remote window goes through px(). 100% is the size of the design.
SIZE_MIN, SIZE_MAX, SIZE_STEP, SIZE_STANDARD = 50, 200, 5, 100
_scale = 1.0


def valid_size(value) -> int:
    """A saved size as a percent the slider can show: a missing or out-of-range value is 100."""
    if isinstance(value, bool) or not isinstance(value, (int, float)) or not SIZE_MIN <= value <= SIZE_MAX:
        return SIZE_STANDARD
    return round(value / SIZE_STEP) * SIZE_STEP


def valid_theme(value) -> str:
    """A saved theme choice, "dark" or "light"; anything else is no choice: the window follows the desktop."""
    return value if value in ("dark", "light") else ""


def set_size(percent: int):
    global _scale
    _scale = percent / 100


def px(value: float) -> int:
    """A design pixel at the interface size; a positive size never drops to 0."""
    scaled = int(value * _scale + 0.5) if value >= 0 else -int(-value * _scale + 0.5)
    return max(scaled, 1) if value > 0 else scaled


def qsize(value: float) -> QSize:
    return QSize(px(value), px(value))

# Favourite tiles: input code, label until the receiver sends its own names, icon.
FAVORITES = [("BD", "Blu-ray", "disc"), ("SAT/CBL", "CBL/SAT", "cable"), ("GAME1", "Game", "game"),
             ("MPLAY", "Media Player", "stream"), ("TV", "TV Audio", "tv"), ("NET", "HEOS Music", "globe"),
             ("TUNER", "Tuner", "antenna")]
SOURCE_ICONS = {code: icon for code, _, icon in FAVORITES} | {
    "GAME": "game", "DVD": "disc", "CD": "disc", "PHONO": "phono", "AUX1": "auxiliary", "AUX2": "auxiliary",
    "BT": "bluetooth", "USB/IPOD": "pc", "USB": "pc", "SOURCE": "receiver"}
MAIN_MODES = [("Movie", "MOVIE"), ("Music", "MUSIC"), ("Game", "GAME"), ("Pure", "PURE DIRECT")]

ICONS = {id_: icon for id_, _, icon in FAVORITES} | {
    "11": "stream", "05": "pc", "23": "tv", "12": "tv", "22": "phono", "2E": "bluetooth"}
SERVICE_LABELS = {"18": "Airplay", "F0": "USB Front", "40": "Chromecast"}
DEFAULT_MODES = [("Movie", "MOVIE"), ("Music", "MUSIC"), ("Game", "GAME"), ("THX", "04")]


# The two themes. Every colour in the window comes from here; "icon" is also the colour the icon files in
# art/icons-dark/ and art/icons-light/ are drawn in, which the app swaps for another where it needs one.
DARK = {
    "window": "#1e2124",     # page background
    "bar": "#2a2e32",        # top and bottom bars
    "bar_hover": "#3a4046",
    "text": "#eceff1",
    "text_dim": "#9aa1a7",   # sound mode description
    "icon": "#dfe3e6",
    "tile": "#33383d",       # buttons and tiles
    "tile_hover": "#3f454b",
    "tile_pressed": "#4b5259",
    "tile_disabled": "#26292d",
    "text_disabled": "#61686e",
    "accent": "#2b6cb0",     # selected input, zone, quick select; the blue from the icon
    "accent_light": "#5aa0e6",
    "border": "#4a5056",
    "flyout": "#2a2e32",
    "nav_icon": "#ffffff",   # the icons of the top bar
    "on_accent": "#ffffff",  # text and icons on the accent blue
    "mode_active": "#ffffff",  # the active sound mode and its dot
}
LIGHT = {
    "window": "#f3f4f6",
    "bar": "#e2e5e8",
    "bar_hover": "#d2d6da",
    "text": "#1e2124",
    "text_dim": "#6b7177",
    "icon": "#3a3f44",
    "tile": "#e6e9ec",
    "tile_hover": "#d9dde1",
    "tile_pressed": "#cbd0d5",
    "tile_disabled": "#eceef0",
    "text_disabled": "#a3a9ae",
    "accent": "#2b6cb0",
    "accent_light": "#3d85d0",
    "border": "#c2c7cc",
    "flyout": "#e2e5e8",
    "nav_icon": "#1e2124",
    "on_accent": "#ffffff",
    "mode_active": "#000000",
}
C = dict(DARK)  # the colours of the current theme
_dark = True


def set_theme(dark: bool):
    """Every colour and icon drawn after this call comes from the dark or the light theme."""
    global _dark
    _dark = dark
    C.clear()
    C.update(DARK if dark else LIGHT)

def style_sheet() -> str:
    """The style of the remote window at the interface size."""
    return f"""
#remote {{ background: {C["window"]}; }}
#remote QLabel {{ color: {C["text"]}; background: transparent; }}
#nav {{ background: {C["bar"]}; }}
#nav QLabel {{ color: {C["text"]}; font-size: {px(18)}px; }}
#bar {{ background: {C["bar"]}; }}
#separator {{ background: {C["text_dim"]}; }}
QToolButton {{ border: none; background: transparent; }}
#nav QToolButton:hover, #bar QToolButton:hover, #plain:hover {{ background: {C["bar_hover"]}; }}
#nav QToolButton:disabled {{ background: transparent; }}
QPushButton {{ background: {C["tile"]}; color: {C["text"]}; border: none; font-size: {px(16)}px; }}
QPushButton:hover {{ background: {C["tile_hover"]}; }}
QPushButton:pressed {{ background: {C["tile_pressed"]}; }}
QPushButton:checked {{ background: {C["accent"]}; color: {C["on_accent"]}; }}
QPushButton:disabled {{ background: {C["tile_disabled"]}; color: {C["text_disabled"]}; }}
QDialogButtonBox QPushButton {{ padding: {px(5)}px {px(16)}px; min-width: {px(60)}px; margin-left: {px(8)}px; }}
#tile {{ font-size: {px(13)}px; text-align: left; padding-left: {px(10)}px; }}
#modelist {{ background: transparent; color: {C["text_dim"]}; border: none; outline: none; font-size: {px(14)}px; }}
#modelist::item:hover {{ color: {C["text"]}; }}  /* no other ::item rule: it would hide the active line's colour */
#modelist:disabled {{ color: {C["text_disabled"]}; }}
#pad {{ background: {C["tile"]}; border: 1px solid {C["border"]}; }}
#pad:hover {{ background: {C["tile_hover"]}; }}
#pad:pressed {{ background: {C["tile_pressed"]}; }}
#flyout {{ background: {C["flyout"]}; border: 1px solid {C["border"]}; }}
#flyout QLabel {{ color: {C["text"]}; background: transparent; }}
QSlider::groove:horizontal {{ height: {px(4)}px; background: {C["border"]}; }}
QSlider::sub-page:horizontal {{ background: {C["accent_light"]}; }}
QSlider::handle:horizontal {{ background: {C["text"]}; width: {px(10)}px; margin: {-px(10)}px 0; }}
QSlider::handle:horizontal:disabled, QSlider::sub-page:horizontal:disabled {{ background: {C["border"]}; }}
"""


# Used only when the icons in art/ are missing: a receiver front panel.
FALLBACK_ICON = ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">'
                 '<rect x="2" y="15" width="60" height="34" rx="4" fill="#2b2f33" stroke="#aab2b7" stroke-width="2"/>'
                 '<circle cx="11" cy="32" r="6" fill="#d5dade"/><circle cx="53" cy="32" r="6" fill="#d5dade"/>'
                 '<rect x="20" y="25" width="24" height="14" rx="1.5" fill="#4fc3f7"/></svg>')


def dark_theme(tray: bool = False) -> bool:
    """True when the desktop is dark. On Windows the tray follows the taskbar's own theme; everything else follows
    Qt's colour scheme, or, when Qt does not know it, the brightness of the window colour."""
    if WINDOWS and tray:
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, PERSONALIZE_KEY) as key:
                return winreg.QueryValueEx(key, "SystemUsesLightTheme")[0] == 0
        except OSError:
            pass  # an older Windows without the setting
    scheme = QGuiApplication.styleHints().colorScheme()
    if scheme != Qt.ColorScheme.Unknown:
        return scheme == Qt.ColorScheme.Dark
    return QGuiApplication.palette().window().color().lightness() < 128


def icon_path(kind: str, dark: bool) -> Path:
    """Kind "icon": art/denon-remote.svg, the application icon, in every theme (G-51). Kind "tray":
    art/denon-remote-tray-<dark|light>.svg; a missing tray icon gives way to the application icon."""
    application = ART / "denon-remote.svg"
    if kind != "tray":
        return application
    path = ART / f"denon-remote-tray-{'dark' if dark else 'light'}.svg"
    return path if path.exists() else application


def app_icon(path: Path, opacity: float = 1.0) -> QIcon:
    """An icon from an SVG in art/; the front panel drawing when it is missing or broken."""
    renderer = QSvgRenderer(str(path)) if path.exists() else QSvgRenderer()
    if not renderer.isValid():
        renderer = QSvgRenderer(QByteArray(FALLBACK_ICON.encode()))
    icon = QIcon()
    for size in (16, 22, 24, 32, 48, 64, 128, 256):
        pixmap = QPixmap(size, size)
        pixmap.fill(Qt.GlobalColor.transparent)
        painter = QPainter(pixmap)
        painter.setOpacity(opacity)
        renderer.render(painter)
        painter.end()
        icon.addPixmap(pixmap)
    return icon


def icon_file(name: str) -> Path:
    """art/icons-dark/<name>.svg or art/icons-light/<name>.svg, by the current theme."""
    return ART / f"icons-{'dark' if _dark else 'light'}" / f"{name}.svg"


def svg_pixmap(name: str, color: str, size: int) -> QPixmap:
    """An icon file in the given colour: its own colour (the theme's "icon") is swapped for it. Empty when
    missing."""
    scale = 3  # stays sharp on HiDPI screens
    pixmap = QPixmap(size * scale, size * scale)
    pixmap.fill(Qt.GlobalColor.transparent)
    try:
        svg = icon_file(name).read_text(encoding="utf-8")
    except (OSError, UnicodeDecodeError):
        return pixmap
    svg = re.sub(re.escape(C["icon"]), color, svg, flags=re.IGNORECASE)
    painter = QPainter(pixmap)
    QSvgRenderer(QByteArray(svg.encode())).render(painter)
    painter.end()
    return pixmap


def logo_pixmap(size: QSize, color: str, ratio: float) -> QPixmap:
    """The logo's drawing (not the empty canvas around it) in one colour, as large as fits size with its proportions
    kept, sharp at the screen's pixel ratio. Empty when the file is missing or broken."""
    renderer = QSvgRenderer(str(LOGO))
    if not renderer.isValid():
        return QPixmap()
    canvas = QPixmap(1024, 1024)  # large, so the drawing stays sharp after the crop
    canvas.fill(Qt.GlobalColor.transparent)
    painter = QPainter(canvas)
    renderer.render(painter)
    painter.end()
    drawn = QRegion(canvas.mask()).boundingRect()
    if drawn.isEmpty():
        return QPixmap()
    logo = canvas.copy(drawn).scaled(size * ratio, Qt.AspectRatioMode.KeepAspectRatio,
                                     Qt.TransformationMode.SmoothTransformation)
    painter = QPainter(logo)  # every drawn pixel takes the colour, its transparency stays
    painter.setCompositionMode(QPainter.CompositionMode.CompositionMode_SourceIn)
    painter.fillRect(logo.rect(), QColor(color))
    painter.end()
    logo.setDevicePixelRatio(ratio)
    return logo


def mode_dot(on: bool) -> QIcon:
    """The small dot before the active sound mode (white, black in the light theme); an empty one of the same size
    keeps the other names in line."""
    scale = 3  # drawn larger, so it stays round at every interface size
    pixmap = QPixmap(px(10) * scale, px(10) * scale)
    pixmap.fill(Qt.GlobalColor.transparent)
    if on:
        painter = QPainter(pixmap)
        painter.setRenderHint(QPainter.RenderHint.Antialiasing)
        painter.setPen(Qt.PenStyle.NoPen)
        painter.setBrush(QColor(C["mode_active"]))
        side = pixmap.width()
        painter.drawEllipse(QRectF(side * 0.2, side * 0.2, side * 0.6, side * 0.6))
        painter.end()
    return QIcon(pixmap)


def svg_icon(name: str, color: str = "", size: int = 0, checked: str = "") -> QIcon:
    size = size or px(24)
    icon = QIcon(svg_pixmap(name, color or C["icon"], size))
    if checked:
        icon.addPixmap(svg_pixmap(name, checked, size), QIcon.Mode.Normal, QIcon.State.On)
    return icon


class VolumeSlider(QSlider):
    """Jumps to wherever the track is clicked, and moves exactly one step per wheel notch."""

    def __init__(self, parent=None):
        super().__init__(Qt.Orientation.Horizontal, parent)
        self.setSingleStep(1)
        self.setPageStep(1)
        self.wheel_rest = 0

    def mousePressEvent(self, event):
        if event.button() == Qt.MouseButton.LeftButton:
            option = QStyleOptionSlider()
            self.initStyleOption(option)
            style = self.style()
            groove = style.subControlRect(QStyle.ComplexControl.CC_Slider, option,
                                          QStyle.SubControl.SC_SliderGroove, self)
            handle = style.subControlRect(QStyle.ComplexControl.CC_Slider, option,
                                          QStyle.SubControl.SC_SliderHandle, self)
            x = round(event.position().x())
            if not handle.contains(x, round(event.position().y())):
                span = groove.width() - handle.width()
                offset = x - groove.x() - handle.width() // 2
                self.setValue(QStyle.sliderValueFromPosition(self.minimum(), self.maximum(),
                                                             offset, span, option.upsideDown))
        # The handle is now under the pointer, so holding the button and moving drags it.
        super().mousePressEvent(event)

    def wheelEvent(self, event):
        self.wheel_rest += event.angleDelta().y()
        steps = int(self.wheel_rest / 120)  # touchpads send many small deltas
        self.wheel_rest -= steps * 120
        if steps:
            self.setValue(self.value() + steps)
        event.accept()


class VolumeFlyout(QWidget):
    """Hangs below the speaker icon.

    A Qt popup would grab the mouse and keyboard while open, which blocks screenshot
    tools such as Spectacle. This is a plain floating window instead, and the remote
    window closes it on an outside click, Esc, or when the app loses focus.
    """

    def __init__(self, parent):
        super().__init__(parent, Qt.WindowType.ToolTip)
        self.setObjectName("flyout")
        self.setAttribute(Qt.WidgetAttribute.WA_StyledBackground)
        self.setFixedSize(px(320), px(64))
        self.mute_button = QToolButton(self, objectName="plain", checkable=True)
        self.mute_button.setGeometry(px(10), px(10), px(44), px(44))
        self.mute_button.setIconSize(qsize(26))
        self.mute_button.setToolTip("Mute")
        self.slider = VolumeSlider(self)
        self.slider.setGeometry(px(62), px(10), px(190), px(44))
        self.label = QLabel("--", self)
        self.label.setGeometry(px(258), px(10), px(50), px(44))
        self.label.setStyleSheet(f"font-size: {px(20)}px;")
        self.label.setAlignment(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter)


class SizeFlyout(QWidget):
    """Stands above the size icon of the bottom bar: the interface size, 50% to 200% in steps of 5%.

    A plain floating window like VolumeFlyout, for the same reason."""

    def __init__(self, parent):
        super().__init__(parent, Qt.WindowType.ToolTip)
        self.setObjectName("flyout")
        self.setAttribute(Qt.WidgetAttribute.WA_StyledBackground)
        self.setFixedSize(px(260), px(64))
        self.slider = VolumeSlider(self)  # one step per wheel notch, jumps to a click on the track
        self.slider.setRange(SIZE_MIN // SIZE_STEP, SIZE_MAX // SIZE_STEP)  # one slider step is 5%
        self.slider.setGeometry(px(14), px(10), px(166), px(44))
        self.label = QLabel(self)
        self.label.setGeometry(px(186), px(10), px(60), px(44))
        self.label.setStyleSheet(f"font-size: {px(20)}px;")
        self.label.setAlignment(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter)

    def percent(self) -> int:
        return self.slider.value() * SIZE_STEP


def fill_mode_menu(menu: QMenu, state: State, with_groups: bool = False):
    """The receiver's own modes for the current input, the active one ticked."""
    menu.clear()
    for name in state.mode_options:
        action = menu.addAction(name, lambda n=name: state.select_mode_option(n))
        action.setCheckable(True)
        action.setChecked(name == state.mode_label)
    if not state.mode_options:
        menu.addAction("No modes reported yet").setEnabled(False)
    if with_groups:
        menu.addSeparator()
        for label, code in SOUND_MODES:
            menu.addAction(label, lambda c=code: state.set_mode(c))


class RemoteWindow(QWidget):
    address_requested = Signal()
    size_changed = Signal(int)  # a new interface size in percent, to be saved
    theme_changed = Signal(str)  # "dark" or "light", chosen with the theme button, to be saved
    restyled = Signal()  # built again in another theme or size: the other windows follow
    about_requested = Signal()

    def __init__(self, state: State, theme: str = ""):
        super().__init__()
        self.state = state
        self.theme_choice = theme  # "" follows the desktop
        set_theme(theme == "dark" if theme else dark_theme())
        self.zone_id = 1
        self.pending_volume: int | None = None
        self.more_menu: QMenu | None = None
        self.saver: PositionSaver | None = None
        self.setObjectName("remote")
        self.setAttribute(Qt.WidgetAttribute.WA_StyledBackground)
        self.setWindowTitle(TITLE)
        self._update_icon()
        QGuiApplication.styleHints().colorSchemeChanged.connect(self._on_desktop_theme)

        self.volume_timer = QTimer(self, singleShot=True, interval=VOLUME_SEND_MS)
        self.volume_timer.timeout.connect(self._flush_volume)
        self.volume_hold = QTimer(self, singleShot=True, interval=VOLUME_HOLD_MS)
        self.volume_hold.timeout.connect(self.refresh)  # catch up with anything held back
        # A new size is applied after the event that chose it, never inside the slider's own event.
        self.size_timer = QTimer(self, singleShot=True, interval=0)
        self.size_timer.timeout.connect(self._apply_size)
        QGuiApplication.instance().focusWindowChanged.connect(self._on_focus_window)
        QShortcut(QKeySequence(Qt.Key.Key_F1), self, self.about_requested.emit)

        self._build()
        state.changed.connect(self.refresh)
        state.info_changed.connect(self.rebuild)
        self.rebuild()

    def _build(self):
        """Every widget of the window, at the interface size."""
        self.setFixedSize(px(WINDOW_W), px(WINDOW_H))
        self.setStyleSheet(style_sheet())
        self._build_nav()
        self.pages = QStackedWidget(self)
        self.pages.setGeometry(0, px(NAV_H), px(WINDOW_W), px(BODY_H))
        self.main_page = QWidget()
        self.inputs_page = QWidget()
        for page in (self.main_page, self.inputs_page):
            self.pages.addWidget(page)
        self._build_main_page()
        self._build_inputs_page()
        self._build_flyout()
        self._build_size_flyout()
        self._build_bottom_bar()

    # Widget helpers. Coordinates below are window pixels measured from the design.
    def _label(self, parent, text, x, y, w, h, size, weight=400, align=None) -> QLabel:
        label = QLabel(text, parent)
        label.setGeometry(px(x), px(y - NAV_H), px(w), px(h))
        label.setStyleSheet(f"font-size: {px(size)}px; font-weight: {weight};")
        if align:
            label.setAlignment(align)
        return label

    def _button(self, parent, text, x, y, w, h, on_click) -> QPushButton:
        button = QPushButton(text, parent)
        button.setGeometry(px(x), px(y - NAV_H), px(w), px(h))
        button.clicked.connect(lambda: on_click())
        return button

    def _icon_button(self, parent, icon, cx, cy, size, on_click, tip="", color="") -> QToolButton:
        button = QToolButton(parent)
        button.setGeometry(px(cx - size // 2), px(cy - size // 2), px(size), px(size))
        button.setIcon(svg_icon(icon, color))
        button.setIconSize(qsize(24))
        button.setToolTip(tip)
        button.clicked.connect(lambda: on_click())
        return button

    def _build_nav(self):
        nav = QWidget(self, objectName="nav")
        nav.setAttribute(Qt.WidgetAttribute.WA_StyledBackground)
        nav.setGeometry(0, 0, px(WINDOW_W), px(NAV_H))
        self.page_buttons = []
        for index, (icon, cx, tip) in enumerate((("home", 37, "Home"), ("grid", 104, "Zones and sources"))):
            self.page_buttons.append(
                self._icon_button(nav, icon, cx, 22, 44, lambda i=index: self.show_page(i), tip, C["nav_icon"]))
        self.speaker_button = self._icon_button(nav, "speaker", 173, 22, 44, self.open_volume, "Volume",
                                                C["nav_icon"])
        line = QWidget(nav, objectName="separator")
        line.setAttribute(Qt.WidgetAttribute.WA_StyledBackground)
        line.setGeometry(px(223), px(11), px(1), px(22))
        self.nav_shortcuts: dict[str, QToolButton] = {}
        for icon, cx, code in (("disc", 273, "BD"), ("cable", 340, "SAT/CBL"), ("game", 409, "GAME1")):
            self.nav_shortcuts[code] = self._icon_button(
                nav, icon, cx, 22, 44, lambda c=code: self.state.set_source(self.zone_id, c), "", C["nav_icon"])
        self.source_label = QLabel(nav)
        self.source_label.setGeometry(px(440), 0, px(180), px(NAV_H))
        self.source_label.setAlignment(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter)
        self.nav_more = self._icon_button(nav, "more", 656, 22, 44, lambda: self._popup_more(self.nav_more),
                                          "More", C["nav_icon"])

    def _build_main_page(self):
        page = self.main_page
        self.power_button = QToolButton(page, objectName="plain", checkable=True)
        self.power_button.setGeometry(px(26), px(72 - NAV_H), px(46), px(46))
        self.power_button.setIcon(svg_icon("power", C["icon"], checked=C["accent_light"]))
        self.power_button.setIconSize(qsize(42))
        self.power_button.setToolTip("Power")
        self.power_button.clicked.connect(lambda on: self.state.set_power(self.zone_id, on))
        self.title = self._label(page, "", 88, 62, 420, 34, 24)
        self.zone_label = self._label(page, "Main", 88, 96, 420, 26, 18, 500)
        self._button(page, "Option", 532, 66, 120, 32, lambda: self._send("MNOPT"))
        self._button(page, "Info", 532, 106, 120, 32, lambda: self._send("MNINF"))
        self.model_photo = QLabel(page)  # the receiver's front, between the model name and Option/Info
        self.model_photo.setGeometry(px(266), px(69 - NAV_H), px(221), px(67))
        self.model_photo.setAlignment(Qt.AlignmentFlag.AlignCenter)

        self._label(page, "Favorites", 38, 155, 200, 22, 14)
        self.tiles: dict[str, QPushButton] = {}
        for index, (code, label, icon) in enumerate(FAVORITES):
            x, y = 44 + (index % 4) * 152, 186 + (index // 4) * 56
            button = self._button(page, f"  {label}", x, y, 140, 44,
                                  lambda c=code: self.state.set_source(self.zone_id, c))
            button.setObjectName("tile")
            button.setIcon(svg_icon(icon))
            button.setIconSize(qsize(22))
            self.tiles[code] = button

        self.main_only = QWidget(page)
        self.main_only.setGeometry(0, px(300 - NAV_H), px(WINDOW_W), px(WINDOW_H - BAR_H - 300))
        area = self.main_only

        def at(widget, x, y, w, h):
            widget.setGeometry(px(x), px(y - 300), px(w), px(h))
            return widget

        at(QLabel("Sound Mode", area), 86, 315, 200, 22).setStyleSheet(f"font-size: {px(14)}px;")
        for index, (label, code) in enumerate(MAIN_MODES):
            button = at(QPushButton(label, area), 90 + index * 128, 344, 120, 32)
            button.clicked.connect(lambda _c, c=code: self.state.set_mode(c))
        # Every mode the receiver offers for this input, one per line; a click selects it, the active one is lit.
        self.mode_list = at(QListWidget(area, objectName="modelist"), 235, 459, 285, 152)
        self.mode_list.setIconSize(qsize(10))
        self.mode_list.setSelectionMode(QAbstractItemView.SelectionMode.NoSelection)
        self.mode_list.setFocusPolicy(Qt.FocusPolicy.NoFocus)
        self.mode_list.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
        self.mode_list.setVerticalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)  # the wheel scrolls it
        self.mode_list.itemClicked.connect(lambda item: self.state.select_mode_option(item.text()))

        for icon, code, column, row in (("up", "MNCUP", 1, 0), ("left", "MNCLT", 0, 1), ("square", "MNENT", 1, 1),
                                        ("right", "MNCRT", 2, 1), ("down", "MNCDN", 1, 2)):
            button = at(QToolButton(area, objectName="pad"), 35 + column * 44, 476 + row * 44, 45, 45)
            button.setIcon(svg_icon(icon, C["text"]))
            button.setIconSize(qsize(22))
            button.setToolTip("Enter" if code == "MNENT" else "")
            button.clicked.connect(lambda _c, c=code: self._send(c))

        for icon, cx, cy, tip, action in (("repeat", 35, 472, "Refresh status", self.state.requery),
                                          ("gear", 167, 473, "Setup menu", self.state.toggle_setup_menu),
                                          ("back", 167, 612, "Back", lambda: self._send("MNRTN"))):
            button = self._icon_button(area, icon, cx, cy - 300, 30, action, tip, C["text"])
            button.setObjectName("plain")

        self.quick_buttons: list[QPushButton] = []
        for number in range(1, 5):
            button = at(QPushButton(f"Quick Select {number}", area), 532, 466 + (number - 1) * 40, 120, 32)
            button.setCheckable(True)
            button.setStyleSheet(f"font-size: {px(14)}px;")
            button.clicked.connect(lambda _c, n=number: self.state.quick_select(n))
            self.quick_buttons.append(button)

    def _build_inputs_page(self):
        self.input_group = QButtonGroup(self)
        self.zone_row: list[QPushButton] = []
        self.zone_power: dict[int, QToolButton] = {}
        for text, y in (("Zones", 56), ("Sources", 133), ("Sound Mode", 331)):
            self._label(self.inputs_page, text, 10, y, 200, 22, 15)
        self.mode_tiles: list[QPushButton] = []
        for index, (label, code) in enumerate(SOUND_MODES):
            button = self._tile(label, "speaker", index, 356, lambda c=code: self.state.set_mode(c))
            self.mode_tiles.append(button)

    def _tile(self, label, icon, index, top, on_click) -> QPushButton:
        button = self._button(self.inputs_page, f"  {label}", 16 + (index % 4) * 152,
                              top + (index // 4) * 52, 140, 44, on_click)
        button.setObjectName("tile")
        button.setIcon(svg_icon(icon, checked=C["on_accent"]))
        button.setIconSize(qsize(22))
        button.show()
        return button

    def _build_flyout(self):
        self.flyout = VolumeFlyout(self)
        self.mute_button = self.flyout.mute_button
        self.slider = self.flyout.slider
        self.volume_label = self.flyout.label
        self.mute_button.clicked.connect(lambda: self.state.toggle_mute(self.zone_id))
        self.slider.valueChanged.connect(self._on_slider)

    def _build_size_flyout(self):
        self.size_flyout = SizeFlyout(self)
        slider = self.size_flyout.slider
        slider.setValue(round(_scale * 100) // SIZE_STEP)
        self._show_size(slider.value())
        slider.valueChanged.connect(self._on_size_slider)
        slider.sliderReleased.connect(self.size_timer.start)

    def _show_size(self, value: int):
        self.size_flyout.label.setText(f"{value * SIZE_STEP}%")

    def _on_size_slider(self, value: int):
        self._show_size(value)
        if not self.size_flyout.slider.isSliderDown():  # a drag takes effect on release
            self.size_timer.start()

    def open_size(self):
        """The size icon opens its flyout above it, or closes it when it is already open."""
        if self.size_flyout.isVisible():
            self.close_size()
            return
        self.close_volume()
        button = self.size_button
        self.size_flyout.move(button.mapToGlobal(button.rect().topLeft()) - QPoint(0, self.size_flyout.height()))
        self.size_flyout.show()
        QApplication.instance().installEventFilter(self)

    def close_size(self):
        self.size_flyout.hide()
        if not self.flyout.isVisible():
            QApplication.instance().removeEventFilter(self)

    def _apply_size(self):
        """Build the window again at the size the slider shows; it keeps its place, page and zone."""
        percent = self.size_flyout.percent()
        if percent == round(_scale * 100):
            return
        set_size(percent)
        self._build_again()
        self.size_changed.emit(percent)

    def toggle_theme(self):
        """The theme button: the other theme, at once, remembered between starts."""
        self.theme_choice = "light" if _dark else "dark"
        self._use_theme(self.theme_choice == "dark")
        self.theme_changed.emit(self.theme_choice)

    def _on_desktop_theme(self, *_):
        """Without a choice of the theme button the window follows the desktop."""
        if not self.theme_choice and dark_theme() != _dark:
            self._use_theme(not _dark)

    def _use_theme(self, dark: bool):
        set_theme(dark)
        self._update_icon()
        self._build_again()

    def _build_again(self):
        """Build every part of the window again (new size or theme); it keeps its place, page, zone and open size
        flyout."""
        page = self.pages.currentIndex()
        reopen = self.size_flyout.isVisible()
        self.close_volume()
        self.close_size()
        self.input_group.deleteLater()
        self._delete(self.findChildren(QWidget, options=Qt.FindChildOption.FindDirectChildrenOnly))
        self._build()
        for part in self.findChildren(QWidget, options=Qt.FindChildOption.FindDirectChildrenOnly):
            if not part.isWindow():  # made in a window already shown: Qt keeps it hidden until told (not the flyouts)
                part.show()
        self.rebuild()
        self.show_page(page)
        if reopen:
            self.open_size()
        self.restyled.emit()

    def open_volume(self):
        """The speaker icon opens the flyout, or closes it when it is already open."""
        if self.flyout.isVisible():
            self.close_volume()
            return
        self.close_size()
        self.refresh()
        button = self.speaker_button
        self.flyout.move(button.mapToGlobal(button.rect().bottomLeft()))
        self.flyout.show()
        QApplication.instance().installEventFilter(self)

    def close_volume(self):
        self.flyout.hide()
        if not self.size_flyout.isVisible():
            QApplication.instance().removeEventFilter(self)

    def eventFilter(self, watched, event):
        """While a flyout is open: close it on clicks elsewhere; Esc and arrows act on it."""
        if self.size_flyout.isVisible():
            kind = event.type()
            if kind == QEvent.Type.MouseButtonPress and isinstance(watched, QWidget):
                if watched.window() is not self.size_flyout and watched is not self.size_button:
                    self.close_size()
            elif kind == QEvent.Type.KeyPress and isinstance(watched, QWidget):
                key = event.key()
                if key == Qt.Key.Key_Escape:
                    self.close_size()
                    return True
                steps = {Qt.Key.Key_Right: 1, Qt.Key.Key_Left: -1}
                if key in steps:
                    slider = self.size_flyout.slider
                    slider.setValue(slider.value() + steps[key])
                    return True
        elif self.flyout.isVisible():
            kind = event.type()
            if kind == QEvent.Type.MouseButtonPress and isinstance(watched, QWidget):
                if watched.window() is not self.flyout and watched is not self.speaker_button:
                    self.close_volume()
            elif kind == QEvent.Type.KeyPress and isinstance(watched, QWidget):
                key = event.key()
                if key == Qt.Key.Key_Escape:
                    self.close_volume()
                    return True
                steps = {Qt.Key.Key_Right: 1, Qt.Key.Key_Up: 1, Qt.Key.Key_Left: -1, Qt.Key.Key_Down: -1}
                if key in steps and self.slider.isEnabled():
                    self.slider.setValue(self.slider.value() + steps[key])
                    return True
        return super().eventFilter(watched, event)

    def _on_focus_window(self, window):
        # Focus left the app (another app was clicked): close like a popup would.
        if window is None and self.flyout.isVisible():
            self.close_volume()
        if window is None and self.size_flyout.isVisible():
            self.close_size()

    def _build_bottom_bar(self):
        bar = self.bar = QWidget(self, objectName="bar")
        bar.setAttribute(Qt.WidgetAttribute.WA_StyledBackground)
        bar.setGeometry(0, px(WINDOW_H - BAR_H), px(WINDOW_W), px(BAR_H))
        self.theme_button = self._icon_button(bar, "theme", 270, 24, 44, self.toggle_theme,
                                              "Light theme" if _dark else "Dark theme")
        self.size_button = self._icon_button(bar, "size", 332, 24, 44, self.open_size, "Interface size")
        self._icon_button(bar, "receiver", 394, 24, 44, self.state.receiver.reconnect, "Reconnect to the receiver")
        self.zone_menu_button = self._icon_button(bar, "tower", 462, 24, 44, self._popup_zones, "Zone")
        self._icon_button(bar, "cast", 530, 24, 44, lambda: self.state.set_source(self.zone_id, "NET"), "HEOS Music")
        self._icon_button(bar, "gear", 598, 24, 44, self.address_requested.emit, "Receiver address")
        self.bar_more = self._icon_button(bar, "more", 656, 24, 44, lambda: self._popup_more(self.bar_more), "More")

    def _send(self, message: str):
        self.state.receiver.send(message)

    def show_page(self, index: int):
        self.pages.setCurrentIndex(index)
        self.bar.setVisible(index == 0)  # the design has no bottom bar on the second page

    def _popup_more(self, anchor):
        if self.more_menu:
            self.more_menu.popup(anchor.mapToGlobal(anchor.rect().bottomLeft()))

    def _popup_zones(self):
        menu = QMenu(self)
        for zone in self.state.info.zones:
            action = menu.addAction(zone.name, lambda z=zone.id: self.set_zone(z))
            action.setCheckable(True)
            action.setChecked(zone.id == self.zone_id)
        menu.popup(self.zone_menu_button.mapToGlobal(self.zone_menu_button.rect().topLeft()))

    def _show_model_photo(self, model: str):
        """The photo of the model, as high as its place and centred in it; the logo in the theme's dim text colour
        for a model without a photo; empty while there is no model."""
        path = model_picture(model) if model else None
        photo = QPixmap(str(path)) if path else QPixmap()
        ratio = self.model_photo.devicePixelRatioF()  # sharp on HiDPI screens
        if model and not path:
            photo = logo_pixmap(self.model_photo.size(), C["text_dim"], ratio)
        elif not photo.isNull():
            photo = photo.scaled(self.model_photo.size() * ratio, Qt.AspectRatioMode.KeepAspectRatio,
                                 Qt.TransformationMode.SmoothTransformation)
            photo.setDevicePixelRatio(ratio)
        self.model_photo.setPixmap(photo)

    @staticmethod
    def _delete(widgets):
        for widget in widgets:
            widget.setParent(None)
            widget.deleteLater()

    def rebuild(self):
        """Refresh everything that depends on what the receiver says it has."""
        info = self.state.info
        self.title.setText(info.model or "Searching for receiver…")
        self._show_model_photo(info.model)
        if self.zone_id not in [z.id for z in info.zones]:
            self.zone_id = 1

        # Favourite tiles and shortcuts carry the receiver's own input names.
        for code, tile in self.tiles.items():
            tile.setText(f"  {self.state.source_label(code)}")
        for code, button in self.nav_shortcuts.items():
            button.setToolTip(self.state.source_label(code))

        self._delete(self.zone_row + list(self.zone_power.values()))
        self.zone_row, self.zone_power = [], {}
        for index, zone in enumerate(info.zones):
            x = 16 + index * 172
            button = self._button(self.inputs_page, zone.name, x, 82, 120, 32,
                                  lambda z=zone.id: self.set_zone(z))
            button.setCheckable(True)
            button.setProperty("zone", zone.id)
            button.show()
            self.zone_row.append(button)
            power = self._icon_button(self.inputs_page, "power", x + 140, 98 - NAV_H, 34, lambda: None,
                                      f"{zone.name} power", C["icon"])
            power.setObjectName("plain")
            power.setCheckable(True)
            power.setIcon(svg_icon("power", C["text_dim"], checked=C["accent_light"]))
            power.clicked.connect(lambda on, z=zone.id: self.state.set_power(z, on))
            power.show()
            self.zone_power[zone.id] = power

        self._rebuild_inputs()
        self.refresh()

    def _rebuild_inputs(self):
        buttons = self.input_group.buttons()
        for button in buttons:
            self.input_group.removeButton(button)
        self._delete(buttons)
        bit = 1 << (self.zone_id - 1)
        selectors = [s for s in self.state.info.selectors if s.zones & bit][:12]  # three rows fit
        for index, selector in enumerate(selectors):
            button = self._tile(selector.name, SOURCE_ICONS.get(selector.id, "auxiliary"), index, 156,
                                lambda s=selector.id: self.state.set_source(self.zone_id, s))
            button.setCheckable(True)
            button.setProperty("selector", selector.id)
            self.input_group.addButton(button)

    def set_zone(self, zone_id: int):
        self.zone_id = zone_id
        self.pending_volume = None
        self.volume_timer.stop()
        self.volume_hold.stop()
        self._rebuild_inputs()
        self.refresh()

    def _on_slider(self, value: int):
        raw = value * 2  # one slider step is always 1.0
        self.pending_volume = raw
        self.volume_hold.start()
        self.volume_label.setText(self.state.format_volume(raw))
        if not self.volume_timer.isActive():
            self.volume_timer.start()

    def _flush_volume(self):
        if self.pending_volume is not None:
            self.state.set_volume(self.zone_id, self.pending_volume)
            self.pending_volume = None

    def refresh(self):
        state, zone_id = self.state, self.zone_id
        zone = state.zone(zone_id)
        online = state.online
        on = online and state.power.get(zone_id, False)
        main_on = online and state.power.get(1, False)

        self.power_button.setEnabled(online)
        self.power_button.setChecked(on)
        self.zone_label.setText(zone.name if zone else "Main")
        if not online:
            self.title.setText(state.info.model or "Searching for receiver…")
        if not online:
            self.source_label.setText("Not connected")
        elif not on:
            self.source_label.setText("Standby")
        else:
            self.source_label.setText(state.source_name(zone_id))

        in_use = {canonical_source(s.id) for s in state.info.selectors}
        for code, tile in self.tiles.items():
            tile.setEnabled(on and canonical_source(code) in in_use)
        for code, button in self.nav_shortcuts.items():
            button.setEnabled(on)

        raw = state.volume.get(zone_id)
        self.slider.setEnabled(on and raw is not None)
        self.mute_button.setEnabled(on)
        muted = state.muted.get(zone_id, False)
        self.mute_button.setChecked(muted)
        self.mute_button.setIcon(svg_icon("mute" if muted else "speaker"))
        if zone and zone.vol_max and self.slider.maximum() != zone.vol_max:
            self.slider.blockSignals(True)
            self.slider.setMaximum(zone.vol_max)
            self.slider.blockSignals(False)
        busy = (self.slider.isSliderDown() or self.volume_hold.isActive()
                or self.pending_volume is not None)
        if raw is None:
            self.volume_label.setText("--")
        elif not busy:
            self.slider.blockSignals(True)
            self.slider.setValue(raw // 2)
            self.slider.blockSignals(False)
            self.volume_label.setText(state.format_volume(raw))

        for button in self.zone_row:
            button.setChecked(button.property("zone") == zone_id)
        for button in self.input_group.buttons():
            button.setEnabled(on)
            button.setChecked(state.same_source(zone_id, button.property("selector")))
        for zone_key, power in self.zone_power.items():
            power.setEnabled(online)
            power.setChecked(online and state.power.get(zone_key, False))
        for button in self.mode_tiles:
            button.setEnabled(zone_id == 1 and main_on)
        for number, button in enumerate(self.quick_buttons, start=1):
            button.setChecked(state.quick == number)

        self.main_only.setEnabled(zone_id == 1 and main_on)
        self._fill_mode_list(state)

    def _fill_mode_list(self, state: State):
        names = list(state.mode_options)
        lit_before = self.active_mode()
        rebuilt = names != [self.mode_list.item(i).text() for i in range(self.mode_list.count())]
        if rebuilt:  # a new list starts at the top
            self.mode_list.clear()
            self.mode_list.addItems(names)
            for i in range(self.mode_list.count()):
                self.mode_list.item(i).setSizeHint(QSize(0, px(22)))
                self.mode_list.item(i).setIcon(mode_dot(False))  # room for the dot on every line keeps the names in line
        for i in range(self.mode_list.count()):
            item = self.mode_list.item(i)
            active = item.text() == state.mode_label
            item.setData(Qt.ItemDataRole.UserRole, active)
            # Only the active line has its own colour and the dot; the others follow the style (grey, hover, disabled).
            item.setData(Qt.ItemDataRole.ForegroundRole, QColor(C["mode_active"]) if active else None)
            item.setIcon(mode_dot(active))
            if active and (rebuilt or item.text() != lit_before):  # only then: it never fights the user's scrolling
                self.mode_list.scrollToItem(item)

    def active_mode(self) -> str:
        """The lit line of the sound mode list, "" when none is."""
        return next((self.mode_list.item(i).text() for i in range(self.mode_list.count())
                     if self.mode_list.item(i).data(Qt.ItemDataRole.UserRole)), "")

    def setVisible(self, visible: bool):
        if visible and not self.isVisible() and self.saver:
            self.saver.place(self)
        super().setVisible(visible)

    def _leave(self, then):
        """Run then() once the position is safely stored."""
        if self.saver and self.isVisible():
            self.saver.capture(self.pos(), then)
        else:
            then()

    def quit(self):
        # exit(), not quit(): quit() first asks every window to close and gives up when one refuses, and this window
        # always refuses (closing hides it to the tray); with a dialog open the app then kept running.
        self._leave(lambda: QApplication.exit(0))

    def _update_icon(self):
        """The app icon of the window's theme, dark or light."""
        self.setWindowIcon(app_icon(icon_path("icon", _dark)))

    def bring_forward(self):
        """Show the window in front, whether it was hidden in the tray, minimised or behind other windows."""
        if self.isMinimized():
            self.showNormal()
        self.show()
        self.raise_()
        self.activateWindow()

    def toggle(self):
        if self.isVisible() and self.isActiveWindow():
            self._leave(self.hide)
        else:
            self.show()
            self.raise_()
            self.activateWindow()

    def hideEvent(self, event):
        self.close_volume()
        super().hideEvent(event)

    def closeEvent(self, event):
        event.ignore()
        self._leave(self.hide)


# --- tray ---------------------------------------------------------------------

class Tray(QObject):
    def __init__(self, state: State, window: RemoteWindow, on_address, on_about=None, parent=None):
        super().__init__(parent)
        self.state, self.window = state, window
        self.look = None
        self.icon = QSystemTrayIcon(self)
        self.icon.activated.connect(self._on_activated)

        self.menu = QMenu()
        self.show_action = self.menu.addAction("Show remote", window.toggle)
        self.menu.addSeparator()
        self.power_action = self.menu.addAction("Power")
        self.power_action.setCheckable(True)
        self.power_action.triggered.connect(lambda on: state.set_power(1, on))
        self.mute_action = self.menu.addAction("Mute")
        self.mute_action.setCheckable(True)
        self.mute_action.triggered.connect(lambda: state.toggle_mute(1))
        self.input_menu = self.menu.addMenu("Input")
        self.mode_menu = self.menu.addMenu("Sound mode")
        self.mode_menu.aboutToShow.connect(lambda: fill_mode_menu(self.mode_menu, state, with_groups=True))
        fill_mode_menu(self.mode_menu, state, with_groups=True)
        self.quick_menu = self.menu.addMenu("Quick Select")
        for number in range(1, 5):
            self.quick_menu.addAction(f"Quick Select {number}", lambda n=number: state.quick_select(n))
        self.dimmer_action = self.menu.addAction("Display dimmer", lambda: state.receiver.send("DIM SEL"))
        self.input_actions = QActionGroup(self)
        self.menu.addSeparator()
        self.autostart_action = self.menu.addAction("Start at login")
        self.autostart_action.setCheckable(True)
        self.autostart_action.triggered.connect(self._set_autostart)
        self.menu.aboutToShow.connect(self._show_autostart)  # the file may change outside the app (install.sh)
        self._show_autostart()
        self.menu.addAction("Receiver address…", on_address)
        if on_about:
            self.menu.addAction("About…", on_about)
        self.menu.addAction("Quit", window.quit)
        self.icon.setContextMenu(self.menu)

        state.changed.connect(self.refresh)
        state.info_changed.connect(self.rebuild)
        self.refresh()
        self.icon.show()

    def _show_autostart(self):
        self.autostart_action.setChecked(autostart_enabled())

    def _set_autostart(self, on: bool):
        error = set_autostart(on)
        self._show_autostart()  # the tick always shows what is really set
        if error:
            self.icon.showMessage(APP_NAME, f"Could not change starting at login: {error}",
                                  QSystemTrayIcon.MessageIcon.Warning)

    def rebuild(self):
        self.input_menu.clear()
        for action in self.input_actions.actions():
            self.input_actions.removeAction(action)
        for selector in self.state.info.selectors:
            if selector.zones & 1:
                action = QAction(selector.name, self, checkable=True)
                action.setData(selector.id)
                action.triggered.connect(lambda _c, s=selector.id: self.state.set_source(1, s))
                self.input_actions.addAction(action)
                self.input_menu.addAction(action)
        self.refresh()

    def _on_activated(self, reason):
        if reason == QSystemTrayIcon.ActivationReason.Trigger:
            self.window.toggle()
        elif reason == QSystemTrayIcon.ActivationReason.MiddleClick:
            self.state.toggle_mute(1)

    def refresh(self):
        state = self.state
        on = state.online and state.power.get(1, False)
        muted = state.muted.get(1, False)

        # The tray uses its own icon, drawn for its small size; the tooltip carries the state.
        if not state.online:
            text = "Not connected"
        elif not on:
            text = f"{state.info.model or 'Receiver'}: standby"
        else:
            volume = "muted" if muted else state.format_volume(state.volume.get(1))
            text = f"{state.info.model}\n{state.source_name()} · {volume}\n{state.mode_name()}"
        if self.look is None:
            self.update_look()
            QGuiApplication.styleHints().colorSchemeChanged.connect(self.update_look)
        self.icon.setToolTip(text)

        self.power_action.setEnabled(state.online)
        self.power_action.setChecked(on)
        for item in (self.mute_action, self.input_menu, self.mode_menu, self.quick_menu, self.dimmer_action):
            item.setEnabled(on)
        self.mute_action.setChecked(muted)
        for action in self.input_actions.actions():
            action.setChecked(state.same_source(1, action.data()))

    def update_look(self, *_):
        """The tray icon of the current theme, dark or light (on Windows: the taskbar's theme)."""
        self.look = icon_path("tray", dark_theme(tray=True))
        self.icon.setIcon(app_icon(self.look))


# --- about box and updates ------------------------------------------------------

REPOSITORY_PAGE = "https://github.com/rob-vandenberg/denon-remote"
RELEASES_ADDRESS = "https://api.github.com/repos/rob-vandenberg/denon-remote/releases?per_page=100"
# The file of each install kind in a release, as build.sh names them.
PACKAGE_ENDINGS = {"deb": "-amd64.deb", "rpm": "-x86_64.rpm", "setup": "-x64-setup.exe"}
INSTALLED_PROGRAM = "/opt/denon-remote/denon-remote"  # where the .deb and the .rpm put the program
DPKG_RECORD = Path("/var/lib/dpkg/info/denon-remote.list")
CHECK_EVERY_S = 24 * 60 * 60  # the automatic check: daily (the owner, Q7)
FIRST_CHECK_MS = 10_000       # the first automatic check, after the start
HOUR_MS = 60 * 60 * 1000      # and after that it looks every hour whether a day has passed
NETWORK_WAIT_MS = 30_000
LARGEST_ANSWER = 4 * 1024 * 1024
LOOK_AGAIN_MS = 1000          # how often a found update looks whether the remote window is on screen
ABOUT_SIZE = (689, 496)       # the About box's first and smallest size at 100% (APPLICATION-REQUIREMENTS 6.1)
UPDATE_TEXT_W = 420           # the width of the update window's text at 100%
OFFERED = ("available", "downloading", "downloaded", "installing", "installed")
# After the update: wait until this copy has ended (at most two minutes), then start the new version; a copy started
# earlier would only bring this one forward.
RESTART_SCRIPT = ('i=0; while kill -0 "$1" 2>/dev/null; do i=$((i+1)); [ "$i" -gt 600 ] && exit 0; sleep 0.2; done; '
                  'exec "$2"')


def version_numbers(text) -> tuple | None:
    """x.y.z as three numbers, compared number by number; None for anything else."""
    match = re.fullmatch(r"(\d+)\.(\d+)\.(\d+)", text.strip()) if isinstance(text, str) else None
    return tuple(int(part) for part in match.groups()) if match else None


def version_text(numbers: tuple) -> str:
    return ".".join(str(number) for number in numbers)


def release_file(asset) -> dict | None:
    """A downloadable file of a release: its name, address, size and GitHub's SHA-256 fingerprint; None when any is
    missing or odd."""
    if not isinstance(asset, dict):
        return None
    name, url, size, digest = (asset.get(key) for key in ("name", "browser_download_url", "size", "digest"))
    if not isinstance(name, str) or not name or "/" in name or "\\" in name or name.startswith("."):
        return None
    if not isinstance(url, str) or not url.startswith("https://") or not isinstance(size, int) or size <= 0:
        return None
    if not isinstance(digest, str) or not re.fullmatch(r"sha256:[0-9a-f]{64}", digest):
        return None
    return {"name": name, "url": url, "size": size, "sha256": digest[len("sha256:"):]}


def newest_update(releases, kind: str, running: tuple, skipped: tuple | None = None) -> dict | None:
    """The newest release above the running version that carries the file of this install kind; drafts,
    pre-releases and the skipped version are left out."""
    ending = PACKAGE_ENDINGS.get(kind)
    best = None
    if not ending or not isinstance(releases, list):
        return None
    for release in releases:
        if not isinstance(release, dict) or release.get("draft") or release.get("prerelease"):
            continue
        version = version_numbers(release.get("tag_name"))
        # A skipped version, and every version below it, is passed over.
        if version is None or version <= running or (skipped and version <= skipped) \
                or (best and version <= best["version"]):
            continue
        file = next((found for found in map(release_file, release.get("assets") or [])
                     if found and found["name"].endswith(ending)), None)
        if file:
            page = release.get("html_url")
            page = page if isinstance(page, str) and page.startswith(REPOSITORY_PAGE + "/releases/") else ""
            best = {"version": version, "page": page, **file}
    return best


def install_kind() -> str:
    """How this copy was installed: "deb", "rpm", "setup" (Windows), or "" when not by an installer."""
    if "__compiled__" not in globals():
        return ""  # run from the source or installed by install.sh
    program = Path(QCoreApplication.applicationFilePath()).resolve()
    if WINDOWS:
        return "setup" if (program.parent / "unins000.exe").exists() else ""
    if str(program) != INSTALLED_PROGRAM:
        return ""
    if DPKG_RECORD.exists():
        return "deb"
    try:
        query = subprocess.run(["rpm", "-q", "--quiet", APP_ID], capture_output=True, timeout=5)
    except (OSError, subprocess.SubprocessError):
        return ""
    return "rpm" if query.returncode == 0 else ""


def install_command(kind: str, path: str) -> list[str]:
    """The system's own package tool, started through pkexec, which asks for the password itself."""
    pkexec = shutil.which("pkexec")
    tools = {"deb": [("apt-get", ["install", "-y", path])],
             "rpm": [("dnf", ["install", "-y", path]), ("zypper", ["--non-interactive", "install", path]),
                     ("rpm", ["-U", path])]}
    for tool, arguments in tools.get(kind, []):
        found = shutil.which(tool)
        if pkexec and found:
            return [pkexec, found, *arguments]
    return []


def fingerprint(path: str) -> str:
    digest = hashlib.sha256()
    try:
        with open(path, "rb") as handle:
            for block in iter(lambda: handle.read(1 << 20), b""):
                digest.update(block)
    except OSError:
        return ""
    return digest.hexdigest()


def licence_text() -> str:
    """The text of LICENSE, exactly as the file holds it: one line per paragraph, so it wraps with the window."""
    try:
        return (Path(__file__).resolve().parent / "LICENSE").read_text(encoding="utf-8")
    except (OSError, UnicodeDecodeError):
        return ""


# Chrono IP Scanner's colours (its dark and light palettes), for the About box and the update window.
CHRONO_LIGHT = {"Window": "#eef1f4", "WindowText": "#1b1f24", "Base": "#ffffff", "AlternateBase": "#f5f7f9",
                "Text": "#1b1f24", "PlaceholderText": "#78828c", "Button": "#e3e8ed", "ButtonText": "#1b1f24",
                "BrightText": "#ffffff", "Highlight": "#2f72b5", "HighlightedText": "#ffffff", "Link": "#1b5fa5",
                "LinkVisited": "#6b429c", "ToolTipBase": "#fbfbe6", "ToolTipText": "#1b1f24", "Light": "#ffffff",
                "Midlight": "#f3f5f7", "Mid": "#b5bdc5", "Dark": "#8e98a2", "Shadow": "#6a737c", "Accent": "#2f72b5"}
CHRONO_DARK = {"Window": "#2a2e33", "WindowText": "#e6e9ec", "Base": "#1e2226", "AlternateBase": "#25292e",
               "Text": "#e6e9ec", "PlaceholderText": "#89939d", "Button": "#363b41", "ButtonText": "#e6e9ec",
               "BrightText": "#ffffff", "Highlight": "#3b7dc0", "HighlightedText": "#ffffff", "Link": "#70aeee",
               "LinkVisited": "#b294e0", "ToolTipBase": "#3a4047", "ToolTipText": "#e6e9ec", "Light": "#464c53",
               "Midlight": "#393e44", "Mid": "#22262a", "Dark": "#191c20", "Shadow": "#121417", "Accent": "#3b7dc0"}


def chrono_palette(dark: bool) -> QPalette:
    palette = QPalette()
    for role, color in (CHRONO_DARK if dark else CHRONO_LIGHT).items():
        palette.setColor(getattr(QPalette.ColorRole, role), QColor(color))
    for role in (QPalette.ColorRole.WindowText, QPalette.ColorRole.Text, QPalette.ColorRole.ButtonText):
        palette.setColor(QPalette.ColorGroup.Disabled, role, QColor("#737b83" if dark else "#9aa2aa"))
    return palette


# The About box's mandatory colours (APPLICATION-REQUIREMENTS 6.1), dark and light.
ABOUT_DARK = {"window": "#2B2D30", "text": "#E8E8E8", "field": "#1F2124", "border": "#222427", "handle": "#707173",
              "button_top": "#4B4E52", "button_bottom": "#404347", "link": "#5A88B5", "outline": "#212224",
              "selection": "#3D81C9", "selected": "#FFFFFF"}
ABOUT_LIGHT = {"window": "#EFEFEF", "text": "#1C1C1C", "field": "#FFFFFF", "border": "#B8B8B8", "handle": "#A4A4A4",
               "button_top": "#FEFEFE", "button_bottom": "#E4E4E4", "link": "#5E8ABE", "outline": "#AFAFAF",
               "selection": "#2D6FB8", "selected": "#FFFFFF"}
_arrows = {}


def arrow_file(direction: str, color: str) -> str:
    """A small arrow for the About box's scroll bar, written once to a temporary folder (a style sheet needs a file)."""
    key = (direction, color)
    if key not in _arrows:
        if not _arrows:
            folder = tempfile.mkdtemp(prefix="denon-remote-")
            atexit.register(shutil.rmtree, folder, True)
            _arrows["folder"] = folder
        points = "1,7 5,3 9,7" if direction == "up" else "1,3 5,7 9,3"
        path = Path(_arrows["folder"]) / f"{direction}-{color.lstrip('#')}.svg"
        path.write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 10 10"><polygon points="{points}" '
                        f'fill="{color}"/></svg>', encoding="utf-8")
        _arrows[key] = path.as_posix()
    return _arrows[key]


class LicenceView(QPlainTextEdit):
    """The licence text: read only; Home and End go to the start and the end of the whole text."""
    def keyPressEvent(self, event):
        if event.key() == Qt.Key.Key_Home:
            self.moveCursor(QTextCursor.MoveOperation.Start)
        elif event.key() == Qt.Key.Key_End:  # through the cursor: the text is laid out down to its end first
            self.moveCursor(QTextCursor.MoveOperation.End)
        else:
            super().keyPressEvent(event)


def chrono_look(window: QWidget):
    """Chrono IP Scanner's look on a dialog: Qt's Fusion style, its colours of the current theme, and the system font
    at the interface size. The remote window keeps its own style."""
    fusion = window.findChild(QStyle, "fusion")
    if fusion is None:  # the window owns its style, so it lives exactly as long as the window
        fusion = QStyleFactory.create("Fusion")
        fusion.setObjectName("fusion")
        fusion.setParent(window)
    for widget in (window, *window.findChildren(QWidget)):
        widget.setStyle(fusion)  # a style is not passed on to the children
    our_colours(window, chrono_palette(_dark))
    for box in window.findChildren(QDialogButtonBox):  # the desktop's icons follow the desktop, not our theme
        for button in box.buttons():
            button.setIcon(QIcon())
    font = QFont(QApplication.font())
    if font.pointSizeF() > 0:
        font.setPointSizeF(font.pointSizeF() * _scale)
    else:  # a system font given in pixels
        font.setPixelSize(max(1, round(font.pixelSize() * _scale)))
    window.setFont(font)


def our_colours(window: QWidget, palette: QPalette):
    """Our theme's colours on the window and on each of its parts by name: a part never takes Qt's colours, which
    follow the desktop (a light desktop gave black text in the dark theme)."""
    for widget in (window, *window.findChildren(QWidget)):
        widget.setPalette(palette)


def link(address: str, text: str) -> str:
    """A link in chrono's link colour of the current theme."""
    return f'<a href="{address}" style="color: {(CHRONO_DARK if _dark else CHRONO_LIGHT)["Link"]};">{text}</a>'


def spacing(layout, room):
    """12 pixels around, 24 above the buttons (the spacing of the chrono programs): room is the spacer before them."""
    layout.setContentsMargins(px(12), px(12), px(12), px(12))
    room.changeSize(0, max(0, px(24) - max(layout.spacing(), 0)), QSizePolicy.Policy.Minimum,
                    QSizePolicy.Policy.Fixed)
    layout.invalidate()


class Updater(QObject):
    """Finds a newer version on GitHub, downloads it, checks its fingerprint and installs it."""
    state_changed = Signal()
    progress_changed = Signal()
    offered = Signal(bool)    # an update was found; True when asked for by hand
    quit_requested = Signal()  # the app must close: Restart, or the Windows setup takes over

    def __init__(self, config: dict, save, kind: str | None = None, parent=None):
        super().__init__(parent)
        self.config, self.save = config, save
        self.kind = install_kind() if kind is None else kind
        self.state, self.message, self.problem = "idle", "", ""
        self.offer: dict | None = None
        self.by_hand = False
        self.reply: QNetworkReply | None = None
        self.part = None
        self.hasher = None
        self.broken = False
        self.progress = 0.0
        self.downloaded_path = ""
        self.process: QProcess | None = None
        self.restart_after_quit = False
        self.network = QNetworkAccessManager(self)
        self.hourly = QTimer(self, interval=HOUR_MS)
        self.hourly.timeout.connect(lambda: self.check(False))
        QCoreApplication.instance().aboutToQuit.connect(self._after_quit)

    def _store(self):
        """Saved where possible: a full disk or a read-only settings folder never stops the update."""
        try:
            self.save()
        except OSError as error:
            print(f"Could not save the settings: {error}", file=sys.stderr)

    def start_automatic_checks(self):
        QTimer.singleShot(FIRST_CHECK_MS, self, lambda: self.check(False))
        self.hourly.start()

    def new_version(self) -> str:
        return version_text(self.offer["version"]) if self.offer else ""

    def download_folder(self) -> str:
        return QDir.toNativeSeparators(str(Path(self.downloaded_path).parent)) if self.downloaded_path else ""

    def _available_text(self) -> str:
        return f"Denon Remote {self.new_version()} is available. You have version {project_version()}."

    def _downloaded_text(self) -> str:
        return f"The update to Denon Remote {self.new_version()} was downloaded and checked: it is complete and unchanged."

    def _set(self, state: str, message: str = "", problem: str = ""):
        self.state, self.message, self.problem = state, message, problem
        self.state_changed.emit()

    def _request(self, address: str) -> QNetworkRequest:
        request = QNetworkRequest(QUrl(address))
        # Nothing about the person: the program's name and version only.
        request.setHeader(QNetworkRequest.KnownHeaders.UserAgentHeader, f"Denon-Remote/{project_version()}")
        request.setRawHeader(b"Accept", b"application/vnd.github+json")
        request.setTransferTimeout(NETWORK_WAIT_MS)
        return request

    def _due(self) -> bool:
        last = self.config.get("update_checked")
        if isinstance(last, bool) or not isinstance(last, (int, float)):
            return True
        passed = time.time() - last
        return passed >= CHECK_EVERY_S or passed < 0  # a clock set back never stops the check

    def check(self, by_hand: bool):
        if self.state == "checking":
            if by_hand and not self.by_hand:  # an automatic check runs: its answer is shown as one by hand
                self.by_hand = True
                self._set("checking", "Looking for a newer version…")
            return
        if self.state in OFFERED:
            if by_hand:  # an update found earlier waits: it comes forward again
                self.offered.emit(True)
            return
        if not self.kind:
            if by_hand:
                self._set("not_installed", "This copy of Denon Remote was not installed from a package, so it cannot "
                                           f"update itself. It is version {project_version()}.")
            return
        if not by_hand and not self._due():
            return
        self.by_hand = by_hand
        self._set("checking", "Looking for a newer version…" if by_hand else "")
        reply = self.reply = self.network.get(self._request(RELEASES_ADDRESS))
        reply.finished.connect(lambda: self._answered(reply))

    def _answered(self, reply: QNetworkReply):
        reply.deleteLater()
        asked = self.by_hand
        body = bytes(reply.read(LARGEST_ANSWER + 1))
        status = reply.attribute(QNetworkRequest.Attribute.HttpStatusCodeAttribute) or 0
        try:
            releases = json.loads(body)
        except ValueError:
            releases = None
        if reply.error() != QNetworkReply.NetworkError.NoError or len(body) > LARGEST_ANSWER \
                or not isinstance(releases, list):
            # An automatic check says nothing and is tried again later.
            if status >= 400:
                why = f"GitHub did not answer the question (error {status}). Try again later."
            elif status:
                why = "GitHub could not be reached: the answer was not GitHub's. Try again later."
            else:
                why = "GitHub could not be reached. Is this computer connected to the internet?"
            self._set("unreachable" if asked else "idle", why if asked else "")
            return
        self.answer(releases, asked)

    def answer(self, releases, by_hand: bool):
        self.config["update_checked"] = time.time()
        self._store()
        running = version_numbers(project_version()) or (0, 0, 0)
        # A skipped version is only kept from the automatic check.
        skipped = None if by_hand else version_numbers(self.config.get("update_skipped"))
        self.offer = newest_update(releases, self.kind, running, skipped)
        if self.offer:
            self._set("available", self._available_text())
            self.offered.emit(by_hand)
        elif by_hand:
            self._set("current", f"You have the newest version, {project_version()}.")
        else:
            self._set("idle")

    def skip(self):
        if self.offer:
            self.config["update_skipped"] = self.new_version()
            self._store()
        self.put_aside()

    def put_aside(self):
        if self.state in ("installing", "installed"):
            return
        self.stop_download()
        self.offer = None
        self._set("idle")

    def download(self):
        if not self.offer or self.state not in ("available", "downloaded"):
            return
        folder = QStandardPaths.writableLocation(QStandardPaths.StandardLocation.DownloadLocation) or QDir.homePath()
        self.downloaded_path = str(Path(folder) / self.offer["name"])
        try:
            Path(folder).mkdir(parents=True, exist_ok=True)
            self.part = open(self.downloaded_path + ".part", "wb")
        except OSError:
            self.downloaded_path = ""
            self._set("available", self.message, f"The update could not be saved in "
                      f"{QDir.toNativeSeparators(folder)}. Choose Download to try again.")
            return
        self.hasher = hashlib.sha256()
        self.broken = False
        self.progress = 0.0
        self.progress_changed.emit()
        self._set("downloading", f"Downloading Denon Remote {self.new_version()}…")
        reply = self.reply = self.network.get(self._request(self.offer["url"]))
        reply.readyRead.connect(lambda: self._chunk(reply))
        reply.finished.connect(lambda: self._finish_download(reply))

    def _chunk(self, reply: QNetworkReply):
        if not self.offer or self.part is None or self.broken:
            return  # put aside (Cancel) while the download ran
        data = bytes(reply.readAll())
        try:
            if self.part.tell() + len(data) > self.offer["size"]:
                raise OSError("larger than GitHub said")
            self.part.write(data)
            self.part.flush()  # a full disk shows here, not only at the end
        except OSError:
            self.broken = True
            reply.abort()
            return
        self.hasher.update(data)
        self.progress = self.part.tell() / self.offer["size"]
        self.progress_changed.emit()

    def stop_download(self):
        if self.reply is not None and self.state == "downloading":
            self.reply.abort()

    def _finish_download(self, reply: QNetworkReply):
        reply.deleteLater()
        if self.part is None:
            return
        part_path = self.part.name
        size = self.part.tell()
        try:
            self.part.close()
        except OSError:
            self.broken = True
        self.part = None
        if not self.offer:
            Path(part_path).unlink(missing_ok=True)
            return
        stopped = reply.error() == QNetworkReply.NetworkError.OperationCanceledError and not self.broken
        complete = reply.error() == QNetworkReply.NetworkError.NoError and not self.broken \
            and size == self.offer["size"]
        offered = self._available_text()
        if not complete:
            Path(part_path).unlink(missing_ok=True)
            self.downloaded_path = ""
            if stopped:
                problem = "The download was stopped. Nothing was installed."
            elif self.broken:
                problem = ("The download did not complete: the update could not be written, so check the free space "
                           "in your Downloads folder. Nothing was installed. Choose Download to try again.")
            else:
                problem = "The download did not complete. Nothing was installed. Choose Download to try again."
            self._set("available", offered, problem)
            return
        if self.hasher.hexdigest() != self.offer["sha256"]:
            Path(part_path).unlink(missing_ok=True)
            self.downloaded_path = ""
            self._set("available", offered, "The downloaded file does not match GitHub's fingerprint, so it was not "
                                             "kept and nothing was installed. Choose Download to try again.")
            return
        try:
            os.replace(part_path, self.downloaded_path)
        except OSError:
            Path(part_path).unlink(missing_ok=True)
            self.downloaded_path = ""
            self._set("available", offered,
                      "The update could not be saved. Nothing was installed. Choose Download to try again.")
            return
        self.progress = 1.0
        self.progress_changed.emit()
        self._set("downloaded", self._downloaded_text())

    def install(self):
        if self.state != "downloaded" or not self.offer:
            return
        if fingerprint(self.downloaded_path) != self.offer["sha256"]:  # still exactly the file that was checked
            self._set("available", self._available_text(), "The update has changed since it was checked, so it was "
                                                           "not installed. Choose Download to download it again.")
            return
        if WINDOWS:
            # The setup starts through Windows, which asks for an administrator where needed; then the app closes,
            # and the setup starts the new version.
            try:
                os.startfile(self.downloaded_path)
            except OSError:
                self._set("downloaded", self.message,
                          "The setup could not be started. It is still in its folder; choose Install to try again.")
                return
            self._set("installing", f"Closing Denon Remote so the setup of {self.new_version()} can install it…")
            self.quit_requested.emit()
            return
        command = install_command(self.kind, self.downloaded_path)
        if not command:
            self._set("downloaded", self.message, "This system's software installer could not be found. The update is "
                                                  "still in its folder; choose Install to try again.")
            return
        process = self.process = QProcess(self)
        process.finished.connect(lambda code, status: self._installed(
            status == QProcess.ExitStatus.NormalExit and code == 0, code, bytes(process.readAllStandardError())))
        process.errorOccurred.connect(lambda error: error == QProcess.ProcessError.FailedToStart
                                      and self._installed(False, -1, b""))
        self._set("installing", "Installing the update… your system may ask for its password.")
        process.start(command[0], command[1:])

    def _installed(self, succeeded: bool, code: int, errors: bytes):
        if self.state != "installing":
            return
        if not succeeded:
            # 126: the password dialog was closed. A cancelled password is a normal event: Install can be tried again.
            lines = [line.strip() for line in errors.decode("utf-8", "replace").splitlines() if line.strip()]
            details = "" if code == 126 or not lines else lines[-1]
            text = (f"The update was not installed: {details}. It is still in its folder; choose Install to try again."
                    if details else
                    "The update was not installed. It is still in its folder; choose Install to try again.")
            self._set("downloaded", self._downloaded_text(), text)
            return
        self._set("installed", f"Denon Remote was updated to {self.new_version()}. Restart it to use the new version.")

    def restart(self):
        self.restart_after_quit = True
        self.quit_requested.emit()

    def _after_quit(self):
        if self.restart_after_quit and not WINDOWS:
            subprocess.Popen(["/bin/sh", "-c", RESTART_SCRIPT, "denon-remote-restart", str(os.getpid()),
                              INSTALLED_PROGRAM], start_new_session=True)


class UpdateWindow(QDialog):
    """Update available: the version, the release notes, Download, Skip this update and Cancel; then the download,
    Install, and Restart or Close."""

    def __init__(self, updater: Updater, parent: QWidget | None = None):
        super().__init__(parent)
        self.updater = updater
        self.message, self.notes, self.folder, self.problem = QLabel(), QLabel(), QLabel(), QLabel()
        for label in (self.message, self.problem):
            label.setTextFormat(Qt.TextFormat.PlainText)
            label.setWordWrap(True)
        for label in (self.notes, self.folder):
            label.setTextFormat(Qt.TextFormat.RichText)
            label.setTextInteractionFlags(Qt.TextInteractionFlag.LinksAccessibleByMouse
                                          | Qt.TextInteractionFlag.LinksAccessibleByKeyboard)
            label.linkActivated.connect(lambda address: QDesktopServices.openUrl(
                QUrl(address) if address.startswith("https://") else QUrl.fromLocalFile(address)))
        self.progress = QProgressBar()
        self.progress.setRange(0, 1000)
        self.buttons = QDialogButtonBox()
        self.skip_button = self.buttons.addButton("Skip this update", QDialogButtonBox.ButtonRole.ResetRole)
        self.download_button = self.buttons.addButton("Download", QDialogButtonBox.ButtonRole.AcceptRole)
        self.stop_button = self.buttons.addButton("Stop", QDialogButtonBox.ButtonRole.ActionRole)
        self.install_button = self.buttons.addButton("Install", QDialogButtonBox.ButtonRole.AcceptRole)
        self.restart_button = self.buttons.addButton("Restart", QDialogButtonBox.ButtonRole.AcceptRole)
        self.close_button = self.buttons.addButton("Cancel", QDialogButtonBox.ButtonRole.RejectRole)
        self.skip_button.clicked.connect(self._skip)
        self.download_button.clicked.connect(updater.download)
        self.stop_button.clicked.connect(updater.stop_download)
        self.install_button.clicked.connect(updater.install)
        self.restart_button.clicked.connect(updater.restart)
        self.close_button.clicked.connect(self.reject)
        layout = QVBoxLayout(self)
        for part in (self.message, self.notes, self.folder, self.progress, self.problem):
            layout.addWidget(part)
        layout.addSpacing(0)
        self.room = layout.itemAt(layout.count() - 1).spacerItem()
        layout.addWidget(self.buttons)
        updater.state_changed.connect(self.show_state)
        updater.progress_changed.connect(lambda: self.progress.setValue(int(updater.progress * 1000)))
        self.restyle()

    def restyle(self):
        chrono_look(self)
        spacing(self.layout(), self.room)
        for label in (self.message, self.problem):
            label.setFixedWidth(px(UPDATE_TEXT_W))
        self.show_state()

    def show_quietly(self):
        """Shown without taking the keyboard from someone who is typing."""
        self.setAttribute(Qt.WidgetAttribute.WA_ShowWithoutActivating, True)
        self.show()
        self.setAttribute(Qt.WidgetAttribute.WA_ShowWithoutActivating, False)

    def _skip(self):
        self.updater.skip()
        self.hide()

    def show_state(self):
        updater, state = self.updater, self.updater.state
        if state not in OFFERED:
            self.hide()
            return
        version = updater.new_version()
        self.setWindowTitle("Denon Remote was updated" if state == "installed" else
                            "Update downloaded" if state in ("downloaded", "installing") else "Update available")
        self.message.setText(updater.message)
        page = updater.offer["page"] if updater.offer else ""
        self.notes.setText(link(page, f"What is new in Denon Remote {version} (on GitHub)") if page else "")
        self.notes.setVisible(bool(page) and state in ("available", "downloading"))
        folder = updater.download_folder()
        self.folder.setText(link(folder, f"Saved in {folder}") if folder else "")
        self.folder.setVisible(bool(folder) and state in ("downloaded", "installing"))
        self.progress.setVisible(state == "downloading")
        self.problem.setText(updater.problem)
        self.problem.setVisible(bool(updater.problem))
        self.skip_button.setVisible(state == "available")
        self.download_button.setVisible(state == "available")
        self.stop_button.setVisible(state == "downloading")
        self.install_button.setVisible(state in ("downloaded", "installing"))
        self.install_button.setEnabled(state == "downloaded")
        self.restart_button.setVisible(state == "installed" and not WINDOWS)
        # Cancel before the download is done, Close after; nothing to close while the system installs.
        cancel = state in ("available", "downloading")
        self.close_button.setText("Cancel" if cancel else "Close")
        self.close_button.setIcon(self.style().standardIcon(QStyle.StandardPixmap.SP_DialogCancelButton if cancel
                                                            else QStyle.StandardPixmap.SP_DialogCloseButton))
        self.close_button.setEnabled(state != "installing")
        first = {"available": self.download_button, "downloaded": self.install_button,
                 "installed": self.restart_button}.get(state)
        for button in (self.download_button, self.install_button, self.restart_button):
            button.setDefault(button is first)
            button.setAutoDefault(button is first)
        if first is not None and self.isActiveWindow():
            first.setFocus()
        self.layout().activate()
        self.setFixedSize(self.sizeHint())

    def reject(self):
        state = self.updater.state
        if state == "installing":
            return  # the system's installer is at work
        if state != "installed":  # after the install the new version runs at the next start
            self.updater.put_aside()
        super().reject()


class AboutBox(QDialog):
    """The icon, the name and version, the copyright, the repository link, the licence, Check for update and Close."""

    def __init__(self, updater: Updater, config: dict, save, parent: QWidget | None = None):
        super().__init__(parent)
        # A window with its own frame buttons, as every resizable window.
        self.setWindowFlags(Qt.WindowType.Window | Qt.WindowType.WindowTitleHint
                            | Qt.WindowType.WindowMaximizeButtonHint | Qt.WindowType.WindowCloseButtonHint)
        self.updater, self.config, self.save = updater, config, save
        self.setWindowTitle("About Denon Remote")
        self.icon = QLabel()
        self.name = name = QLabel(f"Denon Remote {project_version()}".strip())
        self.copyright = QLabel("Copyright © 2026 Rob Vandenberg")
        self.page = QLabel()
        self.page.setTextFormat(Qt.TextFormat.RichText)
        self.page.setOpenExternalLinks(True)
        # The three lines stand exactly as tall as the icon: the name level with its top, the link with its bottom.
        self.words = QWidget()  # held at the icon's height in restyle(), so a small window never squeezes it
        words = QVBoxLayout(self.words)
        words.setContentsMargins(0, 0, 0, 0)
        words.setSpacing(0)
        for part in (name, self.copyright, self.page):
            if part is not name:
                words.addStretch(1)  # the gaps share whatever the icon's height leaves
            words.addWidget(part)
        self.top = QHBoxLayout()
        self.top.addWidget(self.icon, 0, Qt.AlignmentFlag.AlignTop)
        self.top.addWidget(self.words, 1, Qt.AlignmentFlag.AlignTop)
        self.licence = LicenceView(licence_text())
        self.licence.setReadOnly(True)
        self.licence.setVerticalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
        self.licence.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
        # The scroll bar stands outside the text box, 6 pixels beside it, always shown, and moves with the text.
        self.scroll = QScrollBar(Qt.Orientation.Vertical)
        inner = self.licence.verticalScrollBar()
        inner.rangeChanged.connect(lambda low, high: (self.scroll.setRange(low, high),
                                                      self.scroll.setPageStep(inner.pageStep())))
        inner.valueChanged.connect(self.scroll.setValue)
        self.scroll.valueChanged.connect(inner.setValue)
        self.field = QHBoxLayout()
        self.field.addWidget(self.licence, 1)
        self.field.addWidget(self.scroll)
        self.check_button = QPushButton("Check for update")
        self.check_button.clicked.connect(lambda: updater.check(True))  # always checks
        self.answer = QLabel()
        self.answer.setTextFormat(Qt.TextFormat.PlainText)
        self.answer.setWordWrap(True)
        self.close_button = close = QPushButton("Close")
        close.clicked.connect(self.accept)
        self.check_button.setAutoDefault(False)
        close.setDefault(True)
        self.buttons = buttons = QHBoxLayout()
        buttons.addWidget(self.check_button)
        buttons.addWidget(self.answer)
        buttons.addStretch(1)
        buttons.addWidget(close)
        layout = QVBoxLayout(self)
        layout.addLayout(self.top)
        layout.addLayout(self.field, 1)
        layout.addSpacing(0)
        self.room = layout.itemAt(layout.count() - 1).spacerItem()
        layout.addLayout(buttons)
        updater.state_changed.connect(self.show_answer)
        self.restyle()
        self.resize(px(ABOUT_SIZE[0]), px(ABOUT_SIZE[1]))
        stored = self.config.get("about")
        self.placed = isinstance(stored, str) and self.restoreGeometry(QByteArray.fromBase64(stored.encode()))
        self.show_answer()

    def restyle(self):
        """The theme and interface size of the moment, as APPLICATION-REQUIREMENTS 6.1 sets them at 100%."""
        chrono_look(self)
        c = ABOUT_DARK if _dark else ABOUT_LIGHT
        self.setStyleSheet(f"""
QPushButton {{ color: {c["text"]}; border: 1px solid {c["outline"]}; border-radius: {px(3)}px;
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 {c["button_top"]}, stop:1 {c["button_bottom"]}); }}
QPushButton:pressed {{
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 {c["button_bottom"]}, stop:1 {c["button_top"]}); }}
QPushButton:disabled {{ color: {c["handle"]}; }}
QPlainTextEdit {{ background: {c["field"]}; color: {c["text"]}; border: 1px solid {c["border"]};
    selection-background-color: {c["selection"]}; selection-color: {c["selected"]}; }}
QScrollBar:vertical {{ background: {c["field"]}; border: 1px solid {c["border"]}; width: {px(18)}px;
    margin: {px(18)}px 0 {px(18)}px 0; }}
QScrollBar::handle:vertical {{ background: {c["handle"]}; min-height: {px(24)}px; margin: {px(3)}px; }}
QScrollBar::sub-line:vertical {{ subcontrol-origin: margin; subcontrol-position: top; height: {px(18)}px;
    background: {c["field"]}; border: 1px solid {c["border"]}; }}
QScrollBar::add-line:vertical {{ subcontrol-origin: margin; subcontrol-position: bottom; height: {px(18)}px;
    background: {c["field"]}; border: 1px solid {c["border"]}; }}
QScrollBar::up-arrow:vertical {{ image: url("{arrow_file("up", c["text"])}"); width: {px(10)}px; height: {px(10)}px; }}
QScrollBar::down-arrow:vertical {{ image: url("{arrow_file("down", c["text"])}"); width: {px(10)}px;
    height: {px(10)}px; }}
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {{ background: none; }}
""")
        # After the style sheet: setting a style sheet again brings back the palette and font of its first polish.
        palette = self.palette()
        for role, key in (("Window", "window"), ("WindowText", "text"), ("Base", "field"), ("Text", "text"),
                          ("ButtonText", "text"), ("Highlight", "selection"), ("HighlightedText", "selected"),
                          ("Link", "link")):
            palette.setColor(getattr(QPalette.ColorRole, role), QColor(c[key]))
        our_colours(self, palette)
        font = QFont(QApplication.font())
        font.setPointSizeF(11 * _scale)
        for widget in (self, *self.findChildren(QWidget)):  # each part: a polished part keeps its old font
            widget.setFont(font)
        large = QFont(font)
        large.setBold(True)
        large.setPointSizeF(11 * 1.4 * _scale)
        self.name.setFont(large)
        self.licence.document().setDocumentMargin(px(12) - 1)  # with the frame's own pixel: 12 inside the border
        self.check_button.setFixedSize(px(150), px(36))
        self.close_button.setFixedSize(px(100), px(36))
        self.answer.setFixedWidth(px(360))
        self.buttons.setSpacing(px(16))  # the answer stands 16 pixels after Check for update
        self.licence.setMinimumSize(px(629), px(302))
        self.scroll.setFixedWidth(px(18))
        self.field.setSpacing(px(6))
        self.top.setSpacing(px(18))  # 18 pixels between the icon and its lines
        self.layout().setSpacing(px(18))  # and between the icon's row and the licence; the buttons keep 24 above
        spacing(self.layout(), self.room)
        self.layout().setContentsMargins(px(18), px(18), px(18), px(18))  # the About box's wider margin
        self.setMinimumSize(px(ABOUT_SIZE[0]), px(ABOUT_SIZE[1]))
        self.page.setText(f'<a href="{REPOSITORY_PAGE}" style="color: {c["link"]};">{REPOSITORY_PAGE}</a>')
        # The icon is 80 pixels at the interface size, or as tall as the three lines when they need more; the
        # stretches between the lines take up the rest, so the lines end exactly at the icon's bottom.
        side = max(px(80), sum(label.sizeHint().height() for label in (self.name, self.copyright, self.page)))
        self.words.setFixedHeight(side)
        self.icon.setFixedSize(side, side)
        self.icon.setPixmap(app_icon(icon_path("icon", _dark)).pixmap(side, side))
        self.setWindowIcon(app_icon(icon_path("icon", _dark)))

    def show_answer(self):
        state = self.updater.state
        self.check_button.setEnabled(state != "checking")
        # A found update is offered in its own window; the box shows the other answers itself.
        own = state in ("checking", "current", "unreachable", "not_installed")
        self.answer.setText(self.updater.message if own else "")

    def done(self, result: int):
        self.config["about"] = bytes(self.saveGeometry().toBase64()).decode()
        try:
            self.save()
        except OSError as error:  # the box closes all the same
            print(f"Could not save the settings: {error}", file=sys.stderr)
        super().done(result)


# --- app ----------------------------------------------------------------------

def start_command() -> str:
    """The command that starts this same copy: the program, or Python with this file."""
    if "__compiled__" in globals():
        if WINDOWS:  # Qt knows the full path of the running program, whatever name it was started by
            return f'"{QDir.toNativeSeparators(QCoreApplication.applicationFilePath())}"'
        return f'"{os.path.abspath(sys.argv[0])}"'
    python = Path(sys.executable)
    if WINDOWS and python.with_name("pythonw.exe").exists():
        python = python.with_name("pythonw.exe")  # no console window at login
    return f'"{python}" "{Path(__file__).resolve()}"'


def autostart_enabled() -> bool:
    if WINDOWS:
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, RUN_KEY) as key:
                winreg.QueryValueEx(key, RUN_NAME)
            return True
        except OSError:
            return False
    return AUTOSTART_PATH.exists() or any(path.exists() for path in OLD_AUTOSTART_PATHS)


def set_windows_autostart(on: bool):
    with winreg.CreateKey(winreg.HKEY_CURRENT_USER, RUN_KEY) as key:
        if on:
            winreg.SetValueEx(key, RUN_NAME, 0, winreg.REG_SZ, start_command())
        else:
            try:
                winreg.DeleteValue(key, RUN_NAME)
            except FileNotFoundError:
                pass


def move_old_autostart():
    """An autostart entry of an old name becomes one of the current name, so it names the current menu entry."""
    if not WINDOWS and not AUTOSTART_PATH.exists() and any(path.exists() for path in OLD_AUTOSTART_PATHS):
        set_autostart(True)


def set_autostart(on: bool) -> str:
    """Start at login, or not: the autostart entry is a copy of the menu entry, or a small one of its own.

    Returns what went wrong, or "" when it worked."""
    try:
        if WINDOWS:
            set_windows_autostart(on)
            return ""
        if not on:
            for path in (AUTOSTART_PATH,) + OLD_AUTOSTART_PATHS:
                path.unlink(missing_ok=True)
            return ""
        menu_entry = QStandardPaths.locate(QStandardPaths.StandardLocation.ApplicationsLocation, f"{APP_ID}.desktop")
        if menu_entry:
            text = Path(menu_entry).read_text()
        else:  # started from the project folder: start this same copy
            text = (f"[Desktop Entry]\nType=Application\nName={APP_NAME}\nExec={start_command()}\nIcon={APP_ID}\n"
                    "Terminal=false\n")
        AUTOSTART_PATH.parent.mkdir(parents=True, exist_ok=True)
        AUTOSTART_PATH.write_text(text)
        for path in OLD_AUTOSTART_PATHS:  # only now: one entry, so the app is never started twice
            path.unlink(missing_ok=True)
    except OSError as error:
        print(f"Could not change starting at login: {error}", file=sys.stderr)
        return str(error)
    return ""


def load_config() -> dict:
    path = next((path for path in (CONFIG_PATH,) + OLD_CONFIG_PATHS if path.exists()), CONFIG_PATH)
    try:
        return json.loads(path.read_text())
    except (OSError, ValueError):
        return {}


def save_config(config: dict):
    CONFIG_PATH.parent.mkdir(parents=True, exist_ok=True)
    CONFIG_PATH.write_text(json.dumps(config, indent=2) + "\n")


class App(QObject):
    def __init__(self, host: str, port: int, show: bool):
        super().__init__()
        self.config = load_config()
        pinned = bool(host)
        self.receiver = Receiver(host or self.config.get("host", ""), port, self)
        self.receiver.card = self.config.get("card", "")
        self.state = State(self.receiver, self)
        self.state.device_info.connect(self._remember_device)
        set_size(valid_size(self.config.get("size")))
        self.window = RemoteWindow(self.state, valid_theme(self.config.get("theme")))
        self.window.size_changed.connect(self.store_size)
        self.window.theme_changed.connect(self.store_theme)
        self.window.saver = PositionSaver(self.config.get("window"), self.store_position, self)
        self.tray = Tray(self.state, self.window, self.ask_address, self.show_about, self)
        self.window.more_menu = self.tray.menu
        self.window.address_requested.connect(self.ask_address)
        self.window.about_requested.connect(self.show_about)
        self.window.restyled.connect(self._restyle)
        self.about: AboutBox | None = None
        self.update_window: UpdateWindow | None = None
        self.update_waiting = False
        self.updater = Updater(self.config, lambda: save_config(self.config), parent=self)
        self.updater.offered.connect(self.offer_update)
        self.updater.quit_requested.connect(self.window.quit)
        self.updater.start_automatic_checks()

        # Keep looking while offline, so a new DHCP address is picked up by itself.
        self.discovery = Discovery(self)
        self.discovery.found.connect(self.on_found)
        self.scan = QTimer(self, interval=RECONNECT_MS * 2)
        self.scan.timeout.connect(self._scan_tick)
        if not pinned:
            self.scan.start()
            self.discovery.probe()
        self.receiver.connect_now()
        if show:
            self.window.show()

    def _scan_tick(self):
        if not self.receiver.online:
            self.discovery.probe()

    def on_found(self, host: str):
        if self.receiver.online or host == self.receiver.host and self.receiver.socket.state() != \
                QAbstractSocket.SocketState.UnconnectedState:
            return
        saved_mac = self.config.get("mac")
        if not saved_mac:
            self._use_host(host)
            return

        def check(info: dict):  # only follow the receiver we already know
            if info.get("mac", "").upper() == saved_mac.upper() and not self.receiver.online:
                self._use_host(host)
        fetch_device_info(self.state.network, host, check)

    def _use_host(self, host: str):
        self.config["host"] = host
        save_config(self.config)
        self.receiver.set_host(host)

    def _remember_device(self, info: dict):
        changed = False
        for key in ("model", "mac"):
            if info.get(key) and self.config.get(key) != info[key]:
                self.config[key] = info[key]
                changed = True
        if self.config.get("host") != self.receiver.host:
            self.config["host"] = self.receiver.host
            changed = True
        # The card the receiver answers from (the info page's MAC address can be another card of the receiver).
        card = card_address(self.receiver.host, read_arp_table()) if LINUX else ""
        if card and self.config.get("card") != card:
            self.config["card"] = self.receiver.card = card
            changed = True
        if changed:
            save_config(self.config)

    def store_position(self, position: list[int]):
        self.config["window"] = position
        save_config(self.config)

    def store_size(self, percent: int):
        self.config["size"] = percent
        save_config(self.config)

    def store_theme(self, theme: str):
        self.config["theme"] = theme
        save_config(self.config)

    def show_about(self):
        """The About box: one at a time, brought forward when it is open already."""
        if self.about is None:
            self.about = AboutBox(self.updater, self.config, lambda: save_config(self.config))
            if not self.about.placed:  # the first time: centred on the remote window, or on the screen
                frame = self.window.frameGeometry() if self.window.isVisible() else \
                    QGuiApplication.primaryScreen().availableGeometry()
                self.about.move(frame.center() - self.about.rect().center())
        self.about.show()
        self.about.raise_()
        self.about.activateWindow()

    def offer_update(self, by_hand: bool):
        if self.update_window is None:
            self.update_window = UpdateWindow(self.updater)
        if by_hand:  # asked for in the About box: the About box closes and the update comes forward
            if self.about is not None:
                self.about.close()
            self.update_waiting = False
            self._centre(self.update_window)
            self.update_window.show()
            self.update_window.raise_()
            self.update_window.activateWindow()
            return
        if not self.update_window.isVisible():
            self.update_waiting = True
            self._offer_waiting_update()

    def _offer_waiting_update(self):
        """A found update waits until the remote window is on screen, and never takes the keyboard."""
        if not self.update_waiting or self.updater.state != "available":
            self.update_waiting = False
            return
        if not self.window.isVisible() or self.window.isMinimized() or QApplication.activeModalWidget():
            QTimer.singleShot(LOOK_AGAIN_MS, self, self._offer_waiting_update)
            return
        self.update_waiting = False
        self._centre(self.update_window)
        self.update_window.show_quietly()

    def _centre(self, window: QWidget):
        frame = self.window.frameGeometry() if self.window.isVisible() else \
            QGuiApplication.primaryScreen().availableGeometry()
        window.move(frame.center() - QPoint(window.sizeHint().width() // 2, window.sizeHint().height() // 2))

    def _restyle(self):
        for window in (self.about, self.update_window):
            if window is not None:
                window.restyle()

    def address_dialog(self) -> QInputDialog:
        """The question for the receiver's address, in the About box's look. It has no parent: as a child of the
        remote window it took that window's colours (white text on Windows' light grey dialog)."""
        dialog = QInputDialog()
        dialog.setWindowTitle(TITLE)
        dialog.setWindowIcon(app_icon(icon_path("icon", _dark)))  # without a parent it has no icon of its own
        dialog.setLabelText("Receiver IP address or hostname:")
        dialog.setTextValue(self.receiver.host)
        dialog.setWindowModality(Qt.WindowModality.ApplicationModal)
        chrono_look(dialog)
        self._centre(dialog)
        return dialog

    def ask_address(self):
        dialog = self.address_dialog()
        ok = dialog.exec() == QDialog.DialogCode.Accepted
        host = dialog.textValue().strip()
        dialog.deleteLater()
        if ok and host:
            self.config.pop("mac", None)  # a manual choice replaces the remembered receiver
            self.config.pop("model", None)
            self.config.pop("card", None)
            self.receiver.card = ""
            self._use_host(host)


def use_noto_sans(application: QApplication):
    """Noto Sans from the program's fonts folder becomes the font of the whole app, at the system's size. Without the
    files (a copy run from elsewhere) the system font stays."""
    families = []
    for name in ("NotoSans-Regular.ttf", "NotoSans-Bold.ttf"):
        font_id = QFontDatabase.addApplicationFont(str(FONTS / name))
        if font_id >= 0:
            families += QFontDatabase.applicationFontFamilies(font_id)
    if families:
        font = QFont(application.font())
        font.setFamily(families[0])
        application.setFont(font)


def qt_arguments() -> list[str]:
    """What Qt gets: the program name and -nograb, so an open drop-down or menu never takes the keyboard and mouse of
    the whole desktop (L-10). The app's own options are read from sys.argv."""
    return sys.argv[:1] + ["-nograb"]


def lock_folder() -> str:
    """Qt's runtime folder on Linux; on Windows the temp folder (there Qt names the home folder)."""
    if WINDOWS:
        return tempfile.gettempdir()
    return QStandardPaths.writableLocation(QStandardPaths.StandardLocation.RuntimeLocation) or tempfile.gettempdir()


# The running copy listens here; a second start says "show" and quits. One name per user.
INSTANCE_NAME = f"{APP_ID}-{getpass.getuser()}"
SHOW_MESSAGE = b"show"


def listen_for_show(window: RemoteWindow, name: str = INSTANCE_NAME) -> QLocalServer:
    """The running copy: bring the window forward whenever a second start asks."""
    server = QLocalServer(window)
    QLocalServer.removeServer(name)  # left behind by a copy that crashed; ours, since we hold the lock

    def on_connection():
        while server.hasPendingConnections():
            connection = server.nextPendingConnection()

            def on_read(c=connection):
                if SHOW_MESSAGE in bytes(c.readAll()):
                    window.bring_forward()
            connection.readyRead.connect(on_read)
            connection.disconnected.connect(connection.deleteLater)
            on_read()  # the message may have arrived before the connection was taken
    server.newConnection.connect(on_connection)
    if not server.listen(name):
        print(f"A second start cannot reach this one: {server.errorString()}", file=sys.stderr)
    return server


def ask_running_copy(name: str = INSTANCE_NAME) -> bool:
    """A second start: ask the running copy to bring its window forward. True when the request went out."""
    socket = QLocalSocket()
    socket.connectToServer(name)
    if not socket.waitForConnected(1000):
        return False
    socket.write(SHOW_MESSAGE)
    if socket.bytesToWrite():  # Windows writes to the pipe in the background: let it go out before quitting
        loop = QEventLoop()
        socket.bytesWritten.connect(loop.quit)
        QTimer.singleShot(1000, loop.quit)
        loop.exec()
    sent = socket.bytesToWrite() == 0
    socket.disconnectFromServer()
    return sent


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--host", default="", help="receiver address (default: find it automatically)")
    parser.add_argument("--port", type=int, default=PORT)
    parser.add_argument("--show", action="store_true", help="open the remote at startup")
    args = parser.parse_args()

    QApplication.setDesktopFileName(APP_ID)
    application = QApplication(qt_arguments())
    application.setApplicationName(APP_ID)
    application.setQuitOnLastWindowClosed(False)
    use_noto_sans(application)
    signal.signal(signal.SIGINT, signal.SIG_DFL)

    lock = QLockFile(os.path.join(lock_folder(), f"{APP_ID}.lock"))
    lock.setStaleLockTime(0)
    if not lock.tryLock(0):
        print(f"{APP_NAME} is already running.", file=sys.stderr)
        ask_running_copy()
        return 0

    move_old_autostart()
    app = App(args.host, args.port, args.show)
    server = listen_for_show(app.window)  # noqa: F841 (kept alive while the app runs)
    code = application.exec()
    del app
    return code


if __name__ == "__main__":
    sys.exit(main())
