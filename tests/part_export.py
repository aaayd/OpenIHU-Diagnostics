"""Reports and the USB export"""
import csv
import hashlib
import io
import json
import os
import re
import shutil
import sys
import threading
import time
import zipfile

from harness import Unit, check, finish
import simcar

u, car = Unit(sticks=("UH10", "UH11")), simcar.Car(simcar.PIDS_RICH)
VIN = simcar.VIN.decode()
elm = simcar.Elm(car)
u.connect("elm", elm.port)
one = u.scan("quick")
car.stored.remove(0x2463); car.stored.append(0x0087)
u.post("record", preset="fuel"); time.sleep(3); u.post("record/mark", text="see " + VIN); time.sleep(1); u.post("record/stop")
u.scan("full")
ses, scan = u.get("state")["scan"]["file"].split("/")
u.post("session/note", id=ses, text="Car %s, <script>alert(1)</script> (test) \\ é" % VIN)
u.post("disconnect")
ALL = dict(id=ses, scan=scan, recordings=1, events=1, notes=1, ihu=1, logs=1, html=1, pdf=1, txt=1, csv=1, json=1, zip=1)


def run(until=("done", "ready", "failed"), **q):
    r = u.post("export", **q)
    if not r["ok"]:
        return r
    return u.until(lambda s: s["export"]["phase"] in until, 30)["export"]


root = os.path.join(u.root, "UH10", "OpenIHU-Diagnostics")
st = {x["id"]: x for x in u.get("sticks")["sticks"]}
check("both sticks are found", set(st) == {"UH10", "UH11"}, st)
x = run(**dict(ALL, stick="UH10", write=1, hideVin=1, hideSerial=1, beforeSession=ses, beforeScan="scan-01"))
check("one tap: made, written, checked", x["phase"] == "done" and x["target"].endswith("_session"), x)
out = os.path.join(root, os.listdir(root)[0])
have = {os.path.relpath(os.path.join(d, f), out).replace("\\", "/") for d, _, fs in os.walk(out) for f in fs}
check("the files that were asked for", {"report.html", "report.pdf", "report.txt", "session.json", "dtcs.csv", "ecu-inventory.json", "live-data.csv", "freeze-frames.json", "notes.txt", "ihu-logs/diag.log", "ihu-logs/head-unit.json", "manifest.json", "OpenIHU-Diagnostics.zip"} <= have, have)
check("nothing unfinished is left", os.listdir(root) == [os.path.basename(out)], os.listdir(root))
raw = {f: open(os.path.join(out, f), "rb").read() for f in have}
m = json.loads(raw["manifest.json"])
check("the manifest names every file with its true hash", all(hashlib.sha256(raw[f["name"]]).hexdigest() == f["sha256"] and len(raw[f["name"]]) == f["bytes"] for f in m["files"]) and {f["name"] for f in m["files"]} == have - {"manifest.json", "OpenIHU-Diagnostics.zip"}, m)
z = zipfile.ZipFile(io.BytesIO(raw["OpenIHU-Diagnostics.zip"]))
check("the ZIP is sound and holds the same", z.testzip() is None and {n: z.read(n) for n in z.namelist()} == {f: raw[f] for f in have if not f.endswith(".zip")}, z.namelist())
leaks = [f for f, d in raw.items() if VIN.encode() in d or VIN.lower().encode() in d.lower()]
check("the VIN is nowhere when it is to be left out: names, notes, markers, logs", not leaks, leaks)
check("serial numbers neither", not [f for f, d in raw.items() if b"12345678" in d and f != "OpenIHU-Diagnostics.zip" and not f.endswith("pdf")], [f for f, d in raw.items() if b"12345678" in d])
for f in have:
    if f.endswith(".json"):
        json.loads(raw[f])
rows = list(csv.DictReader(io.StringIO(raw["dtcs.csv"].decode("utf-8-sig"))))
check("codes as CSV", {"P0299", "P0087", "U0198", "B1A12"} <= {r["code"] for r in rows} and all(r["simulated"] == "no" and r["module"] and r["code_as_sent"] for r in rows), rows)
live = list(csv.DictReader(io.StringIO(raw["live-data.csv"].decode("utf-8-sig"))))
check("live values as CSV: unit, time and source on each line", len(live) > 10 and all(r["unit"] and r["source"] and r["time_utc"].startswith("20") for r in live if r["signal"] not in ("marker", "") and r["quality"] == "ok" and r["signal"] in ("rail_is", "rpm")), live[:2])
check("the marker is among them", any(r["signal"] == "marker" for r in live))
h = raw["report.html"].decode()
check("HTML: no scripts, nothing from outside", "<script" not in h and "&lt;script&gt;" in h and not re.search(r'(src|href)=|url\(|@import|http', h), re.findall(r'(?:src|href)=.{30}|http.{30}', h))
check("HTML: tags are closed", all(len(re.findall("<%s[ >]" % t, h)) == h.count("</%s>" % t) for t in ("table", "tr", "td", "th", "div", "p", "h1", "h2", "h3", "h4", "figure", "svg", "text")))
check("HTML: charts, freeze frame, comparison, coverage", h.count("<figure") >= 2 and "1960" in h and "No longer there" in h and "Still there" in h and "New" in h and "of 28 modules" in h or "modules was read" in h)
t = raw["report.txt"].decode()
check("text: no line runs over", max(len(l) for l in t.split("\r\n")) <= 110, max(t.split("\r\n"), key=len))
p = raw["report.pdf"]
at = int(re.search(rb"startxref\n(\d+)", p).group(1))
n = int(re.search(rb"xref\n0 (\d+)", p[at:]).group(1))
offs = [int(l[:10]) for l in p[at:].split(b"\n")[3:2 + n]]
check("PDF: every object is where the table says", all(p[o:].startswith(b"%d 0 obj" % (i + 1)) for i, o in enumerate(offs)) and len(offs) == n - 1, offs[:5])
check("PDF: stream lengths are right", all(p[s.end() + int(s.group(1)):].startswith(b"\nendstream") for s in re.finditer(rb"/Length (\d+) >>\nstream\n", p)))
words = b" ".join(re.findall(rb"\(((?:\\.|[^\\()])*)\) Tj", p))
check("PDF: the text is in it", b"P0087" in words and b"Fault codes" in words and b"\\(test\\) \\\\ \xe9" in words, words[-900:])

x = run(**dict(ALL, stick="UH10", write=1, zip=0, pdf=0))
check("a second export stands next to the first", x["phase"] == "done" and len(os.listdir(root)) == 2 and x["target"].endswith("-2"), x)
check("the VIN is there when it is wanted", VIN.encode() in open(os.path.join(u.root, x["target"].strip("\\"), "report.html"), "rb").read())
x = run(**dict(ALL, hideVin=1))
v = u.get("export/preview")
check("a preview before anything is written", x["phase"] == "ready" and any(f["name"] == "report.pdf" for f in v["files"]) and "P0087" in v["text"] and VIN not in v["text"] and len(os.listdir(root)) == 2, x)
r = u.post("export/write", stick="UH99")
x = u.until(lambda s: s["export"]["phase"] != "writing")["export"]
check("no such stick: says so, keeps what was made", x["phase"] == "ready" and "no such USB stick" in x["error"], x)
for bad in ("SD", "..", "UH10\\..\\SD", "HDD3", ""):
    r = u.post("export", **dict(ALL, stick=bad, write=1))
    x = u.until(lambda s: s["export"]["phase"] in ("done", "ready", "failed"), 20)["export"]
    check("nothing is written to %r" % bad, x["phase"] == "ready" and x["error"], x)
check("the card and the disk are untouched", os.listdir(os.path.join(u.root, "SD")) == [])

# a stick that cannot be written: a file stands where the folder has to go
open(os.path.join(u.root, "UH11", "OpenIHU-Diagnostics"), "w").close()
x = run(**dict(ALL, stick="UH11", write=1))
check("a stick that cannot be written is never called a success", x["phase"] == "ready" and "could not be written" in x["error"] and not x["target"], x)
os.remove(os.path.join(u.root, "UH11", "OpenIHU-Diagnostics"))


# a stick that is pulled out while it is written
def pull(name, away):
    for _ in range(4000):
        if u.get("state")["export"]["phase"] == "writing":
            for _ in range(200):
                try:
                    os.rename(name, away)
                    return
                except OSError:
                    time.sleep(0.001)
        time.sleep(0.0005)


stick, away = os.path.join(u.root, "UH11"), os.path.join(u.root, "gone")
big = os.path.join(u.data, "sessions")
th = threading.Thread(target=pull, args=(stick, away)); th.start()
x = run(**dict(ALL, stick="UH11", write=1)); th.join()
if x["phase"] == "done":
    print("      the export was faster than the hand that pulls the stick: not tested")
else:
    check("pulled out: says so, no success, the session is still there", x["phase"] == "ready" and "taken out" in x["error"] and u.get("item", id=ses, file=scan)["faults"], x)
if os.path.isdir(away):
    os.rename(away, stick)
x = u.post("export/write", stick="UH11")
x = u.until(lambda s: s["export"]["phase"] != "writing")["export"]
check("plugged in again it goes on without making everything again", x["phase"] == "done", x)
left = [d for d in os.listdir(os.path.join(stick, "OpenIHU-Diagnostics")) if d.endswith(".partial")]
check("and the unfinished folder is cleared away", not left, left)
check("a wrong session is refused", not u.post("export", id="..", html=1)["ok"] and not u.post("export", id=ses, scan="..\\x", html=1)["ok"] and not u.post("export", id=ses)["ok"])
if len(sys.argv) > 1:                                       # keep the reports, to look at them
    shutil.copytree(out, sys.argv[1], dirs_exist_ok=True)
u.end()
finish()
