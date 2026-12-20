"""A simulated Denon receiver (control protocol + Deviceinfo.xml), so tests never touch the real one."""
import http.server
import socket
import socketserver
import threading
import time

# --- Version ------------------------------------------------------------
__version__ = "fake_receiver.py 0.0.18"

# --- Version history ----------------------------------------------------
# v0.0.18: A reply is written under a lock, so a push from the test never mixes with a reply from the fake's thread

SOURCES = ["BD", "TV", "SAT/CBL", "MPLAY", "GAME1", "AUX1", "CD", "AUX2", "PHONO", "TUNER", "NET"]
RENAMES = {"BD": "Blu-ray", "TV": "TV Audio", "SAT/CBL": "SHIELD", "MPLAY": "Media Player", "GAME1": "Game",
           "AUX1": "AUX1", "CD": "CD", "AUX2": "AUX2", "PHONO": "Phono", "TUNER": "Tuner"}
ACCEPTED_INPUTS = {"BD", "TV", "SAT/CBL", "MPLAY", "GAME", "AUX1", "CD", "AUX2", "PHONO", "TUNER", "NET"}
# The sound mode list the real AVC-X3900H offers for a Dolby Digital Plus signal, with the
# MS code it reports for each, and the direct commands that were found to select them.
MODE_LIST = [("Stereo", "STEREO"), ("Dolby Audio - Dolby Digital Plus", "DOLBY AUDIO-DD+"),
             ("Dolby Atmos/DSurr", "DOLBY AUDIO-DSUR"), ("DTS Neural:X", "NEURAL:X"),
             ("AURO Surround", "AURO2DSURR"), ("Multi Ch Stereo", "MCH STEREO"), ("Mono Movie", "MONO MOVIE")]
DIRECT = {"STEREO": 0, "MCH STEREO": 5, "MONO MOVIE": 6, "AURO2DSURR": 4, "DTS SURROUND": 3, "MOVIE": 2,
          "MUSIC": 0}
DEVICE_INFO = ("<?xml version='1.0'?><Device_Info><ModelName>AVC-X3900H</ModelName>"
               "<DeviceZones>2</DeviceZones><MacAddress>000678E95350</MacAddress></Device_Info>")


class Fake:
    def __init__(self):
        self.state = {"ZM": "ON", "MV": "50", "MU": "OFF", "SI": "SAT/CBL", "MS": "DOLBY AUDIO-DSUR",
                      "QUICK": "0", "Z2": "ON", "Z2SI": "SOURCE", "Z2MV": "40", "Z2MU": "OFF", "MNMEN": "OFF"}
        self.display = "ABS"
        self.mode_index = 2          # Dolby Atmos/DSurr
        self.ignore: set[str] = set()  # direct commands this "firmware" refuses
        self.in_game = False           # a game mode, which has its own short list
        self.received: list[tuple[float, str]] = []
        self.clients = []
        self.write_lock = threading.Lock()  # the test thread pushes while the fake's thread replies
        fake = self

        class Handler(socketserver.BaseRequestHandler):
            def handle(self):
                fake.clients.append(self.request)
                buffer = b""
                while True:
                    try:
                        data = self.request.recv(4096)
                    except OSError:
                        return
                    if not data:
                        return
                    buffer += data
                    while b"\r" in buffer:
                        line, buffer = buffer.split(b"\r", 1)
                        fake.on(self.request, line.decode())

        socketserver.ThreadingTCPServer.allow_reuse_address = True
        self.server = socketserver.ThreadingTCPServer(("127.0.0.1", 0), Handler)
        self.server.daemon_threads = True
        self.port = self.server.server_address[1]
        threading.Thread(target=self.server.serve_forever, daemon=True).start()

        class Info(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                body = DEVICE_INFO.encode() if self.path == "/goform/Deviceinfo.xml" else b""
                self.send_response(200 if body else 404)
                self.end_headers()
                self.wfile.write(body)

            def log_message(self, *args):
                pass

        self.http = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Info)
        self.http_port = self.http.server_address[1]
        threading.Thread(target=self.http.serve_forever, daemon=True).start()

    @property
    def commands(self) -> list[str]:
        return [m for _, m in self.received]

    def reply(self, conn, *lines):
        data = "".join(line + "\r" for line in lines).encode()
        # split every reply in two writes to exercise partial reads; the lock keeps the two together
        with self.write_lock:
            conn.sendall(data[:3])
            conn.sendall(data[3:])

    def mode_list(self, after_change=False):
        if after_change:
            # Like the real one: group-tagged lines that also carry other groups' entries.
            lines = [f"OPSMLALL MOV{i:02d}{'1' if i - 1 == self.mode_index else '0'}{name}"
                     for i, (name, _) in enumerate(MODE_LIST, 1)]
            return lines + ["OPSMLALL MUS080Stereo", "OPSMLALL MUS090Rock Arena"]
        if self.in_game:
            return ["OPSML 010Stereo", "OPSML 021Game Surround", "OPSML END"]
        return [f"OPSML {i:02d}{'1' if i - 1 == self.mode_index else '0'}{name}"
                for i, (name, _) in enumerate(MODE_LIST, 1)] + ["OPSML END"]

    def on(self, conn, m):
        self.received.append((time.monotonic(), m))
        s = self.state
        if m == "PW?":
            self.reply(conn, "PWON")
        elif m == "ZM?" or m in ("ZMON", "ZMOFF"):
            if m != "ZM?":
                s["ZM"] = m[2:]
            self.reply(conn, "ZM" + s["ZM"])
        elif m == "MV?":
            self.reply(conn, "MV" + s["MV"], "MVMAX 80")
        elif m.startswith("MV") and m[2:].isdigit():
            s["MV"] = m[2:]
            self.reply(conn, "MV" + s["MV"])
        elif m == "MU?" or m in ("MUON", "MUOFF"):
            if m != "MU?":
                s["MU"] = m[2:]
            self.reply(conn, "MU" + s["MU"])
        elif m == "SI?":
            self.reply(conn, "SI" + s["SI"])
        elif m.startswith("SI"):
            if m[2:] in ACCEPTED_INPUTS:  # like real firmware: GAME1 is listed but only GAME works
                s["SI"] = m[2:]
                self.reply(conn, "SI" + s["SI"])
        elif m == "MSQUICK ?":
            self.reply(conn, "MSQUICK" + s["QUICK"])
        elif m.startswith("MSQUICK"):
            s["QUICK"] = m[7:]
            self.reply(conn, "MSQUICK" + s["QUICK"])
        elif m == "MS?":
            self.reply(conn, "MS" + s["MS"])  # like the real one: the list only comes when asked
        elif m == "OPSML ?":
            self.reply(conn, *self.mode_list())
        elif m.startswith("MS"):
            code = m[2:]
            if code in self.ignore or code.startswith("DOLBY"):
                return  # like the real one with this signal: its Dolby entries are reached by steps
            if code != "GAME":
                self.in_game = False
            if code in ("LEFT", "RIGHT"):
                self.mode_index = max(0, min(len(MODE_LIST) - 1, self.mode_index + (1 if code == "RIGHT" else -1)))
            elif code in DIRECT:
                self.mode_index = DIRECT[code]
            elif code == "GAME":  # a mode outside this list, like the real receiver's game modes
                s["MS"] = "GAME"
                self.reply(conn, "MSGAME", "OPSMLALL GAM010Stereo", "OPSMLALL GAM021Game Surround")
                self.in_game = True
                return
            else:
                s["MS"] = code  # e.g. PURE DIRECT: reported, but not part of this list
                self.reply(conn, "MS" + code)
                return
            s["MS"] = MODE_LIST[self.mode_index][1]
            self.reply(conn, "MS" + s["MS"], *self.mode_list(after_change=True))
        elif m == "SSVCTZMA ?":
            self.reply(conn, f"SSVCTZMADIS {self.display}", "SSVCTZMALIM 80")
        elif m == "SSFUN ?":
            self.reply(conn, *[f"SSFUN{c} {n:<16}" for c, n in RENAMES.items()], "SSFUN END")
        elif m == "SSSOD ?":
            self.reply(conn, *[f"SSSOD{c} USE" for c in SOURCES], "SSSODDVD DEL", "SSSOD END")
        elif m == "Z2?":
            self.reply(conn, "Z2" + s["Z2"], "Z2" + s["Z2SI"], "Z2" + s["Z2MV"])
        elif m in ("Z2ON", "Z2OFF"):
            s["Z2"] = m[2:]
            self.reply(conn, m)
        elif m == "Z2MU?" or m in ("Z2MUON", "Z2MUOFF"):
            if m != "Z2MU?":
                s["Z2MU"] = m[4:]
            self.reply(conn, "Z2MU" + s["Z2MU"])
        elif m.startswith("Z2") and m[2:].isdigit():
            s["Z2MV"] = m[2:]
            self.reply(conn, m)
        elif m.startswith("Z2"):
            s["Z2SI"] = m[2:]
            self.reply(conn, m)
        elif m == "MNMEN?" or m.startswith("MNMEN "):
            if m != "MNMEN?":
                s["MNMEN"] = m[6:]
            self.reply(conn, "MNMEN " + s["MNMEN"])

    def push(self, *lines):
        for conn in self.clients:
            self.reply(conn, *lines)

    def drop(self):
        for conn in self.clients:
            try:
                conn.shutdown(socket.SHUT_RDWR)
                conn.close()
            except OSError:
                pass
        self.clients.clear()
