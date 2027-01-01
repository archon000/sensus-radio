#!/usr/bin/env python3
"""The table of places: searching, and naming a position."""
import time
from harness import Unit, check, finish

u = Unit()
first = lambda q: (u.get("search", q=q)["results"] or [{"name": None, "sub": None}])[0]
for q, name, sub in (("stockholm", "Stockholm", "Stockholm, Sweden"), ("göteborg", "Gothenburg", "Västra Götaland, Sweden"), ("GOTEBORG", "Gothenburg", "Västra Götaland, Sweden"), ("malmo", "Malmö", "Skåne, Sweden"),
                     ("munchen", "Munich", "Bavaria, Germany"), ("köln", "Köln", "North Rhine-Westphalia, Germany"), ("lon", "London", "England, United Kingdom"), ("new york", "New York City", "New York, United States"),
                     ("paris, tex", "Paris", "Texas, United States"), ("paris", "Paris", "Île-de-France, France"), ("springfield, illinois", "Springfield", "Illinois, United States"), ("kobenhavn", "Copenhagen", None), ("st petersburg, fl", "St. Petersburg", "Florida, United States"),
                     ("clermont ferrand", "Clermont-Ferrand", None), ("ystad", "Ystad", None)):
    r = first(q)
    check("search: " + q, r["name"] == name and (sub is None or r["sub"] == sub), u.get("search", q=q)["results"][:3])
for q in ("", " ", ",", "zzzzqx", "a" * 300, "%", "|", "\t", "köln\n"):
    r = u.get("search", q=q)["results"]
    check("odd search %r" % q[:12], r == [] or q.strip() == "köln", r[:2])
check("never more than 8", len(u.get("search", q="san")["results"]) == 8)
t = time.time()
for _ in range(20): u.get("search", q="san")
print("one search: %.0f ms on this PC" % ((time.time() - t) * 50))
u.end()

v = Unit(link=True)
v.post("add/car")
for lat, lon, name, sub in ((57.7089, 11.9746, "Gothenburg", "Västra Götaland, Sweden"), (-33.87, 151.21, "Sydney", None), (40.7128, -74.006, None, "United States"), (67.0, 20.0, "Near ", None), (64.15, -21.94, "Reykjavík", None),
                            (-16.8, 179.98, None, "Fiji"), (0.0, -140.0, "Where the car is", None)):
    v.get("state"); time.sleep(0.2)
    before = v.get("state")["stamp"]
    v.gps(lat, lon)
    s = v.until(lambda s: s["stamp"] != before, 5)
    p = s["places"][0]
    check("a position in %s" % (name or sub), (name is None or p["name"].startswith(name)) and (sub is None or p["sub"].endswith(sub)) and s["gps"] == "ok" and p["known"], p)
check("no position is written to the log", "57.7" not in v.log() and "57708" not in v.log(), v.log())
v.end()
finish()
