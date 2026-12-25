"""The first four pages in the dark theme, with what opens from them"""
from look import PAGES, check, finish, s, tour, u

tour("dark", True, PAGES[:4])
check("no warnings from the screens", not s.warnings, sorted(set(s.warnings))[:12])
u.end()
finish()
