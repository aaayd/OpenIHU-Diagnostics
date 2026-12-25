"""look.py - every page with the simulation behind it; used by part_dark.py, part_dark2.py and part_light.py, which take a folder for pictures"""
import os
import sys

from harness import Unit, check, finish  # noqa: F401
from screenkit import Screen, lacking

bad = lacking()
check("the screens use nothing that the unit's Qt lacks", not bad, bad)
u = Unit(ticks=5000000)
folder = sys.argv[1] if len(sys.argv) > 1 else None
if folder:
    os.makedirs(folder, exist_ok=True)
s = Screen(u, pictures=folder)
s.wait(1.5)
s.picture("00-welcome")
u.post("set", key="accepted", value=1)
s.wait(1.2)
s.picture("01-off")
u.connect("sim", 0)
u.scan("full")
u.post("record", preset="fuel")
s.wait(8)
ses = u.get("state")["session"]
u.post("record/mark", text="Under load")
s.wait(1.5)
u.post("record/stop")
PAGES = ["Overview", "Diagnostics", "Live data", "Modules", "History", "Head unit", "Export", "Settings"]


def tour(tag, all_=False, pages=PAGES):
    for p in pages:
        n = PAGES.index(p)
        s.tap("nav:" + p)
        s.wait(1.4)
        check("%s: %s shows its title" % (tag, p), s.says(p), s.texts()[:20])
        out = s.narrow()
        check("%s: %s has no text beyond the edge" % (tag, p), not out, out)
        s.picture("%s-%d-%s" % (tag, n + 1, p.replace(" ", "")))
        if p == "Diagnostics" and all_:
            for t in ("coverage", "compare", "can", "faults"):
                s.tap("chip:" + t)
                s.picture("%s-2-%s" % (tag, t))
            f = [i for i in s.items() if i.objectName().startswith("fault:")][0].objectName()
            s.tap(f); s.wait(1.2); s.picture(tag + "-2-fault"); s.tap("back")
        if p == "Live data" and all_:
            s.tap("preset:fuel"); s.wait(4); s.picture(tag + "-3-graphs"); s.tap("back")
            s.tap("sig:volts"); s.wait(3); s.picture(tag + "-3-reading"); s.tap("back")
        if p == "Modules" and all_:
            s.tap("mapView"); s.picture(tag + "-4-map"); s.tap("mapView")
            s.tap("module:ECM"); s.wait(1); s.picture(tag + "-4-module"); s.tap("back")
        if p == "History" and all_:
            s.tap("trends"); s.wait(0.6); s.picture(tag + "-5-trends"); s.tap("back")
            s.tap("session:" + ses); s.wait(0.6); s.picture(tag + "-5-session")
            s.tap("item:rec-01"); s.wait(1); s.tap("plotTouch"); s.picture(tag + "-5-replay"); s.tap("back"); s.tap("back")
        if p == "Export" and all_:
            s.tap("options"); s.picture(tag + "-7-options"); s.tap("options")
