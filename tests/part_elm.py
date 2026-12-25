"""A Wi-Fi adapter: a car as OBDb recorded one, with 11-bit OBD identifiers"""
import time

from harness import Unit, check, finish, module
import simcar

u, car = Unit(ticks=2**31 + 5000), simcar.Car()
elm = simcar.Elm(car)
s = u.connect("elm", elm.port)
check("connects", s["phase"] == "on", s["message"])
check("says what the adapter is", "ELM327" in s["linkText"] and "11 bit" in s["linkText"], s["linkText"])
check("the VIN comes in over several frames", s["vin"] == simcar.VIN.decode(), s["vin"])
v = u.signals("rpm,coolant,volts,map,rail_abs,timing,batt_adapter,egr_err2")
want = dict(rpm=800, coolant=87, volts=14.1, map=101, rail_abs=32000, timing=4, batt_adapter=14.1, egr_err2=0)
for k, x in want.items():
    check("value of " + k, v[k]["q"] == "ok" and abs(v[k].get("v", 1e9) - x) < 0.06 * abs(x) + 0.05, v[k])
v = u.signals("bat_v,bat_soc,bat_a,tcm_t,tcm_gear,brake_fl,brake_rr,service_km,cabin_t", 30)
want = dict(bat_v=14.62, bat_soc=76, bat_a=6, tcm_t=75, tcm_gear=3, brake_fl=42, brake_rr=36, service_km=11230, cabin_t=21.6)
for k, x in want.items():
    check("Volvo value of " + k, v[k]["q"] == "ok" and abs(v[k].get("v", 1e9) - x) < 0.51, v[k])
v = u.signals("rpm", 5, lambda v: v["rpm"]["q"] == "ok" and v["rpm"]["age"] < 2)
check("OBD goes on after modules were asked", v["rpm"]["q"] == "ok" and v["rpm"]["age"] < 2, v)
v = u.signals("oil_temp,regen_due,boost_want,boost_diff", 2)
check("what the car lacks is unsupported, with a reason and no value", all(x["q"] == "unsupported" and x.get("why") and "v" not in x for x in v.values()), v)
check("the odometer comes from the driver display", abs((u.until(lambda s: s["odo"], 8)["odo"] or 0) - 84210) < 1)

q = u.scan("quick")
m = module(q, "ECM-OBD")
check("quick scan: codes over several frames", [d["code"] for d in m["dtcs"]] == ["P0299", "P2463", "P0401", "U0100"], m)
d = {x["code"]: x for x in m["dtcs"]}
check("stored and pending are told apart", d["P0299"]["status"] == ["stored", "pending"] and d["P2463"]["status"] == ["stored"], d)
check("titles", "Underboost" in d["P0299"]["title"], d["P0299"])
check("quick scan: the second module answers without codes", module(q, "TCM-OBD")["dtcs"] == [] and module(q, "TCM-OBD")["read"]["stored"], q)
check("quick scan: diesel monitors", q["ignition"] == "spark" or q["monitors"], q.get("monitors"))
t = time.time()
f = u.scan("full", 90)
check("full scan is complete", f["outcome"] == "complete", f["outcome"])
print("      full scan took %.1f s" % (time.time() - t))
e = module(f, "ECM-OBD")
fr = next(x for x in e["dtcs"] if x["code"] == "P0299").get("freeze", [])
check("freeze frame belongs to its code", {x["id"]: x["value"] for x in fr}.get("rpm") == "1960" and not any(x.get("freeze") for x in e["dtcs"] if x["code"] != "P0299"), fr)
m = module(f, "ECM")
idents = {x["label"]: x["value"] for x in m["ident"]}
check("part numbers in Volvo's form", idents.get("Hardware part number (Volvo)") == "31665196 SB" and "31665197 AA, 31665198 AB" == idents.get("Software part numbers (Volvo)"), idents)
check("snapshot decoded as far as it is standardised", {x["id"]: x["value"] for x in m["dtcs"][0].get("freeze", [])} == {"rpm": "1960", "coolant": "88"}, m["dtcs"])
c = module(f, "CEM")
check("a module that says wait is waited for", c["state"] == "ok" and len(c["dtcs"]) == 2, c)
b = {x["code"]: x for x in c["dtcs"]}
check("a maker's code is kept as it is, without a title", b["B1A12"]["title"] == "" and b["B1A12"]["raw"] == "9A1213" and not b["B1A12"]["standard"] and "active" in b["B1A12"]["status"], b)
check("failure type and intermittent", b["U0198"]["ftbText"] == "Missing message" and "intermittent" in b["U0198"]["status"], b)
check("a module that refuses is not counted as read", module(f, "BCM")["state"] == "refused" and not module(f, "BCM")["read"]["stored"], module(f, "BCM"))
check("a module that is silent is listed with the reason", module(f, "TVM")["state"] == "silent" and "No answer" in module(f, "TVM")["stateText"], module(f, "TVM"))
check("each code counts once however often it is seen", f["faults"] == 6, f["faults"])

car.speed_kmh = 60
u.signals("speed", 4, lambda v: v["speed"].get("v") == 60)
s = u.get("state")
check("moving: locked", s["locked"] and not s["canPark"], s["lockWhy"])
check("moving: no full scan", not u.post("scan", kind="full")["ok"])
n = len(car.heard)
time.sleep(2)
heard = car.heard[n:]
check("moving: only OBD is asked, five times a second at most", all(w == "obd" for w, _ in heard) and len(heard) <= 12, (len(heard), heard[:3]))

elm.drop()
s = u.until(lambda s: s["phase"] == "lost", 5)
check("a lost connection is seen", s["phase"] == "lost", s)
s = u.until(lambda s: s["phase"] == "on", 20)
check("it connects again by itself", s["phase"] == "on", s)
s = u.until(lambda s: s["locked"], 5)
elm.mute = True
time.sleep(1)
u.until(lambda s: s["canPark"], 25)
s = u.get("state")
check("no fresh speed after driving: still locked until said otherwise", s["locked"] and s["canPark"], s["lockWhy"])
u.post("parked")
check("parked is believed", not u.get("state")["locked"])
bad = sorted({q[:1].hex() for _, q in car.heard} - {"01", "02", "03", "07", "09", "0a", "19", "22"})
check("nothing but reads ever reached the car", not bad, bad)
unknown = [x for x in elm.said if elm.command(x) == "?"]
check("every command is one the adapter knows", not unknown, unknown)
u.post("disconnect")
check("disconnects", u.until(lambda s: s["phase"] == "off", 5)["phase"] == "off")
u.end()
finish()
