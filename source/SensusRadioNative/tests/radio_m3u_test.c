#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "radio/radio_m3u.h"

int main(int argc, char **argv)
{
    FILE *f;
    long size;
    char *text;
    radio_playlist *playlist;
    int i, count;

    if (argc != 2) {
        fprintf(stderr, "Usage: radio_m3u_test playlist.m3u\n");
        return 1;
    }

    f = fopen(argv[1], "rb");
    if (!f) {
        perror("Cannot open playlist");
        return 1;
    }

    if (fseek(f, 0, SEEK_END) != 0 ||
        (size = ftell(f)) < 0 ||
        fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return 1;
    }

    text = malloc((size_t)size + 1);
    playlist = malloc(sizeof(*playlist));

    if (!text || !playlist) {
        fprintf(stderr, "Out of memory\n");
        fclose(f);
        free(text);
        free(playlist);
        return 1;
    }

    if (fread(text, 1, (size_t)size, f) != (size_t)size) {
        fprintf(stderr, "Read failed\n");
        fclose(f);
        free(text);
        free(playlist);
        return 1;
    }

    fclose(f);
    text[size] = 0;

    count = radio_m3u_parse(text, playlist);

    printf("Parsed %d stations\n", count);

    for (i = 0; i < count; i++) {
        printf("%2d. %s%s\n",
               i + 1,
               playlist->stations[i].name,
               playlist->stations[i].logo[0] ? " [artwork]" : "");
    }

    free(playlist);
    free(text);

    if (count <= 0)
        return 2;
    if (count > RADIO_MAX_STATIONS)
        return 3;
    return 0;
}