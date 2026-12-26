/* The saved heroes (Save files page): what is in the game's save folder, backups of it and of the settings, and putting one back (saves.c). */
#pragma once
#include "app.h"

enum { SV_OK, SV_DAMAGED, SV_NEWER };                        /* can't be read; written by a newer version of the game */
typedef struct {
    int num, state;                                          /* the number in its file's name */
    char name[9]; int cls, color, level, gold;               /* of the class played last: each class has its own */
    char others[200];                                        /* "Warrior 12, Wizard 3": the other classes with progress */
    long long time;                                          /* the file's date: when the game saved it */
    unsigned sum;                                            /* of the file's contents */
} SaveHero;
#define SV_NSETS 7                                           /* the settings files a backup holds (saves.c) */
enum { SV_REPLACED = 1, SV_DELETED };                        /* what a restore replaced; a hero deleted in the game */
#define SV_ALL (-1)
#define SV_SETTINGS (-2)
typedef struct {
    char id[64]; int kept, when[6]; SaveHero *h; int n;      /* kept: not made by "Back up", but SV_REPLACED or SV_DELETED */
    unsigned has, set[SV_NSETS];                             /* which settings files it holds, a bit each (none: from before they were kept), and their sums */
} SaveBackup;

void saves_init(const char *launcher_ini);                   /* the launcher's own settings file */

/* looks at the folders again; force: also reads files that seem unchanged. Returns a number that is another one whenever something changed */
int saves_look(const char *install, int force);
const SaveHero *saves_heroes(int *n);                        /* by number */
const SaveBackup *saves_backups(int *n);                     /* newest first */
int saves_game_running(void);                                /* as of the last look */
const char *saves_class(int cls), *saves_color(int color);
/* where a backup's hero would go: its own number, or a free one when another hero has that by now. *now: what is there, or NULL.
 * Returns the number; -1 when this very save is there already */
int saves_target(const SaveHero *b, const SaveHero **now);
/* how many of a backup's settings files differ from the ones now; what: which settings, as "controls, graphics and launcher" */
int saves_settings_differ(const SaveBackup *b, char *what, int cap);
/* num SV_ALL: every hero, and the settings of the game and the launcher. msg: what happened, for the player */
int saves_backup(const char *install, int num, char *msg, int cap);
/* one hero of a backup, only its settings with SV_SETTINGS, or everything with SV_ALL. rev: what saves_look returned when the player saw what it replaces */
int saves_restore(const char *install, const char *id, int hero, int rev, char *msg, int cap);
