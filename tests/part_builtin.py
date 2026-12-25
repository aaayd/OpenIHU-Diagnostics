"""The way without an adapter: the car's own gateway, found by the unit itself; and the check of what a unit can reach"""
import os
import shutil
import sys

from harness import Unit, check, finish
from screenkit import Screen
import simcar

GATE = "127.0.0.2"                                       # part_doip.py has 127.0.0.1
folder = sys.argv[1] if len(sys.argv) > 1 else None
u, car = Unit(ticks=2**31 - 9000, gateway=GATE), simcar.Car(simcar.PIDS_RICH)
state = lambda: u.get("state")
essential = os.path.join(u.root, "HDD3", "Qt", "Essential")
os.makedirs(essential)
windows = os.path.join(os.environ["SystemRoot"], "System32")
shutil.copy(os.path.join(windows, "version.dll"), os.path.join(essential, "QtVictoriaIF.dll"))     # stand-ins: any program file will do
shutil.copy(os.path.join(windows, "version.dll"), os.path.join(essential, "Other.dll"))
shutil.copy(os.path.join(windows, "batmeter.dll"), os.path.join(essential, "Power.dll"))
open(os.path.join(essential, "Diag.exe"), "wb").write(b"MZ" + bytes(range(256)) * 8)                # and one that is damaged
open(os.path.join(essential, "UGW.exe"), "wb").close()
u.post("set", key="accepted", value=1)
s = Screen(u, pictures=folder)
s.wait(1.5)

# no gateway that answers
r = u.post("connect", kind="doip", ip="", port=0)
s.until(lambda: state()["phase"] == "off", 25)
check("nobody there: says so, and does not claim more", state()["message"].startswith("The car did not let the head unit in. The vehicle's gateway could not be reached"), state()["message"])
s.tap("link"); s.picture("built-connect")
s.tap("check"); s.tap("startCheck")
check("the check runs, and shows what it does", s.until(lambda: s.find("stopCheck") is not None, 5), s.texts())
check("it ends", s.until(lambda: u.get("check")["done"], 60), u.get("check"))
s.wait(1)
t = u.get("check")["text"]
check("its result: nobody answered, and the unit has a network", "nobody answered" in t and "Diagnostics without an adapter: no." in t and GATE in t, t)
s.picture("built-check")
full = open(os.path.join(u.data, "check.txt"), encoding="utf-8").read()
check("the names a library offers and what it uses", "offers VerQueryValueW" in full and "uses " in full and "[\\HDD3\\Qt\\Essential\\QtVictoriaIF.dll]" in full, full[-1500:])
check("of other files only what sounds like the car", "Other.dll" not in full, full)
check("and that is found", "[\\HDD3\\Qt\\Essential\\Power.dll] only names" in full and "offers QueryBatteryData" in full and "0 functions" not in t, t)
s.tap("saveCheck", 1)
out = os.path.join(u.root, "UH10", "OpenIHU-Diagnostics", "check")
check("the result is on the stick, and only that", s.until(lambda: s.says("Written and checked"), 10) and os.listdir(out) == ["check.txt"], s.texts())
s.tap("chip:1"); s.tap("saveCheck", 1)
check("the program files only when asked for", s.until(lambda: any("QtVictoriaIF" in f for f in os.listdir(out)), 10), os.listdir(out))
check("no stick of that name", not u.post("check/save", stick="UH77")["ok"])
s.tap("back"); s.tap("nav:Overview")

# a gateway that hangs up on the long form of the request, as an older one may
gate = simcar.Doip(car, host=GATE, port=13400, forms=(7,))
s.tap("link"); s.tap("connect")
check("one tap, no address: connected", s.until(lambda: state()["phase"] == "on", 25), state()["message"])
check("tried both forms", gate.asked == [11, 7], gate.asked)
check("the address it found is shown", state()["address"] == GATE + ":13400", state()["address"])
check("live values, from the car and not simulated", u.signals("rpm")["rpm"].get("v") == 800 and not state()["simulated"])
f = u.scan("full")
check("fault codes without an adapter", {d["code"] for m in f["modules"] for d in m["dtcs"]} == {"P0299", "U0198", "B1A12"}, f["faults"])
check("not while connected", not u.post("check")["ok"])
s.tap("nav:Overview", 1.5); s.picture("built-on")
gate.drop()
check("lost, and found again by itself", s.until(lambda: state()["phase"] == "lost", 8) and s.until(lambda: state()["phase"] == "on", 25), state())
check("only reading requests reached a module", not {q[0] for _, q in car.heard} - {0x19, 0x22}, {q[0] for _, q in car.heard})
u.post("disconnect")
s.until(lambda: state()["phase"] == "off", 10)
u.post("check")
s.until(lambda: u.get("check")["done"], 60)
t = u.get("check")["text"]
check("the check with a gateway: let in, and which modules answered", "A diagnostic gateway answered: " + GATE in t and "let the head unit in" in t, t)
check("no VIN in it", simcar.VIN.decode() not in open(os.path.join(u.data, "check.txt"), encoding="utf-8").read() + t)
check("no warnings from the screens", not s.warnings, sorted(set(s.warnings))[:12])
s.view.close()
s2 = Screen(u)
check("opened again: it connects by itself, as it has worked here", s2.until(lambda: state()["phase"] == "on", 25), state())
u.end()
finish()
