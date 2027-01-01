"""harness.py - the real service (the PC build) against a folder that stands in for the unit, and a stand-in for Open-Meteo"""
import atexit
import json
import math
import mmap
import os
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SVC = os.path.join(HERE, "build", "host", "weathersvc.exe")
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "tests"))
failed, count = [], 0


def check(name, ok, detail=""):
    global count
    count += 1
    if not ok:
        failed.append(name)
    print("%s  %s%s" % ("ok  " if ok else "FAIL", name, "" if ok else "  -> %s" % (str(detail)[:600],)), flush=True)
    return ok


def finish():
    print("%d checks, %d failed%s" % (count, len(failed), ": " + "; ".join(failed) if failed else ""), flush=True)
    os._exit(1 if failed else 0)


def make_forecast(code=2, temp=14.0, swing=5.0, rain=(), night=False, wind=5.0, gusts=9.0, now=None, tz=7200, sunrise=6, sunset=20, visibility=24000, soon=(), humidity=62, uv=5.0, days=None, dry=False):
    """an answer as Open-Meteo gives it. rain: {hour from now: mm}; soon: mm in each quarter of an hour from now"""
    now = int(now or time.time())
    day0 = (now + tz) // 86400 * 86400 - tz
    rain = dict(rain)
    if night:                                               # it is always night in these places
        sunrise, sunset = 23.5, 23.8
    hours = [day0 + 3600 * i for i in range(240)]
    hot = lambda t: temp + swing * math.sin(((t + tz) % 86400 / 3600 - 9) / 24 * 2 * math.pi) - swing * math.sin(((now + tz) % 86400 / 3600 - 9) / 24 * 2 * math.pi) + 1.5 * math.sin((t - now) / 200000)
    light = lambda t: int(sunrise <= (t + tz) % 86400 / 3600 < sunset)
    wet = [rain.get((t - now // 3600 * 3600) // 3600, 0.0) for t in hours]
    codes = [(61 if temp > 1.5 else 73) if w else code if abs(t - now) < 7200 else [code, 2, 3, 1][i // 24 % 4] for i, (t, w) in enumerate(zip(hours, wet))]
    temps = [round(hot(t), 1) for t in hours]
    d = range(10)
    mix = days or [code, 61, 3, 1, 0, 80, 95, 71, 45, 2]
    q0 = now // 900 * 900
    return {
        "latitude": 57.7, "longitude": 11.97, "utc_offset_seconds": tz, "timezone": "Europe/Stockholm", "elevation": 12,
        "current": {"time": q0, "interval": 900, "temperature_2m": round(temp, 1), "apparent_temperature": round(temp - wind / 4, 1), "relative_humidity_2m": humidity, "is_day": 0 if night else light(now),
                    "precipitation": (list(soon) + [0])[0], "weather_code": code, "cloud_cover": 40, "pressure_msl": 1013.4, "wind_speed_10m": wind * 3.6, "wind_direction_10m": 225, "wind_gusts_10m": gusts * 3.6},
        "minutely_15": {"time": [q0 + 900 * i for i in range(16)], "precipitation": [(list(soon) + [0.0] * 16)[i] for i in range(16)]},
        "hourly": {"time": hours, "temperature_2m": temps, "apparent_temperature": [round(t - 1.5, 1) for t in temps], "precipitation_probability": [min(100, 35 + int(w * 40)) if w else i % 9 for i, w in enumerate(wet)],
                   "precipitation": wet, "weather_code": codes, "wind_speed_10m": [round(wind * 3.6 + 4 * math.sin(i / 5), 1) for i in range(240)], "wind_gusts_10m": [round(gusts * 3.6 + 6 * math.sin(i / 5), 1) for i in range(240)],
                   "wind_direction_10m": [(200 + i * 3) % 360 for i in range(240)], "uv_index": [uv if light(t) else 0 for t in hours], "visibility": [visibility] * 240, "is_day": [light(t) for t in hours]},
        "daily": {"time": [day0 + 86400 * i for i in d], "weather_code": [mix[i % len(mix)] for i in d], "temperature_2m_max": [round(max(temps[i * 24:i * 24 + 24]) + (i * 7 % 5) - 2, 1) for i in d],
                  "temperature_2m_min": [round(min(temps[i * 24:i * 24 + 24]) + (i * 3 % 4) - 2, 1) for i in d], "sunrise": [int(day0 + 86400 * i + sunrise * 3600 + 720) for i in d], "sunset": [int(day0 + 86400 * i + sunset * 3600 + 1500) for i in d],
                  "uv_index_max": [uv] * 10, "precipitation_sum": [round(sum(wet[i * 24:i * 24 + 24]) + (3.2 if mix[i % len(mix)] in (61, 80, 95) else 0), 1) for i in d], "precipitation_probability_max": [75 if mix[i % len(mix)] in (61, 80, 95, 71) else 5 for i in d],
                  "snowfall_sum": [2.1 if mix[i % len(mix)] in (71, 73) else 0 for i in d], "wind_speed_10m_max": [wind * 3.6 + 8 + i for i in d], "wind_gusts_10m_max": [gusts * 3.6 + 9 + i for i in d], "wind_direction_10m_dominant": [225 + i * 10 for i in d]}}


class Meteo:
    """plays api., geocoding-api. and air-quality-api.open-meteo.com"""

    def __init__(self):
        me = self
        self.asked, self.status, self.body, self.delay, self.cut = [], 200, None, 0, False
        self.forecast = make_forecast()
        self.air = {"current": {"time": int(time.time()), "european_aqi": 28, "us_aqi": 41, "pm2_5": 6.1, "pm10": 11.0, "ozone": 60, "nitrogen_dioxide": 9}}
        self.found = [{"name": "Smögen", "latitude": 58.3551, "longitude": 11.2249, "country": "Sweden", "admin1": "Västra Götaland"}]

        class H(BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def log_message(self, *a): pass

            def do_GET(self):
                path, _, q = self.path.partition("?")
                q = dict(urllib.parse.parse_qsl(q, keep_blank_values=True))
                me.asked.append((path, q, dict(self.headers)))
                time.sleep(me.delay)
                if path == "/v1/search": o = {"results": me.found} if me.found else {"generationtime_ms": 0.5}
                elif path == "/v1/air-quality": o = me.air
                elif "," in q.get("latitude", ""): o = [dict(me.forecast, latitude=float(x)) for x in q["latitude"].split(",")]
                else: o = me.forecast
                body = me.body if me.body is not None else json.dumps(o).encode()
                self.send_response(me.status)
                self.send_header("Content-Type", "application/json")
                self.send_header("Transfer-Encoding", "chunked")
                self.end_headers()
                for i in range(0, len(body), 1400):
                    p = body[i:i + 1400]
                    self.wfile.write(b"%x\r\n%s\r\n" % (len(p), p))
                    if me.cut:
                        self.wfile.flush(); self.connection.shutdown(socket.SHUT_RDWR); self.close_connection = True
                        return
                self.wfile.write(b"0\r\n\r\n")
        self.http = ThreadingHTTPServer(("127.0.0.1", 0), H)
        self.http.daemon_threads = True
        self.http.handle_error = lambda *a: None               # the service hangs up on what it does not want
        self.url = "http://127.0.0.1:%d" % self.http.server_port
        threading.Thread(target=self.http.serve_forever, daemon=True).start()

    def paths(self): return [p for p, _, _ in self.asked]


class Unit:
    LINK = struct.Struct("<IIIiiIiiiI64s40s")               # core/link.h

    def __init__(self, server=None, link=False, permit=False):
        import build
        self.proc = None
        atexit.register(lambda: self.proc and self.proc.kill())
        self.root = tempfile.mkdtemp(prefix="sensus-weather-")
        self.app = os.path.join(self.root, "HDD3", "Qt", "0x000000D3", "app")
        self.data = os.path.join(self.root, "HDD3", "Qt", "0x000000D3", "data")
        build.content(self.app)
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            self.port = s.getsockname()[1]
        self.server, self.proc, self.permit = server, None, permit
        self.link_name = "SensusWeatherTest%d" % self.port if link else None
        self.link = mmap.mmap(-1, self.LINK.size, tagname=self.link_name) if link else None
        self.start()

    def start(self):
        a = [SVC, "--root", self.root, "--port", str(self.port)] + (["--server", self.server.url.replace("127.0.0.1", "localhost") if self.permit else self.server.url] if self.server else []) + (["--permit"] if self.permit else []) + (["--link", self.link_name] if self.link else [])
        self.proc = subprocess.Popen(a, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(100):
            try:
                self.get("log")
                return
            except OSError:
                time.sleep(0.05)
        raise SystemExit("the service does not answer")

    def kill(self):
        self.proc.kill()
        self.proc.wait()

    def end(self):
        self.kill()
        if self.link: self.link.close()
        shutil.rmtree(self.root, ignore_errors=True)

    def log(self): return open(os.path.join(self.data, "weather.log"), encoding="utf-8", errors="replace").read()

    def call(self, method, path, **q):
        url = "http://127.0.0.1:%d/api/%s" % (self.port, path) + ("?" + urllib.parse.urlencode(q) if q else "")
        try:
            with urllib.request.urlopen(urllib.request.Request(url, method=method), timeout=20) as r:
                return json.loads(r.read())
        except urllib.error.HTTPError as e:
            return dict(json.loads(e.read()), http=e.code)

    def get(self, path, **q): return self.call("GET", path, **q)
    def post(self, path, **q): return self.call("POST", path, **q)

    def until(self, what, seconds=12, path="state"):
        end = time.time() + seconds
        while time.time() < end:
            s = self.get(path)
            if what(s):
                return s
            time.sleep(0.05)
        return self.get(path)

    def add(self, text):
        """searches a place as the screen does and takes the first; returns it"""
        r = self.get("search", q=text)["results"]
        if r: self.post("add", **r[0])
        return r[0] if r else None

    # the screen's half of the shared block
    def linked(self):
        k = "gps_want gps_state gps_seq lat lon units_known temp clock speed tile_seq text icon".split()
        d = dict(zip(k, self.LINK.unpack(self.link[:self.LINK.size])))
        for t in ("text", "icon"): d[t] = d[t].split(b"\0")[0].decode("utf-8")
        return d

    def gps(self, lat, lon):
        seq = self.linked()["gps_seq"]
        self.link[8:12] = struct.pack("<I", seq + 1)
        self.link[12:20] = struct.pack("<ii", round(lat * 3600000), round(lon * 3600000))
        self.link[8:12] = struct.pack("<I", seq + 2)

    def units(self, temp, clock, speed):
        self.link[24:36] = struct.pack("<iii", temp, clock, speed)
        self.link[20:24] = struct.pack("<I", 1)
