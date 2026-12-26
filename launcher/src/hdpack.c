/* The HD interface art (hdpack.h). The game reads every pack (.pak, "GDHD") in the folder and its subfolders, the first copy
 * of a picture counting (port/host/hdart.c), so this looks in the same places in the same order.
 *
 * Check: each file of the download is compared with its SHA-256. A checksum is remembered with the file's size and date in
 * gldata\hdart-check.txt, so an unchanged file is read only once. Other or changed packs are never refused: a player may
 * use art of their own.
 * Download: everything happens in "<folder>\.download" (the game skips names with a dot in front). The zip must match its
 * SHA-256 before it is opened, every file in it again after unpacking, and only then are the files renamed into place; a
 * rename that fails takes the others back. Names inside the zip only pick a line of the table below, they are never used
 * as paths. A player's changed file is kept beside the new one as "<name>.old".
 * What is there of the zip stays when the launcher closes or the connection breaks off, and the next download goes on
 * from it; Cancel, a full drive and a wrong checksum take it away. */
#include "app.h"
#include "hdpack.h"
#include "../third_party/stb_image.h"
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* a new version of the art: change these, HD_PAGE and the table together */
#ifndef HD_URL
#define HD_URL "https://archive.org/download/gauntlet-dl-native-hd-assets-v-1.0/GauntletDL-Native-HD-Assets-v1.0.zip"
#endif
#define ZIP_SIZE 82598134LL
#define ZIP_SHA "5e5dccfcefe0d3f8669aeb507b2f070c6246b296065b41334884477281794cd9"
typedef struct { const char *dir, *name; long long size; const char *sha; } Item;
static const Item items[] = {
    { "Hero Select", "ui_hd_hero_select.pak", 3152214, "cd2d83172b75dde3eb94bc95343ce3ef534eb9b717011998c9b77b3f34fbd038" },
    { "Interface", "ui_hd_interface.pak", 10874734, "238750276404fa96802a48d24069cc6d483f410f3b2b8bb134dfcf59dc2fe908" },
    { "Maps and Loading Pictures", "ui_hd_maps_castle_desert_mountain.pak", 23202884, "165ef9137bba3d4416008cf74012bb3ae074db79690d7f7e6e547767058c45da" },
    { "Maps and Loading Pictures", "ui_hd_maps_dream_ice.pak", 15984493, "2afcd8f068f268c4ff690328228e547043658516e0f3ff52dc7df28a6f81e058" },
    { "Maps and Loading Pictures", "ui_hd_maps_forest_temple_underworld.pak", 12464999, "37829e2764bd779fc16e1fd74d466f920d82492382674aa2e1e20e4903affbde" },
    { "Maps and Loading Pictures", "ui_hd_maps_province_battlefields.pak", 12598416, "8ebe6b04b8e3d7051e26b1aa0459ed6475e602d0063ebfabe5fd753812730b83" },
    { "Maps and Loading Pictures", "ui_hd_maps_sky.pak", 7053696, "a1214e20c03cd1c3d7c81ad9e39c35f24328a0d78b2aee1ae59a31373e6848c4" },
};
#define NITEMS (int)(sizeof items / sizeof items[0])
#define P2 (PATHMAX + 320)
#ifdef _WIN32
#define SEP "\\"
#else
#define SEP "/"
#endif

/* ---- SHA-256 ---- */
typedef struct { uint32_t h[8]; uint64_t n; unsigned char b[64]; } Sha;
static const uint32_t K256[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
static void sha_init(Sha *s) {
    static const uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    memcpy(s->h, h, sizeof h); s->n = 0;
}
#define ROR(x, n) ((x) >> (n) | (x) << (32 - (n)))
static void sha_block(Sha *s, const unsigned char *p) {
    uint32_t w[64], v[8]; int i;
    for (i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (; i < 64; i++) w[i] = w[i - 16] + w[i - 7] + (ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ w[i - 15] >> 3) + (ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ w[i - 2] >> 10);
    memcpy(v, s->h, sizeof v);
    for (i = 0; i < 64; i++) {
        uint32_t a = v[7] + (ROR(v[4], 6) ^ ROR(v[4], 11) ^ ROR(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K256[i] + w[i];
        uint32_t b = (ROR(v[0], 2) ^ ROR(v[0], 13) ^ ROR(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 7 * sizeof v[0]); v[4] += a; v[0] = a + b;
    }
    for (i = 0; i < 8; i++) s->h[i] += v[i];
}
static void sha_add(Sha *s, const void *d, size_t n) {
    const unsigned char *p = d; size_t at = s->n & 63; s->n += n;
    if (at) { size_t k = 64 - at < n ? 64 - at : n; memcpy(s->b + at, p, k); p += k; n -= k; if (at + k < 64) return; sha_block(s, s->b); }
    for (; n >= 64; p += 64, n -= 64) sha_block(s, p);
    memcpy(s->b, p, n);
}
static void sha_hex(Sha *s, char out[65]) {
    uint64_t bits = s->n * 8; unsigned char pad[72] = { 0x80 }; int n = 64 - (int)((s->n + 8) & 63);
    for (int i = 0; i < 8; i++) pad[n + i] = (unsigned char)(bits >> (56 - 8 * i));
    sha_add(s, pad, n + 8);
    for (int i = 0; i < 8; i++) snprintf(out + i * 8, 9, "%08x", (unsigned)s->h[i]);
}

/* ---- the worker: one thread at a time. Its own fields until `running` is 0 again, then hd_poll takes them over ---- */
static struct {
    atomic_int running, cancel, phase; atomic_llong done, total;
    int started, download, again;
    char folder[PATHMAX], install[PATHMAX];
    HdInfo info; char note[400]; int bad;
} w;
static struct { int on, again; char folder[PATHMAX], install[PATHMAX]; } next;   /* the check to make after the running one */
static HdInfo g_info; static char g_note[400]; static int g_bad; static char g_cache[PATHMAX + 32];

static int same(const char *a, const char *b) {                                 /* names, whatever their case (ASCII) */
    for (; *a && *b; a++, b++) { int x = *a, y = *b; if (x >= 'A' && x <= 'Z') x += 32; if (y >= 'A' && y <= 'Z') y += 32; if (x != y) return 0; }
    return *a == *b;
}
static int item_of(const char *name) { for (int i = 0; i < NITEMS; i++) if (same(items[i].name, name)) return i; return -1; }

typedef struct { char path[NITEMS][P2]; long long size[NITEMS], time[NITEMS]; int extra; } Found;
static int is_pack(const char *path) { char h[4] = { 0 }; FILE *f = fopen(path, "rb"); if (!f) return 0; int ok = fread(h, 1, 4, f) == 4 && !memcmp(h, "GDHD", 4); fclose(f); return ok; }
/* depth levels of subfolders, in the game's order; only: a name's beginning, or NULL; stop: gives up once it is set */
static void scan(const char *dir, int depth, const char *only, Found *f, atomic_int *stop) {
    PlatFile *e = NULL; int n = plat_list(dir, &e);
    for (int sub = 0; sub <= (depth > 0); sub++) for (int i = 0; i < n && !*stop; i++) {
        char p[P2]; size_t L = strlen(e[i].name);
        if (e[i].dir != sub || e[i].name[0] == '.' || (size_t)snprintf(p, sizeof p, "%s" SEP "%s", dir, e[i].name) >= sizeof p) continue;
        if (sub) { scan(p, depth - 1, only, f, stop); continue; }
        if (L < 5 || !same(e[i].name + L - 4, ".pak") || (only && strncmp(e[i].name, only, strlen(only)))) continue;
        int k = item_of(e[i].name);
        if (k < 0) f->extra += is_pack(p);
        else if (!f->path[k][0]) { snprintf(f->path[k], P2, "%s", p); f->size[k] = e[i].size; f->time[k] = e[i].time; }
    }
    free(e);
}
static int found_any(const Found *f) { if (f->extra) return 1; for (int i = 0; i < NITEMS; i++) if (f->path[i][0]) return 1; return 0; }
static void default_dir(const char *install, char *out, int cap) { snprintf(out, cap, "%s" SEP HD_DIR, install); }

static int sha_file(const char *path, char out[65]) {
    static unsigned char b[1 << 18]; Sha s; size_t n; FILE *f = fopen(path, "rb"); if (!f) return 0;
    sha_init(&s); while (!w.cancel && (n = fread(b, 1, sizeof b, f)) > 0) { sha_add(&s, b, n); w.done += (long long)n; }
    int ok = !ferror(f) && !w.cancel; fclose(f); sha_hex(&s, out); return ok;
}
/* the remembered checksums: "<size> <date> <sha> <path>" lines */
typedef struct { long long size, time; char sha[65], path[P2]; } Known;
static int cache_read(Known *k, int max) {
    char l[P2 + 160]; int n = 0, at; FILE *f = fopen(g_cache, "rb"); if (!f) return 0;
    while (n < max && fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; at = 0;
        if (sscanf(l, "%lld %lld %64s %n", &k[n].size, &k[n].time, k[n].sha, &at) == 3 && at && l[at]) snprintf(k[n++].path, P2, "%s", l + at); }
    fclose(f); return n;
}
static void judge(const Found *f, int again, HdInfo *r) {
    static Known old[NITEMS], now[NITEMS]; int nold = again ? 0 : cache_read(old, NITEMS), n = 0, fresh = 0; const char *sha[NITEMS] = { 0 };
    long long total = 0; r->extra = f->extra;
    for (int i = 0; i < NITEMS; i++) if (f->path[i][0] && f->size[i] == items[i].size) {        /* another size: changed, no need to read it */
        for (int k = 0; k < nold; k++) if (old[k].size == f->size[i] && old[k].time == f->time[i] && !strcmp(old[k].path, f->path[i])) sha[i] = old[k].sha;
        if (!sha[i]) total += f->size[i]; }
    w.done = 0; w.total = total;
    for (int i = 0; i < NITEMS && !w.cancel; i++) {
        if (!f->path[i][0]) { r->missing++; continue; }
        if (f->size[i] != items[i].size) { r->changed++; continue; }
        Known *k = &now[n]; k->size = f->size[i]; k->time = f->time[i]; snprintf(k->path, P2, "%s", f->path[i]);
        if (sha[i]) snprintf(k->sha, 65, "%s", sha[i]);
        else if (!sha_file(f->path[i], k->sha)) { r->changed++; continue; }                     /* can't be read: the game can't either */
        else fresh = 1;
        n++; if (!strcmp(k->sha, items[i].sha)) r->ok++; else r->changed++;
    }
    if (w.cancel) return;
    if (fresh) { FILE *o = fopen(g_cache, "wb"); if (o) { for (int i = 0; i < n; i++) fprintf(o, "%lld %lld %s %s\n", now[i].size, now[i].time, now[i].sha, now[i].path); fclose(o); } }
    r->state = r->changed ? HD_CHANGED : r->ok == NITEMS ? HD_VALID : r->ok ? HD_PARTIAL : r->extra ? HD_OWN : HD_NONE;
}
static void check(int again) {
    static Found f; HdInfo r = { HD_NONE }; char d[P2]; memset(&f, 0, sizeof f);
    w.phase = HD_CHECKING; w.done = w.total = 0;
    r.gone = !plat_exists(w.folder); if (!r.gone) scan(w.folder, 3, NULL, &f, &w.cancel);
    default_dir(w.install, d, sizeof d);
    if (!found_any(&f) && strcmp(d, w.folder)) { scan(d, 3, NULL, &f, &w.cancel); if (found_any(&f)) r.where = HD_DEFAULT; }
    if (!found_any(&f)) { scan(w.install, 0, "ui_hd", &f, &w.cancel); if (found_any(&f)) r.where = HD_LOOSE; }
    judge(&f, again, &r);
    snprintf(d, sizeof d, "%s" SEP ".download" SEP "pack.zip", w.folder); FILE *z = fopen(d, "rb");
    if (z) { if (!fseek(z, 0, SEEK_END)) r.part = ftell(z); fclose(z); }
    w.info = r;
}

/* ---- download ---- */
static struct { FILE *f; Sha sha; long long got; int status, wrote, came, old, keep; } dl;  /* came: something arrived this time; old: a part from an earlier time is in it; keep: the zip stays for the next time */
static atomic_int closing;                                                      /* cancelled because the launcher closes */
static int dl_sink(const void *d, int n) {
    if (w.cancel) return 0;
    if (dl.status != 206 && dl.got && !dl.wrote) {                              /* the server starts over instead of going on */
        if (fseek(dl.f, 0, SEEK_SET)) return 0;
        dl.got = 0; dl.old = 0; sha_init(&dl.sha); }
    dl.wrote = dl.came = 1;
    if (dl.got + n > ZIP_SIZE) { dl.got = ZIP_SIZE + 1; return 0; }              /* not the file we want: stop */
    if (fwrite(d, 1, n, dl.f) != (size_t)n) { dl.wrote = -1; return 0; }
    sha_add(&dl.sha, d, n); dl.got += n; w.done = dl.got; return 1;
}
static int fail(const char *text) { if (!w.note[0]) snprintf(w.note, sizeof w.note, "%s", text); w.bad = 1; return 0; }
#define NOTHING " Nothing was installed."
#define GOES_ON " Nothing was installed yet. The next download goes on from here."
static int fetch(const char *zip) {
    static unsigned char b[1 << 16]; size_t n;
    memset(&dl, 0, sizeof dl); sha_init(&dl.sha); w.done = 0; w.total = ZIP_SIZE;
    if ((dl.f = fopen(zip, "r+b"))) {                                           /* the part that is there already counts for the checksum too */
        while (!w.cancel && dl.got <= ZIP_SIZE && (n = fread(b, 1, sizeof b, dl.f)) > 0) { sha_add(&dl.sha, b, n); dl.got += (long long)n; }
        if (w.cancel) { fclose(dl.f); dl.keep = closing; return 0; }
        if (ferror(dl.f) || dl.got > ZIP_SIZE || fseek(dl.f, 0, SEEK_END)) { fclose(dl.f); dl.f = NULL; }
        else { dl.old = dl.got > 0; w.done = dl.got; } }
    if (!dl.f) { dl.got = 0; w.done = 0; sha_init(&dl.sha); dl.f = fopen(zip, "wb"); }
    if (!dl.f) return fail("This folder can't be written to. Choose another one.");
    for (int tries = 0; dl.got < ZIP_SIZE && !w.cancel; ) {                      /* a connection that breaks off is taken up where it was */
        long long had = dl.got; dl.status = dl.wrote = 0;
        plat_http_get(HD_URL, dl.got, &dl.status, dl_sink);
        if (w.cancel || dl.wrote < 0 || dl.got > ZIP_SIZE) break;
        if (dl.got > had) tries = 0;
        if (dl.got >= ZIP_SIZE) break;
        if (++tries >= 3 || (dl.status >= 400 && dl.status < 500)) break;
        for (int i = 0; i < tries * 20 && !w.cancel; i++) plat_sleep(100);
    }
    int full = dl.wrote < 0; if (fclose(dl.f)) full = 1;
    if (w.cancel) { dl.keep = closing && !full; return 0; }
    char sha[65]; sha_hex(&dl.sha, sha);
    if (full) return fail("The download couldn't be saved: the drive may be full." NOTHING);
    if (dl.got < ZIP_SIZE) {
        char t[300]; const char *so = dl.got ? GOES_ON : NOTHING; dl.keep = dl.got > 0;
        if (dl.status >= 400) snprintf(t, sizeof t, "The Internet Archive answered with error %d. It may be busy: try again later, or get the file from its web page.%s", dl.status, so);
        else snprintf(t, sizeof t, "%s%s", dl.came ? "The connection broke off and didn't come back. Try again later, or get the file from its web page."
                                                   : "The Internet Archive can't be reached. It may be down, or this PC is offline. Try again later, or use its web page.", so);
        return fail(t); }
    if ((dl.got > ZIP_SIZE || strcmp(sha, ZIP_SHA)) && dl.old) { remove(zip); return fetch(zip); }   /* the older part may be the bad one: once more, from the start */
    if (dl.got > ZIP_SIZE || strcmp(sha, ZIP_SHA)) return fail("The download isn't the expected file (its checksum is different)." NOTHING);
    dl.keep = 1; return 1;                                                      /* a good zip stays until it is installed */
}
static unsigned le(const unsigned char *p, int n) { unsigned v = 0; while (n--) v = v << 8 | p[n]; return v; }
static void part_name(char *out, const char *tmp, int i) { snprintf(out, P2, "%s" SEP "%d.new", tmp, i); }
/* one file of the zip (method 0 stored or 8 deflate) into tmp\<i>.new */
static int unpack_one(FILE *z, unsigned at, int method, unsigned csize, unsigned size, const char *out, char sha[65]) {
    unsigned char h[30]; int ok = 0; char *c = malloc(csize + 1), *d = malloc(size + 1);
    if (c && d && !fseek(z, (long)at, SEEK_SET) && fread(h, 1, 30, z) == 30 && !memcmp(h, "PK\3\4", 4) && !fseek(z, (long)(le(h + 26, 2) + le(h + 28, 2)), SEEK_CUR) && fread(c, 1, csize, z) == csize) {
        if (method == 0 && csize == size) { memcpy(d, c, size); ok = 1; }
        else if (method == 8) ok = stbi_zlib_decode_noheader_buffer(d, (int)size, c, (int)csize) == (int)size; }
    if (ok) { Sha s; sha_init(&s); sha_add(&s, d, size); sha_hex(&s, sha);
        FILE *f = fopen(out, "wb"); ok = f && fwrite(d, 1, size, f) == size; if (f && fclose(f)) ok = 0; }
    free(c); free(d); return ok;
}
static int unpack(const char *zip, const char *tmp) {                           /* items 0.., and NITEMS: README.txt */
    static unsigned char dir[65536]; unsigned char e[22]; char want[P2], name[256], p[P2], sha[65]; int have[NITEMS + 1] = { 0 };
    FILE *z = fopen(zip, "rb"); int ok = z && !fseek(z, -22, SEEK_END) && fread(e, 1, 22, z) == 22 && !memcmp(e, "PK\5\6", 4);
    unsigned n = 0, size = 0, at = 0;
    if (ok) { n = le(e + 10, 2); size = le(e + 12, 4); ok = size <= sizeof dir && !fseek(z, (long)le(e + 16, 4), SEEK_SET) && fread(dir, 1, size, z) == size; }
    w.done = 0; w.total = n;
    for (unsigned k = 0; ok && k < n && !w.cancel; k++) {
        const unsigned char *c = dir + at; if (at + 46 > size || memcmp(c, "PK\1\2", 4)) { ok = 0; break; }
        unsigned L = le(c + 28, 2); if (at + 46 + L > size) { ok = 0; break; }
        snprintf(name, sizeof name, "%.*s", (int)L, (const char *)c + 46); at += 46 + L + le(c + 30, 2) + le(c + 32, 2);
        for (int i = 0; i <= NITEMS; i++) {
            if (i < NITEMS) snprintf(want, sizeof want, HD_DIR "/%s/%s", items[i].dir, items[i].name); else snprintf(want, sizeof want, HD_DIR "/README.txt");
            if (strcmp(name, want) || le(c + 24, 4) > 64u << 20 || le(c + 20, 4) > 64u << 20) continue;
            part_name(p, tmp, i);
            ok = unpack_one(z, le(c + 42, 4), (int)le(c + 10, 2), le(c + 20, 4), le(c + 24, 4), p, sha) && (i == NITEMS || !strcmp(sha, items[i].sha));
            have[i] = ok; break; }
        w.done++;
    }
    if (z) fclose(z);
    if (w.cancel) return 0;
    for (int i = 0; i < NITEMS; i++) if (!have[i]) ok = 0;
    return ok ? 1 : fail("The download couldn't be unpacked: the drive may be full." NOTHING);
}
static int put_in_place(const char *tmp, int *kept) {
    static Found f; static char to[NITEMS][P2], old[NITEMS][P2]; char p[P2], sha[65]; int state[NITEMS] = { 0 }, ok = 1, i;   /* 1: the old one is aside, 2: the new one is in */
    memset(&f, 0, sizeof f); memset(old, 0, sizeof old); scan(w.folder, 3, NULL, &f, &w.cancel); w.done = w.total = 0;
    for (i = 0; i < NITEMS && ok; i++) {                                        /* a file of the same name is replaced where the game finds it */
        if (f.path[i][0]) {
            snprintf(to[i], P2, "%s", f.path[i]);
            if (f.size[i] == items[i].size && sha_file(to[i], sha) && !strcmp(sha, items[i].sha)) continue;
            if (w.cancel) { ok = 0; break; }
            for (int k = 1; k < 100; k++) { snprintf(old[i], P2, k == 1 ? "%.*s.old" : "%.*s.old%d", P2 - 12, to[i], k); if (!plat_exists(old[i])) break; }
            if (!plat_rename(to[i], old[i])) { ok = 0; break; }
            state[i] = 1;
        } else { snprintf(p, sizeof p, "%s" SEP "%s", w.folder, items[i].dir); plat_mkdir(p); snprintf(to[i], P2, "%.*s" SEP "%s", P2 - 80, p, items[i].name); }
        part_name(p, tmp, i); if (!plat_rename(p, to[i])) { ok = 0; break; }
        state[i] |= 2;
    }
    for (i = 0; i < NITEMS; i++) {
        if (!ok) { if (state[i] & 2) remove(to[i]); if (state[i] & 1) plat_rename(old[i], to[i]); }
        else if (state[i] & 1) ++*kept; }
    if (!ok) { for (i = 0; i < NITEMS; i++) { snprintf(p, sizeof p, "%s" SEP "%s", w.folder, items[i].dir); plat_rmdir(p); }   /* (empty ones only) */
        return fail("The files in the folder can't be replaced. Close the game and try again." NOTHING); }
    char readme[P2]; snprintf(readme, sizeof readme, "%s" SEP "README.txt", w.folder); part_name(p, tmp, NITEMS);
    if (!plat_exists(readme)) plat_rename(p, readme);
    return 1;
}
/* makes the folder and those above it; made: how many were new */
static int make_dirs(const char *dir, int *made) {
    char up[PATHMAX]; if (plat_exists(dir)) return 1;
    snprintf(up, sizeof up, "%s", dir); char *a = strrchr(up, '/'), *b = strrchr(up, '\\'); if (b > a) a = b;
    if (a && a > up && a[-1] != ':') { *a = 0; if (!make_dirs(up, made)) return 0; }
    if (!plat_mkdir(dir)) return 0;
    ++*made; return 1;
}
static void clean(const char *tmp, int keep) {                                  /* keep: the zip stays, and with it the folder */
    char p[P2]; snprintf(p, sizeof p, "%s" SEP "pack.zip", tmp); if (!keep) remove(p);
    for (int i = 0; i <= NITEMS; i++) { part_name(p, tmp, i); remove(p); }
    plat_rmdir(tmp);
}
static void download(void) {
    char tmp[PATHMAX + 32], zip[PATHMAX + 64]; int made = 0, ok, kept = 0;
    long long need = ZIP_SIZE + (8 << 20); for (int i = 0; i < NITEMS; i++) need += items[i].size;
    snprintf(tmp, sizeof tmp, "%s" SEP ".download", w.folder); snprintf(zip, sizeof zip, "%s" SEP "pack.zip", tmp);
    w.phase = HD_DOWNLOADING;
    memset(&dl, 0, sizeof dl); ok = make_dirs(w.folder, &made); clean(tmp, 1);
    if (ok) ok = plat_mkdir(tmp);
    if (!ok) fail("This folder can't be made or written to. Is its drive there? Choose another one.");
    else { long long room = plat_free_space(tmp); FILE *z = fopen(zip, "rb");
        if (z) { if (!fseek(z, 0, SEEK_END) && ftell(z) <= ZIP_SIZE) need -= ftell(z); fclose(z); dl.keep = 1; }
        if (room >= 0 && room < need) { char t[120]; snprintf(t, sizeof t, "Not enough room on that drive: it needs %lld MB free." NOTHING, need / 1000000 + 1); ok = fail(t); } }
    if (ok) ok = fetch(zip);
    if (ok) { w.phase = HD_UNPACKING; ok = unpack(zip, tmp); }
    if (ok && !w.cancel) { w.phase = HD_VERIFYING; ok = put_in_place(tmp, &kept); }
    clean(tmp, dl.keep && !ok);
    if (!ok) { char d[PATHMAX]; snprintf(d, sizeof d, "%s", w.folder);          /* the folders made for it go again */
        while (made-- > 0 && plat_rmdir(d)) { char *a = strrchr(d, '/'), *b = strrchr(d, '\\'); if (b > a) a = b; if (!a) break; *a = 0; } }
    if (ok && !w.bad) snprintf(w.note, sizeof w.note, kept ? "Installed. The files that were different (%d) are kept beside the new ones, with .old at the end of their names." : "Installed.", kept);
    else if (w.cancel && !w.bad) snprintf(w.note, sizeof w.note, "Download cancelled." NOTHING);
}
static void work(void) {
    if (w.download) { download(); w.cancel = 0; }
    check(w.again); w.running = 0; plat_wake();
}

/* ---- the UI's side ---- */
void hd_init(const char *datadir) { snprintf(g_cache, sizeof g_cache, "%s/hdart-check.txt", datadir); }
static int start(int dl_, int again, const char *folder, const char *install) {
    w.download = dl_; w.again = again; w.note[0] = 0; w.bad = 0; w.cancel = 0; w.done = w.total = 0; w.phase = dl_ ? HD_DOWNLOADING : HD_CHECKING; memset(&w.info, 0, sizeof w.info);
    snprintf(w.folder, sizeof w.folder, "%s", folder); snprintf(w.install, sizeof w.install, "%s", install);
    w.running = 1; w.started = 1;
    if (!plat_thread(work)) { w.running = 0; w.started = 0; w.phase = HD_IDLE; return 0; }
    return 1;
}
void hd_check(const char *folder, const char *install, int again) {
    if (!w.started) { start(0, again, folder, install); return; }
    if (!w.download && !again && !strcmp(folder, w.folder) && !strcmp(install, w.install)) return;   /* that one is being checked */
    next.on = 1; next.again = again; snprintf(next.folder, sizeof next.folder, "%s", folder); snprintf(next.install, sizeof next.install, "%s", install);
    if (!w.download) w.cancel = 1;
}
int hd_download(const char *folder, const char *install) {
    if (w.started && w.download) return 0;
    if (w.started) { w.cancel = 1; while (w.running) plat_sleep(5); w.started = 0; }
    next.on = 0; g_note[0] = 0; closing = 0; return start(1, 0, folder, install);
}
void hd_cancel(void) { if (w.started && w.download && w.phase == HD_DOWNLOADING) { w.cancel = 1; w.phase = HD_STOPPING; plat_http_cancel(); } }
void hd_stop(void) { next.on = 0; if (!w.started) return; closing = 1; w.cancel = 1; plat_http_cancel(); for (int i = 0; i < 400 && w.running; i++) { plat_sleep(20); if (w.phase == HD_CHECKING) w.cancel = 1; } }
void hd_poll(void) {
    if (!w.started || w.running) return;
    w.started = 0; w.phase = HD_IDLE;
    if (!w.cancel) g_info = w.info;
    if (w.download) { snprintf(g_note, sizeof g_note, "%s", w.note); g_bad = w.bad; }
    if (next.on) { next.on = 0; start(0, next.again, next.folder, next.install); }
}
int hd_phase(void) { return w.started ? w.phase : HD_IDLE; }
int hd_downloading(void) { return w.started && w.download && w.phase != HD_CHECKING; }
void hd_progress(long long *done, long long *total) { *done = w.done; *total = w.total; }
long long hd_size(void) { return ZIP_SIZE; }
int hd_files(void) { return NITEMS; }
const HdInfo *hd_info(void) { return &g_info; }
const char *hd_note(int *bad) { *bad = g_bad; return g_note; }
void hd_note_clear(void) { g_note[0] = 0; }

static int has_art(const char *dir) {                                           /* right in it or one folder down */
    atomic_int never = 0; Found *f = calloc(1, sizeof *f); if (!f) return 0;
    scan(dir, 1, NULL, f, &never); int any = found_any(f); free(f); return any;
}
/* the picked folder when it holds the art or has its name, else "HD Assets" in it: where the art is, or where it will go */
void hd_resolve(const char *picked, char *out, int cap) {
    char d[PATHMAX]; snprintf(d, sizeof d, "%s", picked); size_t L = strlen(d);
    while (L > 1 && (d[L - 1] == '\\' || d[L - 1] == '/')) d[--L] = 0;          /* "D:\" becomes "D:": the rest is always joined to it */
    char *a = strrchr(d, '/'), *b = strrchr(d, '\\'); if (b > a) a = b;
    if (a && same(a + 1, HD_DIR)) { snprintf(out, cap, "%s", d); return; }
    char in[P2]; snprintf(in, sizeof in, "%s" SEP HD_DIR, d);
    int own = !plat_exists(in) && d[L - 1] != ':' && has_art(d);
    snprintf(out, cap, "%s", own ? d : in);
}
