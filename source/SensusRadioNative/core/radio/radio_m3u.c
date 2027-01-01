#include "radio_m3u.h"
#include <string.h>


static int radio_space(unsigned char c)
{
    return c == ' ' || c == '\t' ||
           c == '\r' || c == '\n' ||
           c == '\v' || c == '\f';
}
static void copy_text(char *dst, int cap, const char *src, int n)
{
    if (n < 0) n = 0;
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
}

static void attribute(const char *line, const char *end,
                      const char *key, char *dst, int cap)
{
    int klen = (int)strlen(key);
    const char *p = line;

    dst[0] = 0;

    while (p + klen + 2 < end) {
        if ((p == line || radio_space((unsigned char)p[-1])) &&
            memcmp(p, key, klen) == 0 &&
            p[klen] == '=' && p[klen + 1] == '"') {

            const char *start = p + klen + 2;
            const char *finish = start;

            while (finish < end && *finish != '"') finish++;

            copy_text(dst, cap, start, (int)(finish - start));
            return;
        }
        p++;
    }
}

int radio_m3u_parse(const char *text, radio_playlist *out)
{
    const char *p = text;
    radio_station pending;
    int have_pending = 0;

    memset(out, 0, sizeof(*out));
    memset(&pending, 0, sizeof(pending));

    while (*p) {
        const char *start = p;
        const char *end;
        const char *comma;

        while (*p && *p != '\n') p++;
        end = p;
        if (*p == '\n') p++;

        if (end > start && end[-1] == '\r') end--;

        while (start < end && radio_space((unsigned char)*start))
            start++;

        while (end > start && radio_space((unsigned char)end[-1]))
            end--;

        if (end == start) continue;

        if (end - start >= 8 &&
            memcmp(start, "#EXTINF:", 8) == 0) {

            memset(&pending, 0, sizeof(pending));

            attribute(start, end, "tvg-logo",
                      pending.logo, RADIO_LOGO_MAX);

            comma = end;
            while (comma > start && comma[-1] != ',')
                comma--;

            if (comma > start)
                copy_text(pending.name, RADIO_NAME_MAX,
                          comma, (int)(end - comma));

            have_pending = 1;
        }
        else if (*start != '#' && have_pending) {
            int n = (int)(end - start);

            if (n >= 7 &&
                (memcmp(start, "http://", 7) == 0 ||
                 (n >= 8 && memcmp(start, "https://", 8) == 0))) {

                copy_text(pending.url, RADIO_URL_MAX, start, n);

                if (out->count < RADIO_MAX_STATIONS)
                    out->stations[out->count++] = pending;
            }

            have_pending = 0;
        }
    }

    return out->count;
}