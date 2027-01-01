#include "radio_download.h"
#include "app.h"
#include "net/net.h"
#include "platform/platform.h"
#include "radio_player.h"
void radio_import_usb_config(void);
int radio_usb_drive_count(void);
const char *radio_usb_status(void);

static volatile int g_state = 0;
static volatile int g_retry_now = 0;
static volatile int g_shutdown = 0;
static volatile int g_thread_started = 0;
static volatile int g_thread_done = 1;
static volatile unsigned g_next_retry = 0;
static volatile int g_last_count = 0;
static char g_last_error[256];

enum {
    RADIO_WAITING = 0,
    RADIO_DOWNLOADING = 1,
    RADIO_SUCCESS = 2,
    RADIO_FAILED = 3
};

static void wait_for_retry(unsigned delay)
{
    unsigned elapsed = 0;

    while (elapsed < delay && !g_retry_now && !g_shutdown) {
        pl_sleep(250);
        elapsed += 250;
    }
}

static int startup_cancelled(void)
{
    return g_shutdown;
}

static void startup_refresh(void *unused)
{
    char cache[400];
    char error[256];
    int attempt = 0;
    unsigned delay;

    (void)unused;

    st_fmt(cache, sizeof cache, "%s\\stations.m3u", g_data);

    delay = pl_exists(cache) ? 60000 : 0;

    while (!g_shutdown) {
        int count;

        g_state = RADIO_WAITING;
        g_next_retry = delay ? pl_ticks() + delay : 0;

        wait_for_retry(delay);
        if (g_shutdown) break;

        g_retry_now = 0;
        g_next_retry = 0;
        /* No URL: retry USB discovery instead of downloading. */
        {
            char config[400];

            st_fmt(config, sizeof config,
                   "%s\\playlist-url.txt", g_data);

            if (!pl_exists(config)) {
                radio_import_usb_config();

                if (!pl_exists(config)) {
                    g_state = RADIO_WAITING;
                    g_last_error[0] = 0;
                    delay = 15000;
                    continue;
                }

                pl_log("Radio: playlist configuration available.");
            }
        }

        g_state = RADIO_DOWNLOADING;
        error[0] = 0;
        count = radio_refresh_playlist(error, sizeof error);
        if (g_shutdown) break;

        if (count > 0) {
            g_last_count = count;
            g_last_error[0] = 0;
            g_state = RADIO_SUCCESS;
            attempt = 0;

            pl_log("Radio: playlist refresh succeeded (%d stations).", count);
            radio_player_autoplay();

            /* Wait for a manual Retry Now request. */
            while (!g_retry_now && !g_shutdown)
                pl_sleep(250);

            if (g_shutdown) break;
            delay = 0;
            continue;
        }

        g_state = RADIO_FAILED;

        st_copy(g_last_error, sizeof g_last_error,
        error[0] ? error : "Playlist download failed.");
pl_log("Radio: playlist refresh failed: %s", g_last_error);

        if (attempt == 0)
            delay = 15000;
        else if (attempt == 1)
            delay = 30000;
        else
            delay = 60000;

        attempt++;
    }
    g_thread_done = 1;
}

void radio_startup_refresh(void)
{
    g_thread_started = 1;
    g_thread_done = 0;
    if (pl_thread(startup_refresh, 0)) {
        g_thread_done = 1;
        pl_log("Radio: playlist refresh worker could not start.");
    }
}

void radio_startup_begin_shutdown(void)
{
    g_shutdown = 1;
    g_retry_now = 1;
    http_background(startup_cancelled);
}

int radio_startup_finish_shutdown(void)
{
    unsigned waited;
    if (!g_thread_started || g_thread_done) {
        http_background(0);
        return 1;
    }
    http_background(startup_cancelled);
    for (waited = 0; waited < 15000 && !g_thread_done; waited += 50)
        pl_sleep(50);
    if (!g_thread_done) return 0;
    http_background(0);
    return 1;
}

const char *radio_retry_now(void)
{
    const char *error;

    if (g_state == RADIO_DOWNLOADING)
        return "A playlist refresh is already in progress.";

    error = radio_player_stop();
    if (error)
        return error;

    g_retry_now = 1;
    return 0;
}

static const char *audio_test_state_name(unsigned state)
{
    switch (state) {
        case RADIO_AUDIO_TEST_REQUESTED: return "requested";
        case RADIO_AUDIO_TEST_WAITING: return "waiting";
        case RADIO_AUDIO_TEST_LEFT: return "left";
        case RADIO_AUDIO_TEST_RIGHT: return "right";
        case RADIO_AUDIO_TEST_COMPLETE: return "complete";
        case RADIO_AUDIO_TEST_FAILED: return "failed";
        default: return "idle";
    }
}

static const char *audio_test_error_text(unsigned error)
{
    switch (error) {
        case RADIO_AUDIO_ERROR_VIEW_NOT_READY:
            return "The view audio-test worker is not ready.";
        case RADIO_AUDIO_ERROR_NO_AUDIO_API:
            return "The IHU audio ownership interface is unavailable.";
        case RADIO_AUDIO_ERROR_OWNERSHIP_DENIED:
            return "The car did not grant audio ownership.";
        case RADIO_AUDIO_ERROR_WAVEOUT_UNAVAILABLE:
            return "The IHU waveOut functions are unavailable.";
        case RADIO_AUDIO_ERROR_WAVEOUT_OPEN:
            return "The IHU could not open stereo audio output.";
        case RADIO_AUDIO_ERROR_WAVEOUT_SETUP:
            return "The IHU could not prepare audio buffers.";
        case RADIO_AUDIO_ERROR_PLAYBACK:
            return "Audio output failed or timed out.";
        case RADIO_AUDIO_ERROR_OWNERSHIP_LOST:
            return "Audio ownership was lost during the test.";
        case RADIO_AUDIO_ERROR_CANCELLED:
            return "The audio test was cancelled.";
        case RADIO_AUDIO_ERROR_RELEASE_FAILED:
            return "The IHU did not confirm audio ownership release.";
        default:
            return "";
    }
}

void radio_diagnostics_json(st_buf *b)
{
    char path[400];
    char number[32];
    unsigned remaining = 0;

    if (g_next_retry) {
        unsigned now = pl_ticks();
        if (g_next_retry > now)
            remaining = (g_next_retry - now) / 1000;
    }

    sb_str(b, "{\"service\":\"SensusRadio\",\"serviceVersion\":");
    sb_json(b, ST_VERSION);

    sb_str(b, ",\"usbDriveCount\":");
    st_fmt(number, sizeof number, "%d", radio_usb_drive_count());
    sb_str(b, number);

    sb_str(b, ",\"usbStatus\":");
    sb_json(b, radio_usb_status());

    st_fmt(path, sizeof path, "%s\\playlist-url.txt", g_data);
    sb_str(b, ",\"configured\":");
    sb_str(b, pl_exists(path) ? "true" : "false");

    st_fmt(path, sizeof path, "%s\\stations.m3u", g_data);
    sb_str(b, ",\"cache\":");
    sb_str(b, pl_exists(path) ? "true" : "false");

    sb_str(b, ",\"state\":");
    switch (g_state) {
        case RADIO_WAITING: sb_json(b, "waiting"); break;
        case RADIO_DOWNLOADING: sb_json(b, "downloading"); break;
        case RADIO_SUCCESS: sb_json(b, "success"); break;
        case RADIO_FAILED: sb_json(b, "failed"); break;
        default: sb_json(b, "starting");
    }

    sb_str(b, ",\"retrySeconds\":");
    st_fmt(number, sizeof number, "%u", remaining);
    sb_str(b, number);

    sb_str(b, ",\"lastCount\":");
    st_fmt(number, sizeof number, "%d", g_last_count);
    sb_str(b, number);

    sb_str(b, ",\"lastError\":");
    sb_json(b, g_last_error);

    sb_str(b, ",\"audioTestState\":");
    sb_json(b, audio_test_state_name(
        g_link ? LINK_LOAD(g_link->audio_test_state) : RADIO_AUDIO_TEST_IDLE));

    sb_str(b, ",\"audioTestError\":");
    sb_json(b, audio_test_error_text(
        g_link ? LINK_LOAD(g_link->audio_test_error) : RADIO_AUDIO_ERROR_NONE));

    sb_str(b, "}");
}