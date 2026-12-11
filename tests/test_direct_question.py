"""Tests the direct question to the receiver's network card (ask_directly and what decides when it is sent).

Run from the project folder:  python3 -u tests/test_direct_question.py
"""
import os
import sys
import tempfile

os.environ["QT_QPA_PLATFORM"] = "offscreen"
os.environ["XDG_CONFIG_HOME"] = tempfile.mkdtemp()
os.environ["APPDATA"] = os.environ["XDG_CONFIG_HOME"]  # never the real settings
sys.path.insert(0, ".")
from PySide6.QtNetwork import QAbstractSocket  # noqa: E402
from PySide6.QtWidgets import QApplication  # noqa: E402

import denon_remote as o  # noqa: E402

# --- Version ------------------------------------------------------------
__version__ = "test_direct_question.py 1.0.50"

# --- Version history ----------------------------------------------------
# v1.0.50: Switching the network right on fails quietly when the program does not hold it
# v1.0.49: Initial: the card address from the system's table, the direct question, when it is sent

app = QApplication([])
fails = []


def check(name, ok):
    print(("ok   " if ok else "FAIL ") + name)
    if not ok:
        fails.append(name)


# --- the system's table ---------------------------------------------------------
TABLE = """IP address       HW type     Flags       HW address            Mask     Device
192.0.2.51        0x1         0x2         02:00:00:00:00:51     *        wlp3s0
192.0.2.52        0x1         0x0         00:00:00:00:00:00     *        wlp3s0
192.0.2.200       0x1         0x2         02:00:00:00:02:00     *        wlp3s0
"""
check("a complete entry gives the card address", o.card_address("192.0.2.51", TABLE) == "02:00:00:00:00:51")
check("an incomplete entry gives nothing", o.card_address("192.0.2.52", TABLE) == "")
check("no entry gives nothing", o.card_address("192.0.2.53", TABLE) == "")
check("an empty or unreadable table gives nothing", o.card_address("192.0.2.51", "") == "")

# --- the direct question ---------------------------------------------------------
frame = o.arp_request("02:00:00:00:00:76", "192.0.2.76", "02:00:00:00:00:51", "192.0.2.51")
check("the question goes to the receiver's card, not to everyone", frame[:6] == bytes.fromhex("020000000051"))
check("it comes from our card", frame[6:12] == bytes.fromhex("020000000076"))
check("it is an ARP request", frame[12:14] == b"\x08\x06" and frame[20:22] == b"\x00\x01")
check("it carries our address and asks for the receiver's",
      frame[22:28] == bytes.fromhex("020000000076") and frame[28:32] == bytes([192, 0, 2, 76])
      and frame[38:42] == bytes([192, 0, 2, 51]) and len(frame) == 42)

# --- when it is sent ---------------------------------------------------------------
sent = []
o.ask_directly = lambda ip, card: sent.append((ip, card)) or True
table = {"text": ""}
o.read_arp_table = lambda: table["text"]


class Socket:
    def __init__(self, state):
        self.value = state

    def state(self):
        return self.value


CONNECTING = QAbstractSocket.SocketState.ConnectingState
receiver = o.Receiver("192.0.2.51")
receiver.card = "02:00:00:00:00:51"
receiver.socket = Socket(CONNECTING)


def asks() -> bool:
    sent.clear()
    receiver._ask_directly()
    return sent == [("192.0.2.51", "02:00:00:00:00:51")]


check("asked while connecting, card known, system has no entry", asks())
table["text"] = TABLE
check("not asked when the system already knows the receiver", not asks())
table["text"] = ""
receiver.card = ""
check("not asked without a remembered card", not asks())
receiver.card = "02:00:00:00:00:51"
receiver.socket = Socket(QAbstractSocket.SocketState.UnconnectedState)
check("not asked when no attempt is under way", not asks())
receiver.socket = Socket(CONNECTING)
receiver.host = "receiver.local"
check("not asked for a host name (only an IP address has an entry)", not asks())
receiver.host = "192.0.2.51"
receiver.online = True
check("not asked while connected", not asks())

# --- without the network right --------------------------------------------------
import importlib  # noqa: E402
fresh = importlib.reload(o)
try:
    result = fresh.ask_directly("192.0.2.51", "02:00:00:00:00:51")
    ok = result is False or os.geteuid() == 0  # a normal user has no network right; root may send it
except Exception as error:  # noqa: BLE001
    ok, result = False, error
check(f"without the network right nothing is sent and nothing breaks ({result})", ok)

try:
    switched = fresh.switch_on_network_right()
    ok = switched is False or os.geteuid() == 0  # a normal user's Python holds no network right to switch on
except Exception as error:  # noqa: BLE001
    ok, switched = False, error
check(f"switching on a network right the program does not hold fails quietly ({switched})", ok)

print("\nALL OK" if not fails else f"\n{len(fails)} FAILED: {fails}")
sys.exit(1 if fails else 0)
