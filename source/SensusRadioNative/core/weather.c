/* weather.c - the places and settings, and the forecasts for them from Open-Meteo.
 *
 * One thread does everything on the internet, one thing after the other, as the unit lets the app reach one host at a
 * time. Nothing goes online before the user has said yes. A forecast is kept on the disk as it came, so the app has
 * something to show at once, and in a tunnel. */
#include "app.h"
#include "platform/platform.h"
#include "net/net.h"

#define FRESH_SHOWN 900u                              /* seconds: how old a forecast may get while somebody looks, */
#define FRESH_HIDDEN 3600u                            /* and while only the tile shows it */
#define FRESH_AIR 3600u
#define SHOWN_MS 10000u                               /* the screen asks at least every few seconds */
#define FORECAST_MAX (256u << 10)

static const char FORECAST[] = "/v1/forecast?timezone=auto&timeformat=unixtime&forecast_days=10&forecast_minutely_15=16"
  "&current=temperature_2m,apparent_temperature,relative_humidity_2m,is_day,precipitation,weather_code,cloud_cover,pressure_msl,wind_speed_10m,wind_direction_10m,wind_gusts_10m"
  "&minutely_15=precipitation"
  "&hourly=temperature_2m,apparent_temperature,precipitation_probability,precipitation,weather_code,wind_speed_10m,wind_gusts_10m,wind_direction_10m,uv_index,visibility,is_day"
  "&daily=weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset,uv_index_max,precipitation_sum,precipitation_probability_max,snowfall_sum,wind_speed_10m_max,wind_gusts_10m_max,wind_direction_10m_dominant";
static const char AIR[] = "/v1/air-quality?timezone=auto&timeformat=unixtime&current=european_aqi,us_aqi,pm2_5,pm10,ozone,nitrogen_dioxide";
static const char OVERVIEW[] = "/v1/forecast?timezone=auto&timeformat=unixtime&forecast_days=1&current=temperature_2m,weather_code,is_day&daily=temperature_2m_max,temperature_2m_min";
static const char SEARCH[] = "/v1/search?count=10&language=en&format=json&name=";

static struct { const char *key, *allowed; char value[8]; } g_set[] = {
  { "temp", "auto c f ", "auto" }, { "wind", "auto kmh mph ms ", "auto" }, { "rain", "mm in ", "mm" }, { "clock", "auto 24 12 ", "auto" },
};
enum { SET_TEMP, SET_WIND, SET_RAIN, SET_CLOCK, SETS };

typedef struct { char *text; u32 len, at; int lat, lon; u32 id; } sheet;      /* an answer, when it came and where it is for */

static place g_place[PLACES_MAX];
static u32 g_places, g_selected, g_next_id = CAR_ID + 1;
static int g_online, g_asked;                         /* may it go online; has the user been asked */
static const char *g_server;

static sheet g_fc, g_air, g_over;
static u32 g_stamp = 1, g_over_stamp, g_shown_at, g_ever_shown;
static int g_force, g_over_want, g_find_want, g_find_busy;
static const char *g_busy = "";
static char g_error[260], g_find[80], *g_found, g_find_error[260];
static u32 g_tries;                                    /* forecasts asked for, with or without success */
static u32 g_wait_from, g_wait_ms, g_fails, g_air_tried, g_air_waits;
static u32 g_gps_seq, g_gps_since, g_tile_at;
static int g_gps_fix, g_near_lat = NOWHERE, g_near_lon = NOWHERE;

static place *find(u32 id) { u32 i; for (i = 0; i < g_places; i++) if (g_place[i].id == id) return &g_place[i]; return 0; }
static int shown(void) { return g_ever_shown && pl_ticks() - g_shown_at < SHOWN_MS; }
static int far(int a, int b, int most) { return a - b > most || b - a > most; }
static void changed(void) { g_tile_at = 0; g_stamp++; }

/* ---- the disk ---------------------------------------------------------------------- */

static void save(void)
{
  st_buf b;
  char path[340];
  u32 i;
  sb_init(&b);
  sb_fmt(&b, "{\"online\":%s,\"asked\":%s,\"selected\":%u,\"next\":%u", g_online ? "true" : "false", g_asked ? "true" : "false", g_selected, g_next_id);
  for (i = 0; i < SETS; i++) sb_fmt(&b, ",\"%s\":\"%s\"", g_set[i].key, g_set[i].value);
  sb_str(&b, ",\"places\":[");
  for (i = 0; i < g_places; i++) {
    sb_fmt(&b, "%s{\"id\":%u,\"lat\":%d,\"lon\":%d,\"name\":", i ? "," : "", g_place[i].id, g_place[i].lat, g_place[i].lon);
    sb_json(&b, g_place[i].name); sb_str(&b, ",\"sub\":"); sb_json(&b, g_place[i].sub); sb_str(&b, "}");
  }
  sb_str(&b, "]}\n");
  st_fmt(path, sizeof path, "%s\\settings.json", g_data);
  if (b.failed || pl_write_all(path, b.p, b.len)) pl_log("the settings could not be saved");
  sb_free(&b);
}

static int allowed(const char *list, const char *v)
{
  char w[12];
  st_fmt(w, sizeof w, "%s ", v);
  return st_len(v) > 0 && st_len(v) < 8 && !st_find(v, " ") && st_find(list, w) != 0 && (st_starts(list, w) || st_find(list, w)[-1] == ' ');
}

static int position_ok(int lat, int lon) { return lat >= -90000 && lat <= 90000 && lon >= -180000 && lon <= 180000; }

static void load(void)
{
  char path[340], *t;
  u32 n = 0, i;
  js_arena a;
  js_node *o, *p;
  st_fmt(path, sizeof path, "%s\\settings.json", g_data);
  t = pl_read_all(path, &n, 65536);
  if (!t) { st_cat(path, sizeof path, ".tmp"); t = pl_read_all(path, &n, 65536); }      /* the power went between the old and the new one */
  if (!t) return;
  o = js_parse(t, n, &a);
  if (o) {
    g_online = js_bool(o, "online", 0); g_asked = js_bool(o, "asked", 0);
    g_selected = js_num(o, "selected", 0);
    for (i = 0; i < SETS; i++) { const char *v = js_str(o, g_set[i].key, ""); if (allowed(g_set[i].allowed, v)) st_copy(g_set[i].value, sizeof g_set[i].value, v); }
    p = js_get(o, "places");
    for (p = p && p->type == JS_ARR ? p->child : 0; p && g_places < PLACES_MAX; p = p->next) {
      place *q = &g_place[g_places];
      if (p->type != JS_OBJ) continue;
      q->id = js_num(p, "id", 0);
      q->lat = (int)js_real(p, "lat", NOWHERE); q->lon = (int)js_real(p, "lon", NOWHERE);
      st_copy(q->name, sizeof q->name, js_str(p, "name", "")); st_copy(q->sub, sizeof q->sub, js_str(p, "sub", ""));
      if (!q->id || find(q->id) || (q->id != CAR_ID && (!position_ok(q->lat, q->lon) || !q->name[0]))) continue;
      if (q->id >= g_next_id) g_next_id = q->id + 1;
      g_places++;
    }
    if (js_num(o, "next", 0) > g_next_id) g_next_id = js_num(o, "next", 0);
    js_free(&a);
  } else pl_log("settings.json cannot be read: starting anew");
  pl_free(t);
  if (!find(g_selected)) g_selected = g_places ? g_place[0].id : 0;
}

static void clear(sheet *s) { pl_free(s->text); memset(s, 0, sizeof *s); }

static void sheet_path(char *out, u32 cap, const char *kind, u32 id) { st_fmt(out, cap, "%s\\%s-%u.txt", g_data, kind, id); }

/* first line: when it came and the position; then the answer as it was */
static void sheet_save(const char *kind, const sheet *s)
{
  st_buf b;
  char path[340];
  sb_init(&b);
  sb_fmt(&b, "{\"at\":%u,\"lat\":%d,\"lon\":%d}\n", s->at, s->lat, s->lon);
  sb_add(&b, s->text, s->len);
  sheet_path(path, sizeof path, kind, s->id);
  if (b.failed || pl_write_all(path, b.p, b.len)) pl_log("%s cannot be written", path);
  sb_free(&b);
}

static void sheet_load(const char *kind, u32 id, sheet *s)
{
  char path[340], head[120], *t;
  u32 n = 0, k;
  js_arena a;
  js_node *o;
  clear(s);
  sheet_path(path, sizeof path, kind, id);
  t = pl_read_all(path, &n, FORECAST_MAX + 200);
  if (!t) return;
  for (k = 0; k < n && k < sizeof head - 1 && t[k] != '\n'; k++) head[k] = t[k];
  head[k] = 0;
  if (t[k] == '\n' && js_sound(t + k + 1, n - k - 1) && (o = js_parse(head, k, &a)) != 0) {
    s->at = js_num(o, "at", 0); s->lat = (int)js_real(o, "lat", NOWHERE); s->lon = (int)js_real(o, "lon", NOWHERE);
    s->id = id;
    js_free(&a);
    s->len = n - k - 1;
    for (n = 0; n <= s->len; n++) t[n] = t[k + 1 + n];
    s->text = t;
    return;
  }
  pl_log("%s is damaged and left out", path);
  pl_free(t);
}

static void show_selected(void)                       /* what is kept for the place now selected */
{
  clear(&g_fc); clear(&g_air);
  if (g_selected) { sheet_load("forecast", g_selected, &g_fc); sheet_load("air", g_selected, &g_air); }
  g_fails = 0; g_wait_ms = 0; g_air_waits = 0; g_error[0] = 0;
  changed();
}

/* ---- the internet -------------------------------------------------------------------- */

static int stopped(void) { return !g_online; }
static int into_buf(void *ctx, const u8 *p, u32 n) { sb_add(ctx, p, n); return ((st_buf *)ctx)->failed; }

/* fetches a sound JSON text; 0 ok, then b holds it */
static int fetch(const char *host, const char *path, st_buf *b, char *err, u32 errcap)
{
  st_buf url;
  st_sink s;
  int rc;
  u32 t = pl_ticks();
  sb_init(&url); sb_init(b);
  if (g_server) sb_str(&url, g_server); else { sb_str(&url, "https://"); sb_str(&url, host); }
  sb_str(&url, path);
  memset(&s, 0, sizeof s);
  s.data = into_buf; s.ctx = b; s.max = FORECAST_MAX;
  http_background(stopped);
  rc = url.failed ? -1 : http_get(url.p, &s, err, errcap);
  if (rc == 0 && (b->failed || !b->len || !js_sound(b->p, b->len))) { rc = -1; st_copy(err, errcap, "The answer was not complete."); }
  if (rc == 0) sb_add(b, "", 1), b->len--;            /* terminated */
  sb_free(&url);
  if (s.status >= 400) st_fmt(err, errcap, s.status == 429 ? "The weather service is asked too often (429)." : "The weather service answered %u.", s.status);
  if (rc) { pl_log("%s: %s", host, err); sb_free(b); }
  else pl_log("%s: %u bytes in %u ms", host, s.got, pl_ticks() - t);
  return rc;
}

/* a position with two decimals, about a kilometre: weather needs no more, and nobody has to know more */
static void degrees(st_buf *b, int v)
{
  sb_real(b, (v < 0 ? (double)((v - 5) / 10) : (double)((v + 5) / 10)) / 100.0, 2);
}

static void at_position(st_buf *b, int lat, int lon) { sb_str(b, "&latitude="); degrees(b, lat); sb_str(b, "&longitude="); degrees(b, lon); }

/* fetches into a sheet for one place; 0 ok. Locked only to read and to store. */
static int fetch_sheet(const char *host, const char *what, const char *kind, sheet *into, const place *p, char *err, u32 errcap)
{
  st_buf path, b;
  int rc;
  sb_init(&path);
  sb_str(&path, what); at_position(&path, p->lat, p->lon); sb_str(&path, "");
  rc = path.failed ? -1 : fetch(host, path.p, &b, err, errcap);
  sb_free(&path);
  if (rc) return rc;
  pl_lock();
  if (g_selected == p->id) {
    clear(into);
    into->text = b.p; into->len = b.len; into->at = pl_unix(); into->lat = p->lat; into->lon = p->lon; into->id = p->id;
    sheet_save(kind, into);
    changed();
  } else sb_free(&b);                                 /* another place was chosen meanwhile */
  pl_unlock();
  return 0;
}

static void busy(const char *what) { pl_lock(); g_busy = what; pl_unlock(); }

static void do_forecast(place p)
{
  static const u32 WAIT[5] = { 5000, 15000, 30000, 60000, 180000 };
  char err[260] = "";
  int rc;
  busy("forecast");
  rc = fetch_sheet("api.open-meteo.com", FORECAST, "forecast", &g_fc, &p, err, sizeof err);
  pl_lock();
  g_busy = ""; g_tries++;
  if (g_selected == p.id) {
    if (rc) { st_copy(g_error, sizeof g_error, err); g_wait_from = pl_ticks(); g_wait_ms = WAIT[g_fails > 4 ? 4 : g_fails]; g_fails++; }
    else { g_error[0] = 0; g_fails = 0; g_wait_ms = 0; }
  }
  pl_unlock();
}

static void do_air(place p)                           /* an extra: when it fails nobody is told */
{
  char err[260] = "";
  busy("air");
  g_air_waits = fetch_sheet("air-quality-api.open-meteo.com", AIR, "air", &g_air, &p, err, sizeof err) ? 600000u : 0;
  g_air_tried = pl_ticks();
  busy("");
}

static void do_overview(void)
{
  st_buf path, b;
  char err[260] = "";
  place p[PLACES_MAX];
  u32 i, n = 0;
  int rc;
  pl_lock();
  for (i = 0; i < g_places; i++) if (g_place[i].lat != NOWHERE) p[n++] = g_place[i];
  g_over_want = 0;
  pl_unlock();
  if (!n) return;
  sb_init(&path);
  sb_str(&path, OVERVIEW); sb_str(&path, "&latitude=");
  for (i = 0; i < n; i++) { if (i) sb_str(&path, ","); degrees(&path, p[i].lat); }
  sb_str(&path, "&longitude=");
  for (i = 0; i < n; i++) { if (i) sb_str(&path, ","); degrees(&path, p[i].lon); }
  busy("overview");
  rc = path.failed ? -1 : fetch("api.open-meteo.com", path.p, &b, err, sizeof err);
  sb_free(&path);
  pl_lock();
  g_busy = "";
  if (!rc) {
    st_buf o;
    sb_init(&o);
    sb_str(&o, "\"ids\":[");
    for (i = 0; i < n; i++) sb_fmt(&o, i ? ",%u" : "%u", p[i].id);
    sb_str(&o, b.p[0] == '[' ? "],\"data\":" : "],\"data\":[");      /* one place comes without the list around it */
    sb_add(&o, b.p, b.len);
    if (b.p[0] != '[') sb_str(&o, "]");
    sb_free(&b);
    if (o.failed) sb_free(&o);
    else { clear(&g_over); g_over.text = o.p; g_over.len = o.len; g_over.at = pl_unix(); g_over_stamp++; }
  }
  pl_unlock();
}

/* the search on the internet, for places too small for the table */
static void do_find(void)
{
  static const char HEX[] = "0123456789ABCDEF";
  st_buf path, b, o;
  char err[260] = "", text[80], sub[200];
  u32 i, n = 0;
  int rc;
  js_arena a;
  js_node *root, *r;
  pl_lock(); st_copy(text, sizeof text, g_find); g_find_want = 0; pl_unlock();
  sb_init(&path); sb_str(&path, SEARCH);
  for (i = 0; text[i]; i++) {
    u8 c = (u8)text[i];
    char h[4] = { '%', HEX[c >> 4], HEX[c & 15], 0 };
    if ((c >= '0' && c <= '9') || (st_lower((char)c) >= 'a' && st_lower((char)c) <= 'z')) sb_add(&path, &c, 1); else sb_str(&path, h);
  }
  rc = path.failed ? -1 : fetch("geocoding-api.open-meteo.com", path.p, &b, err, sizeof err);
  sb_free(&path);
  sb_init(&o); sb_str(&o, "[");
  if (!rc && (root = js_parse(b.p, b.len, &a)) != 0) {
    r = js_get(root, "results");
    for (r = r && r->type == JS_ARR ? r->child : 0; r; r = r->next) {
      double la = js_real(r, "latitude", 999), lo = js_real(r, "longitude", 999);
      const char *c = js_str(r, "country", ""), *region = js_str(r, "admin1", "");
      if (la < -90 || la > 90 || lo < -180 || lo > 180) continue;
      st_fmt(sub, sizeof sub, "%s%s%s", region, region[0] && c[0] ? ", " : "", c);
      sb_str(&o, n++ ? ",{\"name\":" : "{\"name\":"); sb_json(&o, js_str(r, "name", "")); sb_str(&o, ",\"sub\":"); sb_json(&o, sub);
      sb_fmt(&o, ",\"lat\":%d,\"lon\":%d}", (int)(la * 1000 + (la < 0 ? -0.5 : 0.5)), (int)(lo * 1000 + (lo < 0 ? -0.5 : 0.5)));
    }
    js_free(&a);
  }
  if (!rc) sb_free(&b);
  sb_str(&o, "]"); sb_add(&o, "", 1);
  pl_lock();
  pl_free(g_found); g_found = 0;
  if (!o.failed) g_found = o.p; else sb_free(&o);
  st_copy(g_find_error, sizeof g_find_error, rc ? err : "");
  if (!g_find_want) g_find_busy = 0;
  pl_unlock();
}

/* ---- where the car is, from the view ------------------------------------------------------ */

static void follow_car(void)
{
  place *p = find(CAR_ID);
  int want = p && g_selected == CAR_ID && shown();
  u32 seq;
  int lat, lon;
  char name[72], sub[96];
  double km;
  if (want != (int)LINK_LOAD(g_link->gps_want)) { LINK_STORE(g_link->gps_want, (unsigned)want); if (want) { g_gps_since = pl_ticks(); g_gps_fix = 0; } }
  if (!want) return;
  seq = LINK_LOAD(g_link->gps_seq);
  if (!seq || (seq & 1) || seq == g_gps_seq) return;
  lat = g_link->gps_lat; lon = g_link->gps_lon;
  if (LINK_LOAD(g_link->gps_seq) != seq) return;      /* written meanwhile: the next time */
  g_gps_seq = seq;
  if ((!lat && !lon) || lat < -324000000 || lat > 324000000 || lon < -648000000 || lon > 648000000) return;      /* no position yet */
  lat /= 3600; lon /= 3600;                           /* thousandths of an arcsecond -> thousandths of a degree */
  if (!g_gps_fix) pl_log("the unit gives a position");      /* not which: the log may go to somebody */
  g_gps_fix = 1;
  if (p->lat != NOWHERE && !far(lat, g_near_lat, 20) && !far(lon, g_near_lon, 30)) return;      /* within some 2 km of where it was named */
  g_near_lat = lat; g_near_lon = lon;
  km = places_near(lat, lon, name, sizeof name, sub, sizeof sub);
  if (km < 0) { st_copy(p->name, sizeof p->name, "Where the car is"); p->sub[0] = 0; }
  else st_fmt(p->name, sizeof p->name, km > 9 ? "Near %s" : "%s", name), st_copy(p->sub, sizeof p->sub, sub);
  p->lat = lat; p->lon = lon; g_over.at = 0;
  g_wait_ms = 0; g_fails = 0;
  save();
  changed();
}

/* ---- the tile on the home screen --------------------------------------------------------------- */

static const char *picture(u32 code, int day)
{
  switch (code) {
  case 0: return day ? "clear-day" : "clear-night";
  case 1: return day ? "mostly-clear-day" : "mostly-clear-night";
  case 2: return day ? "partly-cloudy-day" : "partly-cloudy-night";
  case 3: return "overcast";
  case 45: case 48: return "fog";
  case 51: case 53: case 55: return "overcast-drizzle";
  case 56: case 57: case 66: return "overcast-sleet";
  case 67: return "extreme-sleet";
  case 61: return "rain";
  case 63: return "overcast-rain";
  case 65: case 82: return "extreme-rain";
  case 71: case 77: return "snow";
  case 73: return "overcast-snow";
  case 75: case 86: return "extreme-snow";
  case 80: case 81: return day ? "partly-cloudy-day-rain" : "partly-cloudy-night-rain";
  case 85: return day ? "partly-cloudy-day-snow" : "partly-cloudy-night-snow";
  case 95: return "thunderstorms-overcast-rain";
  case 96: case 99: return "thunderstorms-hail";
  default: return "";
  }
}

static js_node *nth(js_node *list, u32 i) { js_node *n = list && list->type == JS_ARR ? list->child : 0; while (n && i--) n = n->next; return n && n->type == JS_NUM ? n : 0; }

/* the weather of this hour: measured if it is new, else as it was forecast; 0 if there is none */
static int weather_now(double *t, u32 *code, int *day)
{
  js_arena a;
  js_node *o, *h, *n, *x, *y, *z;
  u32 now = pl_unix(), i = 0;
  char *copy;
  int ok = 0;
  if (!g_fc.text || (copy = pl_alloc(g_fc.len + 1)) == 0) return 0;
  memcpy(copy, g_fc.text, g_fc.len);
  if ((o = js_parse(copy, g_fc.len, &a)) != 0) {
    h = js_get(o, "current");
    if (now - g_fc.at < 2700u && h && js_get(h, "temperature_2m") && js_get(h, "temperature_2m")->type == JS_NUM) {
      *t = js_real(h, "temperature_2m", 0); *code = js_num(h, "weather_code", 999); *day = (int)js_num(h, "is_day", 1); ok = 1;
    } else if ((h = js_get(o, "hourly")) != 0) {
      n = js_get(h, "time");
      for (n = n && n->type == JS_ARR ? n->child : 0; n; n = n->next, i++) if (n->num <= now && now < n->num + 3600u) break;
      x = n ? nth(js_get(h, "temperature_2m"), i) : 0; y = n ? nth(js_get(h, "weather_code"), i) : 0; z = n ? nth(js_get(h, "is_day"), i) : 0;
      if (x && y) { *t = st_atof(x->str); *code = y->num; *day = z ? (int)z->num : 1; ok = 1; }
    }
    js_free(&a);
  }
  pl_free(copy);
  return ok;
}

static int fahrenheit(void) { return st_eq(g_set[SET_TEMP].value, "f") || (st_eq(g_set[SET_TEMP].value, "auto") && LINK_LOAD(g_link->units_known) && g_link->temp == 1); }

static void tile(void)
{
  char text[64] = "", name[44], num[16];
  const char *icon = "";
  place *p = find(g_selected);
  double t;
  u32 code, seq, n;
  int day;
  if (g_tile_at && pl_ticks() - g_tile_at < 300000u) return;
  g_tile_at = pl_ticks() | 1u;
  if (p && weather_now(&t, &code, &day)) {
    st_real(num, sizeof num, fahrenheit() ? t * 1.8 + 32 : t, 0);
    st_copy(name, sizeof name, p->name);
    for (n = st_len(name); st_len(p->name) >= sizeof name && n && ((u8)name[n - 1] & 0x80); n--) name[n - 1] = 0;      /* not half a letter */
    st_fmt(text, sizeof text, "%s %s\xC2\xB0", name, num);
    icon = picture(code, day);
  }
  if (st_eq(text, g_link->tile_text) && st_eq(icon, g_link->tile_icon)) return;
  seq = g_link->tile_seq | 1u;                        /* also when a service before this one ended while writing */
  LINK_STORE(g_link->tile_seq, seq);
  st_copy(g_link->tile_text, sizeof g_link->tile_text, text);
  st_copy(g_link->tile_icon, sizeof g_link->tile_icon, icon);
  LINK_STORE(g_link->tile_seq, seq + 1);
}

/* ---- the thread ---------------------------------------------------------------------------- */

static int due(const place *p)
{
  u32 age = pl_unix() - g_fc.at;
  if (g_force) return 1;
  if (g_wait_ms && pl_ticks() - g_wait_from < g_wait_ms) return 0;
  if (!g_fc.text || (int)age < -600) return 1;        /* none, or the clock has been put back */
  if (p->id == CAR_ID && (far(p->lat, g_fc.lat, 80) || far(p->lon, g_fc.lon, 130))) return 1;      /* some 9 km on */
  return age >= (shown() ? FRESH_SHOWN : FRESH_HIDDEN);
}

static void worker(void *arg)
{
  (void)arg;
  for (;; pl_sleep(150)) {
    place p, *s;
    int what = 0;
    pl_lock();
    follow_car();
    tile();
    s = find(g_selected);
    if (g_online && permit_view()) {
      if (g_find_want) what = 1;
      else if (s && s->lat != NOWHERE && due(s)) { p = *s; what = 2; g_force = 0; }
      else if (g_over_want) what = 3;
      else if (s && g_fc.text && !g_wait_ms && shown() && pl_unix() - g_air.at >= FRESH_AIR && (!g_air_waits || pl_ticks() - g_air_tried > g_air_waits)) { p = *s; what = 4; }
    }
    pl_unlock();
    if (what == 1) do_find();
    else if (what == 2) do_forecast(p);
    else if (what == 3) do_overview();
    else if (what == 4) do_air(p);
    else places_tidy();
    if (what) permit_release();                        /* after every job, as Homebrew does: the next one registers its host anew */
  }
}

void weather_start(const char *test_server)
{
  g_server = test_server;
  if (test_server) http_allow_plain(1);
  load();
  show_selected();
  if (g_online) pl_log("going online is allowed: %x", (u32)pl_allow_out(1));
  pl_thread(worker, 0);
}

void weather_shown(void) { g_shown_at = pl_ticks(); g_ever_shown = 1; }

/* ---- what the screen asks for ------------------------------------------------------------------- */

const char *weather_online(int on)
{
  int r = pl_allow_out(on);
  pl_lock();
  g_online = on; g_asked = 1;
  g_wait_ms = 0; g_fails = 0; g_error[0] = 0;
  save();
  pl_unlock();
  pl_log("going online: %s (%x)", on ? "allowed" : "no longer allowed", (u32)r);
  return 0;                                           /* without the rule it is tried all the same: the permit of the view may do */
}

const char *weather_set(const char *key, const char *value)
{
  u32 i;
  for (i = 0; i < SETS; i++) {
    if (!st_eq(key, g_set[i].key)) continue;
    if (!allowed(g_set[i].allowed, value)) return "There is no such choice.";
    pl_lock(); st_copy(g_set[i].value, sizeof g_set[i].value, value); save(); g_tile_at = 0; pl_unlock();
    return 0;
  }
  return "There is no such setting.";
}

const char *weather_select(u32 id)
{
  const char *e = 0;
  pl_lock();
  if (!find(id)) e = "There is no such place.";
  else if (id != g_selected) { g_selected = id; save(); show_selected(); }
  pl_unlock();
  return e;
}

const char *weather_add(const char *name, const char *sub, int lat, int lon)
{
  const char *e = 0;
  u32 i;
  if (!name[0] || !position_ok(lat, lon)) return "That is not a place.";
  pl_lock();
  for (i = 0; i < g_places; i++) if (g_place[i].id != CAR_ID && g_place[i].lat == lat && g_place[i].lon == lon) { e = weather_select(g_place[i].id); goto out; }
  if (g_places >= PLACES_MAX) e = "There is room for 8 places. Remove one first.";
  else {
    place *p = &g_place[g_places++];
    p->id = g_next_id++; p->lat = lat; p->lon = lon;
    st_copy(p->name, sizeof p->name, name); st_copy(p->sub, sizeof p->sub, sub);
    g_selected = p->id; g_over.at = 0;                /* the overview does not have it yet */
    save(); show_selected();
  }
out:
  pl_unlock();
  return e;
}

const char *weather_add_car(void)
{
  const char *e = 0;
  pl_lock();
  if (!find(CAR_ID)) {
    if (g_places >= PLACES_MAX) e = "There is room for 8 places. Remove one first.";
    else {
      u32 i;
      for (i = g_places++; i; i--) g_place[i] = g_place[i - 1];      /* always the first */
      memset(&g_place[0], 0, sizeof g_place[0]);
      g_place[0].id = CAR_ID; g_place[0].lat = g_place[0].lon = NOWHERE;
      st_copy(g_place[0].name, sizeof g_place[0].name, "Where the car is");
      g_near_lat = g_near_lon = NOWHERE;
    }
  }
  if (!e) { g_selected = CAR_ID; g_gps_since = pl_ticks(); save(); show_selected(); }
  pl_unlock();
  return e;
}

const char *weather_remove(u32 id)
{
  char path[340];
  place *p;
  pl_lock();
  p = find(id);
  if (p) {
    for (g_places--; p < g_place + g_places; p++) p[0] = p[1];
    sheet_path(path, sizeof path, "forecast", id); pl_delete(path);
    sheet_path(path, sizeof path, "air", id); pl_delete(path);
    if (g_selected == id) { g_selected = g_places ? g_place[0].id : 0; show_selected(); }
    save();
  }
  pl_unlock();
  return p ? 0 : "There is no such place.";
}

const char *weather_refresh(void) { if (!g_online) return "The app may not go online."; pl_lock(); g_force = 1; pl_unlock(); return 0; }
const char *weather_overview(void) { if (!g_online) return "The app may not go online."; pl_lock(); if (!g_over.text || pl_unix() - g_over.at > 600u || g_over_stamp == 0) g_over_want = 1; pl_unlock(); return 0; }

const char *weather_find(const char *text)
{
  if (!g_online) return "The app may not go online.";
  if (st_len(text) < 2) return "Type at least two letters.";
  pl_lock();
  st_copy(g_find, sizeof g_find, text);
  pl_free(g_found); g_found = 0;
  g_find_error[0] = 0;
  g_find_want = g_find_busy = 1;
  pl_unlock();
  return 0;
}

/* ---- the answers ------------------------------------------------------------------------------- */

void weather_state_json(st_buf *b)
{
  u32 i;
  const place *s;
  pl_lock();
  s = find(g_selected);
  sb_fmt(b, "{\"version\":\"%s\",\"now\":%u,\"online\":%s,\"asked\":%s,\"busy\":\"%s\",\"error\":", ST_VERSION, pl_unix(), g_online ? "true" : "false", g_asked ? "true" : "false", g_busy);
  sb_json(b, g_error);
  sb_fmt(b, ",\"tries\":%u", g_tries);
  sb_fmt(b, ",\"stamp\":%u,\"overview\":%u,\"finding\":%s,\"settings\":{", g_stamp, g_over_stamp, g_find_busy ? "true" : "false");
  for (i = 0; i < SETS; i++) sb_fmt(b, "%s\"%s\":\"%s\"", i ? "," : "", g_set[i].key, g_set[i].value);
  sb_str(b, "},\"unit\":");
  if (LINK_LOAD(g_link->units_known)) sb_fmt(b, "{\"temp\":%d,\"clock\":%d,\"speed\":%d}", g_link->temp, g_link->clock, g_link->speed); else sb_str(b, "null");
  sb_fmt(b, ",\"gps\":\"%s\"", !s || s->id != CAR_ID ? "off" : g_gps_fix ? "ok" : LINK_LOAD(g_link->gps_state) == GPS_MISSING ? "missing" : pl_ticks() - g_gps_since > 30000u ? "none" : "waiting");
  sb_fmt(b, ",\"selected\":%u,\"places\":[", g_selected);
  for (i = 0; i < g_places; i++) {
    sb_fmt(b, "%s{\"id\":%u,\"known\":%s,\"name\":", i ? "," : "", g_place[i].id, g_place[i].lat != NOWHERE ? "true" : "false");
    sb_json(b, g_place[i].name); sb_str(b, ",\"sub\":"); sb_json(b, g_place[i].sub); sb_str(b, "}");
  }
  sb_str(b, "]}");
  pl_unlock();
}

void weather_forecast_json(st_buf *b)
{
  pl_lock();
  sb_fmt(b, "{\"stamp\":%u,\"id\":%u,\"at\":%u,\"data\":", g_stamp, g_fc.id, g_fc.at);
  if (g_fc.text) sb_add(b, g_fc.text, g_fc.len); else sb_str(b, "null");
  sb_str(b, ",\"air\":");
  if (g_air.text && pl_unix() - g_air.at < 3u * 3600u) sb_add(b, g_air.text, g_air.len); else sb_str(b, "null");
  sb_str(b, "}");
  pl_unlock();
}

void weather_overview_json(st_buf *b)
{
  pl_lock();
  sb_fmt(b, "{\"stamp\":%u,\"at\":%u,", g_over_stamp, g_over.at);
  if (g_over.text) sb_add(b, g_over.text, g_over.len); else sb_str(b, "\"ids\":[],\"data\":[]");
  sb_str(b, "}");
  pl_unlock();
}

void weather_found_json(st_buf *b)
{
  pl_lock();
  sb_fmt(b, "{\"busy\":%s,\"text\":", g_find_busy ? "true" : "false"); sb_json(b, g_find);
  sb_str(b, ",\"error\":"); sb_json(b, g_find_error);
  sb_str(b, ",\"results\":"); sb_str(b, g_found ? g_found : "[]"); sb_str(b, "}");
  pl_unlock();
}
