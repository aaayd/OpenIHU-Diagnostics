"""Using the app as somebody would: every step by tapping the real screens, with an adapter and a car behind them"""
import os
import sys
import zipfile

from harness import Unit, check, finish
from screenkit import QPoint, QTest, Qt, Screen
import simcar

u, car = Unit(ticks=2**31 - 20000), simcar.Car(simcar.PIDS_RICH)
elm = simcar.Elm(car)
folder = sys.argv[1] if len(sys.argv) > 1 else None
s = Screen(u, pictures=folder)
state = lambda: u.get("state")
check("the first notice comes first, with Volvo's warning", s.until(lambda: s.says("Volvo warns")) and not s.find("fullScan"))
s.tap("accept", 1.5)
check("and only once", not s.says("Before you start") and state()["settings"]["accepted"] == 1)

s.tap("link")
check("nothing to plug in is what it starts with", s.says("Nothing to plug in"), s.texts())
s.tap("chip:elm")
check("the connection page repeats the warning", s.says("take the adapter out"))
s.tap("ip")
for _ in range(14):
    s.tap("key:DEL", 0.02)
s.type("127.0"); s.tap("kbDone")
check("half an address is refused, and stays", s.says("Four numbers"), s.texts()[-20:])
s.type(".0.1"); s.picture("use-keypad"); s.tap("kbDone")
s.tap("port")
for _ in range(5):
    s.tap("key:DEL", 0.02)
s.type(str(elm.port)); s.tap("kbDone")
s.picture("use-connect")
s.tap("connect")
check("it connects", s.until(lambda: state()["phase"] == "on", 15), state()["message"])
check("no simulation bar for a car", not s.says("SIMULATION"))
s.wait(2)
check("the overview has values and states", s.says("14.1") and s.says("Charging"), s.texts()[:40])
s.tap("fullScan", 0.6)
check("a scan shows how far it is, and can be stopped", s.find("stopScan") is not None and any(" of " in t for t in s.texts()), s.texts()[:30])
s.picture("use-scanning")
check("it finishes", s.until(lambda: not state()["scan"]["kind"], 40) and s.until(lambda: s.says("The scan is complete"), 5))
s.tap("nav:Diagnostics", 1)
faults = [i.objectName() for i in s.items() if i.objectName().startswith("fault:")]
check("the codes are listed", len(faults) == 7 and "fault:P0299:ECM-OBD" in faults, faults)
s.tap("chip:pending")
left = [i.objectName() for i in s.items() if i.objectName().startswith("fault:")]
check("a filter", sorted(left) == ["fault:P0299:ECM", "fault:P0299:ECM-OBD"], left)
s.tap("chip:all"); s.tap("search"); s.type("cem"); s.tap("kbDone")
left = [i.objectName() for i in s.items() if i.objectName().startswith("fault:")]
check("a search by module", sorted(left) == ["fault:B1A12:CEM", "fault:U0198:CEM"], left)
s.tap("fault:B1A12:CEM", 1)
check("a maker's code: no invented meaning", s.says("does not know what it means and does not guess") and not s.says("Possible causes"), s.texts()[:40])
s.tap("back"); s.tap("nav:Live data"); s.tap("nav:Diagnostics")
check("filter and search are still there after other pages", s.says("Cem"), s.texts()[:30])
s.tap("search")
s.tap("fault:P0299:ECM-OBD", 1.5)
check("a fault: general advice, when it was set, what to watch", s.says("less boost") and s.says("Safe checks") and s.says("When it was set"), s.texts()[:60])
s.picture("use-fault")
s.tap("faultNote"); s.type("hose split"); s.picture("use-keyboard"); s.tap("kbDone", 0.8)
ses = state()["session"]
check("a note on it is kept", u.get("session", id=ses)["notes"][0]["text"] == "P0299, ECM-OBD: Hose split", u.get("session", id=ses)["notes"])
s.tap("back")

s.tap("nav:Live data"); s.tap("preset:fuel", 1.2); s.tap("record", 1.2)
check("a recording runs and says so on every page", state()["recording"]["on"] and s.find("mark") is not None)
s.wait(2); s.tap("mark", 0.8); s.wait(1.5)
s.picture("use-recording")
s.tap("stopRec", 2)
check("stopping opens it, with its marker", not state()["recording"]["on"] and s.find("play") is not None and s.says("Markers"), s.texts()[:40])
s.tap("plotTouch")
check("a finger on the graph shows the values there", s.says("At "), s.texts()[-12:])
w = s.find("zoomIn"); s.tap("zoomIn", 0.8); s.tap("zoomIn", 0.8)
check("zooming", s.find("zoomOut").property("active") is True and s.find("later").property("active") or s.find("earlier").property("active"))
s.picture("use-zoom")

s.tap("nav:Export", 1.5)
check("export: the stick and the last full scan are chosen by themselves", s.find("stick:UH10") is not None and s.find("exportNow").property("active") is True, s.texts()[:40])
s.tap("options"); s.tap("form:zip"); s.tap("form:txt"); s.picture("use-options"); s.tap("preview")
check("a preview", s.until(lambda: s.find("readPreview") is not None, 15), s.texts())
s.tap("readPreview", 0.8)
text = max(s.texts(), key=len)
check("the report can be read before it is written, without the VIN", "P0299" in text and "Hose split" in text and simcar.VIN.decode() not in text, text[:300])
s.picture("use-preview")
s.tap("back"); s.tap("writePreview")
check("written, and says what and where", s.until(lambda: s.says("Written and checked"), 20) and s.says("OpenIHU-Diagnostics/"), s.texts())
s.picture("use-exported")
d = os.path.join(u.root, "UH10", "OpenIHU-Diagnostics")
d = os.path.join(d, os.listdir(d)[0])
check("it is on the stick", zipfile.ZipFile(os.path.join(d, "OpenIHU-Diagnostics.zip")).testzip() is None and os.path.getsize(os.path.join(d, "report.pdf")) > 5000, os.listdir(d))

car.speed_kmh = 50
check("driving: the app locks", s.until(lambda: s.says("Locked while driving"), 8))
check("with values, not only the names", s.until(lambda: any(t.endswith(" V") for t in s.texts()) and any(t.endswith("\u00b0C") for t in s.texts()), 8), s.texts())
s.picture("use-locked")
QTest.mouseClick(s.view, Qt.MouseButton.LeftButton, Qt.KeyboardModifier.NoModifier, QPoint(60, 84 + 350))
s.wait(0.5)
check("nothing behind the lock can be tapped", s.core.property("page") == 6, s.core.property("page"))
car.speed_kmh = 0
check("standing again: it unlocks", s.until(lambda: not s.says("Locked while driving"), 8))
elm.drop()
check("a lost connection is shown", s.until(lambda: state()["phase"] == "lost", 6) and (s.tap("nav:Overview", 1.3) or True) and (s.says("Connection lost") or state()["phase"] == "on"), s.texts()[:30])
s.picture("use-lost")
s.until(lambda: state()["phase"] == "on", 15)
s.tap("nav:History", 1); s.tap("session:" + ses, 1)
s.tap("rename")
for _ in range(30):
    s.tap("key:DEL", 0.01)
s.type("before repair"); s.tap("kbDone", 1)
check("a session gets a name", u.get("session", id=ses)["info"]["name"] == "before repair", u.get("session", id=ses)["info"])
s.tap("deleteItem"); s.tap("askNo")
check("deleting asks first", len(u.get("session", id=ses)["items"]) == 2)
s.tap("deleteItem"); s.tap("askYes", 1)
check("and then deletes that one", len(u.get("session", id=ses)["items"]) == 1)
check("no warnings from the screens", not s.warnings, sorted(set(s.warnings))[:12])
u.end()
finish()
