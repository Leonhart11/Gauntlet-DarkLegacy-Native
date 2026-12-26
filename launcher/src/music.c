/* Gauntlet Launcher: plays the selected game's music from the player's own game files.
 * What the songs are and how to read them comes from the game (Game.songs, song_seconds, song_load); here is the order, the
 * volume and the sound output. A thread feeds the output (plat_audio_*) and lives only while something is heard: a player
 * that is paused, or quiet because the game runs, costs nothing. The window and the thread share the block marked "shared", under a small lock. */
#include "music.h"
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define RATE 48000
#define FRAMES 960                       /* 20 ms at a time */
#define MAXSONGS 96

/* ---- shared ---- */
static atomic_flag lk = ATOMIC_FLAG_INIT;
static Song q_song; static const Game *q_game; static char q_install[PATHMAX];
static int alive;                                   /* the thread runs */
static atomic_int want, gen, ended, broken;         /* play; the song's number; the song that is over; the sound output failed */
static atomic_int now_ms, len_ms, fade_ms = 250;
static _Atomic float level = .25f;                  /* the volume, as a factor */
static void lock(void) { while (atomic_flag_test_and_set(&lk)) plat_sleep(0); }
static void unlock(void) { atomic_flag_clear(&lk); }

/* ---- the thread ---- */
static struct { int gen, part; double at, before; float len; Song s; const Game *g; char install[PATHMAX]; Pcm p; } t;   /* kept while paused */

static void take_song(int g) {
    lock(); t.s = q_song; t.g = q_game; snprintf(t.install, sizeof t.install, "%s", q_install); unlock();
    free(t.p.pcm); t.p.pcm = NULL; t.gen = g; t.part = 0; t.at = t.before = 0;
    t.len = t.g->song_seconds(t.install, &t.s);
    atomic_store(&now_ms, 0); atomic_store(&len_ms, (int)(t.len * 1000));
}
static float sample(const Pcm *p, long i, int c) { return i < 0 || i >= p->frames ? 0 : p->channels > 1 ? p->pcm[i * 2 + c] : p->pcm[i] * .7071f; }   /* mono: in the middle, no louder than stereo */
/* 20 ms of the song, resampled with a cubic curve; silence after its end */
static void render(float *out) {
    for (int n = 0; n < FRAMES; n++) {
        out[n * 2] = out[n * 2 + 1] = 0;
        while (t.part < t.s.parts && (!t.p.pcm || t.at >= t.p.frames)) {
            if (t.p.pcm) { t.at -= t.p.frames; t.before += (double)t.p.frames / t.p.rate; free(t.p.pcm); t.p.pcm = NULL; if (++t.part >= t.s.parts) break; }
            memset(&t.p, 0, sizeof t.p);
            if (!t.g->song_load(t.install, &t.s, t.part, &t.p)) { t.p.pcm = NULL; t.part++; }
        }
        if (t.part >= t.s.parts) { atomic_store(&ended, t.gen); return; }
        long i = (long)t.at; float f = (float)(t.at - i);
        for (int c = 0; c < 2; c++) {
            float a = sample(&t.p, i - 1, c), b = sample(&t.p, i, c), d = sample(&t.p, i + 1, c), e = sample(&t.p, i + 2, c);
            out[n * 2 + c] = b + .5f * f * (d - a + f * (2 * a - 5 * b + 4 * d - e + f * (3 * (b - d) + e - a)));
        }
        t.at += (double)t.p.rate / RATE;
    }
}
static void feed(void) {
    static float mix[FRAMES * 2]; static short out[FRAMES * 2]; int bad = 0;
    for (;;) {
        float fade = 0, vol = atomic_load(&level); int go_on = atomic_load(&want), open = go_on && plat_audio_open(RATE);
        if (go_on && !open) bad = 99;
        while (open) {
            int g = atomic_load(&gen), go = atomic_load(&want) && (g == t.gen || fade <= 0);
            if (!go && fade <= 0) break;
            if (go && g != t.gen) take_song(g);
            render(mix);
            double sec = t.before + (t.p.pcm ? t.at / t.p.rate : 0), left = t.len - sec; float tail = left > 3 ? 1 : left < 0 ? 0 : (float)left / 3;   /* songs loop in the game: here the last seconds fade */
            float to = atomic_load(&level), step = 1000.f / RATE / atomic_load(&fade_ms);
            for (int i = 0; i < FRAMES; i++) {
                fade += go ? step : -step; fade = fade < 0 ? 0 : fade > 1 ? 1 : fade;
                vol += (to - vol) * .002f;
                for (int c = 0; c < 2; c++) { float v = mix[i * 2 + c] * t.s.gain * vol * fade * tail; out[i * 2 + c] = (short)(v > 32767 ? 32767 : v < -32768 ? -32768 : lrintf(v)); }
            }
            if (g == t.gen) atomic_store(&now_ms, (int)(sec * 1000));
            if (!plat_audio_write(out, FRAMES)) { bad++; break; }
            bad = 0;
        }
        if (open) plat_audio_close();
        lock();
        if (bad > 3) { atomic_store(&want, 0); atomic_store(&broken, 1); }   /* no sound output: quiet, until play is pressed again */
        if (!atomic_load(&want)) { free(t.p.pcm); t.p.pcm = NULL; alive = 0; unlock(); return; }
        unlock();
    }
}

/* ---- the window's side ---- */
static Song songs[MAXSONGS]; static int order[MAXSONGS], n_songs, at, fails;
static Game *game; static char install[PATHMAX];
static int playing, held, ignore; static long long held_at, looked;   /* playing: what the player wants; held: the game runs; ignore: play was pressed all the same */
static unsigned rnd(unsigned n) {
    static unsigned long long s; if (!s) s = ((unsigned long long)time(NULL) * 1000003ULL) ^ ((unsigned long long)plat_now_ms() << 20) ^ 0x9E3779B97F4A7C15ULL;
    s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (unsigned)(s >> 33) % n;
}
static void shuffle(int not_first) {
    for (int i = 0; i < n_songs; i++) order[i] = i;
    for (int i = n_songs - 1; i > 0; i--) { int j = rnd(i + 1), k = order[i]; order[i] = order[j]; order[j] = k; }
    if (n_songs > 1 && order[0] == not_first) { int j = 1 + rnd(n_songs - 1), k = order[0]; order[0] = order[j]; order[j] = k; }
}
static void apply(void) {                                               /* the thread does what the player and the game's state ask for */
    int on = playing && !held && n_songs, start = 0;
    lock(); atomic_store(&want, on); if (on && !alive) { alive = 1; start = 1; } unlock();
    if (start && !plat_thread(feed)) { lock(); alive = 0; unlock(); playing = 0; }
}
static void cue(void) {
    lock(); q_song = songs[order[at]]; q_game = game; snprintf(q_install, sizeof q_install, "%s", install); atomic_fetch_add(&gen, 1); unlock();
    atomic_store(&now_ms, 0); atomic_store(&len_ms, 0);
}
static int game_runs(void) { char p[PATHMAX + 64]; snprintf(p, sizeof p, "%s/%s", install, game->exe_rel); return plat_in_use(p); }

void music_select(Game *g, int start) {
    const char *dir = g->state == G_READY && g->songs ? g->install : "";
    if (g == game && !strcmp(dir, install) && (n_songs || !dir[0])) return;
    game = g; snprintf(install, sizeof install, "%s", dir); n_songs = at = fails = held = ignore = 0;
    if (dir[0]) n_songs = g->songs(dir, songs, MAXSONGS);
    playing = start && n_songs; atomic_store(&broken, 0); atomic_store(&fade_ms, 250);
    if (n_songs) { shuffle(-1); cue(); held = game_runs(); held_at = looked = plat_now_ms(); }
    apply();
}
void music_poll(void) {
    if (!n_songs) return;
    long long now = plat_now_ms();
    if (atomic_exchange(&broken, 0)) playing = 0;
    if (playing && now - looked >= 2000) {
        int run = game_runs(); looked = now;
        if (!run) ignore = 0;
        if (run && !held && !ignore) music_game_starts();
        else if (held && !run && now - held_at > 3000) { held = 0; atomic_store(&fade_ms, 800); apply(); }
    }
    if (playing && atomic_load(&ended) == atomic_load(&gen)) {
        fails = atomic_load(&len_ms) ? 0 : fails + 1;
        if (fails >= 3) { playing = fails = 0; apply(); }                /* files that can't be read */
        music_step(1);
    }
}
int music_next_ms(void) { return !n_songs || !playing ? -1 : held ? 2000 : 1000 - atomic_load(&now_ms) % 1000; }
int music_count(void) { return n_songs; }
const Song *music_song(void) { return n_songs ? &songs[order[at]] : NULL; }
void music_time(int *a, int *l) { *a = atomic_load(&now_ms) / 1000; *l = (atomic_load(&len_ms) + 500) / 1000; if (*a > *l) *a = *l; }
int music_on(void) { return playing && !held; }
int music_waiting(void) { return playing && held; }
void music_play(int on) {
    if (on && playing && held) { held = 0; ignore = 1; }
    playing = on && n_songs; atomic_store(&broken, 0); atomic_store(&fade_ms, 250); apply();
}
void music_step(int by) {
    if (!n_songs) return;
    int last = order[at];
    if (by > 0 && ++at >= n_songs) { shuffle(last); at = 0; }
    if (by < 0 && at > 0) at--;
    atomic_store(&fade_ms, 250); cue();
}
void music_volume(int v, int mute) { v = v < 0 ? 0 : v > 100 ? 100 : v; atomic_store(&level, mute ? 0 : v * v / 10000.f); }   /* the game's own Music bar has the same curve */
void music_game_starts(void) { if (!n_songs) return; held = 1; ignore = 0; held_at = looked = plat_now_ms(); atomic_store(&fade_ms, 800); apply(); }
void music_quit(void) {
    playing = 0; atomic_store(&fade_ms, 150); apply();
    for (int i = 0, on = 1; i < 60 && on; i++) { lock(); on = alive; unlock(); if (on) plat_sleep(10); }
}
