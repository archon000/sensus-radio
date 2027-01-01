#include "radio_player.h"
#include "radio_hls.h"
#include "radio_m3u.h"
#include "app.h"
#include "media/aac.h"
#include "media/ts.h"
#include "net/net.h"
#include "platform/platform.h"

#define HLS_PLAYLIST_MAX (256u * 1024u)
#define HLS_SEGMENT_MAX (2u * 1024u * 1024u)
#define HLS_POLL_MS 1000u
#define HLS_INITIAL_SEGMENTS 2u

typedef struct {
  st_buf body;
} fetch_body;

typedef struct {
  unsigned sequence;
  unsigned decoded_frames;
  unsigned bad_frames;
  unsigned empty_audio_segments;
  aac *codec;
  char trouble[96];
  int failed;
} decoder_context;

static const char *output_error(unsigned error);

static volatile unsigned g_request_seq;
static volatile unsigned g_active_seq;
static volatile unsigned g_selected;
static volatile int g_requested;
static volatile int g_running;
static volatile int g_worker_started;
static volatile int g_auto_pending;
static unsigned g_handled_seq;
static char g_station_name[RADIO_NAME_MAX];
static char g_error[192];
static unsigned g_state = RADIO_STREAM_IDLE;

static void set_status(unsigned state, const char *error)
{
  pl_lock();
  g_state = state;
  st_copy(g_error, sizeof(g_error), error ? error : "");
  pl_unlock();
  if (g_link) {
    LINK_STORE(g_link->radio_stream_state, state);
    if (error && *error)
      LINK_STORE(g_link->radio_stream_error, RADIO_STREAM_ERROR_SOURCE);
    else
      LINK_STORE(g_link->radio_stream_error, RADIO_STREAM_ERROR_NONE);
  }
}

static int cancelled(void)
{
  return !g_requested || g_request_seq != g_active_seq;
}

static int http_cancelled(void)
{
  return cancelled() || (g_link && !LINK_LOAD(g_link->audio_test_ready));
}

static void save_station_url(const char *url)
{
  char path[400];
  st_fmt(path, sizeof(path), "%s\\station-selection.txt", g_data);
  if (pl_write_all(path, url, st_len(url)))
    pl_log("Radio player: could not save the selected station.");
}

static radio_playlist *load_playlist(char *error, u32 error_cap)
{
  char path[400];
  char *text;
  u32 size = 0;
  radio_playlist *playlist;

  st_fmt(path, sizeof(path), "%s\\stations.m3u", g_data);
  text = pl_read_all(path, &size, 1024u * 1024u);
  if (!text) {
    st_copy(error, error_cap, "No station playlist is available.");
    return 0;
  }

  playlist = pl_alloc(sizeof(*playlist));
  if (!playlist) {
    pl_free(text);
    st_copy(error, error_cap, "Out of memory while loading stations.");
    return 0;
  }

  if (radio_m3u_parse(text, playlist) <= 0) {
    pl_free(text);
    pl_free(playlist);
    st_copy(error, error_cap, "The station playlist contains no stations.");
    return 0;
  }

  pl_free(text);
  return playlist;
}

static int receive_body(void *ctx, const u8 *p, u32 n)
{
  fetch_body *body = (fetch_body *)ctx;
  sb_add(&body->body, p, n);
  return body->body.failed;
}

static int fetch(const char *url, u32 max, st_buf *body,
                 char *final_url, u32 final_url_cap,
                 char *error, u32 error_cap)
{
  st_sink sink;
  char detail[192] = "";
  fetch_body received;
  int rc;

  sb_init(&received.body);
  memset(&sink, 0, sizeof(sink));
  sink.data = receive_body;
  sink.ctx = &received;
  sink.max = max;
  sink.final_url = final_url;
  sink.final_url_cap = final_url_cap;
  rc = http_get(url, &sink, detail, sizeof(detail));
  if (received.body.failed) {
    st_copy(error, error_cap,
            "Out of memory while buffering the stream response.");
    pl_log("Radio player: response buffering ran out of memory (HTTP %u).",
           sink.status);
    sb_free(&received.body);
    return 0;
  }

  if (rc) {
    if (sink.status < 200 || sink.status >= 300) {
      st_fmt(error, error_cap, "Stream server returned HTTP %u.", sink.status);
      pl_log("Radio player: stream server returned HTTP %u.", sink.status);
    } else if (detail[0]) {
      st_copy(error, error_cap, detail);
      pl_log("Radio player: stream response failed (HTTP %u): %s",
             sink.status, detail);
    } else {
      st_copy(error, error_cap,
              "The stream response was incomplete or could not be read.");
      pl_log("Radio player: stream response failed (HTTP %u).",
             sink.status);
    }
    sb_free(&received.body);
    return 0;
  }

  if (!received.body.len) {
    sb_free(&received.body);
    st_copy(error, error_cap, "The stream server returned an empty response.");
    pl_log("Radio player: stream server returned an empty response (HTTP %u).",
           sink.status);
    return 0;
  }
  if (received.body.len > max) {
    sb_free(&received.body);
    st_copy(error, error_cap, "The stream response exceeded its size limit.");
    pl_log("Radio player: stream response exceeded its size limit (HTTP %u).",
           sink.status);
    return 0;
  }
  *body = received.body;
  return 1;
}

static void store_pcm(void *ctx, const short *pairs, int frames)
{
  decoder_context *decoder = (decoder_context *)ctx;
  unsigned rate;
  int left = frames;
  unsigned at = 0;

  if (!g_link || frames <= 0)
    return;

  if (!LINK_LOAD(g_link->audio_test_ready) ||
      LINK_LOAD(g_link->audio_output_state) == RADIO_STREAM_FAILED) {
    decoder->failed = 1;
    return;
  }

  rate = (unsigned)aac_rate(decoder->codec);
  if ((LINK_LOAD(g_link->pcm_rate) &&
       LINK_LOAD(g_link->pcm_rate) != rate) ||
      (rate != 48000 && rate != 44100)) {
    decoder->failed = 1;
    return;
  }
  LINK_STORE(g_link->pcm_rate, rate);
  while (left > 0 && !cancelled()) {
    unsigned write = LINK_LOAD(g_link->pcm_write_frame);
    unsigned read = LINK_LOAD(g_link->pcm_read_frame);
    unsigned used = write - read;
    unsigned available;
    unsigned slot;
    unsigned count;
    unsigned i;

    if (!LINK_LOAD(g_link->audio_test_ready) ||
        LINK_LOAD(g_link->audio_output_state) == RADIO_STREAM_FAILED) {
      decoder->failed = 1;
      return;
    }
    if (used > RADIO_PCM_RING_FRAMES) {
      decoder->failed = 1;
      return;
    }
    available = RADIO_PCM_RING_FRAMES - used;
    if (!available) {
      pl_sleep(3);
      continue;
    }
    count = (unsigned)left < available ? (unsigned)left : available;
    slot = write & (RADIO_PCM_RING_FRAMES - 1);
    if (count > RADIO_PCM_RING_FRAMES - slot)
      count = RADIO_PCM_RING_FRAMES - slot;
    for (i = 0; i < count * 2; i++)
      g_link->pcm_ring[slot * 2 + i] = pairs[at * 2 + i];
    LINK_STORE(g_link->pcm_write_frame, write + count);
    at += count;
    left -= (int)count;
  }
  decoder->decoded_frames += (unsigned)frames;
}

static void ignore_video(void *ctx, const u8 *p, u32 n, u32 pts)
{
  (void)ctx;
  (void)p;
  (void)n;
  (void)pts;
}

static void decode_audio(void *ctx, const u8 *p, u32 n, u32 pts)
{
  decoder_context *decoder = (decoder_context *)ctx;
  int bad;
  (void)pts;

  if (cancelled() || decoder->failed)
    return;
  bad = aac_push(decoder->codec, p, n, store_pcm, decoder);
  if (bad) {
    decoder->bad_frames += (unsigned)bad;
    st_copy(decoder->trouble, sizeof(decoder->trouble),
            aac_trouble(decoder->codec));
  }
}

static int player_fetch(const char *url, u32 max, st_buf *body,
                        char *final_url, u32 final_url_cap,
                        char *error, u32 error_cap)
{
  int ok;
  if (cancelled())
    return 0;
  ok = fetch(url, max, body, final_url, final_url_cap, error, error_cap);
  return ok && !cancelled();
}

static int download_playlist(const char *initial_url, char *media_url,
                             u32 media_url_cap, radio_hls_playlist *playlist,
                             char *error, u32 error_cap)
{
  char current[RADIO_URL_MAX];
  unsigned depth;

  st_copy(current, sizeof(current), initial_url);
  for (depth = 0; depth < 4; depth++) {
    st_buf body;
    char effective[RADIO_URL_MAX];
    char next[RADIO_URL_MAX];
    int kind;

    effective[0] = 0;
    if (!player_fetch(current, HLS_PLAYLIST_MAX, &body,
                      effective, sizeof(effective), error, error_cap))
      return 0;
    if (!effective[0])
      st_copy(effective, sizeof(effective), current);
    sb_add(&body, "", 1);
    body.len--;
    kind = radio_hls_parse(body.p, playlist, error, error_cap);
    sb_free(&body);
    if (kind == RADIO_HLS_INVALID)
      return 0;
    if (kind == RADIO_HLS_MEDIA) {
      st_copy(media_url, media_url_cap, effective);
      return 1;
    }
    http_resolve(effective, playlist->next_uri, next, sizeof(next));
    if (!http_url_ok(next)) {
      st_copy(error, error_cap,
              "The HLS playlist points to an invalid or unsupported URL.");
      return 0;
    }
    st_copy(current, sizeof(current), next);
  }
  st_copy(error, error_cap, "The HLS playlist has too many nested variants.");
  return 0;
}

static void decoder_reset(decoder_context *decoder, aac *aac_decoder, ts *transport)
{
  decoder->bad_frames = 0;
  decoder->failed = 0;
  decoder->trouble[0] = 0;
  aac_reset(aac_decoder);
  ts_reset(transport);
}

static int decode_segment(const radio_hls_segment *segment,
                          const char *media_url,
                          decoder_context *decoder, aac *aac_decoder,
                          ts *transport, unsigned *next_sequence,
                          char *error, u32 error_cap)
{
  char url[RADIO_URL_MAX];
  st_buf body;
  unsigned decoded_before;

  http_resolve(media_url, segment->uri, url, sizeof(url));
  if (!http_url_ok(url)) {
    st_copy(error, error_cap, "The HLS segment URL is invalid or unsupported.");
    return 0;
  }
  if (!player_fetch(url, HLS_SEGMENT_MAX, &body, NULL, 0,
                    error, error_cap))
    return 0;

  if (segment->discontinuity)
    decoder_reset(decoder, aac_decoder, transport);
  decoded_before = decoder->decoded_frames;
  ts_push(transport, (const u8 *)body.p, body.len);
  sb_free(&body);
  *next_sequence = segment->sequence + 1;

  if (decoder->failed) {
    unsigned output = LINK_LOAD(g_link->audio_output_error);
    const char *why = output_error(output);
    st_copy(error, error_cap, why[0] ? why : "PCM buffering failed.");
    return 0;
  }
  if (decoder->decoded_frames > decoded_before) {
    decoder->empty_audio_segments = 0;
    LINK_STORE(g_link->pcm_rate, (unsigned)aac_rate(aac_decoder));
    set_status(RADIO_STREAM_PLAYING, "");
  } else {
    decoder->empty_audio_segments++;
    if (transport->known && transport->apid < 0) {
      st_copy(error, error_cap,
              "The MPEG-TS stream contains no supported AAC audio track.");
      return 0;
    }
    if (decoder->empty_audio_segments >= 5) {
      st_copy(error, error_cap,
              "No AAC-LC audio frames were decoded from the stream.");
      return 0;
    }
  }
  if (decoder->bad_frames >= 5 && !decoder->decoded_frames) {
    st_fmt(error, error_cap, "The stream is not supported AAC-LC audio: %s.",
           decoder->trouble[0] ? decoder->trouble : "no AAC frames decoded");
    return 0;
  }
  return 1;
}

static int run_station(unsigned sequence, const char *url,
                       char *error, u32 error_cap)
{
  char media_url[RADIO_URL_MAX];
  radio_hls_playlist *playlist;
  aac *aac_decoder;
  decoder_context decoder;
  ts transport;
  unsigned next_sequence = 0;
  int have_sequence = 0;
  int result = 0;

  (void)sequence;
  playlist = pl_alloc(sizeof(*playlist));
  aac_decoder = pl_alloc((u32)aac_size());
  if (!playlist || !aac_decoder) {
    st_copy(error, error_cap, "Not enough memory to start stream playback.");
    pl_free(playlist);
    pl_free(aac_decoder);
    return 0;
  }

  memset(&decoder, 0, sizeof(decoder));
  decoder.sequence = sequence;
  decoder.codec = aac_decoder;
  aac_init(aac_decoder);
  ts_init(&transport);
  transport.audio = decode_audio;
  transport.video = ignore_video;
  transport.ctx = &decoder;
  st_copy(error, error_cap, "The HLS stream ended.");
  set_status(RADIO_STREAM_BUFFERING, "");

  {
    unsigned waited;
    for (waited = 0; waited < 10000 && !cancelled(); waited += 100) {
      if (LINK_LOAD(g_link->audio_test_ready))
        break;
      pl_sleep(100);
    }
    if (cancelled())
      goto done;
    if (!LINK_LOAD(g_link->audio_test_ready)) {
      st_copy(error, error_cap, "The view audio worker is not ready.");
      goto done;
    }
  }

  if (!download_playlist(url, media_url, sizeof(media_url), playlist,
                         error, error_cap))
    goto done;

  for (;;) {
    unsigned i;
    unsigned processed = 0;

    if (cancelled())
      break;

    if (playlist->encrypted) {
      st_copy(error, error_cap, "Encrypted HLS streams are not supported.");
      goto done;
    }
    if (playlist->unsupported) {
      st_copy(error, error_cap,
              "This HLS playlist uses fragmented MP4 or byte ranges, which are not supported.");
      goto done;
    }

    if (!have_sequence) {
      unsigned first = playlist->segments[0].sequence;
      unsigned last = playlist->segments[playlist->count - 1].sequence;
      next_sequence = last > first ? last - (HLS_INITIAL_SEGMENTS - 1) : first;
      have_sequence = 1;
    } else if (playlist->count &&
               playlist->segments[0].sequence > next_sequence) {
      next_sequence = playlist->segments[0].sequence;
    }

    for (i = 0; i < playlist->count; i++) {
      if (cancelled())
        break;
      if (playlist->segments[i].sequence < next_sequence)
        continue;
      if (!decode_segment(&playlist->segments[i], media_url,
                          &decoder, aac_decoder, &transport, &next_sequence,
                          error, error_cap))
        goto done;
      processed++;
    }

    if (cancelled())
      break;
    if (playlist->endlist && processed) {
      st_copy(error, error_cap, "The HLS stream has ended.");
      goto done;
    }

    pl_sleep(processed ? 100 : HLS_POLL_MS);
    if (!download_playlist(media_url, media_url, sizeof(media_url), playlist,
                           error, error_cap))
      goto done;
  }
  result = 1;

done:
  if (!result && !cancelled())
    pl_log("Radio player: %s", error);
  ts_free(&transport);
  pl_free(aac_decoder);
  pl_free(playlist);
  return result;
}

static void complete_request(unsigned sequence, int ok, const char *error)
{
  if (g_request_seq != sequence)
    return;

  if (ok || !g_requested) {
    if (g_link)
      LINK_STORE(g_link->radio_stream_requested, 0);
    g_requested = 0;
    if (g_link)
      LINK_STORE(g_link->radio_stream_seq,
                 LINK_LOAD(g_link->radio_stream_seq) + 1);
    if (ok)
      set_status(RADIO_STREAM_IDLE, "");
    else if (error && *error)
      set_status(RADIO_STREAM_FAILED, error);
    return;
  }

  if (g_link) {
    LINK_STORE(g_link->radio_stream_requested, 0);
    LINK_STORE(g_link->radio_stream_seq,
               LINK_LOAD(g_link->radio_stream_seq) + 1);
  }
  g_requested = 0;
  set_status(RADIO_STREAM_FAILED, error);
}

static int set_request(unsigned index, const char *name, const char *url,
                       int only_if_idle)
{
  pl_lock();
  if (only_if_idle && (g_requested || !g_auto_pending)) {
    pl_unlock();
    return 0;
  }
  g_selected = index;
  g_requested = 1;
  g_request_seq++;
  g_auto_pending = 0;
  st_copy(g_station_name, sizeof(g_station_name), name);
  g_error[0] = 0;
  g_state = RADIO_STREAM_REQUESTED;
  pl_unlock();

  if (g_link) {
    LINK_STORE(g_link->pcm_read_frame, 0);
    LINK_STORE(g_link->pcm_write_frame, 0);
    LINK_STORE(g_link->pcm_rate, 0);
    LINK_STORE(g_link->audio_output_error, RADIO_STREAM_ERROR_NONE);
    LINK_STORE(g_link->audio_output_state, RADIO_STREAM_IDLE);
    LINK_STORE(g_link->radio_stream_error, RADIO_STREAM_ERROR_NONE);
    LINK_STORE(g_link->radio_stream_state, RADIO_STREAM_REQUESTED);
    LINK_STORE(g_link->radio_stream_requested, 1);
    LINK_STORE(g_link->radio_stream_seq,
               LINK_LOAD(g_link->radio_stream_seq) + 1);
  }
  save_station_url(url);
  pl_log("Radio player: starting station %s.", name);
  return 1;
}

static void choose_autoplay(void)
{
  char error[128] = "";
  char path[400];
  char *saved;
  u32 saved_size = 0;
  radio_playlist *playlist = load_playlist(error, sizeof(error));
  unsigned i, selected = 0;

  if (!playlist)
    return;
  st_fmt(path, sizeof(path), "%s\\station-selection.txt", g_data);
  saved = pl_read_all(path, &saved_size, RADIO_URL_MAX);
  if (saved) {
    while (saved_size &&
           (saved[saved_size - 1] == '\r' || saved[saved_size - 1] == '\n'))
      saved[--saved_size] = 0;
    for (i = 0; i < (unsigned)playlist->count; i++) {
      if (st_eq(saved, playlist->stations[i].url)) {
        selected = i;
        break;
      }
    }
    pl_free(saved);
  }
  set_request(selected, playlist->stations[selected].name,
              playlist->stations[selected].url, 1);
  pl_free(playlist);
}

static void player_worker(void *unused)
{
  (void)unused;
  for (;;) {
    int autoplay_pending;
    unsigned sequence;
    unsigned index;
    char name[RADIO_NAME_MAX];
    char url[RADIO_URL_MAX];
    char error[192] = "";
    radio_playlist *playlist;

    pl_lock();
    autoplay_pending = g_auto_pending && !g_requested;
    pl_unlock();
    if (autoplay_pending) {
      playlist = load_playlist(error, sizeof(error));
      if (playlist) {
        pl_free(playlist);
        choose_autoplay();
      }
    }
    if (!g_requested || g_request_seq == g_handled_seq) {
      pl_sleep(250);
      continue;
    }

    sequence = g_request_seq;
    g_active_seq = sequence;
    index = g_selected;
    g_handled_seq = sequence;
    playlist = load_playlist(error, sizeof(error));
    if (!playlist || index >= (unsigned)playlist->count) {
      pl_free(playlist);
      complete_request(sequence, 0,
                       error[0] ? error : "The selected station is no longer available.");
      continue;
    }
    st_copy(name, sizeof(name), playlist->stations[index].name);
    st_copy(url, sizeof(url), playlist->stations[index].url);
    pl_free(playlist);

    pl_lock();
    g_running = 1;
    pl_unlock();
    http_background(http_cancelled);
    if (!cancelled())
      run_station(sequence, url, error, sizeof(error));
    http_background(0);
    pl_lock();
    g_running = 0;
    pl_unlock();

    if (g_request_seq == sequence && g_requested)
      complete_request(sequence, 0,
                       error[0] ? error : "Stream playback stopped unexpectedly.");
    (void)name;
  }
}

static int stop_current(unsigned wait_ms)
{
  unsigned waited;
  pl_lock();
  g_requested = 0;
  g_request_seq++;
  g_auto_pending = 0;
  pl_unlock();
  if (g_link) {
    LINK_STORE(g_link->radio_stream_requested, 0);
    LINK_STORE(g_link->radio_stream_seq,
               LINK_LOAD(g_link->radio_stream_seq) + 1);
  }
  for (waited = 0; waited < wait_ms; waited += 50) {
    unsigned output = g_link ? LINK_LOAD(g_link->audio_output_state) :
                               RADIO_STREAM_IDLE;
    int output_active = output == RADIO_STREAM_BUFFERING ||
                        output == RADIO_STREAM_PLAYING;
    if (!g_running && !output_active)
      return 1;
    pl_sleep(50);
  }
  {
    unsigned output = g_link ? LINK_LOAD(g_link->audio_output_state) :
                               RADIO_STREAM_IDLE;
    return !g_running && output != RADIO_STREAM_BUFFERING &&
           output != RADIO_STREAM_PLAYING;
  }
}

void radio_player_start(void)
{
  if (g_worker_started)
    return;
  g_worker_started = 1;
  pl_lock();
  g_auto_pending = 1;
  pl_unlock();
  if (pl_thread(player_worker, 0)) {
    g_worker_started = 0;
    set_status(RADIO_STREAM_FAILED, "The stream worker could not start.");
    return;
  }
}

void radio_player_autoplay(void)
{
  pl_lock();
  g_auto_pending = 1;
  pl_unlock();
}

const char *radio_player_play(unsigned index)
{
  char error[128] = "";
  char name[RADIO_NAME_MAX];
  char url[RADIO_URL_MAX];
  radio_playlist *playlist = load_playlist(error, sizeof(error));

  if (!playlist)
    return "No loaded station playlist.";
  if (index >= (unsigned)playlist->count) {
    pl_free(playlist);
    return "The selected station number is out of range.";
  }
  st_copy(name, sizeof(name), playlist->stations[index].name);
  st_copy(url, sizeof(url), playlist->stations[index].url);
  pl_free(playlist);

  if (!stop_current(5000))
    return "The previous stream did not stop cleanly.";
  set_request(index, name, url, 0);
  return 0;
}

const char *radio_player_stop(void)
{
  if (!stop_current(5000))
    return "The stream did not stop cleanly.";
  if (g_link) {
    LINK_STORE(g_link->pcm_read_frame, 0);
    LINK_STORE(g_link->pcm_write_frame, 0);
    LINK_STORE(g_link->pcm_rate, 0);
    LINK_STORE(g_link->audio_output_error, RADIO_STREAM_ERROR_NONE);
    LINK_STORE(g_link->audio_output_state, RADIO_STREAM_IDLE);
  }
  set_status(RADIO_STREAM_IDLE, "");
  return 0;
}

unsigned radio_player_selected(void)
{
  return g_selected;
}

static const char *state_name(unsigned state)
{
  switch (state) {
    case RADIO_STREAM_REQUESTED: return "starting";
    case RADIO_STREAM_BUFFERING: return "buffering";
    case RADIO_STREAM_PLAYING: return "streaming";
    case RADIO_STREAM_FAILED: return "failed";
    default: return "stopped";
  }
}

static const char *output_error(unsigned error)
{
  switch (error) {
    case RADIO_STREAM_ERROR_NO_AUDIO_API:
      return "The car audio interface is unavailable.";
    case RADIO_STREAM_ERROR_OWNERSHIP_DENIED:
      return "The car did not grant audio ownership.";
    case RADIO_STREAM_ERROR_WAVEOUT_UNAVAILABLE:
      return "The IHU waveOut functions are unavailable.";
    case RADIO_STREAM_ERROR_WAVEOUT_OPEN:
      return "The IHU could not open stereo audio output.";
    case RADIO_STREAM_ERROR_WAVEOUT_SETUP:
      return "The IHU could not prepare audio buffers.";
    case RADIO_STREAM_ERROR_PLAYBACK:
      return "Audio output failed.";
    case RADIO_STREAM_ERROR_OWNERSHIP_LOST:
      return "Audio ownership was lost during playback.";
    case RADIO_STREAM_ERROR_RATE_UNSUPPORTED:
      return "The stream sample rate is not supported.";
    default:
      return "";
  }
}

void radio_player_json(st_buf *b)
{
  char name[RADIO_NAME_MAX];
  char error[192];
  unsigned state, index, output, output_err;

  pl_lock();
  st_copy(name, sizeof(name), g_station_name);
  st_copy(error, sizeof(error), g_error);
  state = g_state;
  index = g_selected;
  pl_unlock();
  output = g_link ? LINK_LOAD(g_link->audio_output_state) : RADIO_STREAM_IDLE;
  output_err = g_link ? LINK_LOAD(g_link->audio_output_error) :
                        RADIO_STREAM_ERROR_NONE;

  sb_str(b, "{\"state\":");
  sb_json(b, state_name(state));
  sb_str(b, ",\"error\":");
  sb_json(b, error[0] ? error : output_error(output_err));
  sb_str(b, ",\"index\":");
  sb_fmt(b, "%u", index);
  sb_str(b, ",\"station\":");
  sb_json(b, name);
  sb_str(b, ",\"output\":");
  sb_json(b, state_name(output));
  sb_str(b, "}");
}
