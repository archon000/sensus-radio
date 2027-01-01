#ifndef RADIO_DOWNLOAD_H
#define RADIO_DOWNLOAD_H

/* Download and cache the configured M3U playlist.
   Returns the number of stations on success, negative on failure. */
int radio_refresh_playlist(char *error, unsigned error_cap);

#endif