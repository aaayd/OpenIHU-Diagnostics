"""Every page in the light theme, with the largest text and other units"""
from look import check, finish, s, tour, u

for k, v in dict(theme="light", textScale=130, temp="F", pressure="psi", distance="mi").items():
    u.post("set", key=k, value=v)
s.wait(1.3)
tour("light", True)
check("no warnings from the screens", not s.warnings, sorted(set(s.warnings))[:12])
u.end()
finish()
