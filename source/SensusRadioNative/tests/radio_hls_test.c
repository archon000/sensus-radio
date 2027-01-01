#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "radio/radio_hls.h"

static int failed;

static void check(int ok, const char *name)
{
  if (!ok) {
    fprintf(stderr, "FAIL: %s\n", name);
    failed++;
  }
}

int main(void)
{
  static const char master_audio[] =
      "#EXTM3U\n"
      "#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"audio\",NAME=\"Stereo\","
      "DEFAULT=YES,URI=\"audio/live.m3u8\"\n"
      "#EXT-X-STREAM-INF:BANDWIDTH=700000,CODECS=\"avc1.4d401f,mp4a.40.2\"\n"
      "video/high.m3u8\n";
  static const char master_video[] =
      "#EXTM3U\n"
      "#EXT-X-STREAM-INF:BANDWIDTH=700000\n"
      "video/high.m3u8\n"
      "#EXT-X-STREAM-INF:BANDWIDTH=180000\n"
      "video/low.m3u8\n";
  static const char media[] =
      "#EXTM3U\n"
      "#EXT-X-VERSION:3\n"
      "#EXT-X-TARGETDURATION:5\n"
      "#EXT-X-MEDIA-SEQUENCE:40\n"
      "#EXTINF:4.0,\n"
      "seg40.ts\n"
      "#EXT-X-DISCONTINUITY\n"
      "#EXTINF:4.0,\n"
      "seg41.ts\n"
      "#EXT-X-ENDLIST\n";
  static const char encrypted[] =
      "#EXTM3U\n"
      "#EXT-X-KEY:METHOD=AES-128,URI=\"key.bin\"\n"
      "#EXTINF:4.0,\n"
      "seg.ts\n";
  static const char fragmented[] =
      "#EXTM3U\n"
      "#EXT-X-MAP:URI=\"init.mp4\"\n"
      "#EXTINF:4.0,\n"
      "seg.m4s\n";
  static const char malformed[] =
      "#EXTM3U\n"
      "#EXT-X-MEDIA-SEQUENCE:not-a-number\n"
      "#EXTINF:4.0,\n"
      "seg.ts\n";
  char rolling[8192];
  char error[128];
  radio_hls_playlist *out = calloc(1, sizeof(*out));
  int result;
  unsigned i;
  unsigned used;

  if (!out)
    return 2;

  result = radio_hls_parse(master_audio, out, error, sizeof(error));
  check(result == RADIO_HLS_MASTER, "master playlist with audio rendition");
  check(strcmp(out->next_uri, "audio/live.m3u8") == 0,
        "prefer separate audio rendition");

  result = radio_hls_parse(master_video, out, error, sizeof(error));
  check(result == RADIO_HLS_MASTER, "master playlist with variants");
  check(strcmp(out->next_uri, "video/low.m3u8") == 0,
        "choose lowest-bandwidth variant");

  result = radio_hls_parse(media, out, error, sizeof(error));
  check(result == RADIO_HLS_MEDIA && out->count == 2,
        "parse media segments");
  check(out->segments[0].sequence == 40 &&
        strcmp(out->segments[0].uri, "seg40.ts") == 0 &&
        !out->segments[0].discontinuity,
        "first segment sequence and URI");
  check(out->segments[1].sequence == 41 &&
        out->segments[1].discontinuity && out->endlist,
        "discontinuity and end list");

  result = radio_hls_parse(encrypted, out, error, sizeof(error));
  check(result == RADIO_HLS_MEDIA && out->encrypted,
        "detect encrypted stream");
  result = radio_hls_parse(fragmented, out, error, sizeof(error));
  check(result == RADIO_HLS_MEDIA && out->unsupported,
        "detect fragmented MP4 stream");

  used = (unsigned)snprintf(rolling, sizeof(rolling),
                            "#EXTM3U\n#EXT-X-MEDIA-SEQUENCE:100\n");
  for (i = 0; i < RADIO_HLS_MAX_SEGMENTS + 1; i++) {
    int n = snprintf(rolling + used, sizeof(rolling) - used,
                     "#EXTINF:1,\n%u.ts\n", i);
    if (n < 0 || (unsigned)n >= sizeof(rolling) - used) {
      free(out);
      return 2;
    }
    used += (unsigned)n;
  }
  result = radio_hls_parse(rolling, out, error, sizeof(error));
  check(result == RADIO_HLS_MEDIA &&
        out->count == RADIO_HLS_MAX_SEGMENTS &&
        out->segments[0].sequence == 101 &&
        out->segments[RADIO_HLS_MAX_SEGMENTS - 1].sequence == 164,
        "retain bounded live window");

  result = radio_hls_parse(malformed, out, error, sizeof(error));
  check(result == RADIO_HLS_INVALID && error[0] != 0,
        "reject malformed media sequence explicitly");

  free(out);
  if (failed)
    return 1;
  puts("HLS parser tests passed");
  return 0;
}
