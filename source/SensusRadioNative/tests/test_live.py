#!/usr/bin/env python3
"""The real service against the real Open-Meteo: TLS, certificate, the whole query. Needs the internet; asks four times."""
from harness import Unit, check, finish

u = Unit()
s = u.get("state")
check("nothing is asked for before the user says yes", not s["online"] and not s["asked"])
p = u.add("gothenburg")
check("Gothenburg is found without the internet", p and p["sub"] == "Västra Götaland, Sweden", p)
u.post("online", on=1)
s = u.until(lambda s: s["error"] or u.get("forecast")["data"], 40)
f = u.get("forecast")
d = f["data"] or {}
check("a forecast comes", bool(d) and not s["error"], (s["error"], u.log()[-800:]))
if d:
    check("for that place", abs(d["latitude"] - 57.7) < 0.3 and abs(d["longitude"] - 12) < 0.3 and d["utc_offset_seconds"] in (3600, 7200))
    for part, n in (("hourly", 240), ("daily", 10), ("minutely_15", 16)):
        bad = [k for k, v in d[part].items() if len(v) != n or v[0] is None]
        check("%s: every value asked for is there, %d times" % (part, n), not bad and len(d[part]) > 1, bad)
    check("the weather now: every value", all(isinstance(v, (int, float)) for v in d["current"].values()) and len(d["current"]) == 13, d["current"])
a = u.until(lambda f: f["air"], 30, "forecast")["air"]
check("the air quality comes", bool(a) and a["current"]["european_aqi"] is not None, u.log()[-500:])
u.post("find", q="Smögen")
r = u.until(lambda r: not r["busy"], 30, "found")
check("the search on the internet", any(x["name"] == "Smögen" for x in r["results"]), r)
u.add("malmö")
u.post("overview")
o = u.until(lambda o: o["data"], 30, "overview")
check("the overview of two places", len(o["data"]) == 2 and len(o["ids"]) == 2, str(o)[:300])
print(u.log())
u.end()
finish()
