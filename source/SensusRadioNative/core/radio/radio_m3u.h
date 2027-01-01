#ifndef RADIO_M3U_H
#define RADIO_M3U_H

#define RADIO_MAX_STATIONS 100
#define RADIO_NAME_MAX 160
#define RADIO_LOGO_MAX 512
#define RADIO_URL_MAX 2048

typedef struct {
    char name[RADIO_NAME_MAX];
    char logo[RADIO_LOGO_MAX];
    char url[RADIO_URL_MAX];
} radio_station;

typedef struct {
    radio_station stations[RADIO_MAX_STATIONS];
    int count;
} radio_playlist;

int radio_m3u_parse(const char *text, radio_playlist *out);

#endif