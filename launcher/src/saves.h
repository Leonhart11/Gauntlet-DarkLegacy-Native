/* The saved heroes (Save files page): what is in the game's save folder, backups of it, and putting one back (saves.c). */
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
typedef struct { char id[64]; int kept, when[6]; SaveHero *h; int n; } SaveBackup;   /* kept: made by a restore, of what it replaced */

/* looks at the folders again; force: also reads files that seem unchanged. Returns a number that is another one whenever something changed */
int saves_look(const char *install, int force);
const SaveHero *saves_heroes(int *n);                        /* by number */
const SaveBackup *saves_backups(int *n);                     /* newest first */
int saves_game_running(void);                                /* as of the last look */
const char *saves_class(int cls), *saves_color(int color);
/* where a backup's hero would go: its own number, or a free one when another hero has that by now. *now: what is there, or NULL.
 * Returns the number; -1 when this very save is there already */
int saves_target(const SaveHero *b, const SaveHero **now);
/* num -1: every hero. msg: what happened, for the player */
int saves_backup(const char *install, int num, char *msg, int cap);
/* one hero of a backup, or all with hero -1. rev: what saves_look returned when the player saw what it replaces */
int saves_restore(const char *install, const char *id, int hero, int rev, char *msg, int cap);
