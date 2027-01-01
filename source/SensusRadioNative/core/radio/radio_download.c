#include "radio_download.h"
#include "radio_m3u.h"
#include "app.h"
#include "net/net.h"
#include "platform/platform.h"

#include <string.h>

#define RADIO_PLAYLIST_MAX (1024u * 1024u)

static int receive(void *ctx, const u8 *p, u32 n)
{
    st_buf *b = (st_buf *)ctx;
    sb_add(b, p, n);
    return b->failed;
}

int radio_refresh_playlist(char *error, unsigned error_cap)
{
    char config[400];
    char cache[400];
    char backup[400];
    char *url;
    u32 url_size = 0;
    st_buf body;
    st_sink sink;
    radio_playlist *playlist;
    int count;
    int rc;

    st_fmt(config, sizeof config, "%s\\playlist-url.txt", g_data);
    st_fmt(cache, sizeof cache, "%s\\stations.m3u", g_data);
    st_fmt(backup, sizeof backup, "%s\\stations.m3u.bak", g_data);

    url = pl_read_all(config, &url_size, 4096);

    if (!url) {
        st_copy(error, error_cap, "Playlist URL not configured.");
        return -1;
    }

    while (url_size &&
           (url[url_size - 1] == '\r' ||
            url[url_size - 1] == '\n' ||
            url[url_size - 1] == ' ')) {
        url[--url_size] = 0;
    }

    if (!http_url_ok(url)) {
        st_copy(error, error_cap, "Playlist URL must use HTTPS.");
        pl_free(url);
        return -2;
    }

    sb_init(&body);
    memset(&sink, 0, sizeof sink);

    sink.data = receive;
    sink.ctx = &body;
    sink.max = RADIO_PLAYLIST_MAX;

    rc = http_get(url, &sink, error, error_cap);
    pl_free(url);

    if (rc || body.failed || !body.len) {
        if (!rc)
            st_copy(error, error_cap, "Playlist download incomplete.");

        sb_free(&body);
        return -3;
    }

    sb_add(&body, "", 1);
    body.len--;

    playlist = pl_alloc(sizeof(*playlist));

    if (!playlist) {
        sb_free(&body);
        st_copy(error, error_cap, "Out of memory.");
        return -4;
    }

    count = radio_m3u_parse(body.p, playlist);
    pl_free(playlist);

    if (count <= 0) {
        sb_free(&body);
        st_copy(error, error_cap, "No valid stations found.");
        return -5;
    }

    /* Preserve the last working playlist. */
    pl_delete(backup);

    if (pl_exists(cache) && pl_copy(cache, backup)) {
        sb_free(&body);
        st_copy(error, error_cap, "Cannot back up playlist.");
        return -6;
    }

    rc = pl_write_all(cache, body.p, body.len);
    sb_free(&body);

    if (rc) {
        if (pl_exists(backup))
            pl_copy(backup, cache);

        st_copy(error, error_cap, "Cannot save playlist.");
        return -7;
    }

    return count;
}