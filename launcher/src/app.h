/* Gauntlet Launcher: shared declarations. */
#pragma once
#include "gfx.h"

#define LW 1600   /* logical layout size; the window scales it */
#define LH 960
#define PATHMAX 1024
#define MAXSHOTS 8   /* pictures a game can show on the Play page */
#define ART_MARK "done2.txt"   /* in a game's art folder once its pictures are made; another name makes them again */
#ifndef LAUNCHER_VERSION
#define LAUNCHER_VERSION "dev"   /* the builds pass port/version.txt */
#endif

/* the files the two systems call differently. On Linux the package has the finished game program in program/ (it holds nothing of
 * the disc), which also does the setup; on Windows the setup compiles it. */
#ifdef LAUNCHER_LINUX
#define GAME_EXE "gauntlet_dl"
#define LAUNCHER_EXE "GauntletLauncher"
#define SETUP_FILE "program/gauntlet_dl"
#define UPDATE_FILE "setup/update.py"
#define VERSION_FILE "program/version.txt"
#define DISC_FILES "*.iso;*.gcm;*.ciso"
int plat_find_disc(char *out, int cap);            /* the player's disc image in the usual folders */
#ifdef __APPLE__
#define LAUNCHER_MAC
#endif
#else
#define GAME_EXE "GauntletDL.exe"
#define LAUNCHER_EXE "GauntletLauncher.exe"
#define SETUP_FILE "setup/setup.ps1"
#define UPDATE_FILE "setup/update.ps1"
#define VERSION_FILE "source/port/version.txt"
#define DISC_FILES "*.iso;*.gcm;*.ciso;main.dol"
#endif
#ifdef LAUNCHER_MAC
#define GLDATA_WHERE "your Library, under Application Support/Gauntlet Dark Legacy"
#else
#define GLDATA_WHERE "the gldata folder next to the launcher"
#endif

/* ---- ini files (Windows GetPrivateProfile-compatible text format) ---- */
int ini_geti(const char *file, const char *sec, const char *key, int def);
void ini_gets(const char *file, const char *sec, const char *key, const char *def, char *out, int cap);
int ini_set(const char *file, const char *sec, const char *key, const char *val);
int ini_seti(const char *file, const char *sec, const char *key, int v);

/* ---- games ---- */
/* a song of the game: played from one or more files in its folder, one after the other */
#define SONG_PARTS 12
typedef struct { char title[40], place[40]; float gain; int parts; char part[SONG_PARTS][64]; } Song;   /* gain: 1 as it is in the file */
typedef struct { int rate, channels, frames; short *pcm; } Pcm;                                             /* pcm: malloc'd */
typedef enum { G_READY, G_NEEDS_FOLDER, G_PLANNED } GameState;
typedef struct Game {
    const char *id, *title, *series, *platform, *year, *disc_id, *blurb, *players, *scope;   /* scope: what the game holds, for the Play page */
    Color accent, accent2, accent_dark;         /* theme */
    int playable;                                 /* 0 = shown as planned */
    /* per-game hooks (NULL when not supported yet) */
    int (*find_install)(const char *folder);      /* does this folder hold an install? */
    int (*extract_art)(const char *install, const char *outdir, char *err, int errcap);
    const char *exe_rel;                          /* relative to the install folder */
    int (*songs)(const char *install, Song *out, int max);            /* its music, for the player in the sidebar (music.c); the number found */
    float (*song_seconds)(const char *install, const Song *s);        /* this and the next one run beside the window, on a thread */
    int (*song_load)(const char *install, const Song *s, int part, Pcm *out);
    /* runtime */
    char install[PATHMAX];
    GameState state;
    int art_loaded;
    Image art_bg, art_logo, art_shots[MAXSHOTS], art_tile; int n_shots;
    const char *shot_caps[MAXSHOTS];
} Game;

extern Game g_games[];
extern int g_ngames;
void games_init(const char *datadir, const char *cfg);
void game_load_art(Game *g, const char *datadir);
int game_launch(Game *g, const char *args, char *err, int errcap);

/* Dark Legacy (darklegacy.c) */
int gdl_find_install(const char *folder);
int gdl_extract_art(const char *install, const char *outdir, char *err, int errcap);
const Image *gdl_hero_picture(const char *install, int cls, int color);   /* head and shoulders, 128x146; NULL when it can't be read */

int gdl_songs(const char *install, Song *out, int max);
float gdl_song_seconds(const char *install, const Song *s);
int gdl_song_load(const char *install, const Song *s, int part, Pcm *out);

/* ---- platform services (plat_*.c) ---- */
int plat_mkdir(const char *path);
int plat_exists(const char *path);
int plat_run(const char *exe, const char *args, const char *cwd, char *err, int errcap);
int plat_pick_folder(char *out, int cap, const char *title);
int plat_pick_file(char *out, int cap, const char *title, const char *what, const char *patterns); /* patterns: "*.iso;*.gcm" */
void plat_open_folder(const char *path);
long long plat_now_ms(void);
void plat_sleep(int ms);
/* one background tool at a time, with its output captured line by line */
int proc_start(const char *cmdline, const char *cwd, char *err, int errcap);
int proc_running(void);
int proc_exit_code(void);              /* valid once proc_running() is 0 */
int proc_read_line(char *out, int cap); /* 1 when a line was taken */
void proc_kill(void);
/* controller buttons held on any connected controller (XInput bits; LT and RT as PADB_LT / PADB_RT); 0 when none */
#define PADB_LT 0x10000
#define PADB_RT 0x20000
unsigned plat_pad_buttons(void);
int plat_keys(unsigned char down[256]);            /* the keys and mouse buttons held now, by Windows key code; 0: the window is not in front */
int plat_handheld(void);                           /* a Steam Deck */
/* "Try the controls" (trywin.c): zeroed memory shared with one game, which gets its name with -tryout. The game ends with the launcher */
void *plat_try_memory(int size);
int plat_try_run(const char *exe, const char *cwd, char *err, int errcap);
int plat_try_alive(int *exit_code);
void plat_try_end(void);                           /* ends the game at once and frees the memory */
int plat_monitor_count(void);
/* for the saved heroes (saves.c) */
unsigned char *plat_read_file(const char *path, int max, int *n);   /* never in the way of the game replacing that file; free it */
int plat_write_file(const char *path, const void *data, int n, long long time);   /* a new file, checked, then swapped in; time: a PlatFile's */
int plat_in_use(const char *exe);                  /* that program is running */
void plat_local_time(long long time, int v[6]);    /* year, month, day, hour, minute, second; 0: now */
/* for the HD art (hdpack.c) */
typedef struct { char name[400]; int dir; long long size, time; } PlatFile;
int plat_list(const char *dir, PlatFile **out);   /* a folder's entries, in the order the game sees them; free(*out) */
int plat_rename(const char *from, const char *to); /* never replaces a file */
int plat_rmdir(const char *path);                  /* an empty folder only */
long long plat_free_space(const char *dir);        /* bytes; -1: not known */
int plat_thread(void (*fn)(void));
void plat_wake(void);                              /* from a thread: the window looks for news */
/* gets url from byte `from` on; the sink returns 0 to stop. status: the server's answer, 0 when there was none. 1: read to the end */
int plat_http_get(const char *url, long long from, int *status, int (*sink)(const void *data, int n));
/* sound for music.c, all called from its thread: 16-bit stereo; write waits until there is room. 0: no sound output (any more) */
int plat_audio_open(int rate);
int plat_audio_write(const short *pcm, int frames);
void plat_audio_close(void);
void plat_http_cancel(void);                       /* from another thread: ends the running plat_http_get at once */

/* ---- UI ---- */
typedef enum { EV_NONE, EV_MOVE, EV_DOWN, EV_UP, EV_WHEEL, EV_KEY } EvType;
enum { K_UP = 1, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_ESC, K_TAB };
typedef struct { EvType type; float x, y; int key; float wheel; int vk; } Event;   /* vk: the Windows virtual-key code of EV_KEY */

void ui_init(const char *rootdir, const char *datadir);
void ui_event(const Event *e);         /* coordinates in logical units */
int ui_frame(Image *canvas, float scale); /* draws; returns 1 while animating */
int ui_should_quit(void);
int ui_busy(void);      /* the running task is work to finish, not just a look for updates */
int ui_binding(void);   /* the Controls page waits for a key (1) or a controller button (2) */
/* the bind screen's small window while the game plays in it, without drawing the whole page: -1: the page must be drawn (ui_frame),
 * 0: there is no new picture yet, 1: it was drawn, into this part of the canvas (x, y, w, h). ui_quiet: this event, already given to
 * ui_event, belongs to that window and changes nothing on the page */
int ui_live(int part[4]);   /* (NULL: only asks if the page must be drawn) */
int ui_quiet(const Event *e);
int ui_next_ms(void);   /* -1 = sleep until input */
void ui_set_page(int page);
void ui_select_game(int i);
void ui_first_page(void); /* the Setup page when there is something to set up */
void ui_invalidate_bg(void);
