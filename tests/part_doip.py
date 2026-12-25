"""Diagnostics over IP"""
import time

from harness import Unit, check, finish, module
import simcar

u, car = Unit(ticks=2**32 - 9000), simcar.Car(simcar.PIDS_RICH)      # the clock runs over in the middle of this
gate = simcar.Doip(car)
if gate.udp:
    u.post("find", ip="127.0.0.1")
    end = time.time() + 8
    while time.time() < end and u.get("found")["looking"]:
        time.sleep(0.1)
    g = u.get("found")
    check("the search finds the gateway", [(x["ip"], x["address"], x["vin"]) for x in g["gateways"]] == [("127.0.0.1", "0x1001", simcar.VIN.decode())], g)
else:
    print("      UDP port 13400 is in use: the search is not tested")
s = u.connect("doip", gate.port)
check("connects", s["phase"] == "on" and "0x1001" in s["linkText"], s)
check("live values by UDS", u.signals("rpm")["rpm"].get("v") == 800, u.get("signals", ids="rpm"))
check("Volvo values", abs(u.signals("bat_v", 8)["bat_v"].get("v", 0) - 14.62) < 0.02)
q = u.scan("quick")
check("quick scan: the eight main modules", len(q["modules"]) == 8, len(q["modules"]))
f = u.scan("full")
check("an address the gateway does not know is no fault", module(f, "SRS")["state"] == "unrouted" and "not fitted" in module(f, "SRS")["stateText"], module(f, "SRS"))
check("a silent module is told apart from it", module(f, "TVM")["state"] == "silent", module(f, "TVM"))
check("codes", {d["code"] for m in f["modules"] for d in m["dtcs"]} == {"P0299", "U0198", "B1A12"}, f["faults"])
i = [m["code"] for m in u.get("modules")["modules"]].index("CEM")
o = u.scan("module", module=i)
check("one module alone", [m["code"] for m in o["modules"]] == ["CEM"] and o["kind"] == "module", o["modules"])
check("the count of the last full scan stays", u.get("state")["last"]["kind"] == "full")

car.modules[0x1777] = {0xF187: b"PART-1"}
u.post("scan", kind="find")
s = u.until(lambda s: not s["scan"]["kind"], 60)
mods = u.get("modules")["modules"]
check("the address search finds one that is on no list", any(m["address"] == "0x1777" for m in mods), s["message"])

u.post("scan", kind="full")
time.sleep(0.3)
u.post("scan/stop")
s = u.until(lambda s: not s["scan"]["kind"], 10)
ses, name = s["scan"]["file"].split("/")
f = u.get("item", id=ses, file=name)
check("a stopped scan says so, and names what it left out", f["outcome"] == "stopped" and any(m["state"] == "skipped" for m in f["modules"]) and s["scan"]["last"] == "stopped", f["outcome"])
check("after a stop it goes on reading", u.signals("rpm", 5, lambda v: v["rpm"]["q"] == "ok" and v["rpm"]["age"] < 2)["rpm"]["age"] < 2)
u.post("scan", kind="full")
time.sleep(0.4)
gate.drop()
s = u.until(lambda s: not s["scan"]["kind"], 10)
f = u.get("item", id=ses, file=s["scan"]["file"].split("/")[1])
check("connection lost in a scan: the result says so", f["outcome"] == "link lost" and s["scan"]["last"] == "lost", f["outcome"])
check("a code (04, 14, 2E, 31 ...) never reached a module", not {q[0] for _, q in car.heard} - {0x19, 0x22}, {q[0] for _, q in car.heard})
u.post("disconnect")
u.until(lambda s: s["phase"] == "off", 10)
for code, words in ((0x04, "authentication"), (0x11, "confirmation"), (0x02, "0x02")):
    s = u.connect("doip", simcar.Doip(car, code).port)
    check("refused with %02x: says so" % code, s["phase"] == "off" and words in s["message"], s["message"])
u.end()
finish()
