/* Linux and Mac, before the game starts: its files. Windows has the launcher and setup.ps1 for this; here the program does it
 * itself, so it can be started from Steam on a Steam Deck without any of that.
 *
 * The game's files come from the player's own disc image (.iso, .gcm or .ciso; USA, revision 1). When game/files isn't there
 * yet, an image is looked for beside the program and in the usual folders and copied out into game/, with its progress on the
 * screen. The program holds nothing of the game: the static model, its animations and the 8x8 font, which the Windows build
 * takes from main.dol when it is compiled (extract_static.py), are read from game/sys/main.dol here at each start. */
#include "unix_port.h"
#undef fopen
#undef freopen
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <time.h>

#define GAME_ID "GUNE5D"
#define DOL_SHA1 "7cba77aa496eb0fc5ffec60efd9680aa9635d679"    /* config/GUNE5D/build.sha1 */

/* config/GUNE5D/symbols.txt */
extern unsigned char gStaticModelData[], gStaticAnimData[], gDefaultFontData[];
static const struct { unsigned char* to; unsigned addr, size; } s_assets[] = {
    {gStaticModelData, 0x80129740, 0x10E460}, {gStaticAnimData, 0x80237BA0, 0xC0}, {gDefaultFontData, 0x80237C60, 0x630}
};

static unsigned be32(const unsigned char* p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }

static void sha1(const unsigned char* d, size_t n, char hex[41]) {
    unsigned h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0}, w[80];
    size_t full = (n + 9 + 63) / 64, b;
    int i;
    for (b = 0; b < full; b++) {
        unsigned a, c, e[5], t, f, k;
        for (i = 0; i < 64; i++) {
            size_t at = b * 64 + (size_t)i;
            unsigned v = at < n ? d[at] : at == n ? 0x80 : at >= full * 64 - 8 ? (unsigned)((unsigned long long)n * 8 >> (8 * (full * 64 - 1 - at))) & 255 : 0;
            w[i / 4] = w[i / 4] << 8 | v;
        }
        for (i = 16; i < 80; i++) { t = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16]; w[i] = t << 1 | t >> 31; }
        memcpy(e, h, sizeof e);
        for (i = 0; i < 80; i++) {
            a = e[1]; c = e[2];
            if (i < 20) { f = (a & c) | (~a & e[3]); k = 0x5A827999; }
            else if (i < 40) { f = a ^ c ^ e[3]; k = 0x6ED9EBA1; }
            else if (i < 60) { f = (a & c) | (a & e[3]) | (c & e[3]); k = 0x8F1BBCDC; }
            else { f = a ^ c ^ e[3]; k = 0xCA62C1D6; }
            t = (e[0] << 5 | e[0] >> 27) + f + e[4] + k + w[i];
            e[4] = e[3]; e[3] = e[2]; e[2] = e[1] << 30 | e[1] >> 2; e[1] = e[0]; e[0] = t;
        }
        for (i = 0; i < 5; i++) h[i] += e[i];
    }
    for (i = 0; i < 5; i++) snprintf(hex + i * 8, 9, "%08x", h[i]);
}

/* ---- the disc image ---- */
typedef struct { FILE* f; unsigned block; int index[0x7FF8]; } Disc;     /* block 0: a plain image */
static int disc_read(Disc* d, unsigned long long off, void* out, size_t n) {
    unsigned char* o = (unsigned char*)out;
    if (!d->block) return fseeko(d->f, (off_t)off, SEEK_SET) == 0 && fread(o, 1, n, d->f) == n;
    while (n) {
        unsigned long long b = off / d->block;
        size_t at = (size_t)(off % d->block), k = d->block - at;
        if (k > n) k = n;
        if (b < 0x7FF8 && d->index[b] >= 0) {
            if (fseeko(d->f, (off_t)(0x8000 + (unsigned long long)d->index[b] * d->block + at), SEEK_SET) || fread(o, 1, k, d->f) != k) return 0;
        } else {
            memset(o, 0, k);
        }
        o += k; off += k; n -= k;
    }
    return 1;
}
static int disc_open(Disc* d, const char* path, unsigned char boot[0x440]) {     /* 1 only for a GameCube disc */
    static unsigned char head[0x8000];
    size_t i, n;
    memset(d, 0, sizeof *d);
    d->f = fopen(path, "rb");
    if (!d->f) return 0;
    n = fread(head, 1, sizeof head, d->f);
    if (n == sizeof head && !memcmp(head, "CISO", 4)) {
        int used = 0;
        d->block = head[4] | (unsigned)head[5] << 8 | (unsigned)head[6] << 16 | (unsigned)head[7] << 24;
        for (i = 0; i < 0x7FF8; i++) d->index[i] = head[8 + i] ? used++ : -1;
        if (!d->block) { fclose(d->f); return 0; }
    }
    if (n < 0x440 || !disc_read(d, 0, boot, 0x440) || be32(boot + 0x1C) != 0xC2339F3D) { fclose(d->f); return 0; }
    return 1;
}

/* ---- what is on the screen meanwhile ---- */
#define COL(r, g, b) RGB(r, g, b)
static int s_silent;
static int s_told;          /* -setup: the progress is printed for the launcher instead */
static int show(const char* const* lines, int n, int percent) {     /* 0 when the player wants to leave */
    int w, h, i, x, y, k;
    unsigned* px;
    float u;
    HDC dc;
    HBITMAP bm;
    HFONT big, small;
    BITMAPINFO bi;
    void* bits;
    if (s_told) {
        static double from;
        struct timespec t;
        double now;
        clock_gettime(CLOCK_MONOTONIC, &t);
        now = (double)t.tv_sec + (double)t.tv_nsec / 1e9;
        if (percent <= 0 || from == 0) from = now;
        printf("[%3d%%] Copying the game's files from your disc (about 1.2 GB)", 5 + percent * 85 / 100);
        if (percent >= 5 && now - from > 1) {
            int left = (int)((now - from) * (100 - percent) / percent);
            if (left < 60) printf(" | less than a minute left");
            else printf(" | about %d minute%s left", (left + 59) / 60, left > 60 ? "s" : "");
        }
        printf("\n");
        fflush(stdout);
        return 1;
    }
    if (s_silent) return 1;
    if (!unix_screen_open(&w, &h)) { s_silent = 1; for (i = 0; i < n; i++) fprintf(stderr, "%s\n", lines[i]); return 1; }
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    dc = CreateCompatibleDC(NULL);
    bm = CreateDIBSection(dc, &bi, 0, &bits, NULL, 0);
    px = (unsigned*)bits;
    for (i = 0; i < w * h; i++) px[i] = 0xFF14100C;
    u = (float)h / 800;
    if ((float)w / 1280 < u) u = (float)w / 1280;
    big = CreateFontA(-(int)(44 * u), 0, 0, 0, FW_BOLD, 0, 0, 0, 0, 0, 0, 0, 0, "");
    small = CreateFontA(-(int)(25 * u), 0, 0, 0, FW_BOLD, 0, 0, 0, 0, 0, 0, 0, 0, "");
    SelectObject(dc, bm);
    y = h / 2 - (int)((float)(60 + 40 * n) * u / 2);
    for (i = 0; i < n; i++) {
        RECT r = {0, y, w, y + (int)((i ? 40 : 60) * u)};
        SelectObject(dc, i ? small : big);
        SetTextColor(dc, i ? COL(210, 200, 185) : COL(240, 180, 60));
        DrawTextA(dc, lines[i], -1, &r, DT_CENTER | DT_VCENTER);
        y = r.bottom;
    }
    if (percent >= 0) {
        int bw = (int)(700 * u), bh = (int)(18 * u);
        y += (int)(24 * u);
        for (k = 0; k < bh; k++)
            for (x = 0; x < bw; x++)
                if (y + k < h) px[(y + k) * w + (w - bw) / 2 + x] = x * 100 < percent * bw ? 0xFFF0B43C : 0xFF3A322A;
    }
    i = unix_screen_show(bits);
    DeleteObject(big);
    DeleteObject(small);
    DeleteObject(bm);
    DeleteDC(dc);
    return i;
}

/* ---- copying the disc out ---- */
typedef struct { Disc* d; const unsigned char *fst; unsigned n, size; unsigned long long total, done; int shown; const char* error; } Job;
static const char* entry_name(Job* j, unsigned i) {
    unsigned at = 12 * j->n + (be32(j->fst + i * 12) & 0xFFFFFF);
    return at < j->size && memchr(j->fst + at, 0, j->size - at) ? (const char*)j->fst + at : "";
}
static int write_file(const char* path, const void* d, size_t n) {
    FILE* f = fopen(path, "wb");
    int ok = f && fwrite(d, 1, n, f) == n;
    if (f && fclose(f)) ok = 0;
    return ok;
}
static int copy_out(Job* j, unsigned i, unsigned end, const char* folder) {
    static unsigned char buf[1 << 20];
    char path[MAX_PATH];
    while (i < end) {
        const char* name = entry_name(j, i);
        unsigned a = be32(j->fst + i * 12 + 4), s = be32(j->fst + i * 12 + 8);
        FILE* f;
        int ok = 1;
        if (!name[0] || strchr(name, '/') || strchr(name, '\\') || !strcmp(name, "..") || !strcmp(name, ".")) { j->error = "The disc image is damaged."; return 0; }
        if (snprintf(path, sizeof path, "%s/%s", folder, name) >= (int)sizeof path) { j->error = "The folder's path is too long."; return 0; }
        if (j->fst[i * 12] == 1) {
            if (s <= i || s > end) { j->error = "The disc image is damaged."; return 0; }
            if (mkdir(path, 0755) && errno != EEXIST) { j->error = "The files could not be written here."; return 0; }
            if (!copy_out(j, i + 1, s, path)) return 0;
            i = s;
            continue;
        }
        f = fopen(path, "wb");
        while (f && ok && s) {
            size_t k = s < sizeof buf ? s : sizeof buf;
            if (!disc_read(j->d, a, buf, k)) { fclose(f); j->error = "The disc image is damaged or cut short."; return 0; }
            ok = fwrite(buf, 1, k, f) == k;
            a += (unsigned)k; s -= (unsigned)k; j->done += k;
            if ((int)(j->done * 100 / j->total) != j->shown) {
                const char* l[] = {"Gauntlet: Dark Legacy", "Copying the game's files from your disc image.", "This happens only once."};
                j->shown = (int)(j->done * 100 / j->total);
                if (!show(l, 3, j->shown)) { fclose(f); j->error = ""; return 0; }
            }
        }
        if (!f || fclose(f) || !ok) { j->error = errno == ENOSPC ? "There is not enough free space." : "The files could not be written here."; return 0; }
        i++;
    }
    return 1;
}
static void remove_all(const char* path) {      /* only ever called for our own game.new folder */
    char p[MAX_PATH];
    DIR* d = opendir(path);
    struct dirent* e;
    struct stat st;
    while (d && (e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (snprintf(p, sizeof p, "%s/%s", path, e->d_name) >= (int)sizeof p) continue;
        if (!lstat(p, &st) && S_ISDIR(st.st_mode)) remove_all(p);
        else unlink(p);
    }
    if (d) closedir(d);
    rmdir(path);
}
/* NULL when it worked, "" when the player stopped it */
static const char* extract(const char* image, const char* to) {
    static Disc d;
    static unsigned char boot[0x440], head[0x100];
    unsigned char *dol = NULL, *fst = NULL;
    unsigned i, dol_off, fst_off, fst_size, dol_size = 0;
    char tmp[MAX_PATH], path[MAX_PATH + 20], hex[41];
    Job j;
    memset(&j, 0, sizeof j);
    if (!disc_open(&d, image, boot)) return "That file is not a GameCube disc image.";
    dol_off = be32(boot + 0x420);
    fst_off = be32(boot + 0x424);
    fst_size = be32(boot + 0x428);
    snprintf(tmp, sizeof tmp, "%s.new", to);
    remove_all(tmp);
    if (!disc_read(&d, dol_off, head, sizeof head) || fst_size < 12 || fst_size > 16u << 20) { j.error = "The disc image is damaged."; goto end; }
    for (i = 0; i < 18; i++) if (be32(head + i * 4) + be32(head + 0x90 + i * 4) > dol_size) dol_size = be32(head + i * 4) + be32(head + 0x90 + i * 4);
    if (dol_size > 32u << 20) { j.error = "The disc image is damaged."; goto end; }
    dol = (unsigned char*)malloc(dol_size + 1);
    fst = (unsigned char*)malloc(fst_size + 1);
    if (!disc_read(&d, dol_off, dol, dol_size) || !disc_read(&d, fst_off, fst, fst_size)) { j.error = "The disc image is damaged or cut short."; goto end; }
    sha1(dol, dol_size, hex);
    if (strcmp(hex, DOL_SHA1) && !getenv("GDL_TEST_DISC")) { j.error = "This is another edition of the disc. The game needs the USA disc, revision 1."; goto end; }
    j.d = &d;
    j.fst = fst;
    j.size = fst_size;
    j.n = be32(fst + 8);
    j.shown = -1;
    if (j.n < 2 || (unsigned long long)j.n * 12 > fst_size) { j.error = "The disc image is damaged."; goto end; }
    for (i = 1; i < j.n; i++) if (fst[i * 12] == 0) j.total += be32(fst + i * 12 + 8);
    if (!j.total) j.total = 1;
    mkdir(tmp, 0755);
    snprintf(path, sizeof path, "%s/sys", tmp);
    mkdir(path, 0755);
    snprintf(path, sizeof path, "%s/sys/main.dol", tmp);
    if (!write_file(path, dol, dol_size)) { j.error = "The files could not be written here."; goto end; }
    snprintf(path, sizeof path, "%s/files", tmp);
    mkdir(path, 0755);
    if (copy_out(&j, 1, j.n, path) && rename(tmp, to)) j.error = "The game folder could not be replaced. Is there an unfinished \"game\" folder?";
end:
    if (j.error) remove_all(tmp);
    free(dol);
    free(fst);
    fclose(d.f);
    return j.error;
}

/* ---- finding an image ---- */
static int other_kind;      /* a picture of the disc in a format this can't read was seen */
static int is_ours(const char* path) {
    static Disc d;
    static unsigned char boot[0x440];
    if (!disc_open(&d, path, boot)) return 0;
    fclose(d.f);
    return !memcmp(boot, GAME_ID, 6);
}
static int look_in(const char* folder, char* out, int size) {
    DIR* d = opendir(folder);
    struct dirent* e;
    int found = 0;
    while (d && !found && (e = readdir(d)) != NULL) {
        const char* x = strrchr(e->d_name, '.');
        if (!x || e->d_name[0] == '.') continue;
        if (!strcasecmp(x, ".rvz") || !strcasecmp(x, ".gcz") || !strcasecmp(x, ".wia"))
            other_kind |= strcasestr(e->d_name, "gauntlet") != NULL;
        if (strcasecmp(x, ".iso") && strcasecmp(x, ".gcm") && strcasecmp(x, ".ciso")) continue;
        if (snprintf(out, (size_t)size, "%s/%s", folder, e->d_name) < size) found = is_ours(out);
    }
    if (d) closedir(d);
    return found;
}
static int look_roms(const char* base, char* out, int size) {   /* and where EmuDeck and others keep GameCube games */
    static const char* const sub[] = {"", "/roms/gc", "/roms/gamecube", "/Emulation/roms/gc", "/Emulation/roms/gamecube", "/Games", "/ROMs/gc"};
    char p[MAX_PATH];
    int i;
    for (i = 0; i < (int)(sizeof sub / sizeof sub[0]); i++) {
        if (snprintf(p, sizeof p, "%s%s", base, sub[i]) >= (int)sizeof p) continue;
        if (look_in(p, out, size)) return 1;
    }
    return 0;
}
static int look_below(const char* folder, char* out, int size) {    /* the folders in it, one level */
    char p[MAX_PATH];
    DIR* d = opendir(folder);
    struct dirent* e;
    int found = 0;
    while (d && !found && (e = readdir(d)) != NULL)
        if (e->d_name[0] != '.' && snprintf(p, sizeof p, "%s/%s", folder, e->d_name) < (int)sizeof p) found = look_in(p, out, size);
    if (d) closedir(d);
    return found;
}
static int find_image(char* out, int size) {
    static const char* const home_sub[] = {"/Downloads", "/Desktop", "/Documents", ""};
    const char* home = getenv("HOME");
    char p[MAX_PATH];
    int i, level;
    other_kind = 0;
    if (look_in(unix_exe_dir(), out, size)) return 1;
    snprintf(p, sizeof p, "%s..", unix_exe_dir());
    if (look_in(p, out, size)) return 1;
    for (i = 0; home && i < 4; i++) {
        snprintf(p, sizeof p, "%s%s", home, home_sub[i]);
        if (look_roms(p, out, size) || (i < 3 && look_below(p, out, size))) return 1;
    }
    /* SD cards and USB drives: /run/media/<name> and /run/media/<user>/<name> */
    for (level = 0; level < 2; level++) {
        const char* user = getenv("USER");
        DIR* d;
        struct dirent* e;
        int found = 0;
        if (level) snprintf(p, sizeof p, "/run/media/%s", user ? user : "deck");
        else snprintf(p, sizeof p, "/run/media");
        d = opendir(p);
        while (d && !found && (e = readdir(d)) != NULL) {
            char q[MAX_PATH];
            if (e->d_name[0] == '.' || snprintf(q, sizeof q, "%s/%s", p, e->d_name) >= (int)sizeof q) continue;
            found = look_roms(q, out, size) || look_below(q, out, size);
        }
        if (d) closedir(d);
        if (found) return 1;
    }
    return 0;
}

/* ---- the parts of main.dol ---- */
static void read_dol(const char* game) {
    char path[MAX_PATH + 20];
    unsigned char* d;
    long n;
    int i, k;
    FILE* f;
    snprintf(path, sizeof path, "%s/sys/main.dol", game);
    f = fopen(path, "rb");
    if (!f) goto bad;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    d = (unsigned char*)malloc((size_t)n + 1);
    n = (long)fread(d, 1, (size_t)n, f);
    fclose(f);
    if (n < 0x100) goto bad;
    for (k = 0; k < 3; k++) {
        for (i = 0; i < 18; i++) {      /* 7 parts of code, 11 of data: where in the file, the address, the length */
            unsigned off = be32(d + i * 4), start = be32(d + 0x48 + i * 4), len = be32(d + 0x90 + i * 4), at = s_assets[k].addr - start;
            if (s_assets[k].addr < start || at + s_assets[k].size > len || (unsigned long long)off + at + s_assets[k].size > (unsigned long long)n) continue;
            memcpy(s_assets[k].to, d + off + at, s_assets[k].size);
            break;
        }
        if (i == 18) goto bad;
    }
    free(d);
    return;
bad:
    {
        char msg[MAX_PATH + 120];
        snprintf(msg, sizeof msg, "The game's program was not found or is damaged:\n%s\nDelete the \"game\" folder to copy the disc again.", path);
        fprintf(stderr, "%s\n", msg);
        if (!s_silent) MessageBoxA(NULL, msg, "Gauntlet Dark Legacy", MB_ICONERROR);
        exit(1);
    }
}

/* on a Steam Deck the first start fills its whole screen */
static void first_settings(const char* dir) {
    char path[MAX_PATH + 20], name[64] = "";
    FILE* f;
    if (!getenv("SteamDeck") && !getenv("SteamGamepadUI")) {
        f = fopen("/sys/devices/virtual/dmi/id/product_name", "rb");
        if (f) { if (!fgets(name, sizeof name, f)) name[0] = 0; fclose(f); }
        if (strncmp(name, "Jupiter", 7) && strncmp(name, "Galileo", 7)) return;
        setenv("SteamDeck", "1", 1);        /* started without Steam: pad.c asks for it too */
    }
    setenv("GDL_LOG", "1", 0);      /* while the Deck version is being tested: gdl.log says which of the controls sent what */
    snprintf(path, sizeof path, "%s/graphics.ini", dir);
    f = fopen(path, "rb");
    if (f) { fclose(f); return; }
    f = fopen(path, "wb");
    if (!f) return;
    fputs("[Graphics]\r\nDisplayMode=1\r\nWindowWidth=1280\r\nWindowHeight=800\r\n", f);
    fclose(f);
}

/* ---- the launcher's setup ----
 * gauntlet_dl -setup <folder> [-disc <image>]: puts the game together there, from this program and the player's disc image.
 * Safe to run again: the disc is only copied when its files aren't there or not whole, and saves and .ini files are never
 * touched. Progress lines are "[ 42%] text | time left", problems "error: text", as setup.ps1 has them. */
#include "game_version.h"
static void fail(const char* text) {
    printf("error: %s\n", text);
    fflush(stdout);
    exit(1);
}
static unsigned char* read_all(const char* path, size_t* n) {
    FILE* f = fopen(path, "rb");
    struct stat st;
    unsigned char* d = NULL;
    if (f && !fstat(fileno(f), &st) && (d = (unsigned char*)malloc((size_t)st.st_size + 1)) != NULL) {
        *n = (size_t)st.st_size;
        if (fread(d, 1, *n, f) != *n) { free(d); d = NULL; }
    }
    if (f) fclose(f);
    return d;
}
/* a file into the game folder, whole or not at all */
static void put(const char* dir, const char* name, const void* d, size_t n, int mode) {
    char path[MAX_PATH + 80], tmp[MAX_PATH + 90];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    snprintf(tmp, sizeof tmp, "%s.new", path);
    if (!write_file(tmp, d, n) || chmod(tmp, (mode_t)mode) || rename(tmp, path)) {
        unlink(tmp);
        fail(errno == ENOSPC ? "There is not enough free space." : "The game folder can't be written to. Choose another one.");
    }
}
static int whole_game(const char* game) {
    char p[MAX_PATH + 40], hex[41];
    struct stat st;
    size_t n;
    unsigned char* d;
    snprintf(p, sizeof p, "%s/files/check.txt", game);
    if (stat(p, &st)) return 0;
    snprintf(p, sizeof p, "%s/sys/main.dol", game);
    d = read_all(p, &n);
    if (!d) return 0;
    sha1(d, n, hex);
    free(d);
    return !strcmp(hex, DOL_SHA1) || getenv("GDL_TEST_DISC") != NULL;
}
static void make_folders(char* path) {      /* and those above it */
    char* p;
    for (p = path + 1; *p; p++)
        if (*p == '/') { *p = 0; mkdir(path, 0755); *p = '/'; }
    if (mkdir(path, 0755) && errno != EEXIST) fail("The game folder can't be made. Choose another one.");
}
static void setup_tool(const char* folder, const char* disc) {
#ifdef __APPLE__
    static const char* const parts[] = {"gauntlet_dl", "prompts.png", "Inter-Bold.ttf", "lib/libSDL2-2.0.0.dylib"};
#else
    static const char* const parts[] = {"gauntlet_dl", "prompts.png", "Inter-Bold.ttf"};
#endif
    char dir[MAX_PATH], p[MAX_PATH + 40], old[MAX_PATH + 40], a[MAX_PATH], b[MAX_PATH];
    const char* e;
    struct stat st;
    int i, same;
    s_told = 1;
    printf("[  0%%] Checking the setup files\n");
    fflush(stdout);
    if (snprintf(dir, sizeof dir, "%s", folder) >= (int)sizeof dir - 40) fail("The game folder's path is too long.");
    for (i = (int)strlen(dir); i > 1 && dir[i - 1] == '/';) dir[--i] = 0;
    make_folders(dir);
    same = realpath(dir, a) && realpath(unix_exe_dir(), b) && !strcmp(a, b);
    snprintf(p, sizeof p, "%s/game", dir);
    if (!whole_game(p)) {
        if (!disc || !disc[0]) fail("No disc chosen.");
        if (stat(disc, &st)) fail("The disc image is not there any more. Choose it again.");
        snprintf(old, sizeof old, "%s/game.old", dir);
        if (!stat(p, &st) && rename(p, old)) fail("The unfinished \"game\" folder is in the way. Move it out of the game folder.");
        e = extract(disc, p);
        if (e) {
            if (!stat(old, &st) && rename(old, p)) {}
            fail(e[0] ? e : "Stopped.");
        }
        remove_all(old);
    } else {
        printf("The game's files are there already.\n");
    }
    printf("[ 92%%] Putting the game together\n");
    fflush(stdout);
    snprintf(p, sizeof p, "%s/lib", dir);
    if (sizeof parts / sizeof parts[0] > 3) mkdir(p, 0755);
    for (i = 0; !same && i < (int)(sizeof parts / sizeof parts[0]); i++) {
        size_t n;
        unsigned char* d;
        snprintf(p, sizeof p, "%s%s", unix_exe_dir(), parts[i]);
        d = read_all(p, &n);
        if (!d) fail("The launcher's folder is not complete. Extract the whole release again.");
        put(dir, parts[i], d, n, i ? 0644 : 0755);
        free(d);
    }
    snprintf(p, sizeof p, "%s/save", dir);
    mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/save/heroes", dir);       /* so old saves can be put there before the first start */
    mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/setup-files", dir);
    mkdir(p, 0755);
    if (disc && disc[0]) put(dir, "setup-files/disc.txt", disc, strlen(disc), 0644);
    first_settings(dir);        /* before the launcher's pages write into graphics.ini */
    put(dir, "version.txt", GAME_VERSION, strlen(GAME_VERSION), 0644);
    put(dir, ".made-by-setup", "setup\n", 6, 0644);
    printf("[100%%] The game is ready to play\n");
    exit(0);
}

void unix_setup(void) {
    char game[MAX_PATH], path[MAX_PATH + 20], image[MAX_PATH];
    const char *given = unix_arg_value("-game"), *error = NULL;
    struct stat st;
    if (unix_arg_value("-setup")) setup_tool(unix_arg_value("-setup"), unix_arg_value("-disc"));
    if (unix_has_arg("-finddisc")) {        /* the launcher asks which image is there */
        if (!find_image(image, sizeof image)) exit(1);
        printf("%s\n", image);
        exit(0);
    }
    s_silent = unix_has_arg("-headless");
    if (given) {                    /* .../files, as the game wants it */
        char* p;
        snprintf(game, sizeof game, "%s", given);
        while (strlen(game) > 1 && game[strlen(game) - 1] == '/') game[strlen(game) - 1] = 0;
        p = strrchr(game, '/');
        if (p) *p = 0; else strcpy(game, "..");
        read_dol(game);
        return;
    }
    if (!s_silent) first_settings(unix_exe_dir());
    snprintf(game, sizeof game, "%sgame", unix_exe_dir());
    snprintf(path, sizeof path, "%s/files/check.txt", game);
    while (stat(path, &st)) {
        const char* l[8];
        char line[MAX_PATH + 20];
        int n = 0, i, go = 1;
        if (find_image(image, sizeof image)) {
            rmdir(game);            /* an empty one is in the way */
            error = extract(image, game);
            if (!error) break;
            if (!error[0]) exit(0);
        }
        snprintf(line, sizeof line, "%s", unix_exe_dir());
        l[n++] = "Gauntlet: Dark Legacy";
        if (error) { l[n++] = error; l[n++] = image; }
        else {
            l[n++] = "The game needs your own disc image: the USA GameCube disc, revision 1";
            l[n++] = "(.iso, .gcm or .ciso). Copy it into this folder or into Downloads:";
            l[n++] = line;
            if (other_kind) l[n++] = "Found an .rvz or .gcz image. Convert it to .iso in Dolphin first.";
        }
        l[n++] = " ";
        l[n++] = "It is looked for again every few seconds. Esc or B leaves.";
        if (s_silent) { for (i = 0; i < n; i++) fprintf(stderr, "%s\n", l[i]); exit(1); }
        for (i = 0; i < 60 && go; i++) { go = show(l, n, -1); Sleep(50); }
        if (!go) exit(0);
        if (s_silent) exit(1);
        error = NULL;
    }
    unix_screen_close();
    read_dol(game);
}
