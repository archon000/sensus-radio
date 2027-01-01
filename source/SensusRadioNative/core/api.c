/* api.c - the service's address for the screen: HTTP on 127.0.0.1, JSON answers, one request for each connection.
 *
 *   GET  /api/stations  /api/player  /api/diagnostics  /api/log  /api/url
 *   POST /api/play?index= /api/playback/stop /api/audio-test /api/audio-test/stop
 *   POST /api/retry /api/url?url= */
#include "app.h"
#include "net/net.h"
void radio_diagnostics_json(st_buf *b);
const char *radio_retry_now(void);
#include "radio/radio_m3u.h"
#include "radio/radio_download.h"
#include "radio/radio_player.h"
#include "platform/platform.h"

/* the value of one parameter, decoded; 0 if it is not there */
static int query(const char *q, const char *key, char *out, u32 cap)
{
  u32 klen = st_len(key);
  out[0] = 0;
  while (q && *q) {
    if (st_starts(q, key) && q[klen] == '=') {
      u32 n = 0;
      for (q += klen + 1; *q && *q != '&' && n + 1 < cap; q++) {
        if (*q == '%' && st_hexval(q[1]) >= 0 && st_hexval(q[2]) >= 0) { out[n++] = (char)(st_hexval(q[1]) * 16 + st_hexval(q[2])); q += 2; }
        else out[n++] = *q == '+' ? ' ' : *q;
      }
      if (*q && *q != '&') {                           /* cut: not in the middle of a letter */
        while (n && ((u8)out[n - 1] & 0xC0) == 0x80) n--;
        if (n && ((u8)out[n - 1] & 0x80)) n--;
      }
      out[n] = 0;
      return 1;
    }
    while (*q && *q != '&') q++;
    if (*q) q++;
  }
  return 0;
}



static void result(st_buf *b, const char *error)
{
  if (!error) { sb_str(b, "{\"ok\":true}"); return; }
  sb_str(b, "{\"ok\":false,\"error\":"); sb_json(b, error); sb_str(b, "}");
}

static void log_json(st_buf *b)
{
  char p[340], *text;
  u32 n = 0, from;
  st_fmt(p, sizeof p, "%s\\radio-v2.log", g_data);
  text = pl_read_all(p, &n, 1u << 20);
  from = n > 6000 ? n - 6000 : 0;
  while (text && from && from < n && text[from - 1] != '\n') from++;
  sb_str(b, "{\"text\":"); sb_json(b, text ? text + from : ""); sb_str(b, "}");
  pl_free(text);
}


static void radio_stations_json(st_buf *b)
{
    char path[512];
    char *text;
    u32 size = 0;
    radio_playlist *playlist;
    int i;

    st_fmt(path, sizeof path, "%s\\stations.m3u", g_data);

    text = pl_read_all(path, &size, 1024 * 1024);

    if (!text) {
        sb_str(b, "{\"stations\":[],\"error\":\"Playlist unavailable\"}");
        return;
    }

    playlist = pl_alloc(sizeof(*playlist));

    if (!playlist) {
        pl_free(text);
        sb_str(b, "{\"stations\":[],\"error\":\"Out of memory\"}");
        return;
    }

    radio_m3u_parse(text, playlist);

    sb_str(b, "{\"stations\":[");

    for (i = 0; i < playlist->count; i++) {
        if (i) sb_str(b, ",");

        sb_str(b, "{\"name\":");
        sb_json(b, playlist->stations[i].name);

        sb_str(b, ",\"logo\":");
        sb_json(b, playlist->stations[i].logo);

        sb_str(b, ",\"url\":");
        sb_json(b, playlist->stations[i].url);

        sb_str(b, "}");
    }

    sb_str(b, "],\"selected\":");
    sb_fmt(b, "%u", radio_player_selected());
    sb_str(b, "}");

    pl_free(playlist);
    pl_free(text);
}

static void radio_url_json(st_buf *b)
{
    char path[400];
    char *url;
    u32 size = 0;

    st_fmt(path, sizeof path, "%s\\playlist-url.txt", g_data);
    url = pl_read_all(path, &size, 4096);

    sb_str(b, "{\"url\":");

    if (url) {
        while (size &&
               (url[size - 1] == '\r' ||
                url[size - 1] == '\n'))
            url[--size] = 0;

        sb_json(b, url);
        pl_free(url);
    }
    else {
        sb_json(b, "");
    }

    sb_str(b, "}");
}

static const char *radio_save_url(const char *query_text)
{
    char url[2048];
    char path[400];

    if (!query(query_text, "url", url, sizeof url))
        return "Missing URL.";

    if (!http_url_ok(url))
        return "Playlist URL must use HTTPS.";

    st_fmt(path, sizeof path, "%s\\playlist-url.txt", g_data);

    if (pl_write_all(path, url, st_len(url)))
        return "Cannot save playlist URL.";

    return radio_retry_now();
}

static const char *radio_audio_test_request(void)
{
    unsigned state;

    if (!g_link)
        return "Audio test is unavailable.";

    if (LINK_LOAD(g_link->radio_stream_requested) ||
        LINK_LOAD(g_link->audio_output_state) == RADIO_STREAM_BUFFERING ||
        LINK_LOAD(g_link->audio_output_state) == RADIO_STREAM_PLAYING)
        return "Stop stream playback before starting the audio test.";

    if (!LINK_LOAD(g_link->audio_test_ready)) {
        LINK_STORE(g_link->audio_test_error,
                   RADIO_AUDIO_ERROR_VIEW_NOT_READY);
        LINK_STORE(g_link->audio_test_state, RADIO_AUDIO_TEST_FAILED);
        return "The view audio-test worker is not ready.";
    }

    state = LINK_LOAD(g_link->audio_test_state);
    if (state == RADIO_AUDIO_TEST_REQUESTED ||
        state == RADIO_AUDIO_TEST_WAITING ||
        state == RADIO_AUDIO_TEST_LEFT ||
        state == RADIO_AUDIO_TEST_RIGHT)
        return "An audio test is already running.";

    LINK_STORE(g_link->audio_test_error, RADIO_AUDIO_ERROR_NONE);
    LINK_STORE(g_link->audio_test_cancel, 0);
    LINK_STORE(g_link->audio_test_state, RADIO_AUDIO_TEST_REQUESTED);
    LINK_STORE(g_link->audio_test_seq, LINK_LOAD(g_link->audio_test_seq) + 1);
    return 0;
}

static const char *radio_audio_test_cancel(void)
{
    unsigned state;

    if (!g_link || !LINK_LOAD(g_link->audio_test_ready))
        return "The view audio-test worker is not ready.";

    state = LINK_LOAD(g_link->audio_test_state);
    if (state != RADIO_AUDIO_TEST_REQUESTED &&
        state != RADIO_AUDIO_TEST_WAITING &&
        state != RADIO_AUDIO_TEST_LEFT &&
        state != RADIO_AUDIO_TEST_RIGHT)
        return "No audio test is running.";

    LINK_STORE(g_link->audio_test_cancel, 1);
    return 0;
}

static const char *radio_play_request(const char *query_text)
{
    char value[24];
    u32 index;

    if (!query(query_text, "index", value, sizeof(value)))
        return "Missing station index.";
    if (!st_parse_u32(value, &index))
        return "Invalid station index.";
    return radio_player_play(index);
}

/* Radio-only GET routes */
static int get(const char *path, const char *q, st_buf *b)
{
    (void)q;

    if (st_eq(path, "/api/log")) {
          log_json(b);
          return 1;
      }
      if (st_eq(path, "/api/url")) {
        radio_url_json(b);
        return 1;
    }

    if (st_eq(path, "/api/diagnostics")) {
        radio_diagnostics_json(b);
        return 1;
    }

    if (st_eq(path, "/api/stations")) {
        radio_stations_json(b);
        return 1;
    }

    if (st_eq(path, "/api/player")) {
        radio_player_json(b);
        return 1;
    }

    if (st_eq(path, "/api/status")) {
        sb_str(b, "{\"service\":\"SensusRadio\",\"ready\":true}");
        return 1;
    }

    return 0;
}

/* Radio-only POST routes */
static const char *post(const char *path, const char *q, int *known)
{


    (void)q;
    *known = 1;

    
      if (st_eq(path, "/api/url")) {
        return radio_save_url(q);
    }

    if (st_eq(path, "/api/retry")) {
        return radio_retry_now();
    }

    if (st_eq(path, "/api/audio-test"))
        return radio_audio_test_request();

    if (st_eq(path, "/api/audio-test/stop"))
        return radio_audio_test_cancel();

    if (st_eq(path, "/api/play"))
        return radio_play_request(q);

    if (st_eq(path, "/api/playback/stop"))
        return radio_player_stop();

    *known = 0;
    return "Unknown address.";
}
static void handle(int s)
{
  static char req[4096];
  char head[200], *path, *q, *end;
  u32 n = 0;
  st_buf out;
  int is_post, status = 200, known = 1;
  for (;;) {                                           /* up to the end of the headers; nothing here has a body */
    int r = pl_recv(s, req + n, (u32)(sizeof req - 1 - n), 5000);
    if (r <= 0) return;
    n += (u32)r;
    req[n] = 0;
    if (st_find(req, "\r\n\r\n")) break;
    if (n >= sizeof req - 1) return;
  }
  is_post = st_starts(req, "POST ");
  if (!is_post && !st_starts(req, "GET ")) return;
  path = req + (is_post ? 5 : 4);
  for (end = path; *end && *end != ' ' && *end != '\r' && *end != '\n'; end++) {}
  *end = 0;
  for (q = path; *q && *q != '?'; q++) {}
  if (*q) *q++ = 0;
  sb_init(&out);
  if (is_post) { const char *e = post(path, q, &known); result(&out, e); if (!known) status = 404; }
  else if (!get(path, q, &out)) { sb_free(&out); sb_init(&out); status = 404; result(&out, "There is nothing at that address."); }
  if (out.failed) { sb_free(&out); sb_init(&out); status = 500; result(&out, "Not enough memory."); }
  n = (u32)st_fmt(head, sizeof head, "HTTP/1.1 %d %s\r\nContent-Type: application/json; charset=utf-8\r\nContent-Length: %u\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n", status, status == 200 ? "OK" : "Error", out.len);
  if (pl_send(s, head, n) == 0 && out.len) pl_send(s, out.p, out.len);
  sb_free(&out);
}

int api_serve(u16 port)
{
  int ls = pl_listen_loopback(port);
  if (ls < 0) { pl_log("cannot listen on 127.0.0.1:%u", (u32)port); return -1; }
  pl_log("listening on 127.0.0.1:%u", (u32)port);
  for (;;) {
    int s = pl_accept(ls, 1000);
    if (s == -2) continue;
    if (s < 0) { pl_sleep(200); continue; }
    handle(s);
    pl_closesock(s);
  }
}
