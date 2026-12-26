/* Gauntlet Launcher: the selected game's own music, in random order. */
#pragma once
#include "app.h"

void music_select(Game *g, int start);   /* the game picked in the launcher; start: a random song begins. The same game again changes nothing */
void music_poll(void);                   /* once per frame: the next song, and quiet while the game runs */
int music_next_ms(void);                 /* when music_poll has something to do or the time shown changes; -1: nothing to wait for */
int music_count(void);                   /* songs found; 0: no player to show */
const Song *music_song(void);
void music_time(int *at, int *len);      /* seconds */
int music_on(void);                      /* playing */
int music_waiting(void);                 /* quiet because the game runs */
void music_play(int on);
void music_step(int by);                 /* 1 the next song, -1 the one before */
void music_volume(int percent, int mute);
void music_game_starts(void);            /* fade out now */
void music_quit(void);                   /* fade out and wait for it, before the program ends */
