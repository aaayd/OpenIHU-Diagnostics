"""simcar.py - a car for the tests, seen from outside: an ELM327 adapter over TCP and a DoIP gateway, both on 127.0.0.1.

It follows the adapter's data sheet closely where this app depends on it: echo and spaces are on until switched off, an
answer comes only if header, protocol and filter fit, and of a long answer only the first frame comes if flow control is
not set up. Every request that reaches the "car" is kept in .heard, so that a test can say what was asked of it."""
import random
import re
import socket
import struct
import threading
import time

VIN = b"YV1TESTCAR0000001"
PIDS_V90 = {                                    # what OBDb lists for a 2017 V90, probably a diesel
    0x01: "8306EA40", 0x04: "50", 0x05: "7F", 0x0B: "65", 0x0C: "0C80", 0x0D: "00", 0x0F: "3E", 0x10: "0320", 0x11: "20", 0x1C: "06", 0x1F: "00F0",
    0x21: "0000", 0x2C: "40", 0x2D: "80", 0x2F: "A0", 0x30: "20", 0x31: "0400", 0x33: "65", 0x42: "3714", 0x43: "0030", 0x45: "10", 0x46: "37",
    0x49: "28", 0x4A: "14", 0x4C: "20", 0x59: "0C80", 0x5D: "6B00", 0x5E: "0014"}
PIDS_RICH = {
    **PIDS_V90, 0x5C: "7B", 0x69: "07403E80000000", 0x6D: "070C800C7D580000000000", 0x70: "070CA00C9A0000000002", 0x78: "0F1194106811300F3C",
    0x7A: "01FFF600000000", 0x7C: "031194113000000000", 0x83: "0300C8FFFF00000000", 0x8B: "73025000F0019C", 0xA6: "000CD974"}
assert {p: len(v) // 2 for p, v in PIDS_RICH.items() if p > 0x68} == {0x69: 7, 0x6D: 11, 0x70: 10, 0x78: 9, 0x7A: 7, 0x7C: 9, 0x83: 9, 0x8B: 7, 0xA6: 4}
ISO = {0xF190: VIN, 0xF18C: bytes.fromhex("12345678"), 0xF12A: bytes.fromhex("31665196") + b" SB", 0xF12E: b"\x02" + bytes.fromhex("31665197") + b" AA" + bytes.fromhex("31665198") + b" AB"}


class Car:
    def __init__(self, pids=PIDS_V90, wide=False):
        self.pids, self.wide, self.heard = dict(pids), wide, []
        self.stored = [0x0299, 0x2463, 0x0401, 0xC100]      # four: the answer takes more than one frame
        self.pending, self.permanent = [0x0299], []
        self.modules = {
            0x1630: dict(ISO), 0x1632: {0xDA3B: b"\x00\x4B", 0xDA85: b"\x00\x03", 0xDA47: b"\x05\xF0"}, 0x1A01: {0x40CD: b"\x01\x81", 0x4028: b"\x02\xF8", 0x4090: b"\x20\x60", 0x40D3: b"\x43", 0xF190: VIN},
            0x1631: {0xFEE7: bytes.fromhex("01A401A801690168")}, 0x1801: {0x61BB: b"\x01\x48\xF2", 0xD903: b"\x2B\xDE\x00\x10\x00\x20"}, 0x1A11: {0x9843: b"\x66"}}
        self.codes = {0x1630: [(0x029900, 0x2F)], 0x1A01: [(0xC19887, 0x28), (0x9A1213, 0x09)], 0x1632: []}
        self.silent, self.waits = {0x1202}, {0x1A01: 1}      # a module that needs a moment longer, once
        self.speed_kmh = 0

    def live(self, pid):
        if pid % 32 == 0:
            bits = sum(1 << (32 - (p - pid)) for p in self.pids if pid < p <= pid + 32)
            if any(p > pid + 32 for p in self.pids):
                bits |= 1
            return struct.pack(">I", bits)
        if pid == 0x0D:
            return bytes([self.speed_kmh])
        return bytes.fromhex(self.pids[pid]) if pid in self.pids else None

    def obd(self, q):
        """legislated OBD: {which of the two modules: answer}"""
        self.heard.append(("obd", bytes(q)))
        s = q[0]
        if s == 1:
            d = self.live(q[1])
            out = {}
            if d is not None:
                out[0] = bytes([0x41, q[1]]) + d
            if q[1] in (0x00, 0x01):
                out[1] = bytes([0x41, q[1]]) + (bytes.fromhex("80000001") if q[1] == 0 else bytes.fromhex("00040000"))
            return out
        if s == 2 and q[1] in (0, 0x20, 0x40):
            have = {2, 4, 5, 0x0C, 0x0D, 0x42}
            bits = sum(1 << (32 - (p - q[1])) for p in have if q[1] < p <= q[1] + 32) | (1 if q[1] < 0x40 else 0)
            return {0: bytes([0x42, q[1], 0]) + struct.pack(">I", bits)}
        if s == 2:
            d = {2: "0299", 4: "9C", 5: "80", 0x0C: "1EA0", 0x0D: "4A", 0x42: "3714"}.get(q[1])
            return {0: bytes([0x42, q[1], 0]) + bytes.fromhex(d)} if d else {}
        if s in (3, 7, 0x0A):
            c = {3: self.stored, 7: self.pending, 0x0A: self.permanent}[s]
            return {0: bytes([s + 0x40, len(c)]) + b"".join(struct.pack(">H", x) for x in c), 1: bytes([s + 0x40, 0])}
        if s == 9 and q[1] == 2:
            return {0: b"\x49\x02\x01" + VIN}
        if s == 9 and q[1] == 0x0A:
            return {0: b"\x49\x0A\x01ECM\0-EngineControl\0\0", 1: b"\x49\x0A\x01TCM\0-TransmisCtrl\0\0"}
        if s == 9 and q[1] == 4:
            return {0: b"\x49\x04\x01CAL-TEST-0001\0\0\0"}
        return {}

    def uds(self, to, q):
        """one module: its answer, None if it is silent, "no" if nobody has that address"""
        self.heard.append((to, bytes(q)))
        if to in self.silent:
            return None
        if to not in self.modules:
            return "no"
        if self.waits.get(to):
            self.waits[to] -= 1
            return bytes([0x7F, q[0], 0x78])
        if q[0] == 0x22:
            did = q[1] << 8 | q[2]
            if to == 0x1630 and did >> 8 == 0xF4 and self.live(did & 255) is not None:
                return b"\x62" + bytes(q[1:3]) + self.live(did & 255)
            d = self.modules[to].get(did)
            return b"\x62" + bytes(q[1:3]) + d if d else bytes([0x7F, 0x22, 0x31])
        if q[0] == 0x19 and to in self.codes:
            c = [x for x in self.codes[to] if x[1] & q[2]]
            if q[1] == 1:
                return bytes([0x59, 1, 0xFF, 1, 0, len(c)])
            if q[1] == 2:
                return b"\x59\x02\xFF" + b"".join(struct.pack(">I", x[0])[1:] + bytes([x[1]]) for x in c)
            if q[1] == 4:
                return b"\x59\x04" + bytes(q[2:5]) + b"\x2F\x01\x02\xF4\x0C\x1E\xA0\xF4\x05\x80"
        return bytes([0x7F, q[0], 0x11])


def listen(kind=socket.SOCK_STREAM, port=0, host="127.0.0.1"):
    s = socket.socket(socket.AF_INET, kind)
    s.bind((host, port))
    if kind == socket.SOCK_STREAM:
        s.listen(4)
    return s


class Elm:
    """an ELM327 v1.5 on port .port"""

    def __init__(self, car, delay=0.004, wide=None):
        self.car, self.delay, self.sock, self.cut, self.mute = car, delay, listen(), False, False
        self.port, self.said, self.live = self.sock.getsockname()[1], [], []
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        while True:
            c, _ = self.sock.accept()
            self.live.append(c)
            threading.Thread(target=self.talk, args=(c,), daemon=True).start()

    def drop(self, refuse=False):
        """the adapter is pulled out"""
        self.cut = refuse
        for c in self.live:
            try:
                c.shutdown(socket.SHUT_RDWR)
                c.close()
            except OSError:
                pass
        self.live = []

    def reset(self):
        self.echo = self.spaces = True
        self.headers, self.auto, self.proto = False, True, None
        self.header, self.cp, self.filter, self.fc = None, "18", None, ("", "", "0")
        self.searched = False

    def frames(self, ident, data):
        """ISO 15765-2, eight bytes each"""
        if len(data) < 8:
            return [(ident, bytes([len(data)]) + data + bytes(7 - len(data)))]
        out = [(ident, bytes([0x10 | len(data) >> 8, len(data) & 255]) + data[:6])]
        for i, at in enumerate(range(6, len(data), 7)):
            out.append((ident, (bytes([0x20 | (i + 1) & 15]) + data[at:at + 7]).ljust(8, b"\0")))
        return out

    def ask(self, q):
        proto, own = self.proto or ("7" if self.car.wide else "6"), "7" if self.car.wide else "6"
        if proto == "7" and self.cp.upper() == "1D" and self.header and self.header.startswith("D0"):
            to = int(self.header[2:], 16)
            ident = "%08X" % (0x1EC02E80 + ((to - 0x1601) << 13))
            if self.filter and self.filter.upper() != ident:
                return []
            a = self.car.uds(to, q)
            if a is None or a == "no":
                return []
            f = self.frames(ident, a)
            ok = self.fc == ("1DD0%04X" % to, "300000", "1")
            return f if ok else f[:1]
        if self.filter or proto != own or self.header not in (None, "7DF", "DB33F1") or (own == "7" and self.cp != "18"):
            return []
        got = self.car.obd(q)
        ids = ("18DAF110", "18DAF118") if self.car.wide else ("7E8", "7E9")
        lists = [self.frames(ids[k], v) for k, v in got.items()]
        out = []
        while any(lists):                                   # frames of different modules come mixed
            for l in lists:
                if l:
                    out.append(l.pop(0))
        return out

    def talk(self, c):
        self.reset()
        buf = b""
        try:
            while True:
                while b"\r" not in buf:
                    d = c.recv(256)
                    if not d or self.cut:
                        c.close()
                        return
                    buf += d
                line, buf = buf.split(b"\r", 1)
                cmd = line.decode().strip().upper().replace(" ", "")
                if self.mute:
                    continue
                time.sleep(self.delay)
                self.said.append(cmd)
                nl = "\r"
                out = cmd + nl if self.echo else ""
                out += self.command(cmd) + nl + nl + ">"
                if len(out) > 40:                           # Wi-Fi does not keep lines together
                    k = random.randrange(1, len(out) - 1)
                    c.sendall(out[:k].encode()); time.sleep(0.002); c.sendall(out[k:].encode())
                else:
                    c.sendall(out.encode())
        except OSError:
            pass

    def command(self, cmd):
        if not cmd.startswith("AT"):
            if not re.fullmatch("([0-9A-F]{2})+", cmd):
                return "?"
            f = self.ask(bytes.fromhex(cmd))
            head = "" if self.searched or self.proto else "SEARCHING...\r"
            self.searched = True
            if not f:
                return head + "NO DATA"
            sp = " " if self.spaces else ""
            return head + "\r".join((i + sp if self.headers else "") + sp.join("%02X" % b for b in d) for i, d in f)
        a = cmd[2:]
        if a == "Z":
            self.reset()
            return "\r\rELM327 v1.5"
        if a == "I": return "ELM327 v1.5"
        if a == "RV": return "14.1V"
        if a == "DPN": return ("" if self.proto else "A") + (self.proto or ("7" if self.car.wide else "6"))
        if a in ("E0", "E1"): self.echo = a == "E1"
        elif a in ("S0", "S1"): self.spaces = a == "S1"
        elif a in ("H0", "H1"): self.headers = a == "H1"
        elif a in ("L0", "L1", "AT0", "AT1", "AT2", "PC") or re.fullmatch("ST[0-9A-F]{2}", a): pass
        elif a == "SP0": self.proto = None
        elif re.fullmatch("TP[0-9A]", a): self.proto = a[2]
        elif re.fullmatch("CP[0-9A-F]{2}", a): self.cp = a[2:]
        elif a == "AR": self.filter = None
        elif re.fullmatch("SH([0-9A-F]{3}|[0-9A-F]{6})", a): self.header = a[2:]
        elif re.fullmatch("CRA([0-9A-F]{3}|[0-9A-F]{8})", a): self.filter = a[3:]
        elif a.startswith("FCSH"): self.fc = (a[4:], self.fc[1], self.fc[2])
        elif a.startswith("FCSD"): self.fc = (self.fc[0], a[4:], self.fc[2])
        elif a.startswith("FCSM"):
            if a[4:] == "1" and not (self.fc[0] and self.fc[1]): return "?"
            self.fc = (self.fc[0], self.fc[1], a[4:])
        else: return "?"
        return "OK"


class Doip:
    """a DoIP gateway on port .port, and its answer to the search on UDP 13400 if that port is free"""

    def __init__(self, car, code=0x10, host="127.0.0.1", port=0, forms=(7, 11)):
        """forms: the lengths of the request to be let in that it takes; it hangs up on others"""
        self.car, self.code, self.sock, self.live, self.forms, self.asked = car, code, listen(socket.SOCK_STREAM, port, host), [], forms, []
        self.port = self.sock.getsockname()[1]
        threading.Thread(target=self.serve, daemon=True).start()
        try:
            self.udp = listen(socket.SOCK_DGRAM, 13400, host)
            threading.Thread(target=self.found, daemon=True).start()
        except OSError:
            self.udp = None

    @staticmethod
    def message(kind, body):
        return struct.pack(">BBHI", 2, 0xFD, kind, len(body)) + body

    def found(self):
        while True:
            try:
                d, who = self.udp.recvfrom(100)
            except OSError:
                continue
            if d[2:4] == b"\0\1":
                self.udp.sendto(self.message(4, VIN + b"\x10\x01" + bytes(6) + bytes(6) + b"\0"), who)

    def serve(self):
        while True:
            c, _ = self.sock.accept()
            self.live.append(c)
            threading.Thread(target=self.talk, args=(c,), daemon=True).start()

    def drop(self):
        for c in self.live:
            try:
                c.shutdown(socket.SHUT_RDWR)
                c.close()
            except OSError:
                pass
        self.live = []

    def talk(self, c):
        f = c.makefile("rb")
        try:
            while True:
                h = f.read(8)
                if len(h) < 8:
                    return
                kind, n = struct.unpack(">HI", h[2:])
                b = f.read(n)
                if kind == 5:
                    self.asked.append(n)
                    if n not in self.forms:
                        c.close()
                        return
                    c.sendall(self.message(6, b[:2] + b"\x10\x01" + bytes([self.code]) + bytes(4)))
                    c.sendall(self.message(7, b""))         # an alive check in between
                elif kind == 0x8001:
                    me, to, q = b[:2], struct.unpack(">H", b[2:4])[0], b[4:]
                    a = self.car.uds(to, q)
                    if a == "no":
                        c.sendall(self.message(0x8003, b[2:4] + me + b"\x03"))
                        continue
                    c.sendall(self.message(0x8002, b[2:4] + me + b"\0"))
                    if a and a[0] == 0x7F and a[2] == 0x78:
                        c.sendall(self.message(0x8001, b[2:4] + me + a))
                        time.sleep(0.2)
                        a = self.car.uds(to, q)
                    if a:
                        c.sendall(self.message(0x8001, b[2:4] + me + a))
        except OSError:
            pass
