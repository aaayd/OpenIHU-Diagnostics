"""The black box, with the simulated car that gets a new fault and a voltage drop after a minute"""
import time

from harness import Unit, check, finish

u = Unit(ticks=2**32 - 25000)
s = u.connect("sim", 2)
ses = s["session"]
u.post("set", key="boxBefore", value=15), u.post("set", key="boxAfter", value=5)
time.sleep(16)                                              # something has to be there before
u.post("keep", text="By hand")
s = u.until(lambda s: not s["blackbox"]["pending"] and s["blackbox"]["last"], 15)
ev = next(x for x in u.get("session", id=ses)["items"] if x["type"] == "event")
check("the black box keeps what was before and after", ev["seconds"] >= 10 and ev["text"] == "By hand", ev)
d = u.get("series", id=ses, file=ev["file"], ids="rpm", points=100)
at = [m[0] for m in d["marks"]][0]
check("with the moment itself marked", 8000 <= at <= 16500 and d["lengthMs"] > at + 3000, (at, d["lengthMs"]))
s = u.until(lambda s: s["blackbox"]["seen"] >= 2 and not s["blackbox"]["pending"], 70)
evs = [x for x in u.get("session", id=ses)["items"] if x["type"] == "event"]
check("a new fault or a voltage drop is kept without being asked", len(evs) >= 2 and any(x["kind"] in ("fault", "voltage") for x in evs), evs)

u.end()
finish()
