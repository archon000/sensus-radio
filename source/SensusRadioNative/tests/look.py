#!/usr/bin/env python3
"""Pictures of the screens in many kinds of weather, to look at: build/look/*.png.  python tests/look.py [part of a name]"""
import os
import sys
import time

from harness import HERE, Meteo, Unit, make_forecast
from screenkit import Screen

out = os.path.join(HERE, "build", "look")
os.makedirs(out, exist_ok=True)
want = sys.argv[1] if len(sys.argv) > 1 else ""
KINDS = dict(sun=dict(code=0, temp=24, rain={9: .4, 10: .9}), rain=dict(code=63, temp=9, wind=9, gusts=14, humidity=93, soon=[.4, .7, 1.2, .6, .3, .1, 0, 0, 0, 0, 0, 0, 0], rain={0: 2, 1: 1.2, 6: .5}, uv=1),
             night=dict(code=0, temp=6, night=True), ice=dict(code=73, temp=-3, swing=2, rain={0: .5, 1: .4, 2: .2}, soon=[.2] * 16, humidity=95, uv=0, visibility=2400), cloud=dict(code=3, temp=13),
             storm=dict(code=95, temp=19, wind=12, gusts=24, rain={0: 5}), fog=dict(code=45, temp=7, visibility=300, humidity=99), soon=dict(code=2, temp=17, soon=[0, 0, .3, .8, .5, .2, 0, 0, 0, 0, 0, 0]))
m = Meteo()
for name, how in KINDS.items():
    if want not in name:
        continue
    how = dict(dict(sunrise=0.1, sunset=23.9), **how)                       # day, whenever this runs
    m.forecast = make_forecast(**how)
    u = Unit(m); u.add("gothenburg"); u.post("online", on=1); u.until(lambda f: f["air"], path="forecast")
    s = Screen(u, True, out)
    s.until(lambda: s.find("strip:Hours")); s.wait(0.9)
    s.picture(name + "-half")
    s.place(False); s.wait(0.5); s.picture(name + "-full")
    if s.warnings: print(name, s.warnings[:5])
    s.view.close(); u.end()
os._exit(0)
