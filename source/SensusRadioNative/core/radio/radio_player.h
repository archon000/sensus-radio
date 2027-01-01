#pragma once
#include "util/util.h"

void radio_player_start(void);
void radio_player_autoplay(void);
const char *radio_player_play(unsigned index);
const char *radio_player_stop(void);
unsigned radio_player_selected(void);
void radio_player_json(st_buf *b);
