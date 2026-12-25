"""Sessions, recordings, a power cut, limits - with the built-in simulation as the car"""
import glob
import json
import os
import time

from harness import Unit, check, finish, module

u = Unit(ticks=2**32 - 25000)
check("a scan needs a connection", not u.post("scan", kind="full")["ok"])
s = u.connect("sim", 2)
check("the simulation says what it is", s["phase"] == "on" and s["simulated"], s)
f = u.scan("full")
ses = u.get("state")["scan"]["file"].split("/")[0]
check("a simulated scan is marked as one", f["simulated"] is True and f["outcome"] == "complete", f.get("simulated"))
check("the unit itself is one of the modules", module(f, "IHU") is not None)
check("codes in the simulation", {"P2463", "P0299", "U0198"} <= {d["code"] for m in f["modules"] for d in m["dtcs"]}, f["faults"])

r = u.post("record", preset="engine")
check("a recording starts", r["ok"], r)
check("and a second one does not", not u.post("record", preset="fuel")["ok"])
time.sleep(4)
u.post("record/mark", text='Tick "one", <b>two</b>')
time.sleep(1.5)
u.post("record/pause")
a = u.get("state")["recording"]["seconds"]
time.sleep(1.5)
check("a pause stops its clock", u.get("state")["recording"]["seconds"] <= a + 1 and u.get("state")["recording"]["paused"])
u.post("record/continue")
time.sleep(2)
name = u.get("state")["recording"]["file"]
check("it stops", u.post("record/stop")["ok"] and not u.get("state")["recording"]["on"])
i = u.get("item", id=ses, file=name)
check("its description", i["outcome"] == "complete" and i["simulated"] and i["seconds"] >= 6, i)
d = u.get("series", id=ses, file=name, ids="rpm,coolant", points=100)
p = d["series"][0]
check("it can be drawn: min, average, max, times in order", p["count"] > 5 and p["min"] <= p["avg"] <= p["max"] and [x[0] for x in p["points"]] == sorted(x[0] for x in p["points"]), p)
check("the marker is in it", any("two" in m[1] for m in d["marks"]), d["marks"])
z = u.get("series", id=ses, file=name, ids="rpm", points=100, **{"from": 2000, "to": 4000})
check("a part of it can be drawn", all(2000 <= x[0] <= 4000 for x in z["series"][0]["points"]) and z["series"][0]["count"] < p["count"], z)

u.post("set", key="boxBefore", value=15)
check("a name", u.post("session/rename", id=ses, name="Dad's V90 é")["ok"])
u.post("session/note", id=ses, text="First line\nSecond \"line\"")
j = u.get("session", id=ses)
check("notes and name are kept", j["info"]["name"] == "Dad's V90 é" and j["notes"][0]["text"] == 'First line\nSecond "line"', (j["info"], j["notes"]))
for bad in ("..", "..\\..", "2026", "a/b", ""):
    check("session %r is refused" % bad, not u.post("session/rename", id=bad, name="x")["ok"] and u.get("session", id=bad).get("http", 0) >= 400)

u.post("record", preset="battery")
time.sleep(6)
u.kill()
u.start()
it = u.get("session", id=ses)["items"]
rec = [x for x in it if x["type"] == "recording"]
check("a power cut: the recording is there as far as it was written, and says so", len(rec) == 2 and rec[1]["outcome"] != "complete" and rec[1]["seconds"] >= 2, rec)
check("and it can be drawn", u.get("series", id=ses, file=rec[1]["file"], ids="bat_v,volts", points=50)["series"][1]["count"] > 0)
check("settings are kept", u.get("settings")["boxBefore"] in (15, "15"), u.get("settings"))
p = os.path.join(u.data, "settings.json")
open(p, "w").write('{"theme":"da')
u.kill(); u.start()
check("broken settings: starts with the usual ones", u.get("settings")["theme"] == "dark", u.get("settings"))
broken = os.path.join(u.data, "sessions", ses, "session.json")
whole = open(broken, "rb").read()
open(broken, "wb").write(whole[:40])
l = u.get("sessions")["sessions"]
check("a damaged session does not hide the others, and is still listed", len(l) >= 1 and ses in [x["info"]["id"] for x in l] and u.get("session", id=ses)["items"], l)
open(broken, "wb").write(whole)
for k, v in (("theme", "pink"), ("port", "70000"), ("nonsense", "1"), ("boxBefore", "1")):
    check("setting %s=%s is refused" % (k, v), not u.post("set", key=k, value=v)["ok"])

x = u.connect("sim", 1)
u.until(lambda s: s["locked"], 8)
check("moving in the simulation: locked, and connected in a session of its own", u.get("state")["locked"] and u.get("state")["session"] != ses, u.get("state")["session"])
check("deleting one scan", u.post("session/delete", id=ses, file="scan-01")["ok"] and not any(x["type"] == "scan" for x in u.get("session", id=ses)["items"]))
check("deleting a session", u.post("session/delete", id=ses)["ok"] and ses not in [x["info"]["id"] for x in u.get("sessions")["sessions"]])
check("only that one is gone", len(u.get("sessions")["sessions"]) == 1 and not glob.glob(os.path.join(u.data, "**", ses), recursive=True))
check("trends do not learn from the simulation", "simul" in json.dumps(u.get("trends")).lower() or not [t for t in u.get("trends").get("trends", []) if t.get("count")], u.get("trends"))
i = u.get("ihu")
check("the head unit page names what it cannot read", len(i["notReadable"]) >= 4 and all(x.get("why") for x in i["notReadable"]), i.get("notReadable"))
u.end()
finish()
