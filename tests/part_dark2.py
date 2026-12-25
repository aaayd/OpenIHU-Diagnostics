"""The last four pages in the dark theme, and the place on the home screen"""
from look import PAGES, check, finish, s, tour, u

tour("dark", True, PAGES[4:])
s.place(True)
s.wait(1.5)
check("the place on the home screen: values, simulation named", s.says("SIMULATION") and s.says("Battery"), s.texts())
s.picture("tile")
asked = []
s.plane.fullScreenAsked.connect(lambda: asked.append(1))
s.tap("full")
check("and it asks for the full screen", asked == [1])
u.kill()
check("the service gone: says so instead of old values", s.until(lambda: s.says("Starting"), 20), s.texts())
s.picture("tile-off")
check("no warnings from the screens", not s.warnings, sorted(set(s.warnings))[:12])
u.end()
finish()
