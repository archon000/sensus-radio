/* app.h - the weather service: the places and settings, the forecasts, the table of places, the address for the screen */
#pragma once
#include "util/util.h"
#include "link.h"

#define APP_ID "0x000000E7"
#define API_PORT 47132

extern char g_app[300], g_data[300];                  /* the app's folder and the one for its data, without a \ at the end */
extern link_block *g_link;

/* ---- places.c: the table made by tools/make-places.py. Positions in thousandths of a degree. --------- */
void places_init(const char *path);
int places_search(const char *text, st_buf *b, u32 most);              /* adds a JSON array; how many */
double places_near(int lat, int lon, char *name, u32 namecap, char *sub, u32 subcap);      /* the nearest place, and how many km; -1: no table */
void places_tidy(void);                               /* gives the memory back when nobody has asked for a while */

/* ---- weather.c -------------------------------------------------------------------------------------- */
#define PLACES_MAX 8
#define CAR_ID 1u                                     /* the place that is wherever the car is */
#define NOWHERE 999999                                /* a position that is not known */
typedef struct { u32 id; char name[72], sub[96]; int lat, lon; } place;

void weather_start(const char *test_server);
void weather_state_json(st_buf *b);
void weather_forecast_json(st_buf *b);
void weather_overview_json(st_buf *b);
void weather_found_json(st_buf *b);                   /* what the search on the internet found */
void weather_shown(void);                             /* the screen has just asked: somebody is looking */
/* 0: done, else why not */
const char *weather_set(const char *key, const char *value);
const char *weather_online(int on);
const char *weather_add(const char *name, const char *sub, int lat, int lon);
const char *weather_add_car(void);
const char *weather_select(u32 id);
const char *weather_remove(u32 id);
const char *weather_refresh(void);
const char *weather_overview(void);
const char *weather_find(const char *text);

int api_serve(u16 port);
