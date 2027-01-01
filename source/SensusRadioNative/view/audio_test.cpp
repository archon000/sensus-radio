/* audio_test.cpp - a manually requested, quiet left/right tone check */
#include "view.h"
#include "../core/link.h"
#include "../ihu/applog.h"

typedef struct { WORD tag, channels; DWORD rate, bytes_per_second; WORD block, bits, extra; } wave_format;
typedef struct wave_header {
  char *data;
  DWORD length, recorded, user, flags, loops;
  struct wave_header *next;
  DWORD reserved;
} wave_header;

typedef void *(*get_instance)(void);
typedef unsigned char (*listen_fn)(void *, const void *);
typedef unsigned char (*resource_fn)(void *);
typedef unsigned char (*device_id_fn)(void *, int, DWORD *);
typedef unsigned char (*mute_fn)(void *, int);
typedef int (*wave_open_fn)(HANDLE *, UINT, const wave_format *, DWORD, DWORD, DWORD);
typedef int (*wave_header_fn)(HANDLE, wave_header *, UINT);
typedef int (*wave_write_fn)(HANDLE, wave_header *, UINT);
typedef int (*wave_simple_fn)(HANDLE);

enum { AUDIO_BUFFERS = 6, AUDIO_FRAMES = 480, AUDIO_DONE = 1 };
static const unsigned AUDIO_RATE_CANDIDATES[] = { 48000, 44100 };
static const int AUDIO_AMPLITUDE = 1400;

static link_block *g_link;
static HANDLE g_mapping, g_thread, g_victoria;
static HANDLE g_coredll;
static volatile int g_stop, g_sound_ours;
static void *g_resources, *g_media;
static resource_fn g_ask, g_report_stopped;
static device_id_fn g_device_id;
static mute_fn g_set_mute;
static listen_fn g_listen;
static wave_open_fn g_wave_open;
static wave_header_fn g_wave_prepare, g_wave_unprepare;
static wave_write_fn g_wave_write;
static wave_simple_fn g_wave_reset, g_wave_close;
static short g_samples[AUDIO_BUFFERS][AUDIO_FRAMES * 2];
static wave_header g_headers[AUDIO_BUFFERS];

static void audio_nothing(void *self, int value)
{
  (void)self;
  (void)value;
}

static void audio_is_ours(void *self, int value)
{
  (void)self;
  g_sound_ours = (value & 0xFF) != 0;
}

static void audio_given_back(void *self, int value)
{
  (void)self;
  (void)value;
  g_sound_ours = 0;
}

#define AUDIO_NOOP (void *)audio_nothing
static void *const g_callbacks[14] = {
  AUDIO_NOOP, AUDIO_NOOP, AUDIO_NOOP, AUDIO_NOOP,
  (void *)audio_is_ours, (void *)audio_given_back,
  (void *)audio_is_ours,
  AUDIO_NOOP, AUDIO_NOOP, AUDIO_NOOP, AUDIO_NOOP,
  AUDIO_NOOP, AUDIO_NOOP, AUDIO_NOOP
};
static const void *const g_listener[1] = { (const void *)g_callbacks };

static int audio_cancelled(void)
{
  return g_stop || (g_link && LINK_LOAD(g_link->audio_test_cancel));
}

static void audio_state(unsigned state, unsigned error)
{
  if (!g_link)
    return;
  LINK_STORE(g_link->audio_test_error, error);
  LINK_STORE(g_link->audio_test_state, state);
}

static void *audio_export(HANDLE module, const wchar_t *name)
{
  void *proc = module ? GetProcAddressW(module, name) : 0;
  if (!proc)
    ihu_log(L"[audio-test] missing export: %s", name);
  return proc;
}

static int audio_load_interfaces(void)
{
  typedef int (*ask_fn)(void *);
  typedef int (*stopped_fn)(void *);
  typedef int (*priority_fn)(void *);
  get_instance get_resources, get_media;
  stopped_fn report_stopped;
  ask_fn ask;
  priority_fn priority;

  if (g_resources && g_media && g_listen && g_ask && g_report_stopped &&
      g_device_id)
    return 1;

  if (!g_victoria)
    g_victoria = LoadLibraryW(L"QtVictoriaIF.dll");
  if (!g_victoria) {
    ihu_log(L"[audio-test] QtVictoriaIF.dll unavailable: %u", GetLastError());
    return 0;
  }

  get_resources = (get_instance)audio_export(
      g_victoria, L"?GetInstance@QVICIFResourceStat@@SAPAV1@XZ");
  get_media = (get_instance)audio_export(
      g_victoria, L"?GetInstance@QVICIFMedia@@SAPAV1@XZ");
  g_listen = (listen_fn)audio_export(
      g_victoria,
      L"?SetOnEventCallback@QVICIFResourceStat@@QAA_NPAVAbstractQVICIFResourceStatCallBack@@@Z");
  priority = (priority_fn)audio_export(
      g_victoria,
      L"?GetAudioPriority@QVICIFResourceStat@@QBA?AW4QVICIF_AUDIO_PRIORITY@QtVictoriaIF_Common@@XZ");
  ask = (ask_fn)audio_export(
      g_victoria,
      L"?RequestAudioOutputEntertainment@QVICIFResourceStat@@QBA_NXZ");
  report_stopped = (stopped_fn)audio_export(
      g_victoria,
      L"?ReportStoppedOutEntertainment@QVICIFResourceStat@@QBA_NXZ");
  g_set_mute = (mute_fn)audio_export(
      g_victoria,
      L"?RequestSetMuteStatus@QVICIFMedia@@QAA_N_N@Z");
  g_device_id = (device_id_fn)audio_export(
      g_victoria,
      L"?GetWaveDeviceId@QVICIFMedia@@QBA_NW4QVICIF_SOUND_WAVE_DEVICE_TYPE@1@PAK@Z");

  if (!get_resources || !get_media || !g_listen || !ask ||
      !report_stopped || !g_device_id)
    return 0;

  g_resources = get_resources();
  g_media = get_media();
  if (!g_resources || !g_media)
    return 0;

  g_ask = (resource_fn)ask;
  g_report_stopped = (resource_fn)report_stopped;
  g_sound_ours = g_listen(g_resources, g_listener) & 0xFF;
  ihu_log(L"[audio-test] audio priority %d; ownership already held: %d",
          priority ? priority(g_resources) : -1, g_sound_ours);
  return 1;
}

static int audio_load_waveout(void)
{
  if (g_wave_open && g_wave_prepare && g_wave_unprepare &&
      g_wave_write && g_wave_close)
    return 1;
  if (!g_coredll)
    g_coredll = LoadLibraryW(L"coredll.dll");
  g_wave_open = (wave_open_fn)audio_export(g_coredll, L"waveOutOpen");
  g_wave_prepare = (wave_header_fn)audio_export(g_coredll, L"waveOutPrepareHeader");
  g_wave_unprepare = (wave_header_fn)audio_export(g_coredll, L"waveOutUnprepareHeader");
  g_wave_write = (wave_write_fn)audio_export(g_coredll, L"waveOutWrite");
  g_wave_reset = (wave_simple_fn)audio_export(g_coredll, L"waveOutReset");
  g_wave_close = (wave_simple_fn)audio_export(g_coredll, L"waveOutClose");
  return g_wave_open && g_wave_prepare && g_wave_unprepare &&
         g_wave_write && g_wave_close;
}

static void audio_unmute(const wchar_t *source)
{
  if (g_set_mute)
    ihu_log(L"[%s] requested mute off: %u",
            source, (unsigned)(g_set_mute(g_media, 0) & 0xFF));
  else
    ihu_log(L"[%s] mute control is unavailable", source);
}

static int audio_acquire(void)
{
  int i;
  audio_state(RADIO_AUDIO_TEST_WAITING, RADIO_AUDIO_ERROR_NONE);
  if (g_sound_ours)
    return 1;

  g_ask(g_resources);
  for (i = 0; i < 16; i++) {
    if (g_sound_ours)
      return 1;
    if (audio_cancelled())
      return 0;
    Sleep(250);
  }
  return g_sound_ours;
}

static short audio_sine(unsigned phase)
{
  static const short quarter[33] = {
    0, 1608, 3212, 4808, 6393, 7962, 9512, 11039, 12539,
    13999, 15446, 16845, 18204, 19519, 20787, 22004, 23170,
    24279, 25329, 26319, 27245, 28105, 28898, 29621, 30273,
    30852, 31357, 31785, 32137, 32412, 32609, 32728, 32767
  };
  unsigned quadrant = phase >> 30;
  unsigned position = phase & 0x3FFFFFFFu;
  unsigned index;
  unsigned fraction;
  int value;

  if (quadrant & 1)
    position = 0x40000000u - position;
  index = position >> 25;
  if (index >= 32)
    value = quarter[32];
  else {
    fraction = position & 0x1FFFFFFu;
    value = quarter[index] +
        ((quarter[index + 1] - quarter[index]) * (int)(fraction >> 15) >> 10);
  }
  if (quadrant >= 2)
    value = -value;
  return (short)(value * AUDIO_AMPLITUDE >> 15);
}

static unsigned audio_phase_step(unsigned rate)
{
  return (0xFFFFFFFFu / rate) * 440u;
}

static int audio_play_channel(int channel)
{
  HANDLE output = 0;
  DWORD device = 0xFFFFFFFFu;
  unsigned rate = 0, frames_per_buffer, i, prepared = 0, written = 0;
  unsigned phase = 0, phase_step, total_frames;
  int error = 0;

  if (!(g_device_id(g_media, 4, &device) & 0xFF))
    device = 0xFFFFFFFFu;

  for (i = 0; i < sizeof(AUDIO_RATE_CANDIDATES) / sizeof(AUDIO_RATE_CANDIDATES[0]); i++) {
    wave_format format;
    format.tag = 1;
    format.channels = 2;
    format.rate = AUDIO_RATE_CANDIDATES[i];
    format.bytes_per_second = format.rate * 4;
    format.block = 4;
    format.bits = 16;
    format.extra = 0;
    error = g_wave_open(&output, device, &format, 0, 0, 0);
    ihu_log(L"[audio-test] waveOutOpen device %u at %u Hz: %d",
            device, format.rate, error);
    if (!error) {
      rate = format.rate;
      break;
    }
  }
  if (!rate)
    return RADIO_AUDIO_ERROR_WAVEOUT_OPEN;

  frames_per_buffer = rate / 100;
  total_frames = rate * 2;
  phase_step = audio_phase_step(rate);
  for (i = 0; i < AUDIO_BUFFERS; i++) {
    g_headers[i].data = (char *)g_samples[i];
    g_headers[i].length = frames_per_buffer * 4;
    g_headers[i].recorded = 0;
    g_headers[i].user = 0;
    g_headers[i].flags = 0;
    g_headers[i].loops = 0;
    g_headers[i].next = 0;
    g_headers[i].reserved = 0;
    error = g_wave_prepare(output, &g_headers[i], sizeof(g_headers[i]));
    if (error) {
      ihu_log(L"[audio-test] waveOutPrepareHeader failed: %d", error);
      error = RADIO_AUDIO_ERROR_WAVEOUT_SETUP;
      goto cleanup;
    }
    g_headers[i].flags |= AUDIO_DONE;
    prepared++;
  }

  while (written < total_frames / frames_per_buffer) {
    unsigned slot = written % AUDIO_BUFFERS;
    volatile DWORD *flags = &g_headers[slot].flags;
    DWORD started = GetTickCount();
    unsigned frame;

    while (!(*flags & AUDIO_DONE)) {
      if (audio_cancelled()) {
        error = RADIO_AUDIO_ERROR_CANCELLED;
        goto cleanup;
      }
      if (!g_sound_ours) {
        error = RADIO_AUDIO_ERROR_OWNERSHIP_LOST;
        goto cleanup;
      }
      if (GetTickCount() - started > 3000) {
        error = RADIO_AUDIO_ERROR_PLAYBACK;
        goto cleanup;
      }
      Sleep(3);
    }
    if (audio_cancelled()) {
      error = RADIO_AUDIO_ERROR_CANCELLED;
      goto cleanup;
    }
    if (!g_sound_ours) {
      error = RADIO_AUDIO_ERROR_OWNERSHIP_LOST;
      goto cleanup;
    }

    for (frame = 0; frame < frames_per_buffer; frame++) {
      short sample = audio_sine(phase);
      g_samples[slot][frame * 2] = channel == 0 ? sample : 0;
      g_samples[slot][frame * 2 + 1] = channel == 1 ? sample : 0;
      phase += phase_step;
    }
    g_headers[slot].flags &= ~(DWORD)AUDIO_DONE;
    error = g_wave_write(output, &g_headers[slot], sizeof(g_headers[slot]));
    if (error) {
      ihu_log(L"[audio-test] waveOutWrite failed: %d", error);
      error = RADIO_AUDIO_ERROR_PLAYBACK;
      goto cleanup;
    }
    written++;
  }
  ihu_log(L"[audio-test] channel %d queued %u buffers", channel, written);

  for (i = 0; i < AUDIO_BUFFERS; i++) {
    DWORD started = GetTickCount();
    volatile DWORD *flags = &g_headers[i].flags;
    while (!(*flags & AUDIO_DONE)) {
      if (audio_cancelled()) {
        error = RADIO_AUDIO_ERROR_CANCELLED;
        goto cleanup;
      }
      if (!g_sound_ours) {
        error = RADIO_AUDIO_ERROR_OWNERSHIP_LOST;
        goto cleanup;
      }
      if (GetTickCount() - started > 3000) {
        error = RADIO_AUDIO_ERROR_PLAYBACK;
        goto cleanup;
      }
      Sleep(3);
    }
  }
  ihu_log(L"[audio-test] channel %d completed %u buffers",
          channel, written);

cleanup:
  if (g_wave_reset) {
    int reset_error = g_wave_reset(output);
    if (reset_error) {
      ihu_log(L"[audio-test] waveOutReset failed: %d", reset_error);
      if (!error)
        error = RADIO_AUDIO_ERROR_PLAYBACK;
    }
  }
  for (i = 0; i < prepared; i++) {
    int unprepare_error =
        g_wave_unprepare(output, &g_headers[i], sizeof(g_headers[i]));
    if (unprepare_error) {
      ihu_log(L"[audio-test] waveOutUnprepareHeader failed: %d",
              unprepare_error);
      if (!error)
        error = RADIO_AUDIO_ERROR_PLAYBACK;
    }
  }
  {
    int close_error = g_wave_close(output);
    if (close_error) {
      ihu_log(L"[audio-test] waveOutClose failed: %d", close_error);
      if (!error)
        error = RADIO_AUDIO_ERROR_PLAYBACK;
    }
  }
  return error;
}

static int audio_release(const wchar_t *source)
{
  int released = 1;
  if (g_sound_ours && g_report_stopped) {
    int result = g_report_stopped(g_resources) & 0xFF;
    ihu_log(L"[%s] reported entertainment output stopped: %d", source, result);
    released = result != 0;
  }
  g_sound_ours = 0;
  return released;
}

static int audio_stream_cancelled(unsigned sequence)
{
  return g_stop || !LINK_LOAD(g_link->radio_stream_requested) ||
         LINK_LOAD(g_link->radio_stream_seq) != sequence;
}

static void audio_stream_state(unsigned state, unsigned error)
{
  LINK_STORE(g_link->audio_output_error, error);
  LINK_STORE(g_link->audio_output_state, state);
}

static void audio_stream_copy(short *to, const short *from, unsigned frames)
{
  unsigned i;
  for (i = 0; i < frames * 2; i++)
    to[i] = from[i];
}

static int audio_stream_acquire(unsigned sequence)
{
  int i;
  audio_stream_state(RADIO_STREAM_BUFFERING, RADIO_STREAM_ERROR_NONE);
  if (g_sound_ours)
    return 1;

  g_ask(g_resources);
  for (i = 0; i < 16; i++) {
    if (g_sound_ours)
      return 1;
    if (audio_stream_cancelled(sequence))
      return 0;
    Sleep(250);
  }
  return g_sound_ours;
}

static int audio_stream_open(HANDLE *output, unsigned rate)
{
  DWORD device = 0xFFFFFFFFu;
  wave_format format;

  if (!(g_device_id(g_media, 4, &device) & 0xFF))
    device = 0xFFFFFFFFu;

  format.tag = 1;
  format.channels = 2;
  format.rate = rate;
  format.bytes_per_second = rate * 4;
  format.block = 4;
  format.bits = 16;
  format.extra = 0;
  return g_wave_open(output, device, &format, 0, 0, 0);
}

static int audio_stream_play(unsigned sequence)
{
  HANDLE output = 0;
  unsigned rate = 0, frames_per_buffer, prepared = 0, slot = 0;
  unsigned underruns = 0;
  int error = 0, owns_audio = 0;

  audio_stream_state(RADIO_STREAM_BUFFERING, RADIO_STREAM_ERROR_NONE);
  while (!audio_stream_cancelled(sequence)) {
    unsigned write = LINK_LOAD(g_link->pcm_write_frame);
    unsigned read = LINK_LOAD(g_link->pcm_read_frame);
    rate = LINK_LOAD(g_link->pcm_rate);
    if (rate && write - read >= AUDIO_FRAMES * 2)
      break;
    Sleep(10);
  }
  if (audio_stream_cancelled(sequence))
    goto cleanup;

  if (!audio_load_interfaces()) {
    error = RADIO_STREAM_ERROR_NO_AUDIO_API;
    goto cleanup;
  }
  if (!audio_load_waveout()) {
    error = RADIO_STREAM_ERROR_WAVEOUT_UNAVAILABLE;
    goto cleanup;
  }
  if (rate != 48000 && rate != 44100) {
    error = RADIO_STREAM_ERROR_RATE_UNSUPPORTED;
    goto cleanup;
  }
  if (!audio_stream_acquire(sequence)) {
    if (!audio_stream_cancelled(sequence))
      error = RADIO_STREAM_ERROR_OWNERSHIP_DENIED;
    goto cleanup;
  }
  owns_audio = 1;
  audio_unmute(L"audio-stream");

  error = audio_stream_open(&output, rate);
  ihu_log(L"[audio-stream] waveOutOpen at %u Hz: %d", rate, error);
  if (error) {
    error = RADIO_STREAM_ERROR_WAVEOUT_OPEN;
    goto cleanup;
  }

  frames_per_buffer = rate / 100;
  for (slot = 0; slot < AUDIO_BUFFERS; slot++) {
    g_headers[slot].data = (char *)g_samples[slot];
    g_headers[slot].length = frames_per_buffer * 4;
    g_headers[slot].recorded = 0;
    g_headers[slot].user = 0;
    g_headers[slot].flags = 0;
    g_headers[slot].loops = 0;
    g_headers[slot].next = 0;
    g_headers[slot].reserved = 0;
    error = g_wave_prepare(output, &g_headers[slot],
                           sizeof(g_headers[slot]));
    if (error) {
      ihu_log(L"[audio-stream] waveOutPrepareHeader failed: %d", error);
      error = RADIO_STREAM_ERROR_WAVEOUT_SETUP;
      goto cleanup;
    }
    g_headers[slot].flags |= AUDIO_DONE;
    prepared++;
  }

  audio_stream_state(RADIO_STREAM_PLAYING, RADIO_STREAM_ERROR_NONE);
  slot = 0;
  while (!audio_stream_cancelled(sequence)) {
    DWORD started;
    volatile DWORD *flags = &g_headers[slot].flags;
    unsigned read, write, available, take, first;
    unsigned frame;

    if (LINK_LOAD(g_link->pcm_rate) != rate) {
      error = RADIO_STREAM_ERROR_RATE_UNSUPPORTED;
      goto cleanup;
    }

    started = GetTickCount();
    while (!(*flags & AUDIO_DONE)) {
      if (audio_stream_cancelled(sequence))
        goto cleanup;
      if (!g_sound_ours) {
        error = RADIO_STREAM_ERROR_OWNERSHIP_LOST;
        goto cleanup;
      }
      if (GetTickCount() - started > 3000) {
        error = RADIO_STREAM_ERROR_PLAYBACK;
        goto cleanup;
      }
      Sleep(3);
    }

    started = GetTickCount();
    do {
      write = LINK_LOAD(g_link->pcm_write_frame);
      read = LINK_LOAD(g_link->pcm_read_frame);
      available = write - read;
      if (available > RADIO_PCM_RING_FRAMES) {
        error = RADIO_STREAM_ERROR_PLAYBACK;
        goto cleanup;
      }
      if (available >= frames_per_buffer ||
          audio_stream_cancelled(sequence))
        break;
      if (GetTickCount() - started >= 1000)
        break;
      Sleep(3);
    } while (1);
    if (audio_stream_cancelled(sequence))
      goto cleanup;

    take = available < frames_per_buffer ? available : frames_per_buffer;
    first = take;
    if (first > RADIO_PCM_RING_FRAMES -
                (read & (RADIO_PCM_RING_FRAMES - 1)))
      first = RADIO_PCM_RING_FRAMES -
              (read & (RADIO_PCM_RING_FRAMES - 1));
    if (first)
      audio_stream_copy(g_samples[slot], g_link->pcm_ring +
                            (read & (RADIO_PCM_RING_FRAMES - 1)) * 2,
                        first);
    if (take > first)
      audio_stream_copy(g_samples[slot] + first * 2, g_link->pcm_ring,
                        take - first);
    for (frame = take; frame < frames_per_buffer; frame++) {
      g_samples[slot][frame * 2] = 0;
      g_samples[slot][frame * 2 + 1] = 0;
    }
    if (take < frames_per_buffer) {
      underruns++;
      if (underruns == 1 || underruns % 100 == 0)
        ihu_log(L"[audio-stream] PCM underrun %u", underruns);
    }
    LINK_STORE(g_link->pcm_read_frame, read + take);

    if (!g_sound_ours) {
      error = RADIO_STREAM_ERROR_OWNERSHIP_LOST;
      goto cleanup;
    }
    g_headers[slot].flags &= ~(DWORD)AUDIO_DONE;
    error = g_wave_write(output, &g_headers[slot],
                         sizeof(g_headers[slot]));
    if (error) {
      ihu_log(L"[audio-stream] waveOutWrite failed: %d", error);
      error = RADIO_STREAM_ERROR_PLAYBACK;
      goto cleanup;
    }
    slot = (slot + 1) % AUDIO_BUFFERS;
  }

cleanup:
  if (output && g_wave_reset) {
    int reset_error = g_wave_reset(output);
    if (reset_error) {
      ihu_log(L"[audio-stream] waveOutReset failed: %d", reset_error);
      if (!error)
        error = RADIO_STREAM_ERROR_PLAYBACK;
    }
  }
  for (slot = 0; slot < prepared; slot++) {
    int unprepare_error =
        g_wave_unprepare(output, &g_headers[slot], sizeof(g_headers[slot]));
    if (unprepare_error) {
      ihu_log(L"[audio-stream] waveOutUnprepareHeader failed: %d",
              unprepare_error);
      if (!error)
        error = RADIO_STREAM_ERROR_PLAYBACK;
    }
  }
  if (output) {
    int close_error = g_wave_close(output);
    if (close_error) {
      ihu_log(L"[audio-stream] waveOutClose failed: %d", close_error);
      if (!error)
        error = RADIO_STREAM_ERROR_PLAYBACK;
    }
  }
  if (owns_audio && !audio_release(L"audio-stream") && !error)
    error = RADIO_STREAM_ERROR_PLAYBACK;

  if (error)
    audio_stream_state(RADIO_STREAM_FAILED, (unsigned)error);
  else
    audio_stream_state(RADIO_STREAM_IDLE, RADIO_STREAM_ERROR_NONE);
  return error;
}

static void audio_run_test(void)
{
  int error;
  if (audio_cancelled()) {
    audio_state(RADIO_AUDIO_TEST_FAILED, RADIO_AUDIO_ERROR_CANCELLED);
    return;
  }
  if (!audio_load_interfaces()) {
    audio_state(RADIO_AUDIO_TEST_FAILED, RADIO_AUDIO_ERROR_NO_AUDIO_API);
    return;
  }
  if (!audio_load_waveout()) {
    audio_state(RADIO_AUDIO_TEST_FAILED, RADIO_AUDIO_ERROR_WAVEOUT_UNAVAILABLE);
    return;
  }
  if (!audio_acquire()) {
    audio_state(RADIO_AUDIO_TEST_FAILED,
                audio_cancelled() ? RADIO_AUDIO_ERROR_CANCELLED :
                                    RADIO_AUDIO_ERROR_OWNERSHIP_DENIED);
    audio_release(L"audio-test");
    return;
  }

  audio_unmute(L"audio-test");
  audio_state(RADIO_AUDIO_TEST_LEFT, RADIO_AUDIO_ERROR_NONE);
  error = audio_play_channel(0);
  if (!error) {
    for (int i = 0; i < 20 && !audio_cancelled(); i++)
      Sleep(10);
    if (audio_cancelled())
      error = RADIO_AUDIO_ERROR_CANCELLED;
  }
  if (!error) {
    audio_state(RADIO_AUDIO_TEST_RIGHT, RADIO_AUDIO_ERROR_NONE);
    error = audio_play_channel(1);
  }
  if (!audio_release(L"audio-test") && !error)
    error = RADIO_AUDIO_ERROR_RELEASE_FAILED;
  if (error)
    audio_state(RADIO_AUDIO_TEST_FAILED, (unsigned)error);
  else
    audio_state(RADIO_AUDIO_TEST_COMPLETE, RADIO_AUDIO_ERROR_NONE);
}

static DWORD audio_thread(void *unused)
{
  unsigned seen, stream_seen;
  (void)unused;
  seen = LINK_LOAD(g_link->audio_test_seq);
  stream_seen = LINK_LOAD(g_link->radio_stream_seq);
  while (!g_stop) {
    unsigned sequence = LINK_LOAD(g_link->audio_test_seq);
    unsigned stream_sequence = LINK_LOAD(g_link->radio_stream_seq);
    if (sequence != seen) {
      seen = sequence;
      audio_run_test();
    }
    if (stream_sequence != stream_seen) {
      stream_seen = stream_sequence;
      if (LINK_LOAD(g_link->radio_stream_requested))
        audio_stream_play(stream_sequence);
      else
        audio_stream_state(RADIO_STREAM_IDLE, RADIO_STREAM_ERROR_NONE);
    } else if (LINK_LOAD(g_link->radio_stream_requested) &&
               LINK_LOAD(g_link->audio_output_state) == RADIO_STREAM_IDLE) {
      audio_stream_play(stream_sequence);
    }
    Sleep(50);
  }
  LINK_STORE(g_link->audio_test_ready, 0);
  return 0;
}

void audio_test_start(void)
{
  g_mapping = CreateFileMappingW((HANDLE)(size_t)-1, 0, PAGE_READWRITE,
                                 0, sizeof(link_block), LINK_MAP);
  if (!g_mapping) {
    ihu_log(L"[audio-test] cannot open shared link: %u", GetLastError());
    return;
  }
  g_link = (link_block *)MapViewOfFile(g_mapping, FILE_MAP_ALL_ACCESS,
                                       0, 0, sizeof(link_block));
  if (!g_link) {
    ihu_log(L"[audio-test] cannot map shared link: %u", GetLastError());
    CloseHandle(g_mapping);
    g_mapping = 0;
    return;
  }
  g_stop = 0;
  LINK_STORE(g_link->audio_test_ready, 0);
  if (LINK_LOAD(g_link->audio_test_state) == RADIO_AUDIO_TEST_REQUESTED ||
      LINK_LOAD(g_link->audio_test_state) == RADIO_AUDIO_TEST_WAITING ||
      LINK_LOAD(g_link->audio_test_state) == RADIO_AUDIO_TEST_LEFT ||
      LINK_LOAD(g_link->audio_test_state) == RADIO_AUDIO_TEST_RIGHT) {
    LINK_STORE(g_link->audio_test_error, RADIO_AUDIO_ERROR_CANCELLED);
    LINK_STORE(g_link->audio_test_state, RADIO_AUDIO_TEST_FAILED);
  }
  LINK_STORE(g_link->audio_test_cancel, 0);
  LINK_STORE(g_link->audio_output_state, RADIO_STREAM_IDLE);
  LINK_STORE(g_link->audio_output_error, RADIO_STREAM_ERROR_NONE);
  g_thread = CreateThread(0, 0, audio_thread, 0, 0, 0);
  if (!g_thread) {
    ihu_log(L"[audio-test] cannot create worker thread: %u", GetLastError());
    UnmapViewOfFile(g_link);
    CloseHandle(g_mapping);
    g_link = 0;
    g_mapping = 0;
    return;
  }
  LINK_STORE(g_link->audio_test_ready, 1);
  ihu_log(L"[audio-test] manual audio test worker ready");
}

void audio_test_stop(void)
{
  DWORD wait;
  if (!g_thread)
    return;
  g_stop = 1;
  if (g_link) {
    LINK_STORE(g_link->audio_test_cancel, 1);
    LINK_STORE(g_link->radio_stream_requested, 0);
    LINK_STORE(g_link->radio_stream_seq,
               LINK_LOAD(g_link->radio_stream_seq) + 1);
    LINK_STORE(g_link->audio_test_ready, 0);
  }
  wait = WaitForSingleObject(g_thread, 10000);
  if (wait != 0) {
    ihu_log(L"[audio-test] worker did not stop cleanly: %u", wait);
    return;
  }
  CloseHandle(g_thread);
  g_thread = 0;
  if (g_link) {
    UnmapViewOfFile(g_link);
    g_link = 0;
  }
  if (g_mapping) {
    CloseHandle(g_mapping);
    g_mapping = 0;
  }
}
