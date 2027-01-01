#!/usr/bin/env python3
"""The real screens, off the screen, in front of the real service and a stand-in for Open-Meteo. Needs PySide6.
  python tests/test_screens.py [part]     the parts do not depend on each other; without one all run at the same time
Pictures of every page go to build/screens."""
import os
import subprocess
import sys
import time

PARTS = "full half start wrong units".split()
if len(sys.argv) < 2:
    jobs = [(p, subprocess.Popen([sys.executable, os.path.abspath(__file__), p], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", env=dict(os.environ, PYTHONIOENCODING="utf-8"))) for p in PARTS]
    bad = 0
    for p, j in jobs:
        out = j.communicate()[0]
        print("== %s\n%s" % (p, out.rstrip()))
        bad |= j.returncode
    sys.exit(bad)

from harness import HERE, Meteo, Unit, check, finish, make_forecast  # noqa: E402
from PySide6.QtCore import QPointF  # noqa: E402
from screenkit import Screen, lacking  # noqa: E402

OUT = os.path.join(HERE, "build", "screens")
os.makedirs(OUT, exist_ok=True)
DAY = dict(sunrise=0.1, sunset=23.9)


def cut(s):
    """texts that are shortened with dots, and texts that lie on other texts"""
    out = [i.property("text")[:40] for i in s.items() if i.property("truncated") and i.property("text")]
    return out


def scrolls(i):
    while i:
        if i.property("contentY") is not None: return True
        i = i.parentItem()
    return False


def tidy(s, where):
    check("%s: nothing cut off or outside" % where, not cut(s) and not s.narrow(), (cut(s), s.narrow()))
    low = [(i.objectName() or i.metaObject().className(), y) for i in s.items(s.core) for y in [i.mapToItem(s.core, QPointF(0, i.height())).y()] if not scrolls(i) and i.height() > 0 and y > s.core.height() + 1]
    side = [i.property("text") for i in s.items() if i.property("text") and i.property("contentWidth") and i.width() > 0 and i.mapToItem(s.core, QPointF(0, 0)).x() < 8]
    check("%s: nothing below the edge or against the side" % where, not low and not side, (low[:5], side[:5]))
    small = []
    for i in s.items():
        if i.metaObject().className().startswith("QQuickMouseArea") and i.objectName() and (i.width() < 56 or i.height() < 45):
            small.append((i.objectName(), i.width(), i.height()))
    check("%s: everything to press is large enough" % where, not small, small)


def ready(how=None, **kw):
    m = Meteo(); m.forecast = make_forecast(**dict(DAY, **(how or {}))); u = Unit(m, **kw)
    u.add("gothenburg"); u.post("online", on=1); u.until(lambda _: u.get("forecast")["air"])
    return m, u


def again(u, s):
    """refreshes and waits until the screen has it"""
    n = u.get("state")["tries"]; u.post("refresh"); t = u.until(lambda x: x["tries"] > n)["stamp"]
    s.until(lambda: s.core.property("stamp") == t, 8); s.wait(0.2)


def full():
    check("nothing the unit's Qt 5.1 lacks", not lacking(), lacking())
    m, u = ready(dict(code=2, temp=14, soon=[0, 0, .3, .8, .5, .2], rain={5: 1.0, 9: .4}))
    s = Screen(u, False, OUT)
    s.until(lambda: s.says("Partly cloudy")); s.wait(0.5)
    check("now: temperature, words, line", s.says("14°") and s.says("Feels like 13°") and (s.says("Rain in about 30 min") or s.says("Rain in about 15 min")), s.texts())
    check("air quality, source", s.says("Fair") and s.says("Open-Meteo.com"))
    tidy(s, "full"); s.picture("full-1")
    f = s.find("scroll")
    for k in (2, 3):
        f.setProperty("contentY", min(f.property("contentY") + 740, f.property("contentHeight") - f.height())); s.wait(0.2); tidy(s, "full %d" % k); s.picture("full-%d" % k)
    s.tap("day:2"); check("a day opens", s.core.property("page") == "day" and s.says("Hour by hour")); s.wait(0.3); tidy(s, "day"); s.picture("full-day")
    d = s.core.property("dayShown"); s.tap("after"); check("the next day", s.core.property("dayShown") == d + 1)
    for _ in range(12): s.tap("after", 0.02)
    check("the last day is the end", s.core.property("dayShown") == 9); s.wait(0.2); s.picture("full-day-last")
    s.tap("back"); s.tap("settings"); tidy(s, "settings"); s.picture("full-settings")
    s.tap("temp:f"); check("a setting is taken", s.until(lambda: u.get("state")["settings"]["temp"] == "f"))
    s.tap("back"); check("and shown", s.until(lambda: s.says("57°")))
    n = len(m.asked); s.tap("refresh"); check("refresh asks again", s.until(lambda: len(m.asked) > n))
    s.tap("place"); s.tap("find"); s.type("oslo"); check("found while typing", s.until(lambda: s.says("Oslo, Norway")), s.texts()); tidy(s, "search"); s.picture("full-search")
    s.tap("found:0"); check("the new place is shown", s.until(lambda: s.core.property("page") == "" and s.says("Oslo")))
    for t in ("tromso", "new york"): u.add(t)
    s.wait(1); s.tap("place"); check("each with its weather", s.until(lambda: len([t for t in s.texts() if t == "57°"]) >= 4), s.texts()); s.wait(0.3); tidy(s, "places"); s.picture("full-places")
    s.tap("edit"); s.wait(0.2); s.picture("full-places-edit"); i = u.get("state")["places"][1]["id"]; s.tap("remove:%d" % i)
    check("a place is removed", s.until(lambda: len(u.get("state")["places"]) == 3)); s.tap("edit")
    s.tap("at:%d" % u.get("state")["places"][0]["id"]); check("another is chosen", s.until(lambda: s.core.property("page") == "" and s.says("Gothenburg")))
    s.tap("place"); s.tap("find"); s.type("xqz"); s.tap("internet"); check("the search on the internet", s.until(lambda: s.says("Smögen"))); s.tap("found:0")
    check("its place is taken", s.until(lambda: s.says("Smögen")))
    check("no complaints from the QML", not s.warnings, s.warnings[:5]); u.end()


def half():
    m, u = ready(dict(code=3, temp=-12, swing=3, wind=8, gusts=20, uv=0))
    s = Screen(u, True, OUT)
    s.until(lambda: s.says("Overcast")); s.wait(0.5)
    check("now", s.says("-12°") and s.says("Strong gusts"), s.texts()[:30]); tidy(s, "half"); s.picture("half-1")
    asked = []; s.plane.fullScreenAsked.connect(lambda: asked.append(1))
    check("full screen is not asked for by itself", not asked)
    s.tap("full"); check("only by the button", asked == [1])
    s.tap("strip:Days"); check("the days", s.says("Today")); tidy(s, "half days"); s.picture("half-days")
    s.tap("day:1"); s.wait(0.2); check("a day in the half screen", s.core.property("page") == "day"); tidy(s, "half day"); s.picture("half-day")
    s.place(False); s.wait(0.3); check("it stays open in full screen", s.says("Hour by hour")); s.place(True); s.tap("back")
    s.tap("place"); s.wait(0.3); tidy(s, "half places"); s.picture("half-places")
    l = [i for i in s.items() if i.property("contentY") is not None][0]; l.setProperty("contentY", 60); s.wait(3.5); check("a list stays where it was scrolled to", l.property("contentY") == 60, l.property("contentY")); s.tap("find"); s.wait(0.2); s.picture("half-search-empty")
    s.type("malmo"); s.until(lambda: s.says("Malmö")); s.wait(0.2); tidy(s, "half search"); s.picture("half-search"); s.tap("found:0"); check("a place found in the half screen", s.until(lambda: s.says("Malmö")))
    u.post("add", name="Llanfairpwllgwyngyllgogerychwyrndrobwll", sub="Wales, United Kingdom", lat=53220, lon=-4200); s.until(lambda: s.says("Llanfair")); s.wait(0.3)
    check("a long name does not leave its place", not s.narrow() and s.find("place").width() <= 650, s.narrow()); s.picture("half-long")
    s.core.setProperty("page", "settings"); s.wait(0.2); s.picture("half-settings"); s.tap("back")
    check("no complaints from the QML", not s.warnings, s.warnings[:5]); u.end()


def start():
    m = Meteo(); m.forecast = make_forecast(**DAY); u = Unit(m, link=True)
    s = Screen(u, True, OUT); s.until(lambda: s.find("allow")); s.wait(0.2)
    check("first it asks", s.says("The weather for your drive") and m.asked == []); tidy(s, "first question"); s.picture("start-half"); s.place(False); s.wait(0.2); s.picture("start-full")
    s.tap("later"); s.until(lambda: s.says("Which place?")); check("no is taken", u.get("state")["online"] is False); s.picture("start-place"); s.place(True); s.wait(0.2); tidy(s, "which place"); s.picture("start-place-half")
    s.tap("car"); check("waiting for the position", s.until(lambda: s.says("Waiting for the car's position"))); s.picture("start-gps")
    u.gps(59.3293, 18.0686); check("offline, with a way on", s.until(lambda: s.says("The app is offline")), s.texts()); s.picture("start-offline"); check("still nothing asked", m.asked == [])
    s.tap("allow"); check("then the weather where the car is", s.until(lambda: s.says("Stockholm") and s.says("14°")), s.texts()[:20]); s.picture("start-car")
    check("no complaints from the QML", not s.warnings, s.warnings[:5]); u.end()


def wrong():
    m, u = ready(); m.status = 500
    s = Screen(u, False, OUT); s.until(lambda: s.says("14°"))
    s.tap("refresh"); check("a failure is told, the weather stays", s.until(lambda: s.says("answered 500")) and s.says("14°"), s.texts()); s.picture("wrong-refresh")
    u.add("rome"); check("no weather at all: said, with a button", s.until(lambda: s.find("again")), s.texts()); s.wait(0.3); s.picture("wrong-none"); s.place(True); s.wait(0.2); tidy(s, "no weather"); s.picture("wrong-none-half")
    m.status = 200; s.tap("again"); check("and it comes back", s.until(lambda: s.says("Rome") and s.says("14°")))
    for what in ("hourly", "daily", "current", "minutely_15"):               # a part is missing or holds nothing
        m.forecast = make_forecast(**DAY); del m.forecast[what]; again(u, s)
        check("without %s it goes on" % what, not s.warnings and (s.says("14°") or s.find("again") or s.says("Getting")), (s.warnings[:3], s.texts()[:10]))
    f = make_forecast(**DAY); m.forecast = dict(f, hourly={k: v if k == "time" else [None] * 240 for k, v in f["hourly"].items()}); again(u, s)
    m.forecast = dict(f, hourly={k: v if k in ("time", "temperature_2m") else [None] * 240 for k, v in f["hourly"].items()}, daily={k: v if k in ("time", "temperature_2m_max") else [None] * 10 for k, v in f["daily"].items()}); again(u, s)
    s.place(False); s.wait(0.4); check("with nothing but temperatures it still shows them", s.says("14°") and not s.warnings, (s.warnings[:4], s.texts()[:20])); s.picture("wrong-bare")
    u.kill(); s.wait(4); check("the service gone: the last weather stays", s.says("14°"))
    u.start(); check("and it is found again", s.until(lambda: s.core.property("silent") == 0, 8)); u.end()


def units():
    m, u = ready(dict(code=61, temp=0.4, swing=8, wind=10, gusts=15, soon=[.3] * 5, rain={0: 1.2}), link=True); u.units(1, 1, 1)
    s = Screen(u, False, OUT); check("as the car: F, 12 h, mph", s.until(lambda: s.says("33°") and s.says("mph") and s.says("pm")), s.texts()[:60]); s.wait(0.4); tidy(s, "US units"); s.picture("units-1")
    s.find("scroll").setProperty("contentY", 1000); s.wait(0.2); s.picture("units-2"); s.place(True); s.wait(0.3); tidy(s, "US units, half"); s.picture("units-half")
    u.post("set", key="temp", value="c"); u.post("set", key="clock", value="24"); u.post("set", key="wind", value="ms"); u.post("set", key="rain", value="in"); s.place(False)
    check("the own choice comes first", s.until(lambda: s.says("0°") and s.says("m/s") and not s.says(" pm") and s.says(" in"), 8), s.texts()); check("never -0", not any(t.startswith("-0") for t in s.texts()))
    for h, name in ((-3, "west of here"), (13, "far east")):
        m.forecast = make_forecast(tz=h * 3600, **DAY); u.post("refresh")
        t = "%02d" % time.gmtime(time.time() + h * 3600 + 7200).tm_hour; check("the clock of the place, %s" % name, s.until(lambda: s.core.property("m").toVariant()["zone"] == h * 3600 and t in s.texts(), 8), (t, s.texts()))
    check("no complaints from the QML", not s.warnings, s.warnings[:5]); u.end()


globals()[sys.argv[1]]()
finish()
