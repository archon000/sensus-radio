/* link.h - what the two programs of the app tell each other, in a block of shared memory.
 *
 * Only the view can ask the unit for its position, its units and its tile: the unit knows an app by the run its view was
 * started with. The service does everything else. Numbers that belong together are guarded by a counter that is odd
 * while they are being written. */
#pragma once

#define LINK_MAP L"SensusRadioLinkV3"
#define LINK_LOAD(p) __atomic_load_n(&(p), __ATOMIC_ACQUIRE)
#define LINK_STORE(p, v) __atomic_store_n(&(p), (v), __ATOMIC_RELEASE)
#define RADIO_PCM_RING_FRAMES 32768

enum { GPS_OFF, GPS_ASKED, GPS_MISSING };

enum {
  RADIO_AUDIO_TEST_IDLE,
  RADIO_AUDIO_TEST_REQUESTED,
  RADIO_AUDIO_TEST_WAITING,
  RADIO_AUDIO_TEST_LEFT,
  RADIO_AUDIO_TEST_RIGHT,
  RADIO_AUDIO_TEST_COMPLETE,
  RADIO_AUDIO_TEST_FAILED
};

enum {
  RADIO_AUDIO_ERROR_NONE,
  RADIO_AUDIO_ERROR_VIEW_NOT_READY,
  RADIO_AUDIO_ERROR_NO_AUDIO_API,
  RADIO_AUDIO_ERROR_OWNERSHIP_DENIED,
  RADIO_AUDIO_ERROR_WAVEOUT_UNAVAILABLE,
  RADIO_AUDIO_ERROR_WAVEOUT_OPEN,
  RADIO_AUDIO_ERROR_WAVEOUT_SETUP,
  RADIO_AUDIO_ERROR_PLAYBACK,
  RADIO_AUDIO_ERROR_OWNERSHIP_LOST,
  RADIO_AUDIO_ERROR_CANCELLED,
  RADIO_AUDIO_ERROR_RELEASE_FAILED
};

enum {
  RADIO_STREAM_IDLE,
  RADIO_STREAM_REQUESTED,
  RADIO_STREAM_BUFFERING,
  RADIO_STREAM_PLAYING,
  RADIO_STREAM_FAILED
};

enum {
  RADIO_STREAM_ERROR_NONE,
  RADIO_STREAM_ERROR_SOURCE,
  RADIO_STREAM_ERROR_NO_AUDIO_API,
  RADIO_STREAM_ERROR_OWNERSHIP_DENIED,
  RADIO_STREAM_ERROR_WAVEOUT_UNAVAILABLE,
  RADIO_STREAM_ERROR_WAVEOUT_OPEN,
  RADIO_STREAM_ERROR_WAVEOUT_SETUP,
  RADIO_STREAM_ERROR_PLAYBACK,
  RADIO_STREAM_ERROR_OWNERSHIP_LOST,
  RADIO_STREAM_ERROR_RATE_UNSUPPORTED
};

typedef struct {
  unsigned gps_want;                        /* service: 1 while the position is wanted */
  unsigned gps_state;                       /* view: GPS_... */
  unsigned gps_seq;                         /* view: grows with each position */
  int gps_lat, gps_lon;                     /* view: thousandths of an arcsecond, as the unit gives them */
  unsigned units_known;                     /* view: 1 once the three below are read */
  int temp, clock, speed;                   /* view: 0 C, 24 h, km/h; 1 F, 12 h, mph; else not known */
  unsigned tile_seq;                        /* service: grows with each new text */
  char tile_text[64];                       /* service: "Gothenburg 12°", UTF-8; "" for only the app's name */
  char tile_icon[40];                       /* service: tile-<this>.png */
  unsigned audio_test_ready;                /* view: 1 while its manual audio-test worker is running */
  unsigned audio_test_seq;                  /* service: incremented for each accepted manual test */
  unsigned audio_test_state;                /* view: RADIO_AUDIO_TEST_... */
  unsigned audio_test_error;                /* view: RADIO_AUDIO_ERROR_... */
  unsigned audio_test_cancel;               /* service: 1 while cancellation is requested */
  unsigned radio_stream_seq;                /* service: changes for each start, station change, or stop */
  unsigned radio_stream_requested;          /* service: 1 while the stream should play */
  unsigned radio_stream_state;              /* service: RADIO_STREAM_... */
  unsigned radio_stream_error;              /* service: RADIO_STREAM_ERROR_... */
  unsigned audio_output_state;              /* view: RADIO_STREAM_... */
  unsigned audio_output_error;              /* view: RADIO_STREAM_ERROR_... */
  unsigned pcm_read_frame;                  /* view: next frame to consume */
  unsigned pcm_write_frame;                 /* service: next frame to produce */
  unsigned pcm_rate;                        /* service: sample rate of pcm_ring */
  short pcm_ring[RADIO_PCM_RING_FRAMES * 2];/* interleaved stereo PCM, shared between processes */
} link_block;
