#include "radio_hls.h"
#include <limits.h>
#include <string.h>

static int starts(const char *text, const char *prefix)
{
  while (*prefix && *text == *prefix) {
    text++;
    prefix++;
  }
  return !*prefix;
}

static int line_is(const char *line, const char *end, const char *tag)
{
  unsigned n = (unsigned)strlen(tag);
  return (unsigned)(end - line) == n && memcmp(line, tag, n) == 0;
}

static const char *trim(const char *start, const char **end)
{
  while (start < *end && (*start == ' ' || *start == '\t' ||
                          *start == '\r' || *start == '\n'))
    start++;
  while (*end > start && ((*end)[-1] == ' ' || (*end)[-1] == '\t' ||
                          (*end)[-1] == '\r' || (*end)[-1] == '\n'))
    (*end)--;
  return start;
}

static int copy(char *out, unsigned cap, const char *start, unsigned n)
{
  if (!cap || n >= cap)
    return 0;
  memcpy(out, start, n);
  out[n] = 0;
  return 1;
}

static int attribute(const char *line, const char *line_end, const char *key,
                     char *out, unsigned cap)
{
  unsigned key_len = (unsigned)strlen(key);
  const char *p = line;
  while (p < line_end && *p != ':')
    p++;
  if (p == line_end)
    return 0;
  p++;

  while (p < line_end) {
    const char *start;
    const char *token_end;
    while (p < line_end && (*p == ' ' || *p == '\t' || *p == ','))
      p++;
    start = p;
    while (p < line_end && *p != '=' && *p != ',')
      p++;
    if (p == line_end || *p != '=')
      break;
    token_end = p++;
    while (token_end > start &&
           (token_end[-1] == ' ' || token_end[-1] == '\t'))
      token_end--;

    if ((unsigned)(token_end - start) == key_len &&
        memcmp(start, key, key_len) == 0) {
      char quote = 0;
      unsigned n;
      if (p < line_end && (*p == '"' || *p == '\''))
        quote = *p++;
      start = p;
      if (quote) {
        while (p < line_end && *p != quote)
          p++;
      } else {
        while (p < line_end && *p != ',')
          p++;
      }
      n = (unsigned)(p - start);
      return copy(out, cap, start, n) ? 1 : -1;
    }

    if (p < line_end && (*p == '"' || *p == '\'')) {
      char quote = *p++;
      while (p < line_end && *p != quote)
        p++;
      if (p < line_end)
        p++;
    } else {
      while (p < line_end && *p != ',')
        p++;
    }
    if (p < line_end && *p == ',')
      p++;
  }
  return 0;
}

static int equals(const char *a, const char *b)
{
  while (*a && *a == *b) {
    a++;
    b++;
  }
  return *a == *b;
}

static int number(const char *text, unsigned *out)
{
  unsigned n = 0;
  if (!*text)
    return 0;
  for (; *text; text++) {
    unsigned digit;
    if (*text < '0' || *text > '9')
      return 0;
    digit = (unsigned)(*text - '0');
    if (n > (UINT_MAX - digit) / 10)
      return 0;
    n = n * 10 + digit;
  }
  *out = n;
  return 1;
}

static int number_span(const char *text, const char *end, unsigned *out)
{
  unsigned n = 0;
  if (text == end)
    return 0;
  for (; text < end; text++) {
    unsigned digit;
    if (*text < '0' || *text > '9')
      return 0;
    digit = (unsigned)(*text - '0');
    if (n > (UINT_MAX - digit) / 10)
      return 0;
    n = n * 10 + digit;
  }
  *out = n;
  return 1;
}

static int fail(char *error, unsigned cap, const char *text)
{
  if (error && cap) {
    unsigned n = (unsigned)strlen(text);
    if (n >= cap)
      n = cap - 1;
    memcpy(error, text, n);
    error[n] = 0;
  }
  return RADIO_HLS_INVALID;
}

int radio_hls_parse(const char *text, radio_hls_playlist *out,
                    char *error, unsigned error_cap)
{
  const char *p = text;
  char audio_uri[RADIO_HLS_URI_MAX] = "";
  char selected_variant[RADIO_HLS_URI_MAX] = "";
  unsigned best_bandwidth = UINT_MAX;
  unsigned media_sequence = 0;
  unsigned pending_bandwidth = UINT_MAX;
  int expect_variant = 0;
  int pending_segment = 0;
  int pending_discontinuity = 0;
  int saw_media_tag = 0;
  int saw_master_tag = 0;

  if (!text || !out)
    return fail(error, error_cap, "Missing playlist data.");

  memset(out, 0, sizeof(*out));
  if (error && error_cap)
    error[0] = 0;

  while (*p) {
    const char *line = p;
    const char *end;
    while (*p && *p != '\n')
      p++;
    end = p;
    if (*p == '\n')
      p++;
    line = trim(line, &end);
    if (line == end)
      continue;

    if (starts(line, "#EXT-X-STREAM-INF:")) {
      char value[32];
      int got;
      saw_master_tag = 1;
      expect_variant = 1;
      pending_bandwidth = UINT_MAX;
      got = attribute(line, end, "BANDWIDTH", value, sizeof(value));
      if (got < 0)
        return fail(error, error_cap, "HLS variant bandwidth is too long.");
      if (got && !number(value, &pending_bandwidth))
        return fail(error, error_cap, "Invalid HLS variant bandwidth.");
      continue;
    }

    if (starts(line, "#EXT-X-MEDIA:")) {
      char type[24];
      char uri[RADIO_HLS_URI_MAX];
      int got_type = attribute(line, end, "TYPE", type, sizeof(type));
      int got_uri = attribute(line, end, "URI", uri, sizeof(uri));
      if (got_type < 0 || got_uri < 0)
        return fail(error, error_cap, "HLS audio rendition URL is too long.");
      if (got_type && equals(type, "AUDIO") && got_uri && !audio_uri[0]) {
        memcpy(audio_uri, uri, strlen(uri) + 1);
      }
      saw_master_tag = 1;
      continue;
    }

    if (*line == '#') {
      if (starts(line, "#EXTINF:"))
        pending_segment = 1;
      else if (starts(line, "#EXT-X-MEDIA-SEQUENCE:")) {
        if (!number_span(line + 22, end, &media_sequence))
          return fail(error, error_cap, "Invalid HLS media sequence.");
        saw_media_tag = 1;
      } else if (line_is(line, end, "#EXT-X-ENDLIST")) {
        out->endlist = 1;
        saw_media_tag = 1;
      } else if (line_is(line, end, "#EXT-X-DISCONTINUITY")) {
        pending_discontinuity = 1;
        saw_media_tag = 1;
      } else if (starts(line, "#EXT-X-KEY:")) {
        char method[32];
        int got = attribute(line, end, "METHOD", method, sizeof(method));
        if (got < 0)
          return fail(error, error_cap, "HLS encryption method is too long.");
        if (!got)
          return fail(error, error_cap, "Malformed HLS encryption tag.");
        out->encrypted = !equals(method, "NONE");
        saw_media_tag = 1;
      } else if (starts(line, "#EXT-X-MAP:") ||
                 starts(line, "#EXT-X-BYTERANGE:")) {
        out->unsupported = 1;
        saw_media_tag = 1;
      } else if (starts(line, "#EXT-X-TARGETDURATION:") ||
                 starts(line, "#EXT-X-VERSION:") ||
                 starts(line, "#EXT-X-PLAYLIST-TYPE:") ||
                 starts(line, "#EXT-X-DISCONTINUITY-SEQUENCE:") ||
                 starts(line, "#EXT-X-PROGRAM-DATE-TIME:")) {
        saw_media_tag = 1;
      }
      continue;
    }

    if (expect_variant) {
      unsigned bandwidth = pending_bandwidth;
      expect_variant = 0;
      if (!audio_uri[0] &&
          (!selected_variant[0] || bandwidth < best_bandwidth)) {
        if (!copy(selected_variant, sizeof(selected_variant), line,
                  (unsigned)(end - line)))
          return fail(error, error_cap, "HLS variant URL is too long.");
        best_bandwidth = bandwidth;
      }
      saw_master_tag = 1;
      continue;
    }

    if (pending_segment) {
      radio_hls_segment segment;
      unsigned n = (unsigned)(end - line);
      if (n >= sizeof(segment.uri))
        return fail(error, error_cap, "HLS segment URL is too long.");
      memcpy(segment.uri, line, n);
      segment.uri[n] = 0;
      segment.sequence = media_sequence++;
      segment.discontinuity = pending_discontinuity;
      pending_discontinuity = 0;
      if (out->count == RADIO_HLS_MAX_SEGMENTS) {
        memmove(&out->segments[0], &out->segments[1],
                sizeof(out->segments[0]) * (RADIO_HLS_MAX_SEGMENTS - 1));
        out->count--;
      }
      out->segments[out->count++] = segment;
      pending_segment = 0;
      saw_media_tag = 1;
    }
  }

  if (saw_master_tag) {
    const char *uri = audio_uri[0] ? audio_uri : selected_variant;
    if (!uri[0])
      return fail(error, error_cap, "HLS master playlist has no usable variant.");
    memcpy(out->next_uri, uri, strlen(uri) + 1);
    return RADIO_HLS_MASTER;
  }

  if (!saw_media_tag || !out->count)
    return fail(error, error_cap, "HLS media playlist contains no segments.");
  return RADIO_HLS_MEDIA;
}
