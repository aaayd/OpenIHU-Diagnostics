"""The black box by itself: the simulated car gets a new fault and a voltage drop after a minute"""
from harness import Unit, check, finish

u = Unit(ticks=2**32 - 25000)
ses = u.connect("sim", 2)["session"]
u.post("set", key="boxBefore", value=15), u.post("set", key="boxAfter", value=5)
s = u.until(lambda s: s["blackbox"]["seen"] >= 1 and not s["blackbox"]["pending"] and s["blackbox"]["last"], 90)
evs = [x for x in u.get("session", id=ses)["items"] if x["type"] == "event"]
check("a new fault or a voltage drop is kept without being asked", len(evs) >= 1 and all(x["kind"] in ("fault", "voltage") for x in evs), evs)
check("with what was before it", evs and evs[0]["seconds"] >= 15, evs)
u.end()
finish()
