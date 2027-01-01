#include "app.h"
#include "net/net.h"
#include "platform/platform.h"

#include <string.h>

typedef struct {
    char names[8][40];
    int count;
} radio_usb_drives;

enum {
    RADIO_USB_NOT_SCANNED,
    RADIO_USB_CONFIG_PRESENT,
    RADIO_USB_SCAN_FAILED,
    RADIO_USB_NO_DRIVES,
    RADIO_USB_CONFIG_NOT_FOUND,
    RADIO_USB_INVALID_URL,
    RADIO_USB_SAVE_FAILED,
    RADIO_USB_IMPORTED
};

static int g_last_drive_count;
static int g_last_status = RADIO_USB_NOT_SCANNED;

static void radio_usb_set_result(int drive_count, int status)
{
    __atomic_store_n(&g_last_drive_count, drive_count, __ATOMIC_RELEASE);
    __atomic_store_n(&g_last_status, status, __ATOMIC_RELEASE);
}

int radio_usb_drive_count(void)
{
    return __atomic_load_n(&g_last_drive_count, __ATOMIC_ACQUIRE);
}

const char *radio_usb_status(void)
{
    switch (__atomic_load_n(&g_last_status, __ATOMIC_ACQUIRE)) {
        case RADIO_USB_CONFIG_PRESENT: return "config-present";
        case RADIO_USB_SCAN_FAILED: return "scan-failed";
        case RADIO_USB_NO_DRIVES: return "no-drives";
        case RADIO_USB_CONFIG_NOT_FOUND: return "config-not-found";
        case RADIO_USB_INVALID_URL: return "invalid-url";
        case RADIO_USB_SAVE_FAILED: return "save-failed";
        case RADIO_USB_IMPORTED: return "imported";
        default: return "not-scanned";
    }
}

static int valid_url(const char *url)
{
    return http_url_ok(url);
}

static void radio_usb_found(void *ctx, const char *name, int isdir)
{
    radio_usb_drives *drives = (radio_usb_drives *)ctx;

    if (!isdir || drives->count >= 8)
        return;

    if (name[0] != 'U' || name[1] != 'H')
        return;

    if (name[2] < '0' || name[2] > '9')
        return;

    st_copy(drives->names[drives->count],
            sizeof drives->names[0], name);

    drives->count++;
}

void radio_import_usb_config(void)
{
    radio_usb_drives drives;
    char target[400];
    char source[400];
    char *text;
    u32 size;
    int i, scan_result, invalid = 0;

    memset(&drives, 0, sizeof drives);

    st_fmt(target, sizeof target,
           "%s\\playlist-url.txt", g_data);

    /* Match the IHU's mounted USB root pattern directly. */
    scan_result = pl_list_usb(radio_usb_found, &drives);
    radio_usb_set_result(drives.count, RADIO_USB_NOT_SCANNED);

    pl_log("Radio USB: discovered %d USB drive(s).",
           drives.count);

    if (scan_result < 0) {
        radio_usb_set_result(0, RADIO_USB_SCAN_FAILED);
        pl_log("Radio USB: could not enumerate the mounted-drive root.");
        return;
    }
    if (!drives.count) {
        radio_usb_set_result(0, RADIO_USB_NO_DRIVES);
        return;
    }

    /* Never overwrite existing configuration, but still report mounted drives. */
    if (pl_exists(target)) {
        radio_usb_set_result(drives.count, RADIO_USB_CONFIG_PRESENT);
        return;
    }

    for (i = 0; i < drives.count; i++) {
        st_fmt(source, sizeof source,
               "\\%s\\SensusRadio\\playlist-url.txt",
               drives.names[i]);

        pl_log("Radio USB: checking %s", source);

        size = 0;
        text = pl_read_all(source, &size, 4096);

        if (!text) {
            pl_log("Radio USB: file unavailable.");
            continue;
        }

        text[size] = 0;

        while (size &&
               (text[size - 1] == '\r' ||
                text[size - 1] == '\n' ||
                text[size - 1] == ' ')) {
            text[--size] = 0;
        }

        if (size > 0 && valid_url(text)) {
            if (pl_write_all(target, text, size) == 0) {
                radio_usb_set_result(drives.count, RADIO_USB_IMPORTED);
                pl_log("Radio USB: playlist URL imported.");
            } else {
                radio_usb_set_result(drives.count, RADIO_USB_SAVE_FAILED);
                pl_log("Radio USB: cannot save playlist URL.");
            }

            pl_free(text);
            return;
        }

        invalid = 1;
        pl_log("Radio USB: invalid playlist URL.");
        pl_free(text);
    }

    radio_usb_set_result(drives.count,
                         invalid ? RADIO_USB_INVALID_URL :
                                   RADIO_USB_CONFIG_NOT_FOUND);
}