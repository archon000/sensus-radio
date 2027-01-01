#pragma once

#define RADIO_HLS_MAX_SEGMENTS 64
#define RADIO_HLS_URI_MAX 2048

typedef struct {
  char uri[RADIO_HLS_URI_MAX];
  unsigned sequence;
  int discontinuity;
} radio_hls_segment;

typedef struct {
  char next_uri[RADIO_HLS_URI_MAX];
  radio_hls_segment segments[RADIO_HLS_MAX_SEGMENTS];
  unsigned count;
  int endlist;
  int encrypted;
  int unsupported;
} radio_hls_playlist;

enum {
  RADIO_HLS_INVALID = 0,
  RADIO_HLS_MEDIA = 1,
  RADIO_HLS_MASTER = 2
};

int radio_hls_parse(const char *text, radio_hls_playlist *out,
                    char *error, unsigned error_cap);
