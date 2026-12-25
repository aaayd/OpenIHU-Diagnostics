"""An adapter in a car with 29-bit identifiers and more values; adapters and cars that do not work"""
import socket
import threading

from harness import Unit, check, finish, module
import simcar

u, car = Unit(ticks=1000), simcar.Car(simcar.PIDS_RICH, wide=True)
elm = simcar.Elm(car)
s = u.connect("elm", elm.port)
check("connects with 29-bit identifiers", s["phase"] == "on" and "29 bit" in s["linkText"], s)
v = u.signals("oil_temp,rail_want,rail_is,rail_diff,boost_want,boost_is,boost_diff,boost_state,egr_want,egr_is,dpf_dp,egt1,egt4,dpf_t_in,regen_on,regen_kind,regen_due,regen_time,regen_dist,nox1,odo", 12)
want = dict(oil_temp=83, rail_want=32000, rail_is=31970, rail_diff=-30, boost_want=101, boost_is=100.8, boost_diff=-0.2, boost_state=2, egr_want=25.1, egr_is=24.3, dpf_dp=-0.1, egt1=410, egt4=350, dpf_t_in=410,
            regen_on=0, regen_kind=1, regen_due=31.4, regen_time=240, regen_dist=412, nox1=200, odo=84210)
for k, x in want.items():
    check("value of " + k, v[k]["q"] == "ok" and abs(v[k].get("v", 1e9) - x) < 0.02 * abs(x) + 0.06, v[k])
v = u.signals("nox2", 3)
check("a sensor that says it has no value gets none", v["nox2"]["q"] == "invalid" and "v" not in v["nox2"], v)
v = u.signals("bat_v", 8)
check("modules are asked there too", v["bat_v"]["q"] == "ok", v)
f = u.scan("full", 90)
check("full scan", f["outcome"] == "complete" and module(f, "ECM")["state"] == "ok" and module(f, "CEM")["dtcs"], f["outcome"])
u.post("disconnect")
u.until(lambda s: s["phase"] == "off", 5)

car2 = simcar.Car()                                         # a car whose modules cannot be reached by address
car2.modules = {}
e2 = simcar.Elm(car2)
check("connects", u.connect("elm", e2.port)["phase"] == "on")
f = u.scan("full", 90)
later = [m for m in f["modules"] if m["state"] == "skipped"]
check("when no module answers it stops asking after a few", len(later) > 15 and "Not asked" in later[0]["stateText"], len(later))
check("and the OBD part is there all the same", len(module(f, "ECM-OBD")["dtcs"]) == 4)
v = u.signals("bat_v", 2)
check("the reason is given with the value", "did not answer" in v["bat_v"].get("why", "") and v["bat_v"]["q"] != "ok", v)
u.post("disconnect")
u.until(lambda s: s["phase"] == "off", 5)

with socket.socket() as x:
    x.bind(("127.0.0.1", 0))
    free = x.getsockname()[1]
s = u.connect("elm", free)
check("nobody there: says so", s["phase"] == "off" and "could not be reached" in s["message"], s["message"])


class Dead(simcar.Car):
    def obd(self, q): return {}


s = u.connect("elm", simcar.Elm(Dead()).port, 30)
check("ignition off: says so", s["phase"] == "off" and "ignition" in s["message"], s["message"])
odd = simcar.listen()


def web():
    c, _ = odd.accept()
    c.recv(100)
    c.sendall(b"HTTP/1.1 400 Bad Request\r\n\r\n")


threading.Thread(target=web, daemon=True).start()
s = u.connect("elm", odd.getsockname()[1], 30)
check("something else at the address: says so", s["phase"] == "off" and "not as an ELM327" in s["message"], s["message"])
for a in ("999.1.1.1", "", "example.com"):
    check("address %r is refused" % a, not u.post("connect", kind="elm", ip=a, port=35000)["ok"])
u.end()
finish()
