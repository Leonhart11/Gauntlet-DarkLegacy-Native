/* The saved heroes (saves.h). The game (port/sdk/card.c, src/code/game/memcard.c) keeps each in a file of its own,
 * save\heroes\hero_NNNN.gdlhero, with that hero's button mapping beside it (.gdlbinds):
 *   0x00 "GDLH", 0x04 u32 version (1; 2: in a colour of players 5 to 8), 0x08 SavedFileInfo (16), 0x18 PlayerSave (0x1434).
 * PlayerSave (include/code/game/player.h): 0x00 name[8], 0x08 s16 class played last, 0x0A s8 colour,
 *   0x10 atts[16] of 0x18 (s32 experience first), 0x350 stuff[16] of 0xF0 (s32 gold at 0x30). All little-endian.
 *
 * Backups are folders in save\backups, named by their date, with plain copies of those files under the same names (and dates).
 * A backup of everything also holds the settings: the files in s_sets under their own names, and launcher.ini with the launcher's
 * settings (s_keys; not its folders, which belong to this PC). An empty file there means there was none, so the defaults counted:
 * restoring it removes the one there now. A settings file a backup doesn't have at all is left alone. New settings files of the
 * game go in s_sets, new settings of the launcher in s_keys.
 * A hero deleted in the game is moved to a "... deleted" folder there (port/sdk/card.c pc_hero_remove).
 * A restore first copies what it replaces to a "... replaced" folder there. The game reads its list of heroes once, at its
 * start, and writes heroes back as it goes on, so nothing is restored while it runs. */
#include "saves.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HERO_SIZE 5196
#define HERO "gdlhero"
#define BINDS "gdlbinds"

static const char *const classes[16] = { "Warrior", "Valkyrie", "Wizard", "Archer", "Dwarf", "Knight", "Sorceress", "Jester",
                                         "Minotaur", "Falconess", "Jackal", "Tigress", "Ogre", "Unicorn", "Medusa", "Hyena" };
static const char *const colors[8] = { "Yellow", "Blue", "Red", "Green", "Teal", "Purple", "Orange", "White" };
const char *saves_class(int c) { return c >= 0 && c < 16 ? classes[c] : "Hero"; }
const char *saves_color(int c) { return c >= 0 && c < 8 ? colors[c] : ""; }

static const struct { const char *file, *live, *what; } s_sets[SV_NSETS] = {   /* live: where it is in the game folder */
    { "controls.ini", "controls.ini", "controls" }, { "graphics.ini", "graphics.ini", "graphics" }, { "game.ini", "game.ini", "sound and game options" },
    { "options.gdlopts", "save/heroes/options.gdlopts", "sound and game options" },   /* the original game's own options (memcard.c) */
    { "coop.ini", "coop.ini", "coop rules" }, { "online.ini", "online.ini", "online" }, { "launcher.ini", NULL, "launcher" } };
static const struct { const char *sec, *key; int def; } s_keys[] = { { "Launcher", "Logs", 1 }, { "Launcher", "TextSize", 1 }, { "Launcher", "CheckUpdates", 1 },
    { "Music", "Play", 1 }, { "Music", "Volume", 50 }, { "Music", "Mute", 0 } };
#define NKEYS (int)(sizeof s_keys / sizeof s_keys[0])
static char g_ini[PATHMAX]; static unsigned g_set[SV_NSETS];
void saves_init(const char *launcher_ini) { snprintf(g_ini, sizeof g_ini, "%s", launcher_ini); }

static SaveHero *g_h; static int g_n; static SaveBackup *g_b; static int g_nb, g_running, g_rev;

static int s32_at(const unsigned char *p) { return (int)((unsigned)p[0] | (unsigned)p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24); }
static unsigned sum_of(const unsigned char *d, int n) { unsigned h = 2166136261u; for (int i = 0; i < n; i++) h = (h ^ d[i]) * 16777619u; return h; }
static int level_of(int exp) {                               /* player.c ExpToLevel */
    for (int l = 99; l > 1; l--) if (exp >= (l <= 60 ? (l - 1) * (l * 30 + 1000) : 165200 + (l - 60) * 4600)) return l;
    return 1;
}
static void parse(SaveHero *h, const unsigned char *d, int n) {
    h->state = SV_DAMAGED; h->sum = d ? sum_of(d, n) : 0; if (!d || n < 8 || memcmp(d, "GDLH", 4)) return;
    unsigned ver = (unsigned)s32_at(d + 4); if (ver > 2) { if (ver < 100) h->state = SV_NEWER; return; }
    const unsigned char *s = d + 0x18; if (n != HERO_SIZE || !ver) return;
    int cls = (short)(s[8] | s[9] << 8), col = (signed char)s[10]; if (cls < 0 || cls > 15 || col < 0 || col > 7) return;
    int k = 0; for (int i = 0; i < 8 && s[i]; i++) h->name[k++] = s[i] >= 32 && s[i] < 127 ? (char)s[i] : '?';
    h->name[k] = 0; if (!k) strcpy(h->name, "NoName");       /* as the game lists it */
    h->cls = cls; h->color = col; h->state = SV_OK; h->gold = s32_at(s + 0x350 + 0xF0 * cls + 0x30);
    size_t o = 0; for (int i = 0; i < 16; i++) { int l = level_of(s32_at(s + 0x10 + 0x18 * i));
        if (i == cls) h->level = l; else if (l > 1) o += snprintf(h->others + o, sizeof h->others - o, "%s%s %d", o ? ", " : "", classes[i], l); }
}

static void path(char *out, const char *install, const char *rest) { snprintf(out, PATHMAX, "%s/save%s%s", install, rest[0] ? "/" : "", rest); }
static void file_at(char *out, const char *dir, int num, const char *ext) { snprintf(out, PATHMAX, "%s/hero_%04d.%s", dir, num, ext); }

static int by_num(const void *a, const void *b) { const SaveHero *x = a, *y = b; return x->num < y->num ? -1 : x->num > y->num; }
static int by_new(const void *a, const void *b) { return strcmp(((const SaveBackup *)b)->id, ((const SaveBackup *)a)->id); }
static int read_heroes(const char *dir, SaveHero **out) {
    PlatFile *f; int nf = plat_list(dir, &f), n = 0; *out = calloc(nf + 1, sizeof **out); if (!*out) { free(f); return 0; }
    for (int i = 0; i < nf; i++) {
        int num, used = 0; char p[PATHMAX], want[32];
        if (f[i].dir || sscanf(f[i].name, "hero_%d.gdlhero%n", &num, &used) != 1 || !used || f[i].name[used] || num < 0) continue;
        snprintf(want, sizeof want, "hero_%04d." HERO, num); if (strcmp(f[i].name, want)) continue;   /* the only name the game opens */
        SaveHero *h = &(*out)[n++]; int len = 0; h->num = num; h->time = f[i].time; file_at(p, dir, num, HERO);
        unsigned char *d = plat_read_file(p, 1 << 20, &len); parse(h, d, len); free(d);
    }
    free(f); qsort(*out, n, sizeof **out, by_num); return n;
}

/* a folder's entries in one number, to see that something changed */
static unsigned mark_of(const char *dir) {
    PlatFile *f; int n = plat_list(dir, &f); unsigned m = (unsigned)n;
    for (int i = 0; i < n; i++) { size_t L = strlen(f[i].name); if (L > 4 && !strcmp(f[i].name + L - 4, ".tmp")) continue;   /* the game is writing it */
        m = m * 31 + (sum_of((const unsigned char *)f[i].name, (int)L) ^ sum_of((const unsigned char *)&f[i].size, 8) ^ sum_of((const unsigned char *)&f[i].time, 8)); }
    free(f); return m;
}

/* ---- the settings files ---- */
static void set_path(char *out, const char *install, const char *dir, int i) { snprintf(out, PATHMAX, "%s/%s", dir ? dir : install, dir ? s_sets[i].file : s_sets[i].live); }
/* one settings file's contents, in the backup folder dir, or with dir NULL the one that counts now. *n 0: there is none. NULL: it can't be read */
static unsigned char *set_read(const char *install, const char *dir, int i, int *n) {
    char p[PATHMAX]; *n = 0;
    if (!s_sets[i].live) {                                   /* the launcher's: always written out in full */
        char *t = calloc(1, 1024); if (!t) return NULL;
        if (dir) set_path(p, install, dir, i); else snprintf(p, sizeof p, "%s", g_ini);
        for (int k = 0; k < NKEYS; k++) *n += snprintf(t + *n, 1024 - *n, "%s%s%s%s=%d\r\n", !k || strcmp(s_keys[k].sec, s_keys[k - 1].sec) ? "[" : "",
            !k || strcmp(s_keys[k].sec, s_keys[k - 1].sec) ? s_keys[k].sec : "", !k || strcmp(s_keys[k].sec, s_keys[k - 1].sec) ? "]\r\n" : "", s_keys[k].key, ini_geti(p, s_keys[k].sec, s_keys[k].key, s_keys[k].def));
        return (unsigned char *)t;
    }
    set_path(p, install, dir, i); if (!plat_exists(p)) return calloc(1, 1);
    return plat_read_file(p, 1 << 20, n);
}
static unsigned set_sum(const char *install, const char *dir, int i) { int n; unsigned char *d = set_read(install, dir, i, &n); unsigned s = d ? sum_of(d, n) : 0; free(d); return s; }
static int set_put(const char *install, const char *dir, int i) {     /* a backup's file becomes the one that counts */
    char p[PATHMAX]; int n, ok = 1;
    if (!s_sets[i].live) { set_path(p, install, dir, i);
        for (int k = 0; k < NKEYS; k++) { int v = ini_geti(p, s_keys[k].sec, s_keys[k].key, s_keys[k].def);
            if (ini_geti(g_ini, s_keys[k].sec, s_keys[k].key, s_keys[k].def) != v) ok = ini_seti(g_ini, s_keys[k].sec, s_keys[k].key, v) && ok; }
        return ok; }
    unsigned char *d = set_read(install, dir, i, &n); if (!d) return 0;
    set_path(p, install, NULL, i);
    ok = n ? plat_write_file(p, d, n, 0) : !plat_exists(p) || !remove(p); free(d); return ok;
}
static int set_keep(const char *install, const char *dir, int i) {    /* the one that counts now, into a backup */
    char p[PATHMAX]; int n; unsigned char *d = set_read(install, NULL, i, &n); set_path(p, install, dir, i);
    int ok = d && plat_write_file(p, d, n, 0); free(d); return ok;
}
static int differs(const SaveBackup *b, int i) { return (b->has >> i & 1) && b->set[i] != g_set[i]; }
int saves_settings_differ(const SaveBackup *b, char *what, int cap) {
    const char *w[SV_NSETS]; int n = 0, k = 0, o = 0; what[0] = 0;
    for (int i = 0; i < SV_NSETS; i++) if (differs(b, i)) { n++; if (!k || strcmp(w[k - 1], s_sets[i].what)) w[k++] = s_sets[i].what; }
    for (int i = 0; i < k && o < cap; i++) o += snprintf(what + o, cap - o, "%s%s", !i ? "" : i == k - 1 ? " and " : ", ", w[i]);
    return n;
}

int saves_look(const char *install, int force) {
    static char was[PATHMAX]; static unsigned mh, mb; char dh[PATHMAX], db[PATHMAX], exe[PATHMAX];
    path(dh, install, "heroes"); path(db, install, "backups"); snprintf(exe, sizeof exe, "%s/" GAME_EXE, install); g_running = plat_in_use(exe);
    unsigned h = mark_of(dh), b = mark_of(db); int other = strcmp(was, install) != 0; snprintf(was, sizeof was, "%s", install);
    if (force || other || h != mh) { mh = h; free(g_h); g_n = read_heroes(dh, &g_h); g_rev++; }
    for (int i = 0; i < SV_NSETS; i++) { unsigned s = set_sum(install, NULL, i); if (s != g_set[i]) { g_set[i] = s; g_rev++; } }
    if (force || other || b != mb) {
        for (int i = 0; i < g_nb; i++) free(g_b[i].h);
        free(g_b); g_b = NULL; g_nb = 0; mb = b; g_rev++;
        PlatFile *f; int nf = plat_list(db, &f); g_b = calloc(nf + 1, sizeof *g_b);
        for (int i = 0; i < nf && g_b; i++) {
            SaveBackup *k = &g_b[g_nb]; int *w = k->when; char p[PATHMAX];
            if (!f[i].dir || strlen(f[i].name) >= sizeof k->id || sscanf(f[i].name, "%4d-%2d-%2d %2d.%2d.%2d", w, w + 1, w + 2, w + 3, w + 4, w + 5) != 6) continue;
            strcpy(k->id, f[i].name); k->kept = strstr(k->id, " replaced") ? SV_REPLACED : strstr(k->id, " deleted") ? SV_DELETED : 0; snprintf(p, sizeof p, "%s/%s", db, k->id);
            k->n = read_heroes(p, &k->h);
            for (int j = 0; j < SV_NSETS; j++) { char q[PATHMAX]; set_path(q, install, p, j); if (plat_exists(q)) { k->has |= 1u << j; k->set[j] = set_sum(install, p, j); } }
            if (k->n || k->has) g_nb++; else { free(k->h); memset(k, 0, sizeof *k); }
        }
        free(f); if (g_b) qsort(g_b, g_nb, sizeof *g_b, by_new);
    }
    return g_rev;
}
const SaveHero *saves_heroes(int *n) { *n = g_n; return g_h; }
const SaveBackup *saves_backups(int *n) { *n = g_nb; return g_b; }
int saves_game_running(void) { return g_running; }

static const SaveHero *hero_at(int num) { for (int i = 0; i < g_n; i++) if (g_h[i].num == num) return &g_h[i]; return NULL; }
int saves_target(const SaveHero *b, const SaveHero **now) {
    *now = NULL;
    for (int i = 0; i < g_n; i++) if (g_h[i].state == SV_OK && g_h[i].sum == b->sum) return -1;
    const SaveHero *h = hero_at(b->num);
    if (!h || h->state == SV_DAMAGED || (h->state == SV_OK && !strcmp(h->name, b->name))) { *now = h; return b->num; }
    int n = 0; while (hero_at(n)) n++;
    return n;
}

/* a new folder in save\backups, named by the time; its path goes to dir */
static int make_dir(const char *install, const char *tail, char *dir) {
    int v[6]; char p[PATHMAX], name[64]; path(p, install, ""); plat_mkdir(p); path(p, install, "backups"); plat_mkdir(p); plat_local_time(0, v);
    for (int i = 1; i < 100; i++) {
        int n = snprintf(name, sizeof name, "%04d-%02d-%02d %02d.%02d.%02d%s", v[0], v[1], v[2], v[3], v[4], v[5], tail);
        if (i > 1) snprintf(name + n, sizeof name - n, " (%d)", i);
        snprintf(dir, PATHMAX, "%s/%s", p, name); if (!plat_exists(dir)) return plat_mkdir(dir);
    }
    return 0;
}
/* copies one file with its date. Returns 1, 0 when that failed, 2 when there is none */
static int copy(const char *from, const char *to, long long time) {
    int n; if (!plat_exists(from)) return 2;
    unsigned char *d = plat_read_file(from, 1 << 20, &n); int ok = d && plat_write_file(to, d, n, time);
    free(d); return ok;
}
static int copy_hero(const char *from, int num, const char *to, int num2, long long time) {
    char a[PATHMAX], b[PATHMAX]; file_at(a, from, num, HERO); file_at(b, to, num2, HERO); if (copy(a, b, time) != 1) return 0;
    file_at(a, from, num, BINDS); file_at(b, to, num2, BINDS); return copy(a, b, time) != 0;
}
static void drop(const char *dir) {                          /* a backup that didn't finish: only a folder make_dir just made */
    PlatFile *f; int n = plat_list(dir, &f); char p[PATHMAX];
    for (int i = 0; i < n; i++) if (!f[i].dir) { snprintf(p, sizeof p, "%s/%s", dir, f[i].name); remove(p); }
    free(f); plat_rmdir(dir);
}

static int said(char *msg, int cap, int heroes, const char *who, int settings, const char *what) {   /* "2 heroes and your settings are restored." */
    char h[48] = ""; if (heroes == 1) snprintf(h, sizeof h, "%s", who); else if (heroes) snprintf(h, sizeof h, "%d heroes", heroes);
    return snprintf(msg, cap, "%s%s %s %s.", h, !settings ? "" : heroes ? " and your settings" : "Your settings", heroes == 1 && !settings ? "is" : "are", what);
}

int saves_backup(const char *install, int num, char *msg, int cap) {
    char from[PATHMAX], dir[PATHMAX]; int done = 0, left = 0, all = num < 0; const char *who = "";
    saves_look(install, 1); path(from, install, "heroes");
    for (int i = 0; i < g_n; i++) if (num < 0 || g_h[i].num == num) { if (g_h[i].state == SV_OK) { done++; who = g_h[i].name; } else left++; }
    if (!done && !all) { snprintf(msg, cap, left ? "There is nothing readable to back up." : "That hero isn't there any more."); return 0; }
    if (!make_dir(install, "", dir)) { snprintf(msg, cap, "Couldn't make a folder in save\\backups."); return 0; }
    for (int i = 0; i < g_n; i++) if ((num < 0 || g_h[i].num == num) && g_h[i].state == SV_OK && !copy_hero(from, g_h[i].num, dir, g_h[i].num, g_h[i].time)) {
        drop(dir); snprintf(msg, cap, "Couldn't write the backup. Is the disk full?"); saves_look(install, 1); return 0; }
    for (int i = 0; i < SV_NSETS && all; i++) if (!set_keep(install, dir, i)) {
        drop(dir); snprintf(msg, cap, "Couldn't back up the settings (%s), so no backup was made.", s_sets[i].file); saves_look(install, 1); return 0; }
    said(msg, cap, done, who, all, "backed up");
    if (left) { size_t n = strlen(msg); snprintf(msg + n, cap - n, " %d that can't be read left out.", left); }
    saves_look(install, 1); return 1;
}

int saves_restore(const char *install, const char *id, int hero, int rev, char *msg, int cap) {
    char from[PATHMAX], to[PATHMAX], keep[PATHMAX] = "", rel[96]; int done = 0, kept = 0, set = 0; const SaveHero *now; char who[9] = "";
    if (saves_look(install, 0) != rev) { snprintf(msg, cap, "The saves or settings just changed. Look at the list again first."); return 0; }
    if (g_running) { snprintf(msg, cap, "Close the game first: it would save over what is restored."); return 0; }
    const SaveBackup *b = NULL; for (int i = 0; i < g_nb; i++) if (!strcmp(g_b[i].id, id)) b = &g_b[i];
    if (!b) { snprintf(msg, cap, "That backup isn't there any more."); return 0; }
    snprintf(rel, sizeof rel, "backups/%s", b->id); path(from, install, rel); 
    int want = 0;                                            /* now: looking again replaces the lists */
    for (int i = 0; i < SV_NSETS; i++) if ((hero == SV_ALL || hero == SV_SETTINGS) && differs(b, i)) want |= 1 << i;
    path(to, install, ""); plat_mkdir(to); path(to, install, "heroes"); plat_mkdir(to);
    int n = hero == SV_SETTINGS ? 0 : b->n; SaveHero *list = malloc((n + 1) * sizeof *list); if (!list) return 0;
    memcpy(list, b->h, n * sizeof *list);
    msg[0] = 0;
    for (int i = 0; i < n && !msg[0]; i++) {
        if ((hero >= 0 && list[i].num != hero) || list[i].state != SV_OK) continue;
        int num = saves_target(&list[i], &now); if (num < 0) continue;
        if (now) {
            if (!keep[0] && !make_dir(install, " replaced", keep)) { keep[0] = 0; snprintf(msg, cap, "Couldn't keep a copy of the hero it replaces, so nothing was changed."); break; }
            if (!copy_hero(to, num, keep, num, now->time)) { if (!kept) drop(keep); snprintf(msg, cap, "Couldn't keep a copy of %s, so that hero wasn't replaced. Is the disk full?", now->state == SV_OK ? now->name : "the old file"); break; }
            kept++;
        }
        if (!copy_hero(from, list[i].num, to, num, list[i].time)) { snprintf(msg, cap, "Couldn't restore %s completely. Is the disk full?", list[i].name); break; }
        snprintf(who, sizeof who, "%s", list[i].name); done++; saves_look(install, 1);
    }
    free(list);
    if (want && !msg[0]) {                                   /* the settings: first a copy of every one that changes */
        if (!keep[0] && !make_dir(install, " replaced", keep)) { keep[0] = 0; snprintf(msg, cap, "Couldn't keep a copy of your settings, so they weren't changed."); }
        for (int i = 0; i < SV_NSETS && !msg[0]; i++) if ((want >> i & 1) && !set_keep(install, keep, i)) {
            if (!kept) drop(keep); snprintf(msg, cap, "Couldn't keep a copy of your settings (%s), so they weren't changed.", s_sets[i].file); }
        for (int i = 0; i < SV_NSETS && !msg[0]; i++) if (want >> i & 1) {
            kept++; if (set_put(install, from, i)) set++; else snprintf(msg, cap, "Couldn't restore all settings (%s). What was there before is in the list of backups.", s_sets[i].file); }
    }
    saves_look(install, 1);
    if (msg[0]) return 0;
    if (!done && !set) { snprintf(msg, cap, "Nothing to restore: it is all there already."); return 0; }
    int k = said(msg, cap, done, who, set, "restored");
    if (kept) snprintf(msg + k, cap - k, " What was there before is in the list of backups.");
    return 1;
}
