"""harness.py - the real service (the PC build) against a folder that stands in for the unit, on ports of its own"""
import atexit
import json
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.parse
import urllib.request

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SVC = os.path.join(HERE, "build", "host", "diagsvc.exe")
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "tests"))
failed, count = [], 0


def check(name, ok, detail=""):
    global count
    count += 1
    if not ok:
        failed.append(name)
    print("%s  %s%s" % ("ok  " if ok else "FAIL", name, "" if ok else "  -> %s" % (str(detail)[:600],)), flush=True)
    return ok


def finish():
    print("%d checks, %d failed%s" % (count, len(failed), ": " + "; ".join(failed) if failed else ""))
    sys.exit(1 if failed else 0)


class Unit:
    def __init__(self, sticks=("UH10",), ticks=0, gateway="0.0.0.0"):
        import build
        atexit.register(lambda: self.proc and self.proc.kill())      # also when a test falls over
        self.root = tempfile.mkdtemp(prefix="openihu-diag-")
        self.app = os.path.join(self.root, "HDD3", "Qt", "0x000000D1", "app")
        self.data = os.path.join(self.root, "HDD3", "Qt", "0x000000D1", "data")
        os.makedirs(os.path.join(self.root, "SD"))
        for s in sticks:
            os.makedirs(os.path.join(self.root, s))
        build.content(self.app)
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            self.port = s.getsockname()[1]
        self.gateway = gateway                          # of the stand-in unit's only network
        self.proc, self.ticks = None, ticks             # what the unit's millisecond clock starts at; 0: as it is
        self.start()

    def start(self):
        self.proc = subprocess.Popen([SVC, "--root", self.root, "--port", str(self.port), "--ticks", str(self.ticks), "--gateway", self.gateway], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(100):
            try:
                self.get("state")
                return
            except OSError:
                time.sleep(0.05)
        raise SystemExit("the service does not start: " + self.log())

    def kill(self):
        self.proc.kill()
        self.proc.wait()

    def end(self):
        self.kill()
        shutil.rmtree(self.root, ignore_errors=True)

    def log(self):
        try:
            return open(os.path.join(self.data, "diag.log"), encoding="utf-8", errors="replace").read()
        except OSError:
            return ""

    def call(self, method, path, **q):
        url = "http://127.0.0.1:%d/api/%s" % (self.port, path) + ("?" + urllib.parse.urlencode(q) if q else "")
        try:
            with urllib.request.urlopen(urllib.request.Request(url, method=method), timeout=20) as r:
                return json.loads(r.read())
        except urllib.error.HTTPError as e:
            return dict(json.loads(e.read()), http=e.code)

    def get(self, path, **q): return self.call("GET", path, **q)
    def post(self, path, **q): return self.call("POST", path, **q)

    def until(self, what, seconds=20, every=0.1):
        end = time.time() + seconds
        while time.time() < end:
            s = self.get("state")
            if what(s):
                return s
            time.sleep(every)
        return self.get("state")

    def connect(self, kind, port, seconds=20):
        r = self.post("connect", kind=kind, ip="127.0.0.1", port=port)
        if not r["ok"]:
            return dict(self.get("state"), refused=r)
        return self.until(lambda s: s["phase"] not in ("connecting",), seconds)

    def scan(self, kind, seconds=60, **q):
        r = self.post("scan", kind=kind, **q)
        if not r["ok"]:
            return r
        s = self.until(lambda s: not s["scan"]["kind"], seconds)
        ses, f = s["scan"]["file"].split("/")
        return self.get("item", id=ses, file=f)

    def signals(self, ids, seconds=6, ok=lambda v: all(x["q"] == "ok" for x in v.values())):
        end = time.time() + seconds
        while True:
            v = {x["id"]: x for x in self.get("signals", ids=ids)["signals"]}
            if ok(v) or time.time() > end:
                return v
            time.sleep(0.15)


def module(scan, code):
    return next((m for m in scan["modules"] if m["code"] == code), None)
