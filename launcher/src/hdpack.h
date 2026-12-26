/* Gauntlet Launcher: the HD interface art, an optional download. Checks a folder of it and downloads it, on a thread of its
 * own. No art is in the launcher or the repository: only the download's address and checksums (hdpack.c). */
#pragma once

#define HD_PAGE "https://archive.org/details/gauntlet-dl-native-hd-assets-v-1.0"
#define HD_DIR "HD Assets"                /* the folder's name, in the game folder unless the player picks another place */

typedef enum { HD_UNKNOWN, HD_NONE, HD_VALID, HD_PARTIAL, HD_CHANGED, HD_OWN } HdState;   /* OWN: packs, but none of the download's */
enum { HD_THERE, HD_DEFAULT, HD_LOOSE };  /* where: in the folder asked for, in the game folder's own, beside the game's program */
typedef struct {
    HdState state;
    int where, gone;                      /* gone: the folder asked for doesn't exist (or its drive) */
    int ok, changed, missing, extra;      /* files of the download; other packs */
    long long part;                       /* of the zip, from a download that was interrupted */
} HdInfo;

enum { HD_IDLE, HD_CHECKING, HD_DOWNLOADING, HD_VERIFYING, HD_UNPACKING, HD_STOPPING };

void hd_init(const char *datadir);
void hd_check(const char *folder, const char *install, int again);  /* again: read every file, whatever is remembered */
int hd_download(const char *folder, const char *install);           /* 0: something else is running */
void hd_cancel(void);
void hd_stop(void);                       /* the launcher closes: stops, what is there of a download stays for the next time */
void hd_poll(void);                       /* once a frame: takes a finished result over */
int hd_phase(void);
int hd_downloading(void);                 /* a download, from its start to the finished folder */
void hd_progress(long long *done, long long *total);
long long hd_size(void);                  /* of the download */
int hd_files(void);
const HdInfo *hd_info(void);
const char *hd_note(int *bad);            /* how the last download ended; "" when there was none */
void hd_note_clear(void);
void hd_resolve(const char *picked, char *out, int cap);  /* the art's folder for a folder the player picked */
