/* Gauntlet Dark Legacy support: find an install, and pull the launcher's art from the player's own game files.
 *
 * Disc format (see AGENTS.md 6.8 and code/mb/mb_model.c, pb_texture.c in the repository):
 *   objects.ngc  MODELHEADER (0xA0): Version 0xF00B000D at 0x40 (little-endian file; a swapped value means big-endian),
 *                romtex_cnt 0x48, texdef_cnt 0x50, romtexs 0x58, texdefs 0x60 (offsets from the file start).
 *                ROMTEX (0x40): Format 0x00, Flags 0x08 (0x100: no picture), TexBase 0x0C (offset into textures.ngc),
 *                Width 0x16, Height 0x18. TEXDEF (0x24): Name[30], s16 Index (the ROMTEX it names), Width, Height.
 *   textures.ngc GameCube texture data. Format >> 4 = type: 1, 2 = 4-bit colour index (palette 0x20 / 0x40 bytes before
 *                the pixels), 3, 4 = 8-bit colour index (0x200 / 0x400 bytes); 0 = 16-bit RGB5A3. Palettes are RGB5A3,
 *                pixels are in GameCube tiles (8x8 for 4-bit, 8x4 for 8-bit, 4x4 for 16-bit), all big-endian. */
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char *readall(const char *path, long *n) {
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *d = *n > 0 ? malloc(*n) : NULL;
    if (d && fread(d, 1, *n, f) != (size_t)*n) { free(d); d = NULL; }
    fclose(f); return d;
}
static unsigned be16(const unsigned char *p) { return p[0] << 8 | p[1]; }

/* where the game's files are, from the install folder */
static void files_dir(const char *install, char *out, int cap) { snprintf(out, cap, "%s/game/files", install); }

int gdl_find_install(const char *folder) {
    char p[PATHMAX + 96];
    snprintf(p, sizeof p, "%s/" GAME_EXE, folder);
    if (!plat_exists(p)) return 0;
    snprintf(p, sizeof p, "%s/game/files/check.txt", folder);
    if (!plat_exists(p)) return 0;
    snprintf(p, sizeof p, "%s/game/files/Gauntlet/TITLE/textures.ngc", folder);
    return plat_exists(p);
}

/* ---- one model folder (objects.ngc + textures.ngc) ---- */
typedef struct { unsigned char *obj, *tex; long nobj, ntex; int be; } Model;

static unsigned rd16(const Model *m, long off) { const unsigned char *p = m->obj + off; return m->be ? (unsigned)(p[0] << 8 | p[1]) : (unsigned)(p[1] << 8 | p[0]); }
static unsigned rd32(const Model *m, long off) {
    const unsigned char *p = m->obj + off;
    return m->be ? (unsigned)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3] : (unsigned)p[3] << 24 | p[2] << 16 | p[1] << 8 | p[0];
}

static void model_free(Model *m) { free(m->obj); free(m->tex); memset(m, 0, sizeof *m); }
static int model_open(Model *m, const char *files, const char *dir) {
    char p[PATHMAX + 96]; memset(m, 0, sizeof *m);
    snprintf(p, sizeof p, "%s/Gauntlet/%s/objects.ngc", files, dir); m->obj = readall(p, &m->nobj);
    snprintf(p, sizeof p, "%s/Gauntlet/%s/textures.ngc", files, dir); m->tex = readall(p, &m->ntex);
    if (!m->obj || !m->tex || m->nobj < 0xA0) { model_free(m); return 0; }
    const unsigned char *v = m->obj + 0x40;
    if (v[0] == 0x0D && v[1] == 0x00 && v[2] == 0x0B && v[3] == 0xF0) m->be = 0;
    else if (v[0] == 0xF0 && v[1] == 0x0B && v[2] == 0x00 && v[3] == 0x0D) m->be = 1;
    else { model_free(m); return 0; }
    return 1;
}

static uint32_t rgb5a3(unsigned v) {
    if (v & 0x8000) return RGBA(((v >> 10) & 31) * 255 / 31, ((v >> 5) & 31) * 255 / 31, (v & 31) * 255 / 31, 255);
    return RGBA(((v >> 8) & 15) * 17, ((v >> 4) & 15) * 17, (v & 15) * 17, ((v >> 12) & 7) * 255 / 7);
}

/* the picture a texture name stands for; w == 0 when it isn't there or can't be read */
static Image model_texture(const Model *m, const char *name) {
    Image im = { 0 };
    unsigned ntex = rd32(m, 0x48), ndef = rd32(m, 0x50), romtexs = rd32(m, 0x58), texdefs = rd32(m, 0x60);
    int idx = -1;
    for (unsigned i = 0; i < ndef && idx < 0; i++) {
        long b = texdefs + (long)i * 0x24; if (b + 0x24 > m->nobj) break;
        char nm[31]; memcpy(nm, m->obj + b, 30); nm[30] = 0;
        if (!strcmp(nm, name)) idx = (short)rd16(m, b + 0x1E);
    }
    if (idx < 0 || (unsigned)idx >= ntex) return im;
    long r = romtexs + (long)idx * 0x40; if (r + 0x40 > m->nobj) return im;
    unsigned fmt = m->obj[r], flags = rd16(m, r + 8), base = rd32(m, r + 0x0C), w = rd16(m, r + 0x16), h = rd16(m, r + 0x18);
    unsigned type = fmt >> 4;
    if ((flags & 0x100) || !w || !h || w > 1024 || h > 1024 || (type & 8)) return im;
    const unsigned char *d = m->tex + base, *end = m->tex + m->ntex;
    if (base >= (unsigned long)m->ntex) return im;
    if (type >= 1 && type <= 4) {                        /* colour index with an RGB5A3 palette in front */
        int bits = type <= 2 ? 4 : 8, ne = bits == 4 ? 16 : 256, bw = 8, bh = bits == 4 ? 8 : 4;
        static const int pal_bytes[5] = { 0, 0x20, 0x40, 0x200, 0x400 };
        const unsigned char *px = d + pal_bytes[type];
        if (px + (long)w * h * bits / 8 > end) return im;
        uint32_t pal[256]; for (int i = 0; i < ne; i++) pal[i] = rgb5a3(be16(d + 2 * i));
        im = img_new(w, h);
        for (unsigned ty = 0; ty < h; ty += bh) for (unsigned tx = 0; tx < w; tx += bw) {
            for (int y = 0; y < bh; y++) for (int x = 0; x < bw; x++) {
                int k = y * bw + x, v = bits == 4 ? (px[k / 2] >> (k & 1 ? 0 : 4)) & 15 : px[k];
                if (tx + x < w && ty + y < h) im.px[(ty + y) * w + tx + x] = pal[v];
            }
            px += bw * bh * bits / 8;
        }
    } else if (type == 0 && (fmt & 7) <= 1) {           /* 16-bit RGB5A3 */
        if (d + (long)w * h * 2 > end) return im;
        im = img_new(w, h);
        for (unsigned ty = 0; ty < h; ty += 4) for (unsigned tx = 0; tx < w; tx += 4)
            for (int k = 0; k < 16; k++, d += 2) { unsigned x = tx + (k & 3), y = ty + (k >> 2); if (x < w && y < h) im.px[y * w + x] = rgb5a3(be16(d)); }
    }
    return im;
}

/* ---- helpers ---- */
static Image crop(const Image *s, int x, int y, int w, int h) {
    Image d = img_new(w, h);
    for (int j = 0; j < h; j++) memcpy(d.px + j * w, s->px + (y + j) * s->w + x, (size_t)w * 4);
    return d;
}
static int save(Image *im, const char *dir, const char *name) {
    char p[PATHMAX + 64]; snprintf(p, sizeof p, "%s/%s", dir, name);
    int ok = im->w && img_save_png(im, p); img_free(im); return ok;
}
static uint32_t shade(uint32_t q, int num, int den) {
    return RGBA(((q >> 16) & 255) * num / den, ((q >> 8) & 255) * num / den, (q & 255) * num / den, q >> 24);
}
/* see-through pixels keep the palette's colour (often white), which shows as a pale fringe on a dark page: darken
 * them by how see-through they are */
static void clean_alpha(Image *im) {
    for (int i = 0; i < im->w * im->h; i++) { unsigned a = im->px[i] >> 24; im->px[i] = a ? shade(im->px[i], (int)a, 255) : 0; }
}

/* the title screen: four tiles that make a 512x384 picture */
static Image title_picture(const Model *m) {
    static const char *tiles[4] = { "TITLE00", "TITLE01", "TITLE02", "TITLE03" };
    static const int at[4][2] = { { 0, 0 }, { 256, 0 }, { 0, 256 }, { 256, 256 } };
    Image t = { 0 };
    for (int i = 0; i < 4; i++) {
        Image p = model_texture(m, tiles[i]);
        if (!p.w) { img_free(&t); return t; }
        if (!t.w) { t = img_new(512, 384); for (int k = 0; k < 512 * 384; k++) t.px[k] = RGBA(0, 0, 0, 255); }
        for (int y = 0; y < p.h && at[i][1] + y < 384; y++) for (int x = 0; x < p.w && at[i][0] + x < 512; x++)
            t.px[(at[i][1] + y) * 512 + at[i][0] + x] = p.px[y * p.w + x] | 0xFF000000u;
        img_free(&p);
    }
    return t;
}

/* the eight heroes of the character select, each in its usual colour */
static const struct { const char *tex, *name; } heroes[] = {
    { "S12_WAR_RED", "Warrior" }, { "S12_VAL_BLU", "Valkyrie" }, { "S12_WIZ_YEL", "Wizard" }, { "S12_ARC_GRE", "Archer" },
    { "S12_KNI_BLU", "Knight" }, { "S12_DWF_RED", "Dwarf" }, { "S12_JES_GRE", "Jester" }, { "S12_SOR_YEL", "Sorceress" },
};

/* as on the character select: the hero, 28 down, on that class's stone panel of 128x320. Some pictures end at their own
 * edge (the Archer's bow), so they need a panel exactly as wide behind them; w == 0 when there is none */
static Image on_panel(const Model *m, const Image *h, const char *cls) {
    char wn[32]; snprintf(wn, sizeof wn, "S12_WEAP_%.3s", cls);
    Image w = model_texture(m, wn), c = { 0 };
    if (w.w == h->w && h->h + 28 <= 320) {
        c = img_scaled(&w, w.w, 320);
        for (int k = 0; k < c.w * c.h; k++) c.px[k] |= 0xFF000000u;
        for (int y = 0; y < h->h; y++) for (int x = 0; x < h->w; x++) {
            uint32_t q = h->px[y * h->w + x], *o = &c.px[(y + 28) * c.w + x]; int a = q >> 24, r = 255 - a;
            *o = RGBA((((q >> 16) & 255) * a + ((*o >> 16) & 255) * r) / 255, (((q >> 8) & 255) * a + ((*o >> 8) & 255) * r) / 255,
                      ((q & 255) * a + (*o & 255) * r) / 255, 255);
        }
    }
    img_free(&w); return c;
}

int gdl_extract_art(const char *install, const char *out, char *err, int errcap) {
    char files[PATHMAX + 16], p[PATHMAX + 64]; files_dir(install, files, sizeof files);
    Model m;
    if (!model_open(&m, files, "TITLE")) { snprintf(err, errcap, "Can't read the title screen in %s/Gauntlet/TITLE", files); return 0; }
    Image t = title_picture(&m); model_free(&m);
    if (!t.w) { snprintf(err, errcap, "The title screen's pictures weren't found."); return 0; }
    /* background: the title's rune circle, large, soft and dark */
    { Image big = img_scaled(&t, 1380, 1035); img_blur(&big, 16);
      for (int i = 0; i < big.w * big.h; i++) big.px[i] = shade(big.px[i], 9, 20) | 0xFF000000u;
      save(&big, out, "bg.png"); }
    /* logo: the GAUNTLET / DARK LEGACY lettering, its edges faded into the page */
    { Image c = crop(&t, 40, 108, 432, 160);
      for (int y = 0; y < c.h; y++) for (int x = 0; x < c.w; x++) {
          float fx = x < 40 ? x / 40.f : x > c.w - 41 ? (c.w - 1 - x) / 40.f : 1, fy = y < 18 ? y / 18.f : y > c.h - 19 ? (c.h - 1 - y) / 18.f : 1;
          uint32_t q = c.px[y * c.w + x];
          int lum = ((q >> 16) & 255) * 3 + ((q >> 8) & 255) * 6 + (q & 255);          /* the dark stone behind the letters goes too */
          float a = (lum / 10.f - 45) / 70.f; a = a < 0 ? 0 : a > 1 ? 1 : a;
          c.px[y * c.w + x] = (q & 0x00FFFFFFu) | (uint32_t)(255 * a * fx * fy) << 24;
      }
      Image b = img_scaled(&c, c.w * 2, c.h * 2); img_free(&c); save(&b, out, "logo.png"); }
    /* the game's tile on the shelf */
    { Image c = crop(&t, 96, 92, 320, 210); Image s = img_scaled(&c, 300, 198); img_free(&c); save(&s, out, "tile.png"); }
    img_free(&t);

    /* hero portraits */
    FILE *caps; snprintf(p, sizeof p, "%s/shots.ini", out); caps = fopen(p, "wb");
    if (caps) fputs("[Captions]\r\n", caps);
    int shot = 0;
    if (model_open(&m, files, "SELECT")) {
        for (int i = 0; i < (int)(sizeof heroes / sizeof heroes[0]) && shot < MAXSHOTS; i++) {
            Image h = model_texture(&m, heroes[i].tex); if (!h.w) continue;
            Image c = on_panel(&m, &h, heroes[i].tex + 4), b;
            if (!c.w) { clean_alpha(&h); c = h; } else img_free(&h);
            b = img_scaled(&c, c.w * 2, c.h * 2); img_free(&c);
            char nm[32]; snprintf(nm, sizeof nm, "shot%d.png", shot);
            if (save(&b, out, nm)) { if (caps) fprintf(caps, "%d=%s\r\n", shot, heroes[i].name); shot++; }
        }
        model_free(&m);
    }
    if (caps) fclose(caps);
    snprintf(p, sizeof p, "%s/" ART_MARK, out);
    FILE *d = fopen(p, "wb"); if (d) { fputs("art v2\n", d); fclose(d); }
    return 1;
}

/* ---- the saved heroes' faces (Save files page): any class in any colour, kept in memory once made ---- */
static const char *const class_tex[16] = { "WAR", "VAL", "WIZ", "ARC", "DWF", "KNI", "SOR", "JES", "MIN", "FAL", "JAC", "TIG", "OGR", "UNI", "MED", "HYE" };
static const char *const color_tex[8] = { "YEL", "BLU", "RED", "GRE", "GRE", "BLU", "RED", "YEL" };   /* 4-7 are made from these */

/* the colours of players 5 to 8, which the disc doesn't have: the same sums as port/host/recolor.c */
static float ramp(float x, float a, float b) { float t = (x - a) / (b - a); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
static uint32_t recolor(int color, uint32_t q) {
    static const struct { float h0, h1, h2, h3, s0, s1, hue, spread, sat, power, value; } recipe[4] = {
        { 62, 78, 165, 180, .22f, .42f, 174, .25f, .92f, .80f, 1.05f }, { 172, 186, 262, 280, .22f, .42f, 292, .20f, .84f, .80f, .82f },
        { 330, 342, 370, 376, .50f, .68f, 15, .35f, 1.0f, .72f, 1.12f }, { 38, 44, 72, 84, .35f, .55f, 48, .20f, .10f, .75f, 1.08f } };
    if (color < 4) return q;
    float p[3] = { ((q >> 16) & 255) / 255.f, ((q >> 8) & 255) / 255.f, (q & 255) / 255.f };
    float hi = fmaxf(p[0], fmaxf(p[1], p[2])), lo = fminf(p[0], fminf(p[1], p[2])), h, s = (hi - lo) / (hi > 0 ? hi : 1);
    if (hi - lo < 1e-4f) return q;
    h = 60 * (hi == p[0] ? (p[1] - p[2]) / (hi - lo) : hi == p[1] ? (p[2] - p[0]) / (hi - lo) + 2 : (p[0] - p[1]) / (hi - lo) + 4);
    if (h < 0) h += 360;
    const float h3 = recipe[color - 4].h3; if (h3 > 360 && h < 180) h += 360;
    float w = ramp(h, recipe[color - 4].h0, recipe[color - 4].h1) * (1 - ramp(h, recipe[color - 4].h2, h3)) * ramp(s, recipe[color - 4].s0, recipe[color - 4].s1);
    if (w <= 0) return q;
    h = fmodf(recipe[color - 4].hue + (h - (recipe[color - 4].h1 + recipe[color - 4].h2) / 2) * recipe[color - 4].spread + 360, 360) / 60;
    s *= recipe[color - 4].sat; float v = fminf(recipe[color - 4].value * powf(hi, recipe[color - 4].power), 1);
    for (int i = 0; i < 3; i++) {
        float n = fmodf((i == 0 ? 5 : i == 1 ? 3 : 1) + h, 6), k = fminf(n, 4 - n); k = k < 0 ? 0 : k > 1 ? 1 : k;
        p[i] += (v - v * s * k - p[i]) * w;
    }
    return RGBA((int)(p[0] * 255 + .5f), (int)(p[1] * 255 + .5f), (int)(p[2] * 255 + .5f), q >> 24);
}

const Image *gdl_hero_picture(const char *install, int cls, int color) {
    static Image pic[16][8]; static char tried[16][8], from[PATHMAX];
    if (cls < 0 || cls > 15 || color < 0 || color > 7) return NULL;
    if (strcmp(from, install)) { for (int i = 0; i < 128; i++) img_free(&pic[i / 8][i % 8]); memset(tried, 0, sizeof tried); snprintf(from, sizeof from, "%s", install); }
    Image *p = &pic[cls][color];
    if (!tried[cls][color]) {
        char files[PATHMAX + 16], tn[32]; Model m; tried[cls][color] = 1; files_dir(install, files, sizeof files);
        if (!model_open(&m, files, "SELECT")) return NULL;
        snprintf(tn, sizeof tn, "S12_%s_%s", class_tex[cls], color_tex[color]);
        Image h = model_texture(&m, tn);
        if (h.w) {
            for (int i = 0; i < h.w * h.h; i++) h.px[i] = recolor(color, h.px[i]);
            Image c = on_panel(&m, &h, class_tex[cls & 7]);       /* the secret heroes stand on the panel of the class they go with */
            if (c.w >= 128) *p = crop(&c, 0, 30, 128, 146);       /* head and shoulders; the Dwarf is the smallest */
            img_free(&c); img_free(&h);
        }
        model_free(&m);
    }
    return p->w ? p : NULL;
}

/* ---- the music (music.c plays it) ----
 * WDATA\<realm>.WAD, little-endian: u32 offset of the directory, u32 entries; an entry is a tag (letters reversed), offset,
 * size field, count. LEVL (0x10C each): title 0x14, sound entry (s16) 0x5A, music level (float) 0x94. AUDS (0x3C each): stream
 * name 0x18, areas (s16) 0x28, files per area (s16[8]) 0x2C. The files, as BGPlayStream (src/code/game/sounds.c) names them:
 * name, then a letter when the level has several areas, then _1, _2... when an area has several files.
 * STREAMS\*.ads, big-endian: "dhSS", size, 0x20, rate, channels, 0x20, -1, -1, "dbSS", bytes; a DSP-ADPCM header (0x60) per
 * channel with its 16 coefficients at 0x1C; then blocks of 0x20 bytes, the channels in turn. */
#define STREAMS "game/files/Gauntlet/STREAMS"
static int le16(const unsigned char *p) { return (short)(p[0] | p[1] << 8); }
static unsigned le32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
static unsigned be32(const unsigned char *p) { return (unsigned)be16(p) << 16 | be16(p + 2); }
static int same_name(const char *a, const char *b) { for (; *a && (*a | 32) == (*b | 32); a++) b++; return !*a && !*b; }
static const unsigned char *wad_find(const unsigned char *d, int n, const char *tag, int each, int *count) {
    unsigned dir = le32(d), k = le32(d + 4); *count = 0;
    if (dir > (unsigned)n || k > (n - dir) / 16) return NULL;
    for (unsigned i = 0; i < k; i++) { const unsigned char *e = d + dir + i * 16; unsigned at = le32(e + 4), c = le32(e + 12);
        if (e[3] == tag[0] && e[2] == tag[1] && e[1] == tag[2] && e[0] == tag[3] && at <= (unsigned)n && c <= (n - at) / each) { *count = (int)c; return d + at; } }
    return NULL;
}
int gdl_songs(const char *install, Song *out, int max) {
    /* the realms, called as in the game's hints (the tower and the secret levels have no name there); the levels' names are in the files */
    static const char *const realm[][2] = { { "TOWER", "Sumner's Tower" }, { "CASTLE", "Castle Realm" }, { "MOUNT", "Mountain Realm" }, { "DESERT", "Desert Realm" },
        { "FOREST", "Forest Realm" }, { "TEMPLE", "Desecrated Temple" }, { "HELL", "Underworld" }, { "TOWN", "Forsaken Province" }, { "BATTLE", "Battlefield Realm" },
        { "ICE", "Ice Realm" }, { "DREAM", "Dream Realm" }, { "SKY", "Sky Realm" }, { "SECRET", "Secret Level" } };
    char p[PATHMAX + 96]; PlatFile *f; int n = 0; snprintf(p, sizeof p, "%s/" STREAMS, install);
    int nf = plat_list(p, &f);
    for (int r = 0; nf && r < (int)(sizeof realm / sizeof realm[0]); r++) {
        int len, nl = 0, na = 0; snprintf(p, sizeof p, "%s/game/files/Gauntlet/WDATA/%s.WAD", install, realm[r][0]);
        unsigned char *d = plat_read_file(p, 1 << 20, &len);
        const unsigned char *lv = d && len > 8 ? wad_find(d, len, "LEVL", 0x10C, &nl) : NULL, *au = lv ? wad_find(d, len, "AUDS", 0x3C, &na) : NULL;
        for (int i = 0; au && i < nl && n < max; i++) {
            const unsigned char *l = lv + i * 0x10C, *a; int ai = le16(l + 0x5A); if (ai < 0 || ai >= na) continue;
            a = au + ai * 0x3C; Song s; memset(&s, 0, sizeof s);
            snprintf(s.title, sizeof s.title, "%.16s", (const char *)l + 0x14); snprintf(s.place, sizeof s.place, "%s", realm[r][1]);
            if (!strcmp(s.title, "Cemetary")) strcpy(s.title, "Cemetery");
            if (!strcmp(s.title, "Cloud9")) strcpy(s.title, "Cloud 9");
            union { unsigned u; float f; } v = { le32(l + 0x94) }; s.gain = v.f > .1f && v.f < 10 ? sqrtf(v.f) : 1;   /* twice the level is 3 dB in the game (SetChannelVolume) */
            int areas = le16(a + 0x28); if (areas > 8) areas = 8;
            for (int k = 0; k < areas; k++) { int files = le16(a + 0x2C + k * 2);
                for (int q = 0; q < files && q < SONG_PARTS && s.parts < SONG_PARTS; q++) {
                    char nm[48], ar[2] = { areas > 1 ? (char)('a' + k) : 0, 0 }, no[16] = ""; if (files > 1) snprintf(no, sizeof no, "_%d", q + 1);
                    snprintf(nm, sizeof nm, "%.16s%s%s.ads", (const char *)a + 0x18, ar, no);
                    for (int m = 0; m < nf; m++) if (!f[m].dir && same_name(f[m].name, nm)) { snprintf(s.part[s.parts++], sizeof s.part[0], "%.60s", f[m].name); break; } } }
            for (int k = 0; k < n && s.parts; k++) if (!strcmp(out[k].part[0], s.part[0])) s.parts = 0;   /* two levels with the same music */
            if (s.parts) out[n++] = s;
        }
        free(d);
    }
    free(f); return n;
}
static int ads_head(const unsigned char *h, int *rate, int *ch, unsigned *bytes) {
    *rate = (int)be32(h + 12); *ch = (int)be32(h + 16); *bytes = be32(h + 36);
    return !memcmp(h, "dhSS", 4) && !memcmp(h + 32, "dbSS", 4) && be32(h + 8) == 0x20 && be32(h + 20) == 0x20 && (*ch == 1 || *ch == 2) && *rate >= 4000 && *rate <= 96000;
}
float gdl_song_seconds(const char *install, const Song *s) {
    float t = 0;
    for (int i = 0; i < s->parts; i++) { char p[PATHMAX + 96]; unsigned char h[40]; int rate, ch; unsigned n; snprintf(p, sizeof p, "%s/" STREAMS "/%s", install, s->part[i]);
        FILE *f = fopen(p, "rb"); if (!f) continue;
        if (fread(h, 1, 40, f) == 40 && ads_head(h, &rate, &ch, &n)) t += n / ch / 8 * 14 / (float)rate;
        fclose(f); }
    return t;
}
int gdl_song_load(const char *install, const Song *s, int part, Pcm *out) {
    char p[PATHMAX + 96]; int n, rate, ch; unsigned bytes; snprintf(p, sizeof p, "%s/" STREAMS "/%s", install, s->part[part]);
    unsigned char *d = plat_read_file(p, 32 << 20, &n); if (!d) return 0;
    if (n < 40 + 0x60 * 2 || !ads_head(d, &rate, &ch, &bytes)) { free(d); return 0; }
    const unsigned char *b = d + 40 + 0x60 * ch; unsigned have = (unsigned)(n - (b - d)); if (bytes > have) bytes = have;
    int blocks = (int)(bytes / 32 / ch), frames = blocks * 56; short *o = frames ? malloc((size_t)frames * ch * 2) : NULL;
    for (int c = 0; o && c < ch; c++) {
        const unsigned char *h = d + 40 + 0x60 * c; int co[16], y1 = 0, y2 = 0; short *w = o + c; for (int i = 0; i < 16; i++) co[i] = (short)be16(h + 0x1C + i * 2);
        for (int k = 0; k < blocks; k++) for (int q = 0; q < 4; q++) {                              /* 8 bytes: a header, 14 samples */
            const unsigned char *x = b + ((size_t)k * ch + c) * 32 + q * 8; int sh = x[0] & 15, c1 = co[(x[0] >> 4 & 7) * 2], c2 = co[(x[0] >> 4 & 7) * 2 + 1];
            for (int i = 0; i < 14; i++, w += ch) { int v = i & 1 ? x[1 + i / 2] & 15 : x[1 + i / 2] >> 4; if (v > 7) v -= 16;
                long long y = (((long long)v * (1 << sh) * 2048) + 1024 + (long long)c1 * y1 + (long long)c2 * y2) >> 11;
                y2 = y1; y1 = y > 32767 ? 32767 : y < -32768 ? -32768 : (int)y; *w = (short)y1; } }
    }
    free(d); if (!o) return 0;
    *out = (Pcm){ rate, ch, frames, o }; return 1;
}
