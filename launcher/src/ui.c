/* Gauntlet Launcher: pages, widgets and theme. Layout is in logical units (1600 x 960) times the window scale. */
#include "app.h"
#include "controls.h"
#include "hdpack.h"
#include "saves.h"
#include "music.h"
#include "trywin.h"
#include "../../port/host/padart.h"
#include "../../port/host/tryout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

void game_set_install(Game *g, const char *folder);

/* ---- theme: dark stone, old gold, and the game's own accent ---- */
static const Color C_BG = HEX(0x110f12, 255), C_PANEL = HEX(0x18161b, 255), C_LINE = HEX(0x2b2731, 255), C_GOLD = HEX(0xcaa75a, 255),
                   C_PAPER = HEX(0xece4d2, 255), C_DIM = HEX(0xa69e8f, 255), C_TEXT2 = HEX(0xe2dacb, 255), C_OK = HEX(0x8fd14f, 255), C_WARN = HEX(0xd9a23a, 255);
static const Color C_BTN = HEX(0x201e25, 255), C_BTN_HOV = HEX(0x2a2731, 255), C_BTN_LINE = HEX(0x3b3743, 255), C_BTN_LINE_HOV = HEX(0x5a5463, 255),
                   C_BOX_LINE = HEX(0x36323d, 255), C_WELL = HEX(0x0e0d10, 255);
static Color acc, acc2, accd;   /* current game's accent (defaults: torch amber) */
static const Color A_DEF = HEX(0xd08a35, 255), A_DEF2 = HEX(0xa96a22, 255), A_DEFD = HEX(0x45301a, 255);

enum { P_PLAY, P_CONTROLS, P_AUDIO, P_GRAPHICS, P_RULES, P_OPTIONS, P_EXTRAS, P_SETUP, P_SAVES, P_LOG, P_LAUNCHER, P_COUNT };
static const char *page_names[P_COUNT] = { "Play", "Controls", "Audio", "Graphics", "Coop Rules", "Game Options", "HD Extras", "Set up", "Save files", "Log", "Launcher" };

static char g_root[PATHMAX], g_data[PATHMAX], g_cfg[PATHMAX + 32];
static int g_page, g_sel, g_quit;
/* the sidebar belongs to the selected game: a planned one has nothing to set yet, only its Play page and the launcher's own */
static int page_on(const Game *g, int p) { return g->playable || p == P_PLAY || p == P_LAUNCHER; }
static float S = 1;              /* current scale */
static Image *C;                 /* current canvas */
static float mx = -1, my = -1; static int mdown, mclick, mpress; static float wheel;
static int hot_id, active_id;    /* widget ids under the mouse / being dragged */
static char g_status[256]; static long long g_status_t;
static Image g_default_bg;
static int g_shot = 0; static long long g_shot_t;
static Image bgcache; static int bg_key = -1;
static float scroll[P_COUNT];

static void status(const char *fmt, const char *a) { snprintf(g_status, sizeof g_status, fmt, a ? a : ""); g_status_t = plat_now_ms(); }
static void upper(char *s) { for (; *s; s++) if (*s >= 'a' && *s <= 'z') *s -= 32; }

/* ---- logical drawing helpers ---- */
#define X(v) ((v) * S)
static void R(float x, float y, float w, float h, float r, Color c) { gfx_rect(C, X(x), X(y), X(w), X(h), X(r), c); }
static void RV(float x, float y, float w, float h, float r, Color a, Color b) { gfx_rect_vgrad(C, X(x), X(y), X(w), X(h), X(r), a, b); }
static void RH(float x, float y, float w, float h, float r, Color a, Color b) { gfx_rect_hgrad(C, X(x), X(y), X(w), X(h), X(r), a, b); }
static void FR(float x, float y, float w, float h, float r, float t, Color c) { gfx_frame(C, X(x), X(y), X(w), X(h), X(r), X(t) < 1 ? 1 : X(t), c); }
static void SH(float x, float y, float w, float h, float r, float b, Color c) { gfx_shadow(C, X(x), X(y), X(w), X(h), X(r), X(b), c); }
/* Text size (Launcher page): everything under 19 is drawn larger than the layout says, the smallest the most (a 12 becomes
 * 12, 15, 16.5 or 18), and moved up a little so it keeps its middle. */
static const char *const n_text[] = { "Small", "Medium", "Large", "Extra large" };
static float g_grow = .43f;
static void text_size_load(void) { static const float k[] = { 0, .43f, .64f, .85f }; int v = ini_geti(g_cfg, "Launcher", "TextSize", 1); g_grow = k[v < 0 ? 0 : v > 3 ? 3 : v]; }
static float rd(float px) { return px < 19 ? px + (19 - px) * g_grow : px; }
static float T(int f, float px, float sp, float x, float y, Color c, const char *s) { y -= (rd(px) - px) * .6f; px = rd(px); return text_draw(C, f, X(px), X(sp), X(x), X(y), c, s) / S; }
static float TW(int f, float px, float sp, const char *s) { px = rd(px); return text_width(f, X(px), X(sp), s) / S; }
static float TWRAP(int f, float px, float lh, float x, float y, float w, Color c, const char *s) { y -= (rd(px) - px) * .6f; lh += (rd(px) - px) * .8f; px = rd(px); return text_wrap(C, f, X(px), X(lh), X(x), X(y), X(w), c, s, 1) / S; }
static Color alpha(Color c, int a) { return (c & 0x00FFFFFF) | ((uint32_t)a << 24); }
static int inside(float x, float y, float w, float h) { return mx >= x && mx < x + w && my >= y && my < y + h; }

/* ---- widgets ---- */
static int button(int id, float x, float y, float w, float h, const char *label, int primary, int enabled) {
    int hov = enabled && inside(x, y, w, h); if (hov) hot_id = id;
    if (primary) {
        if (enabled) SH(x, y + 8, w, h, 3, 24, alpha(acc2, hov ? 110 : 80));
        RV(x, y, w, h, 3, enabled ? acc : HEX(0x37343c, 255), enabled ? acc2 : HEX(0x2b2930, 255));
        FR(x, y, w, h, 3, 1, enabled ? alpha(acc, 255) : HEX(0x45414c, 255));
        if (hov) R(x, y, w, h, 3, HEX(0xffffff, 18));
        float tw = TW(F_SEMI, 17, 1.5f, label); T(F_SEMI, 17, 1.5f, x + (w - tw) / 2, y + (h - 21) / 2, enabled ? HEX(0xffffff, 255) : C_DIM, label);
    } else {
        R(x, y, w, h, 3, hov ? C_BTN_HOV : C_BTN); FR(x, y, w, h, 3, 1, hov ? C_BTN_LINE_HOV : C_BTN_LINE);
        float tw = TW(F_REG, 15, 0, label); T(F_REG, 15, 0, x + (w - tw) / 2, y + (h - 19) / 2, enabled ? HEX(0xdcd4c4, 255) : C_DIM, label);
    }
    return enabled && hov && mclick;
}

static void chip(float *x, float y, const char *label, Color dot) {
    float w = TW(F_REG, 12.5f, .3f, label) + 32;
    R(*x, y, w, 30, 2, HEX(0x000000, 90)); FR(*x, y, w, 30, 2, 1, C_BTN_LINE);
    gfx_circle(C, X(*x + 14), X(y + 15), X(3.5f), dot);
    T(F_REG, 12.5f, .3f, *x + 24, y + 7, HEX(0xd2cabb, 255), label);
    *x += w + 10;
}

static void eyebrow(float x, float y, const char *s) { T(F_MONO, 12, 2, x, y, C_GOLD, s); }

/* a switch or a choice in the launcher's own settings file (gldata\gauntlet.ini) */
typedef struct { const char *label, *help, *sec, *key; int kind, def, lo, hi; const char *const *names; } Setting;
enum { S_TOGGLE, S_CHOICE };
static float setting_row(int id, float x, float y, float w, const Setting *s) {
    int v = ini_geti(g_cfg, s->sec, s->key, s->def);
    float h = s->help ? 66 : 54;
    int hov = inside(x, y, w, h - 6); if (hov) hot_id = id;
    R(x, y, w, h - 6, 4, hov ? HEX(0x211f25, 235) : HEX(0x19171c, 225)); FR(x, y, w, h - 6, 4, 1, C_BOX_LINE);
    T(F_MED, 15.5f, 0, x + 20, y + (s->help ? 11 : 16), C_PAPER, s->label);
    if (s->help) T(F_REG, 12.5f, 0, x + 20, y + 34, C_DIM, s->help);
    float cy = y + (h - 6) / 2;
    if (s->kind == S_TOGGLE) {
        float tx = x + w - 74;
        RH(tx, cy - 13, 52, 26, 13, v ? acc : HEX(0x38343f, 255), v ? acc2 : HEX(0x2c2a30, 255));
        gfx_circle(C, X(v ? tx + 39 : tx + 13), X(cy), X(10), HEX(0xf1eadb, 255));
        if (hov && mclick) ini_seti(g_cfg, s->sec, s->key, !v);
    } else {
        int n = s->hi - s->lo + 1; float bw = n > 3 ? 112 : 124, bx = x + w - 20 - n * bw;
        for (int i = 0; i < n; i++) {
            int iv = s->lo + i, on = v == iv; float px = bx + i * bw; int hv = inside(px, cy - 16, bw - 6, 32);
            R(px, cy - 16, bw - 6, 32, 3, on ? accd : (hv ? C_BTN_HOV : C_BTN));
            FR(px, cy - 16, bw - 6, 32, 3, 1, on ? acc : C_BTN_LINE);
            float tw = TW(F_REG, 13.5f, 0, s->names[i]); T(F_REG, 13.5f, 0, px + (bw - 6 - tw) / 2, cy - 9, on ? HEX(0xffffff, 255) : C_TEXT2, s->names[i]);
            if (hv && mclick) ini_seti(g_cfg, s->sec, s->key, iv);
        }
    }
    return h;
}

/* ---- default (game-less) background: an original rune circle on a stone floor, drawn once ---- */
static void make_default_bg(void) {
    int w = 1380, h = 960; g_default_bg = img_new(w, h);
    Image *sv = C; float ss = S; C = &g_default_bg; S = 1; gfx_noclip(C);
    gfx_clear(C, HEX(0x1c1a1f, 255));
    srand(11);
    for (int y = 0, row = 0; y < h; y += 96, row++)       /* flagstones */
        for (int x = (row & 1) ? -70 : 0; x < w; x += 140) {
            int t = rand() % 14;
            gfx_rect(C, x + 3, y + 3, 134, 90, 6, RGBA(0x24 + t, 0x22 + t, 0x28 + t, 255));
        }
    float cx = 960, cy = 470;
    for (int k = 0; k < 4; k++) gfx_frame(C, cx - (180 + k * 70), cy - (180 + k * 70), 2 * (180 + k * 70), 2 * (180 + k * 70), 180 + k * 70, k == 1 ? 3 : 1.5f, HEX(0x4a4338, 255));
    for (int i = 0; i < 24; i++) {                        /* the ring's marks */
        float a = i * 6.28318f / 24, c = cosf(a), s = sinf(a);
        gfx_line(C, cx + c * 250, cy + s * 250, cx + c * 320, cy + s * 320, i % 3 ? 1.5f : 3, HEX(0x4a4338, 255));
        if (i % 3 == 0) gfx_frame(C, cx + c * 285 - 12, cy + s * 285 - 12, 24, 24, 4, 1.5f, HEX(0x5a5140, 255));
    }
    for (int k = 0; k < 3; k++) {                         /* a three-pointed knot in the middle */
        float a = -1.5708f + k * 2.0944f;
        gfx_line(C, cx, cy, cx + cosf(a) * 120, cy + sinf(a) * 120, 4, HEX(0x5d7a3c, 220));
        gfx_frame(C, cx + cosf(a) * 120 - 18, cy + sinf(a) * 120 - 18, 36, 36, 18, 3, HEX(0x5d7a3c, 220));
    }
    gfx_frame(C, cx - 40, cy - 40, 80, 80, 40, 3, HEX(0x5d7a3c, 220));
    for (int i = 0; i < w * h; i++) { int n = (rand() & 31) - 16; uint32_t p = g_default_bg.px[i];
        int r = ((p >> 16) & 255) + n, g = ((p >> 8) & 255) + n, b = (p & 255) + n; r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
        g_default_bg.px[i] = RGBA(r, g, b, 255); }
    C = sv; S = ss;
}

/* the original tome card, used when there's no art */
static void tome(float x, float y, Game *g) {
    float cx = x + 160, cy = y + 200;
    gfx_shadow(C, X(x + 14), X(y + 30), X(300), X(380), X(6), X(50), HEX(0x000000, 160));
    gfx_rect_rot(C, X(cx), X(cy), X(300), X(390), -2, HEX(0x3a2a22, 255));               /* leather cover */
    gfx_rect_rot(C, X(cx), X(cy), X(270), X(360), -2, HEX(0x4a362b, 255));
    gfx_rect_rot(C, X(cx), X(cy), X(250), X(340), -2, alpha(C_GOLD, 60));
    gfx_rect_rot(C, X(cx), X(cy), X(244), X(334), -2, HEX(0x4a362b, 255));
    gfx_frame(C, X(cx - 52), X(cy - 132), X(104), X(104), X(52), X(3), alpha(C_GOLD, 200));   /* the clasp's ring */
    for (int k = 0; k < 3; k++) { float a = -1.5708f + k * 2.0944f; gfx_line(C, X(cx), X(cy - 80), X(cx + cosf(a) * 38), X(cy - 80 + sinf(a) * 38), X(3), alpha(C_GOLD, 200)); }
    char up[64]; snprintf(up, sizeof up, "%s", g->title); upper(up);
    float tw = TW(F_BOLD, 24, 2, up); T(F_BOLD, 24, 2, cx - tw / 2, cy - 2, C_PAPER, up);
    char l1[96]; snprintf(l1, sizeof l1, "%s  ·  %s", g->platform, g->year); upper(l1);
    tw = TW(F_MONO, 11.5f, 1, l1); T(F_MONO, 11.5f, 1, cx - tw / 2, cy + 36, alpha(C_GOLD, 220), l1);
    const char *stamp = g->state == G_READY ? "READY" : g->state == G_PLANNED ? "SEALED" : "NO FILES";
    float sw = TW(F_BOLD, 18, 3, stamp) + 28;
    gfx_frame(C, X(cx - sw / 2), X(cy + 92), X(sw), X(36), X(2), X(3), g->state == G_READY ? alpha(C_OK, 210) : HEX(0xa8452c, 210));
    T(F_BOLD, 18, 3, cx - sw / 2 + 14, cy + 99, g->state == G_READY ? alpha(C_OK, 230) : HEX(0xb8513a, 230), stamp);
}

/* the heroes: one portrait at a time, the next one coming in */
static void heroes(float x, float y, Game *g) {
    long long now = plat_now_ms(); if (!g_shot_t) g_shot_t = now;
    if (now - g_shot_t > 5000) { g_shot = (g_shot + 1) % g->n_shots; g_shot_t = now; }
    float t = (now - g_shot_t) / 600.f; if (t > 1) t = 1;
    int n = g->n_shots, cur = g_shot, prev = (g_shot + n - 1) % n;
    /* the whole picture, its own shape kept, in a plain frame: nothing of it is cut off */
    const Image *im = &g->art_shots[cur];
    float H = 550, W = H * im->w / im->h, fx = x + 155 - W / 2;
    if (W > 290) { W = 290; H = W * im->h / im->w; fx = x + 10; }
    gfx_shadow(C, X(fx), X(y + 10), X(W), X(H), X(4), X(40), HEX(0x000000, 140));
    R(fx, y, W, H, 0, HEX(0x110f12, 230));
    if (t < 1) gfx_image(C, &g->art_shots[prev], X(fx), X(y), X(W), X(H), 1);
    gfx_image(C, im, X(fx), X(y), X(W), X(H), t);
    FR(fx - 2, y - 2, W + 4, H + 4, 3, 1.5f, alpha(acc, 150));
    const char *cap = g->shot_caps[cur] && g->shot_caps[cur][0] ? g->shot_caps[cur] : "";
    if (cap[0]) { char up[64]; snprintf(up, sizeof up, "%s", cap); upper(up);
        float cw = TW(F_MONO, 13, 3, up) + 28, cx = x + 155 - cw / 2;
        T(F_MONO, 13, 3, cx + 14, y + H + 12, C_PAPER, up); }
    /* which hero: a dot each */
    for (int i = 0; i < n; i++) gfx_circle(C, X(x + 155 + (i - (n - 1) / 2.f) * 16), X(y + H + 42), X(i == cur ? 4 : 3), i == cur ? acc : alpha(C_DIM, 120));
}

/* ---- pages ---- */
static int setup_have(void); static int setup_update(Game *g, char *have, char *want, int cap); static void read_line(const char *dir, const char *rel, char *out, int cap);
static char *log_args(char *out, int cap) { snprintf(out, cap, "%s", ini_geti(g_cfg, "Launcher", "Logs", 1) ? "-log" : "-nolog"); return out; }
static void play_page(void) {
    Game *g = &g_games[g_sel];
    int art = g->art_logo.w > 0;
    char eb[128]; snprintf(eb, sizeof eb, "%s %02d  ·  %s%s%s%s", g->series, g_sel + 1, g->platform, g->disc_id[0] ? "  ·  USA (" : "", g->disc_id, g->disc_id[0] ? ")" : "");
    upper(eb); eyebrow(276, 44, eb);
    float ix;
    if (art && g->n_shots) { heroes(276, 92, g); ix = 656; }
    else { tome(276, 92, g); ix = 656; }

    float y = 92;
    if (art) { float lw = 600, lh = lw * g->art_logo.h / g->art_logo.w;
        gfx_image(C, &g->art_logo, X(ix - 16), X(y - 6), X(lw), X(lh), 1); y += lh + 10; }
    else {
        char sub[96]; snprintf(sub, sizeof sub, "%s", g->series); upper(sub);
        T(F_REG, 20, 4, ix, y + 6, C_GOLD, sub);
        T(F_BOLD, 56, 1, ix, y + 34, C_PAPER, g->title); y += 120;
    }
    y += TWRAP(F_REG, 16.5f, 27, ix, y, 640, C_TEXT2, g->blurb) + 18;
    float cx = ix;
    if (g->state == G_READY) { chip(&cx, y, "Game files found", C_OK); if (!ini_geti(g_cfg, "Launcher", "Logs", 1)) chip(&cx, y, "Logs are off", C_WARN);
        char a[64], b[64]; if (setup_update(g, a, b, sizeof a)) chip(&cx, y, "Update not finished: see Set up", C_WARN); }
    else if (g->state == G_NEEDS_FOLDER) chip(&cx, y, setup_have() ? "Not set up yet" : "Game folder not set", C_WARN);
    else chip(&cx, y, "Not supported yet", C_DIM);

    /* facts row */
    float sy = 700;
    gfx_line(C, X(276), X(sy), X(LW - 56), X(sy), 1, alpha(C_GOLD, 46));
    char year[48]; snprintf(year, sizeof year, "%s  ·  %s", g->platform, g->year);
    const char *lab[4] = { "PLAYERS", "HEROES", "ORIGINAL", "EDITION" };
    const char *val[4] = { g->players[0] ? g->players : "-", g->scope[0] ? g->scope : "-", year, g->playable ? "Vanilla" : "-" };
    float colw = (LW - 56 - 276) / 4.f;
    for (int i = 0; i < 4; i++) { T(F_REG, 11, 2, 276 + i * colw, sy + 26, C_DIM, lab[i]); T(F_REG, 15.5f, 0, 276 + i * colw, sy + 46, HEX(0xe4dccb, 255), val[i]); }

    /* shelf */
    float bx = 276, by = 820;
    for (int i = 0; i < g_ngames; i++) {
        Game *s = &g_games[i]; float x = bx + i * 166; int on = i == g_sel, hov = inside(x, by, 150, 96);
        if (hov) hot_id = 200 + i;
        if (on) SH(x, by + 6, 150, 96, 4, 20, alpha(s->accent, 60));
        R(x, by, 150, 96, 4, HEX(0x19171c, 220));
        if (s->art_tile.w) { gfx_image_cover(C, &s->art_tile, X(x), X(by), X(150), X(96), .55f); RV(x, by, 150, 96, 4, HEX(0x110f12, 120), HEX(0x110f12, 220)); }
        FR(x, by, 150, 96, 4, on ? 1.5f : 1, on ? s->accent : hov ? C_BTN_LINE_HOV : HEX(0x37333e, 255));
        Color tc = s->playable ? C_PAPER : alpha(C_PAPER, 200);
        T(F_SEMI, 14.5f, 0, x + 13, by + 12, tc, s->title);
        char py[48]; snprintf(py, sizeof py, "%s · %s", s->platform, s->year); T(F_REG, 12, 0, x + 13, by + 33, alpha(HEX(0xd2cabb, 255), s->playable ? 255 : 190), py);
        const char *st = s->state == G_READY ? "INSTALLED" : s->state == G_PLANNED ? "PLANNED" : "SET FOLDER";
        if (s->state == G_READY) gfx_circle(C, X(x + 16), X(by + 78.5f), X(3), C_OK);
        T(F_MONO, 10, 1.5f, x + 13 + (s->state == G_READY ? 10 : 0), by + 72, s->state == G_READY ? C_OK : s->state == G_PLANNED ? alpha(C_DIM, 210) : C_WARN, st);
        if (hov && mclick) ui_select_game(i);
    }
    /* actions */
    if (g->state == G_READY && button(10, LW - 56 - 164 - 12 - 150, 862, 150, 54, "Open folder", 0, 1)) plat_open_folder(g->install);
    const char *pl = g->state == G_READY ? "PLAY" : g->state == G_NEEDS_FOLDER ? (setup_have() ? "SET UP" : "SET FOLDER") : "PLANNED";
    if (button(11, LW - 56 - 164, 862, 164, 54, pl, 1, g->state != G_PLANNED)) {
        if (g->state == G_READY) { char err[256], a[16]; if (game_launch(g, log_args(a, sizeof a), err, sizeof err)) { music_game_starts(); status("Starting %s...", g->title); } else status("%s", err); }
        else ui_set_page(P_SETUP);
    }
    if (g->state == G_READY) { char v[40], t[48]; read_line(g->install, "version.txt", v, sizeof v);   /* the installed game's, not the launcher's */
        if (v[0]) { snprintf(t, sizeof t, "Version %s", v); T(F_REG, 13, 0, LW - 56 - 82 - TW(F_REG, 13, 0, t) / 2, 926, C_TEXT2, t); } }
}

/* ---- controls: the keys and controller buttons (controls.ini in the game folder), one kind of device at a time ---- */
static struct { int kind, idx, slot; unsigned held; } cap;   /* kind 1: waiting for a key, 2: for a controller button */
static char *ctl_file(Game *g, char *out) { snprintf(out, PATHMAX + 64, "%s/controls.ini", g->install); return out; }
static void ctl_get(Game *g, const char *sec, const CtlAction *a, char v[CTL_SLOTS][24]) {
    char f[PATHMAX + 64], b[64]; ini_gets(ctl_file(g, f), sec, a->key, a->def, b, sizeof b); ctl_split(b, v);
}
static void ctl_put(Game *g, const char *sec, const CtlAction *a, char v[CTL_SLOTS][24]) {
    char f[PATHMAX + 64], b[96] = "";
    for (int i = 0; i < CTL_SLOTS; i++) if (v[i][0]) { if (b[0]) strcat(b, ","); strcat(b, v[i]); }
    ini_set(ctl_file(g, f), sec, a->key, b);
}
/* older controls.ini files bound A/Y/X/B/L and the actions separately: put each button's keys into its action's row
 * (button keys first, then the action's own, three at most) and leave the button empty, so the game sees one bind */
static void ctl_migrate(Game *g) {
    char f[PATHMAX + 64]; ctl_file(g, f);
    for (int i = 0; i < 5; i++) {
        char old[64]; ini_gets(f, "Keyboard", ctl_old_keys[i][0], "\x01", old, sizeof old);
        if (!strcmp(old, "")) continue;                                    /* already one bind */
        const CtlAction *a = NULL; for (int k = 0; k < ctl_nkeys; k++) if (!strcmp(ctl_keys[k].key, ctl_old_keys[i][1])) a = &ctl_keys[k];
        if (!a) continue;
        if (strcmp(old, "\x01")) {                                         /* the file binds the button: merge */
            char ov[CTL_SLOTS][24], av[CTL_SLOTS][24], nv[CTL_SLOTS][24] = { { 0 } }; int n = 0;
            ctl_split(old, ov);
            char cur[64]; ini_gets(f, "Keyboard", a->key, "\x01", cur, sizeof cur);
            if (strcmp(cur, "\x01")) ctl_split(cur, av); else { av[0][0] = av[1][0] = av[2][0] = 0; const char *d = strrchr(a->def, ','); if (d) snprintf(av[0], 24, "%s", d + 1); }   /* no action key yet: its mouse button */
            for (int k = 0; k < 2 * CTL_SLOTS && n < CTL_SLOTS; k++) { const char *x = k < CTL_SLOTS ? ov[k] : av[k - CTL_SLOTS]; if (!x[0]) continue;
                int dup = 0; for (int m = 0; m < n; m++) if (!strcmp(nv[m], x)) dup = 1; if (!dup) snprintf(nv[n++], 24, "%s", x); }
            ctl_put(g, "Keyboard", a, nv);
        } else {                                                            /* no file entry: the defaults, written out */
            char cur[64]; ini_gets(f, "Keyboard", a->key, "\x01", cur, sizeof cur);
            if (!strcmp(cur, "\x01")) ini_set(f, "Keyboard", a->key, a->def);
        }
        ini_set(f, "Keyboard", ctl_old_keys[i][0], "");
    }
}
/* files from before the wheel could be bound: it gets its default job, Previous and Next item, beside the keys there, as the
 * game does when it reads such a file (pad.c wheel_key_add). A full row, or a wheel that has a job, stays as it is */
static int ctl_uses(Game *g, int pad, int except, const char *val);
static void ctl_wheel(Game *g) {
    char f[PATHMAX + 64]; ctl_file(g, f);
    if (!plat_exists(f) || ini_geti(f, "Keyboard", "Wheel", 0)) return;
    static const char *const job[2][2] = { { "DLeft", "256" }, { "DRight", "257" } };
    for (int j = 0; j < 2; j++) {
        if (ctl_uses(g, 0, -1, job[j][1])) continue;
        for (int i = 0; i < ctl_nkeys; i++) if (!strcmp(ctl_keys[i].key, job[j][0])) {
            char v[CTL_SLOTS][24]; ctl_get(g, "Keyboard", &ctl_keys[i], v);
            for (int k = 0; k < CTL_SLOTS; k++) if (!v[k][0]) { snprintf(v[k], 24, "%s", job[j][1]); ctl_put(g, "Keyboard", &ctl_keys[i], v); break; } }
    }
    ini_set(f, "Keyboard", "Wheel", "1");
}
static const char *ctl_sec(int pad) { return pad ? "Controller" : "Keyboard"; }
static const CtlAction *ctl_row(int pad, int i) { return pad ? &ctl_pad[i] : &ctl_keys[i]; }
static char b_note[160]; static long long b_noted;        /* what the last press on the bind screen did */
static void ctl_say(const char *fmt, const char *a, const char *b) { snprintf(b_note, sizeof b_note, fmt, a, b); b_noted = plat_now_ms(); }
static void ctl_assign(Game *g, const char *val) {   /* the captured key or button goes to its slot; an empty val clears it */
    int pad = cap.kind == 2, moved = -1; const CtlAction *a = ctl_row(pad, cap.idx);
    char v[CTL_SLOTS][24], was[24]; ctl_get(g, ctl_sec(pad), a, v);
    snprintf(was, sizeof was, "%s", v[cap.slot]);
    for (int k = 0; k < CTL_SLOTS; k++) if (k != cap.slot && val[0] && !strcmp(v[k], val)) { snprintf(v[k], 24, "%s", was); was[0] = 0; }   /* two boxes of one row trade places */
    snprintf(v[cap.slot], 24, "%s", val); ctl_put(g, ctl_sec(pad), a, v); cap.kind = 0;
    for (int i = 0; val[0] && i < (pad ? ctl_npad : ctl_nkeys); i++) { if (i == cap.idx) continue;   /* one job per button: the row that had it gets the old one, as in the game */
        char o[CTL_SLOTS][24]; int hit = 0; ctl_get(g, ctl_sec(pad), ctl_row(pad, i), o);
        for (int k = 0; k < CTL_SLOTS; k++) if (!strcmp(o[k], val)) { snprintf(o[k], 24, "%s", was); was[0] = 0; hit = 1; moved = i; }
        if (hit) ctl_put(g, ctl_sec(pad), ctl_row(pad, i), o); }
    if (!val[0]) ctl_say("%s: that box is empty now.%s", a->label, "");
    else if (moved < 0) ctl_say("%s is set.%s", a->label, "");
    else { char o[CTL_SLOTS][24]; ctl_get(g, ctl_sec(pad), ctl_row(pad, moved), o);
        ctl_say(o[0][0] ? "%s is set. %s had it, and has the other one now." : "%s is set. %s had it, and has none now.", a->label, ctl_row(pad, moved)->label); }
    try_reload();
}
static int ctl_uses(Game *g, int pad, int except, const char *val) {   /* another row has this input too */
    for (int i = 0; i < (pad ? ctl_npad : ctl_nkeys); i++) { if (i == except) continue;
        char v[CTL_SLOTS][24]; ctl_get(g, ctl_sec(pad), ctl_row(pad, i), v);
        for (int k = 0; k < CTL_SLOTS; k++) if (!strcmp(v[k], val)) return 1; }
    return 0;
}
static void ctl_reset(Game *g, int pad) {
    char f[PATHMAX + 64]; ctl_file(g, f);
    for (int i = 0; i < (pad ? ctl_npad : ctl_nkeys); i++) ini_set(f, ctl_sec(pad), ctl_row(pad, i)->key, ctl_row(pad, i)->def);
    if (!pad) for (int i = 0; i < 5; i++) ini_set(f, "Keyboard", ctl_old_keys[i][0], "");
    ctl_say("%s: every action is back on its first button.%s", pad ? "Controllers" : "Keyboard and mouse", ""); try_reload();
}

/* ---- the bind screen: every action with its buttons in one list. "Try It Out" is a page of its own: the game itself in a large window
 * (tryout.c), and below it the controller or keyboard that is used, where every press flashes. The drawings are the game's own
 * (port/host/padart.c) ---- */
static int b_open, b_fam = -1, b_try, b_used;              /* b_used: whose picture Try It Out shows */
static unsigned char b_keys[256]; static unsigned b_pad;    /* held now, on Try It Out */
static long long b_spun[2];                                 /* when the wheel turned last, up and down: a notch has no length */
static unsigned b_ids[2][24][CTL_SLOTS];                    /* what every action is on, keyboard and controllers */
static struct { float glow[PADART_PARTS], row[24]; long long since[PADART_PARTS], t; char on[PADART_PARTS]; } b_lit;   /* how much each button and action still shines */
static void centred(int f, float px, float x, float y, float w, Color c, const char *s) {   /* in a box this wide, smaller when it has to be */
    float tw = TW(f, px, 0, s); while (tw > w && px > 7) { px -= .5f; tw = TW(f, px, 0, s); }
    T(f, px, 0, x + (w - tw) / 2, y - px * .62f, c, s);
}
static void img_from_rgba(Image *im, const unsigned char *p) { for (int i = 0; i < im->w * im->h; i++, p += 4) im->px[i] = RGBA(p[0], p[1], p[2], p[3]); }
static const Image *b_picture(int fam, float w) {         /* made at the size it is shown in */
    static Image im[2]; static int of[2] = { -1, -1 }, next; int pw = (int)(X(w) + .5f), ph = pw * PADART_H / PADART_W;
    for (int i = 0; i < 2; i++) if (of[i] == fam && im[i].w == pw) return &im[i];
    int i = next; next ^= 1; img_free(&im[i]); im[i] = img_new(pw, ph); of[i] = fam;
    unsigned char *p = malloc((size_t)pw * ph * 4); if (p) { padart_draw(fam, pw, ph, p); img_from_rgba(&im[i], p); free(p); }
    return &im[i];
}
static void b_sign(int sign, float x, float y, float size, unsigned rgb) {
    static Image im[SIGN_COUNT]; static unsigned was[SIGN_COUNT]; Image *m = &im[sign];
    if (!m->w) { unsigned char *p = malloc(64 * 64 * 4); if (!p) return; *m = img_new(64, 64); padart_draw_sign(sign, 64, p); img_from_rgba(m, p); free(p); was[sign] = 0xFFFFFF; }
    if (was[sign] != rgb) { for (int i = 0; i < 64 * 64; i++) m->px[i] = (m->px[i] & 0xFF000000) | rgb; was[sign] = rgb; }
    gfx_image(C, m, X(x), X(y), X(size), X(size), 1);
}
static unsigned b_id(int pad, const char *v) { return !v[0] ? 0 : pad ? ctl_pad_bit(v) : (unsigned)atoi(v); }
static const char *b_name(int fam, unsigned id, char *room, int cap_) {
    const char *t = padart_label(fam, id);
    return fam == PADART_KEYS && (!t[0] || id < 8 || id > 255) ? ctl_key_name((int)id, room, cap_) : t;
}
static int b_down(int pad, unsigned id) {
    if (!id || id > 0xFFFFF || (!pad && id > 257)) return 0;
    if (pad) return (b_pad & id) != 0;
    if (id == 256 || id == 257) return plat_now_ms() - b_spun[id - 256] < 120;
    return b_keys[id] || (id == 16 && (b_keys[160] || b_keys[161])) || (id == 17 && (b_keys[162] || b_keys[163])) || (id == 18 && (b_keys[164] || b_keys[165]));
}
static void b_button(int fam, unsigned id, float x, float y, float w, float h) {   /* a button as it looks on that controller */
    unsigned back, ink; char room[32]; int sign = padart_sign(fam, id);
    padart_colours(fam, id, &back, &ink);
    if (padart_round(fam, id)) gfx_circle(C, X(x + w / 2), X(y + h / 2), X(h / 2), HEX(back, 255));
    else { R(x, y, w, h, 4, HEX(back, 255)); if (fam != PADART_KEYS) FR(x, y, w, h, 4, 1, HEX(0x5c5f6d, 255)); }
    if (sign >= 0) b_sign(sign, x + w / 2 - h * .34f, y + h * .16f, h * .68f, ink);
    else centred(F_SEMI, 13.5f, x + 5, y + h / 2, w - 10, HEX(ink, 255), b_name(fam, id, room, sizeof room));
}
static int b_rows(int pad) { return pad ? ctl_npad : ctl_nkeys; }
static void b_load(Game *g) {
    for (int pad = 0; pad < 2; pad++) for (int r = 0; r < b_rows(pad); r++) {
        char v[CTL_SLOTS][24]; ctl_get(g, ctl_sec(pad), ctl_row(pad, r), v); for (int s = 0; s < CTL_SLOTS; s++) b_ids[pad][r][s] = s < (pad ? 2 : CTL_SLOTS) ? b_id(pad, v[s]) : 0; }
}
/* the picture. On Try It Out what is pressed flashes, and fades when it is let go; while a controller's button is waited for, one can be clicked */
static void b_device(Game *g, int fam, float x, float y, float w) {
    PadPart p[PADART_PARTS]; int pad = fam != PADART_KEYS, n = padart_parts(fam, p), asks = !b_try && pad && cap.kind == 2; float k = w / PADART_W; char room[32]; long long now = plat_now_ms();
    { const Image *im = b_picture(fam, w); gfx_image(C, im, X(x), X(y), im->w, im->h, 1); }
    for (int i = 0; i < n; i++) {
        const PadPart *q = &p[i]; float px = x + q->x * k, py = y + q->y * k, pw = q->w * k, ph = q->h * k, a = 0, flash = 0; int used = 0, sign = padart_sign(fam, q->id), round = q->r >= q->w / 2 - .1f && q->w == q->h, stick = pad && (q->id == 0x40 || q->id == 0x80);
        for (int r = 0; r < b_rows(pad); r++) for (int s = 0; s < CTL_SLOTS; s++) if (b_ids[pad][r][s] && padart_same_key(b_ids[pad][r][s], q->id)) used = 1;
        int hv = asks && inside(px, py, pw, ph); if (hv) hot_id = 2700 + i;
        if (asks) a = padart_same_key(b_ids[1][cap.idx][cap.slot], q->id) ? .85f : hv ? .7f : .16f;
        if (b_try) { a = b_lit.glow[i] * .95f; if (b_lit.since[i]) flash = 1 - (now - b_lit.since[i]) / 180.f; }
        for (int l = 0; l < 3; l++) {                       /* the keys that do something, the light, the flash */
            float o = l == 2 && flash > 0 ? 3 * flash : 0; Color c = l == 0 ? alpha(C_GOLD, 70) : l == 1 ? alpha(acc, (int)(a * 255)) : HEX(0xffffff, (int)(flash > 0 ? flash * 220 : 0));
            if (l == 0 ? pad || !used : l == 1 ? a <= 0 : flash <= 0) continue;
            if (round) gfx_circle(C, X(px + pw / 2), X(py + ph / 2), X(pw / 2 + o), c); else R(px - o, py - o, pw + 2 * o, ph + 2 * o, q->r * k, c); }
        unsigned back, ink; padart_colours(fam, q->id, &back, &ink); if (flash > .4f) ink = 0x201830; else if (a > .5f) ink = 0xffffff;
        if (sign >= 0) b_sign(sign, px + pw * .2f, py + ph * .2f, pw * .6f, ink);
        else if (!stick && (pad || (q->id >= 8 && q->id < 256))) centred(F_SEMI, pad ? 12 : 9, px + 1, py + ph / 2, pw - 2, HEX(ink, !used && !pad && a == 0 ? 150 : 255), b_name(fam, q->id, room, sizeof room));
        if (hv && mclick) { const char *nm = ctl_pad_name(q->id); if (nm) { ctl_assign(g, nm); mclick = 0; asks = 0; } }   /* for controllers the launcher can't hear */
    }
}
static void b_row(Game *g, float x, float y, float w, float h, int pad, int i) {
    char v[CTL_SLOTS][24]; int ns = pad ? 2 : CTL_SLOTS, mine = cap.kind == (pad ? 2 : 1) && cap.idx == i, over = !cap.kind && inside(x, y, w, h); ctl_get(g, ctl_sec(pad), ctl_row(pad, i), v);
    R(x, y, w, h, 4, mine ? accd : over ? HEX(0x26232b, 240) : HEX(0x19171c, 235)); FR(x, y, w, h, 4, 1, mine ? acc : over ? C_BTN_LINE_HOV : C_BOX_LINE);
    T(F_MED, 15, 0, x + 18, y + (h - 19) / 2, C_PAPER, ctl_row(pad, i)->label);
    for (int k = 0; k < ns; k++) {
        float bw = pad ? 170 : 128, bh = h - 10, bx = x + w - 6 - (ns - k) * (bw + 8), by = y + 5; int on = mine && cap.slot == k, hv = inside(bx, by, bw, bh);
        if (!v[k][0] && k && !v[k - 1][0] && !on) break;    /* one empty box is enough */
        if (hv) hot_id = 2200 + i * 4 + k;
        if (on) { R(bx, by, bw, bh, 4, acc); FR(bx, by, bw, bh, 4, 1, HEX(0xffffff, 200)); centred(F_REG, 13.5f, bx + 4, by + bh / 2, bw - 8, HEX(0xffffff, 255), pad ? "Press a button" : "Press a key"); }
        else if (v[k][0]) { b_button(b_fam, b_id(pad, v[k]), bx, by, bw, bh); if (hv) FR(bx - 2, by - 2, bw + 4, bh + 4, 5, 2, acc); }
        else { R(bx, by, bw, bh, 4, hv ? C_BTN_HOV : C_WELL); FR(bx, by, bw, bh, 4, 1, hv ? C_BTN_LINE_HOV : C_BTN_LINE); centred(F_REG, 15, bx, by + bh / 2, bw, C_DIM, "+"); }
        if (hv && mclick && cap.kind != 1) { cap.kind = pad ? 2 : 1; cap.idx = i; cap.slot = k; cap.held = plat_pad_buttons(); mclick = 0; }
    }
}
/* the two button layouts there are to pick, in the order of ctl_pad; the game has the same two (port/sdk/pad.c s_layouts) */
static const char *const b_layout[2][12] = { { "A", "B", "X", "Y", "RB,Back", "LT", "RT", "Start", "DUp", "DDown", "DLeft", "DRight" },
    { "A,RT", "B,LB", "X", "Y,RB", "RS,Back", "LS", "LT", "Start", "DUp", "DDown", "DLeft", "DRight" } };
static int b_same(const char *a, const char *b) {        /* the same buttons, in any order */
    char x[CTL_SLOTS][24], y[CTL_SLOTS][24]; if (ctl_split(a, x) != ctl_split(b, y)) return 0;
    for (int i = 0; i < CTL_SLOTS && x[i][0]; i++) { int hit = 0; for (int k = 0; k < CTL_SLOTS; k++) if (!strcmp(x[i], y[k])) hit = 1; if (!hit) return 0; }
    return 1;
}
static int b_layout_now(Game *g) {
    char f[PATHMAX + 64], b[64]; ctl_file(g, f);
    for (int l = 0; l < 2; l++) { int same = 1; for (int i = 0; i < ctl_npad && same; i++) { ini_gets(f, "Controller", ctl_pad[i].key, ctl_pad[i].def, b, sizeof b); same = b_same(b, b_layout[l][i]); } if (same) return l; }
    return -1;
}
static struct { int on, held, seen, inside; float x, y, w, h; long long until; } lv;   /* the game's window as Try It Out drew it (ui_live) */
static int b_in_window(float x, float y) { return b_try && x >= lv.x && x < lv.x + lv.w && y >= lv.y && y < lv.y + lv.h; }
static void b_try_begin(Game *g) { b_try = 1; b_used = b_fam; memset(&b_lit, 0, sizeof b_lit); b_pad = ~0u; b_note[0] = 0; lv.w = 0; try_start(g); }
static void b_try_end(void) { b_try = 0; lv.on = 0; try_stop(); }
static void b_close(void) { b_open = 0; cap.kind = 0; b_try_end(); }

/* ---- Try It Out ---- */
#define TRY_TOP 128
#define TRY_HIGH 585
#define STRIP_Y (TRY_TOP + TRY_HIGH + 12)
#define STRIP_H 215
/* what is held goes to the game and lights up; 0: the player left with Start */
static int b_listen(void) {
    static unsigned was; unsigned char keys[256]; PadPart p[PADART_PARTS]; long long now = plat_now_ms(); float past = b_lit.t ? (now - b_lit.t) / 1000.f : 0; b_lit.t = now;
    if (!plat_keys(keys)) memset(keys, 0, sizeof keys);
    int first = b_pad == ~0u, key = 0; unsigned pad = plat_pad_buttons() | try_pad();
    for (int i = 1; i < 256; i++) if (keys[i] && !b_keys[i] && (i > 6 || b_in_window(mx, my))) key = 1;
    if (!first && try_held() && pad & ~was & 0x10) { was = pad; return 0; }
    was = pad; b_pad = pad; memcpy(b_keys, keys, sizeof keys);
    try_input(b_keys, (mx - lv.x) / (lv.w > 0 ? lv.w : 1), (my - lv.y) / (lv.h > 0 ? lv.h : 1), b_in_window(mx, my));
    if (try_held()) { int to = pad ? b_fam != PADART_KEYS ? b_fam : plat_handheld() ? PADART_DECK : PADART_XBOX : key ? PADART_KEYS : b_used;   /* the picture follows the device that is used */
        if (to != b_used) { b_used = to; memset(b_lit.glow, 0, sizeof b_lit.glow); memset(b_lit.row, 0, sizeof b_lit.row); memset(b_lit.since, 0, sizeof b_lit.since); memset(b_lit.on, 0, sizeof b_lit.on); } }
    int is = b_used != PADART_KEYS, n = padart_parts(b_used, p), live = try_held() && try_state() == TRY_LIVE;
    for (int i = 0; i < n; i++) { int d = live && b_down(is, p[i].id) && (is || p[i].id > 6 || b_in_window(mx, my)); if (d && !b_lit.on[i]) b_lit.since[i] = now; b_lit.on[i] = (char)d; b_lit.glow[i] = d ? 1 : b_lit.glow[i] > past * 4 ? b_lit.glow[i] - past * 4 : 0; }
    for (int r = 0; r < b_rows(is) && r < 24; r++) { int d = 0; for (int s = 0; s < CTL_SLOTS; s++) if (live && b_down(is, b_ids[is][r][s]) && (is || b_ids[is][r][s] > 6 || b_in_window(mx, my))) d = 1;
        b_lit.row[r] = d ? 1 : b_lit.row[r] > past * 2.5f ? b_lit.row[r] - past * 2.5f : 0; if (d) b_lit.row[r] = 1; }
    return 1;
}
static void b_strip(void) {                               /* below the window; drawn by itself too, so nothing behind it shows through */
    float x = 276, w = LW - 276 - 56, dw = (STRIP_H - 18) * (float)PADART_W / PADART_H, dx = x + (w - dw) / 2; int pad = b_used != PADART_KEYS, n = 0;
    R(x, STRIP_Y, w, STRIP_H, 0, HEX(0x141217, 255)); FR(x, STRIP_Y, w, STRIP_H, 0, 1, HEX(0x34303a, 255));
    b_device(NULL, b_used, dx, STRIP_Y + 9, dw);
    for (int r = 0; r < b_rows(pad) && n < 5; r++) {
        if (b_lit.row[r] <= 0) continue;
        unsigned id = 0; for (int s = 0; s < CTL_SLOTS; s++) if (b_ids[pad][r][s] && (!id || b_down(pad, b_ids[pad][r][s]))) id = b_ids[pad][r][s];
        float y = STRIP_Y + 14 + n++ * 38; int on = b_lit.row[r] >= 1;
        if (id) b_button(b_used, id, x + 18, y, 96, 32); if (on) FR(x + 16, y - 2, 100, 36, 5, 2, acc);
        T(F_SEMI, 17, 0, x + 130, y + 6, on ? C_PAPER : C_DIM, ctl_row(pad, r)->label); }
    if (!n) T(F_REG, 15, 0, x + 24, STRIP_Y + STRIP_H / 2 - 10, C_DIM, pad ? "Press any button." : "Press any key.");
    float tx = dx + dw + 30, tw = x + w - tx - 16; int st = try_state();
    TWRAP(F_REG, 15, 22, tx, STRIP_Y + 66, tw, C_TEXT2, st == TRY_LIVE && !try_held() ? "Click the picture to play on." : "Your last hero in an empty room, with endless Turbo. Nothing is saved.");
    T(F_SEMI, 15, 0, tx, STRIP_Y + 128, C_PAPER, "Esc or Start goes back");
}
static void bind_page(Game *g);
static void try_page(Game *g) {
    float x = 276, y = 44, w = LW - 276 - 56, wh = TRY_HIGH, ww = wh * TRY_W / TRY_H, wx = x + (w - ww) / 2, wy = TRY_TOP; int st = try_state(), over = inside(wx, wy, ww, wh);
    lv.x = wx; lv.y = wy; lv.w = ww; lv.h = wh; b_load(g);
    if (button(2100, x + w - 130, y + 20, 130, 40, "Back", 0, 1) || !b_listen()) { b_try_end(); mclick = 0; bind_page(g); return; }
    char eb[96]; snprintf(eb, sizeof eb, "%s  ·  BIND CONTROLS", g->title); upper(eb); eyebrow(x, y, eb);
    T(F_BOLD, 40, 0, x, y + 22, C_PAPER, "Try It Out");
    R(x, wy, w, wh, 0, HEX(0x000000, 255));
    int seen = try_shown(); const Image *im = try_picture();
    if (st == TRY_LIVE && im) gfx_picture(C, im, X(wx), X(wy), X(ww), X(wh));
    else if (st == TRY_LOADING || st == TRY_LIVE) centred(F_REG, 17, wx + 20, wy + wh / 2, ww - 40, C_TEXT2, "Getting your hero ready...");
    else { centred(F_REG, 15, wx + 20, wy + wh / 2 - 50, ww - 40, C_TEXT2, try_error()); if (button(2130, wx + ww / 2 - 110, wy + wh / 2 - 20, 220, 50, "Try again", 1, 1)) { try_start(g); mclick = 0; } }
    if (st == TRY_LIVE && over && mclick) { try_hold(1); mclick = 0; }
    lv.on = st == TRY_LIVE && im; lv.seen = seen; lv.held = try_held();
    FR(x, wy, w, wh, 0, 1, HEX(0x34303a, 255)); if (lv.on && lv.held) FR(wx - 2, wy - 2, ww + 4, wh + 4, 0, 2, acc);
    b_strip();
}

static void bind_page(Game *g) {
    float x = 276, y = 44, w = LW - 276 - 56; int pad = b_fam != PADART_KEYS;
    char eb[96]; snprintf(eb, sizeof eb, "%s  ·  CONTROLS", g->title); upper(eb); eyebrow(x, y, eb);
    T(F_BOLD, 40, 0, x, y + 22, C_PAPER, "Bind Controls");
    if (cap.kind == 2) { unsigned now = plat_pad_buttons(), fresh = now & ~cap.held; cap.held = now; const char *nm = ctl_pad_name(fresh); if (nm) ctl_assign(g, nm); }   /* a newly pressed controller button */
    { const char *t = pad ? "Click a box, then press the controller button for it. What another action had trades places." : "Click a box, then press the key or mouse button for it. What another action had trades places.";
      if (cap.kind == 1) t = "Press the key or mouse button, or turn the wheel, now. Esc stops, Backspace empties the box.";
      else if (cap.kind) t = "Press the controller button now, or click it in the picture. Esc stops, Backspace empties the box.";
      else if (b_note[0] && plat_now_ms() - b_noted < 6000) t = b_note;
      T(F_REG, 15, 0, x, y + 76, cap.kind ? C_WARN : t == b_note ? C_OK : C_TEXT2, t); }
    if (button(2100, x + w - 130, y + 20, 130, 40, "Back", 0, 1)) { b_close(); mclick = 0; return; }
    float ty = y + 108, top = ty + 52, cw = 384, lw = w - cw - 24, cx = x + lw + 24;
    for (int i = 0; i < PADART_FAMILIES; i++) {
        float bw = (lw + 6) / PADART_FAMILIES, bx = x + i * bw; int hv = cap.kind != 1 && inside(bx, ty, bw - 6, 38), on = b_fam == i; if (hv) hot_id = 2110 + i;
        R(bx, ty, bw - 6, 38, 3, on ? accd : hv ? C_BTN_HOV : C_BTN); FR(bx, ty, bw - 6, 38, 3, 1, on ? acc : hv ? C_BTN_LINE_HOV : C_BTN_LINE);
        centred(F_MED, 15, bx + 6, ty + 19, bw - 18, on ? HEX(0xffffff, 255) : C_TEXT2, padart_family(i));
        if (hv && mclick && !on) { b_fam = i; pad = i != PADART_KEYS; cap.kind = 0; b_note[0] = 0; ini_seti(g_cfg, "Launcher", "ControlsPicture", i); mclick = 0; }
    }
    b_load(g);
    /* beside the list: the way to try it, the two layouts, and back to the first buttons */
    float dw = cw - 40, dh = dw * PADART_H / PADART_W, cy = top;
    R(cx, cy, cw, dh + 146, 5, HEX(0x19171c, 235)); FR(cx, cy, cw, dh + 146, 5, 1, cap.kind == 2 ? acc : C_BOX_LINE);
    b_device(g, b_fam, cx + 20, cy + 16, dw);
    centred(F_REG, 14, cx + 16, cy + dh + 40, cw - 32, C_TEXT2, cap.kind == 2 ? "Press it now, or click it here." : "Play your hero with these controls.");
    if (button(2101, cx + 32, cy + dh + 68, cw - 64, 54, "Try It Out", 1, !cap.kind)) { mclick = 0; b_try_begin(g); }
    cy += dh + 162;
    if (pad) { static const char *const nm[2] = { "Original", "Thumbs on Sticks" }; int now = b_layout_now(g); float bw = (cw - 40 - 8) / 2;
        R(cx, cy, cw, 98, 5, HEX(0x19171c, 235)); FR(cx, cy, cw, 98, 5, 1, C_BOX_LINE); T(F_MED, 15, 0, cx + 20, cy + 14, C_PAPER, "Layout");
        for (int l = 0; l < 2; l++) { float bx = cx + 20 + l * (bw + 8), by = cy + 44; int hv = !cap.kind && inside(bx, by, bw, 38), on = now == l; if (hv) hot_id = 2120 + l;
            R(bx, by, bw, 38, 3, on ? accd : hv ? C_BTN_HOV : C_BTN); FR(bx, by, bw, 38, 3, 1, on ? acc : hv ? C_BTN_LINE_HOV : C_BTN_LINE);
            centred(F_REG, 14, bx + 4, by + 19, bw - 8, on ? HEX(0xffffff, 255) : C_TEXT2, nm[l]);
            if (hv && mclick && !on) { char f[PATHMAX + 64]; ctl_file(g, f); for (int i = 0; i < ctl_npad; i++) ini_set(f, "Controller", ctl_pad[i].key, b_layout[l][i]);
                ctl_say(l ? "%s: attack and heavy attack are also on the shoulder buttons, so both thumbs can stay on the sticks.%s" : "%s: the buttons as on the GameCube.%s", nm[l], ""); mclick = 0; } }
        cy += 114; }
    if (button(2102, cx, cy, cw, 42, pad ? "Reset controllers" : "Reset keyboard and mouse", 0, !cap.kind)) ctl_reset(g, pad);
    /* the actions, in the order of the game's page */
    static const signed char rp[] = { 0, 3, 2, 1, 5, 4, 6, 8, 9, 10, 11, 7 }, rk[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, 16, 17, 11 };
    const signed char *ord = pad ? rp : rk; int n = pad ? (int)sizeof rp : (int)sizeof rk; float pitch = pad ? 52 : 40.5f;
    for (int j = 0; j < n; j++) b_row(g, x, top + j * pitch, lw, pitch - 4, pad, ord[j]);
}
static void bind_open(void) {
    if (b_fam < 0) { b_fam = ini_geti(g_cfg, "Launcher", "ControlsPicture", plat_handheld() ? PADART_DECK : PADART_KEYS); if (b_fam < 0 || b_fam >= PADART_FAMILIES) b_fam = PADART_KEYS; }
    b_open = 1; b_note[0] = 0; mclick = 0;
}
static float controls_pointer(float x, float y, float w);   /* below, with the other settings */
static float controls_rumble(float x, float y, float w);
static float controls_items(float x, float y, float w, int pad);
static void controls_page(void) {
    Game *g = &g_games[g_sel]; float x = 276, y = 44, w = LW - 276 - 56; static float total;
    static int pad = -1;                                  /* whose settings are shown */
    if (pad < 0) pad = plat_handheld();
    if (g->state == G_READY && !cap.kind) { ctl_migrate(g); ctl_wheel(g); }   /* older files: one bind per action, and the wheel */
    if (b_open && g->state == G_READY) { if (b_try) try_page(g); else bind_page(g); return; }
    char eb[96]; snprintf(eb, sizeof eb, "%s  ·  CONTROLS", g->title); upper(eb); eyebrow(x, y, eb);
    T(F_BOLD, 40, 0, x, y + 22, C_PAPER, "Controls");
    if (g->state != G_READY) { T(F_REG, 15, 0, x, y + 78, C_WARN, "Choose the game folder on the Set up page first."); return; }
    T(F_REG, 15, 0, x, y + 78, C_TEXT2, "Changes apply the next time the game starts.");
    float top = y + 112, view = LH - top - 24, maxs = total - view; if (maxs < 0) maxs = 0;
    if (inside(x, top, w, view) && wheel != 0) { scroll[g_page] -= wheel * 60; wheel = 0; }
    if (scroll[g_page] < 0) scroll[g_page] = 0; if (scroll[g_page] > maxs) scroll[g_page] = maxs;
    int click = mclick; if (!inside(x, top, w, view)) mclick = 0;
    gfx_clip((int)X(x - 4), (int)X(top), (int)X(w + 8), (int)X(view));
    float yy = top - scroll[g_page], y0 = yy;
    { int hv = inside(x, yy, w, 176); if (hv) hot_id = 2105;   /* the way to the bind screen */
      R(x, yy, w, 176, 5, hv ? HEX(0x211f25, 240) : HEX(0x19171c, 230)); FR(x, yy, w, 176, 5, 1, hv ? acc : C_BOX_LINE);
      T(F_SEMI, 22, 0, x + 28, yy + 30, C_PAPER, "Bind Controls");
      TWRAP(F_REG, 14, 20, x + 28, yy + 66, 400, C_TEXT2, "Choose the button for every action, for your controller and your keyboard, and try them out with your hero.");
      if (button(2106, x + 28, yy + 122, 190, 40, "Open", 1, 1)) bind_open();
      static const int two[2] = { PADART_KEYS, PADART_XBOX }; float pw = 288;
      for (int i = 0; i < 2; i++) { int f = i ? plat_handheld() ? PADART_DECK : two[1] : two[0]; const Image *im = b_picture(f, pw); gfx_image(C, im, X(x + w - (2 - i) * (pw + 24)), X(yy + 13), im->w, im->h, 1); }
      if (hv && mclick) bind_open();
      yy += 194; }
    static const char *const which[2] = { "Keyboard / Mouse", "Controller" };
    for (int i = 0; i < 2; i++) {
        float bw = 220, bx = x + i * bw; int hv = inside(bx, yy, bw, 40), on = pad == i; if (hv) hot_id = 2110 + i;
        R(bx, yy, bw, 40, 3, on ? accd : hv ? C_BTN_HOV : C_BTN); FR(bx, yy, bw, 40, 3, 1, on ? acc : hv ? C_BTN_LINE_HOV : C_BTN_LINE);
        centred(F_MED, 15, bx, yy + 20, bw, on ? HEX(0xffffff, 255) : C_TEXT2, which[i]);
        if (hv && mclick && !on) { pad = i; mclick = 0; }
    }
    yy += 50;
    if (!pad) {                                           /* the mode the game starts in (the game saves it when the key is pressed) */
        char f[PATHMAX + 64]; ctl_file(g, f); int on = ini_geti(f, "Keyboard", "CursorAim", 1);
        int hv = inside(x, yy, w, 58); if (hv) hot_id = 2190;
        R(x, yy, w, 58, 4, HEX(0x19171c, 225)); FR(x, yy, w, 58, 4, 1, C_BOX_LINE);
        T(F_MED, 15, 0, x + 18, yy + 10, C_PAPER, "Default to Cursor Aim");
        T(F_REG, 12.5f, 0, x + 18, yy + 32, C_DIM, "On: the hero faces and attacks toward the mouse pointer. Off: attacks go where the hero is walking.");
        float sx = x + w - 18 - 46; RH(sx, yy + 16, 46, 26, 13, on ? acc : HEX(0x38343f, 255), on ? acc2 : HEX(0x2c2a30, 255));
        gfx_circle(C, X(on ? sx + 33 : sx + 13), X(yy + 29), X(10), HEX(0xf1eadb, 255));
        if (hv && mclick) ini_seti(f, "Keyboard", "CursorAim", !on);
        yy += 66; yy += controls_pointer(x, yy, w) + 2;
    } else yy += controls_rumble(x, yy, w) + 2;
    yy += controls_items(x, yy, w, pad) + 8;
    yy += TWRAP(F_REG, 13, 19, x, yy, w, C_DIM, pad ?
        "Xbox, PlayStation, Switch Pro and most other controllers work.\nEvery player picks a device in the game: press Start on a controller, or Enter on the keyboard, to join." :
        "Every player picks a device in the game: press Enter on the keyboard, or Start on a controller, to join. Change Input in the pause menu moves a player to another one; there a left click picks the keyboard and mouse too.");
    total = yy - y0; mclick = click && !b_open; gfx_noclip(C);
}

/* ---- the game's own settings: the same pages as its Options menu, in the files it reads at start (port/host/settings.h, coop.h):
 * game.ini, coop.ini and graphics.ini in the game folder. Keys, ranges and defaults here must stay equal to port/host/settings.c ---- */
enum { GS_SWITCH, GS_PICK, GS_STEP, GS_SLIDE, GS_SIZE };   /* on/off, buttons side by side, < value >, a bar, the window's size (two keys) */
typedef struct {
    const char *label, *help, *file, *sec, *key; int kind, def;
    int lo, hi, step;                                       /* GS_SLIDE; step 0: 0-255 shown as percent */
    const int *vals; const char *const *names; int n;       /* GS_PICK, GS_STEP; names NULL: percent */
} GSet;
static const int v0123[] = { 0, 1, 2, 3 };
static const int gs_sizes[][2] = { { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1280, 960 }, { 1600, 900 }, { 1600, 1200 }, { 1920, 1080 }, { 1920, 1440 }, { 2560, 1440 }, { 3840, 2160 } };
static char *gs_file(const GSet *s, char *out) { snprintf(out, PATHMAX + 64, "%s/%s", g_games[g_sel].install, s->file); return out; }
static int gs_get(const GSet *s) { char f[PATHMAX + 64]; return ini_geti(gs_file(s, f), s->sec, s->key, s->def); }
static void gs_put(const GSet *s, int v) { char f[PATHMAX + 64]; if (!ini_seti(gs_file(s, f), s->sec, s->key, v)) status("Couldn't write %s", f); }
static int gs_arrow(int id, float x, float y, int right, int enabled) {
    int hv = enabled && inside(x, y, 32, 32); if (hv) hot_id = id;
    R(x, y, 32, 32, 3, hv ? C_BTN_HOV : C_BTN); FR(x, y, 32, 32, 3, 1, hv ? C_BTN_LINE_HOV : C_BTN_LINE);
    float cx = x + 16, cy = y + 16, d = right ? 3.5f : -3.5f; Color c = enabled ? C_TEXT2 : alpha(C_DIM, 120);
    gfx_line(C, X(cx - d), X(cy - 6), X(cx + d), X(cy), 2 * S, c); gfx_line(C, X(cx + d), X(cy), X(cx - d), X(cy + 6), 2 * S, c);
    return hv && mclick;
}
static int gs_bare;                                         /* 1: the row is part of a larger panel and draws no box of its own */
static float gs_row(int id, float x, float y, float w, const GSet *s, int enabled) {
    int v = gs_get(s), hov = inside(x, y, w, 58); float h = 66, cy = y + 29, rx = x + w - 18;
    if (hov) hot_id = id;
    if (!gs_bare) { R(x, y, w, 58, 4, HEX(0x19171c, 225)); FR(x, y, w, 58, 4, 1, C_BOX_LINE); }
    T(F_MED, 15, 0, x + 18, y + (s->help ? 10 : 19), enabled ? C_PAPER : alpha(C_DIM, 150), s->label);
    if (s->help) T(F_REG, 12.5f, 0, x + 18, y + 32, enabled ? C_DIM : alpha(C_DIM, 120), s->help);
    if (s->kind == GS_SWITCH) {
        RH(rx - 46, cy - 13, 46, 26, 13, v ? acc : HEX(0x38343f, 255), v ? acc2 : HEX(0x2c2a30, 255));
        gfx_circle(C, X(v ? rx - 13 : rx - 33), X(cy), X(10), HEX(0xf1eadb, 255));
        if (hov && mclick && enabled) gs_put(s, !v);
    } else if (s->kind == GS_PICK) {
        float bw = 112, bx = rx + 6 - s->n * bw;
        for (int i = 0; i < s->n; i++) {
            int on = v == s->vals[i]; float px = bx + i * bw; int hv = enabled && inside(px, cy - 16, bw - 6, 32);
            R(px, cy - 16, bw - 6, 32, 3, on && enabled ? accd : hv ? C_BTN_HOV : C_BTN); FR(px, cy - 16, bw - 6, 32, 3, 1, on && enabled ? acc : C_BTN_LINE);
            float tw = TW(F_REG, 13.5f, 0, s->names[i]); T(F_REG, 13.5f, 0, px + (bw - 6 - tw) / 2, cy - 9, !enabled ? alpha(C_DIM, 150) : on ? HEX(0xffffff, 255) : C_TEXT2, s->names[i]);
            if (hv && mclick) gs_put(s, s->vals[i]);
        }
    } else if (s->kind == GS_SLIDE) {
        int step = s->step ? s->step : 1; char t[16]; float bw = w > 900 ? 420 : 240, bx = rx - 62 - bw;
        if (enabled && mpress && inside(bx - 12, y, bw + 24, 58)) active_id = id;
        if (active_id == id || (enabled && mpress && inside(bx - 12, y, bw + 24, 58))) {
            float p = (mx - bx) / bw; p = p < 0 ? 0 : p > 1 ? 1 : p;
            int nv = s->lo + (int)(p * (s->hi - s->lo) / step + .5f) * step;
            if (nv != v) { gs_put(s, nv); v = nv; }
        }
        float p = (v - s->lo) / (float)(s->hi - s->lo); p = p < 0 ? 0 : p > 1 ? 1 : p;
        R(bx, cy - 4, bw, 8, 4, C_WELL); FR(bx, cy - 4, bw, 8, 4, 1, C_BTN_LINE); if (p > 0) RH(bx, cy - 4, bw * p, 8, 4, acc2, acc);
        gfx_circle(C, X(bx + bw * p), X(cy), X(active_id == id ? 11 : 9.5f), HEX(0xf1eadb, 255));
        snprintf(t, sizeof t, "%d%%", s->step ? v : (v * 100 + 127) / 255);
        T(F_REG, 14, 0, rx - TW(F_REG, 14, 0, t), cy - 9, C_TEXT2, t);
    } else {                                                /* GS_STEP, GS_SIZE */
        int n = s->n, at = -1; char t[32]; float bw = 170;
        if (s->kind == GS_SIZE) {
            GSet hh = *s; hh.key = "WindowHeight"; hh.def = 960; int vh = gs_get(&hh); n = sizeof gs_sizes / sizeof gs_sizes[0];
            for (int i = 0; i < n; i++) if (gs_sizes[i][0] == v && gs_sizes[i][1] == vh) at = i;
            snprintf(t, sizeof t, "%d x %d", v, vh);
            int go = 0; if (gs_arrow(id + 1, rx - bw - 72, cy - 16, 0, enabled && at != 0)) go = -1; if (gs_arrow(id + 2, rx - 32, cy - 16, 1, enabled && at != n - 1)) go = 1;
            if (go) { if (at < 0) { for (at = 0; at < n - 1 && gs_sizes[at][0] * gs_sizes[at][1] < v * vh; at++) {} if (go < 0 && at > 0) at--; } else at += go;   /* a size of one's own: the listed one next to it */
                gs_put(s, gs_sizes[at][0]); gs_put(&hh, gs_sizes[at][1]); }
        } else {
            for (int i = 0; i < n; i++) if (s->vals[i] == v) at = i;
            if (at >= 0 && s->names) snprintf(t, sizeof t, "%s", s->names[at]); else snprintf(t, sizeof t, s->names ? "%d" : "%d%%", v);
            int go = 0; if (gs_arrow(id + 1, rx - bw - 72, cy - 16, 0, enabled && at != 0)) go = -1; if (gs_arrow(id + 2, rx - 32, cy - 16, 1, enabled && at != n - 1)) go = 1;
            if (go) { if (at < 0) { for (at = n - 1; at > 0 && s->vals[at] > v; at--) {} if (go > 0 && at < n - 1) at++; } else at += go; gs_put(s, s->vals[at]); }
        }
        R(rx - bw - 36, cy - 16, bw, 32, 3, C_WELL); FR(rx - bw - 36, cy - 16, bw, 32, 3, 1, C_BTN_LINE);
        float tw = TW(F_REG, 13.5f, 0, t); T(F_REG, 13.5f, 0, rx - 36 - bw + (bw - tw) / 2, cy - 9, enabled ? C_TEXT2 : alpha(C_DIM, 150), t);
    }
    return h;
}
/* the title of a settings page; 0 when there is no game folder yet */
static int gs_head(const char *title, const char *text) {
    Game *g = &g_games[g_sel]; float x = 276, y = 44; char eb[96]; snprintf(eb, sizeof eb, "%s  ·  %s", g->title, title); upper(eb); eyebrow(x, y, eb);
    T(F_BOLD, 40, 0, x, y + 22, C_PAPER, title);
    if (g->state != G_READY) { T(F_REG, 15, 0, x, y + 78, C_WARN, "Choose the game folder on the Set up page first."); return 0; }
    T(F_REG, 15, 0, x, y + 78, C_TEXT2, text); return 1;
}
#define GS_APPLY "Changes apply the next time the game starts."
/* two settings that stand on the Controls page, as in the game */
static float controls_pointer(float x, float y, float w) {
    static const char *const n_cur[] = { "Steel", "Gilded", "Blackened", "Painted" };
    static const GSet s = { "Mouse Pointer", "The gauntlet pointer's finish; its color follows your hero", "graphics.ini", "Graphics", "Cursor", GS_PICK, 0, 0, 0, 0, v0123, n_cur, 4 };
    return gs_row(3220, x, y, w, &s, !cap.kind);
}
static float controls_rumble(float x, float y, float w) {   /* each player's own: a lit button is on */
    R(x, y, w, 58, 4, HEX(0x19171c, 225)); FR(x, y, w, 58, 4, 1, C_BOX_LINE);
    T(F_MED, 15, 0, x + 18, y + 10, C_PAPER, "Rumble");
    T(F_REG, 12.5f, 0, x + 18, y + 32, C_DIM, "The controller shakes when the hero is hit. Lit players have it on.");
    for (int i = 0; i < 8; i++) {
        char sec[16], t[16]; snprintf(sec, sizeof sec, "Player%d", i + 1); snprintf(t, sizeof t, "Player %d", i + 1);
        GSet s = { "Rumble", NULL, "game.ini", sec, "Rumble", GS_SWITCH, 1 };
        float bw = 84, px = x + w - 12 - (8 - i) * bw, by = y + 13; int on = gs_get(&s), hv = !cap.kind && inside(px, by, bw - 6, 32); if (hv) hot_id = 3230 + i;
        R(px, by, bw - 6, 32, 3, on ? accd : hv ? C_BTN_HOV : C_BTN); FR(px, by, bw - 6, 32, 3, 1, on ? acc : hv ? C_BTN_LINE_HOV : C_BTN_LINE);
        float tw = TW(F_REG, 13.5f, 0, t); T(F_REG, 13.5f, 0, px + (bw - 6 - tw) / 2, by + 7, on ? HEX(0xffffff, 255) : C_TEXT2, t);
        if (hv && mclick) gs_put(&s, !on);
    }
    return 66;
}
/* whose settings a page shows: Controls and Game Options go by the same tabs */
static int g_who;
static float player_tabs(int id, float x, float y, float w) {
    for (int i = 0; i < 8; i++) {
        char t[16]; float st = w / 8, bw = st - 6, px = x + i * st + 3; int hv = !cap.kind && inside(px, y, bw, 32); if (hv) hot_id = id + i; snprintf(t, sizeof t, "Player %d", i + 1);
        R(px, y, bw, 32, 3, i == g_who ? accd : hv ? C_BTN_HOV : C_BTN); FR(px, y, bw, 32, 3, 1, i == g_who ? acc : C_BTN_LINE);
        float tw = TW(F_REG, 13.5f, 0, t); T(F_REG, 13.5f, 0, px + (bw - tw) / 2, y + 7, i == g_who ? HEX(0xffffff, 255) : C_TEXT2, t);
        if (hv && mclick) g_who = i;
    }
    return 44;
}
/* special items: how each device picks them, and which item is kept in which box (the game's Item Slots page). The names are in the
 * order of port/host/itemicon.c, whose numbers from 1 are what ItemSlot1-12 hold; by_name is that list sorted, without the second Speed */
static float controls_items(float x, float y, float w, int pad) {
    static const char *const n_it[] = { "Original", "Bar", "Grid" };
    static const char *const names[] = { "Any item",
        "Fire Amulet", "Electric Amulet", "Light Amulet", "Acid Amulet", "Three Way Shot", "Super Shot", "Reflective Shot",
        "Five Way Shot", "Thunder Hammer", "Rapid Fire", "Gas Mask", "Invulnerable", "Reflective Shield", "Halo",
        "Gold Invulnerable", "Fire Shield", "Electric Shield", "Speed", "Levitation", "X Ray", "Invisible",
        "Stop Time", "Fire Breath", "Acid Breath", "Electric Breath", "Phoenix", "Growth", "Shrink Enemies",
        "Pojo", "Boss Horns", "Boss Mask", "Right Gauntlet", "Left Gauntlet", "Speed", "Turbo",
        "Mikey", "Hand Of Death", "Health Vampire" };
    static const unsigned char by_name[] = { 0, 4, 24, 30, 31, 2, 25, 17, 1, 23, 16, 8, 11, 15, 27, 14, 37, 38, 21, 12, 33, 19, 3, 36, 26, 29, 10, 13, 7, 32, 28, 18, 22, 6, 5, 9, 35, 20 };
    static const signed char at[12][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 }, { 1, -1 }, { 1, 1 }, { -1, 1 }, { -1, -1 }, { 0, -2 }, { 2, 0 }, { 0, 2 }, { -2, 0 } };
    static int box = -1; float y0 = y; char sec[16], key[16], f[PATHMAX + 64]; int v[12];
    eyebrow(x, y + 6, "SPECIAL ITEMS  ·  EACH PLAYER'S OWN"); y += 30; y += player_tabs(3300, x, y, w);
    snprintf(sec, sizeof sec, "Player%d", g_who + 1); snprintf(f, sizeof f, "%s/game.ini", g_games[g_sel].install);
    GSet s = { "Special items", pad ? "Bar: a row of slots that turns. Grid: the D-pad opens the slots, A uses, B closes." : "Bar: a row of slots that turns. Grid: Previous and Next Item go through the slots.",
        "game.ini", sec, pad ? "ItemsController" : "ItemsKeyboard", GS_PICK, ini_geti(f, sec, "Items", 1), 0, 0, 0, v0123, n_it, 3 };
    y += gs_row(3310, x, y, w, &s, !cap.kind);
    if (!gs_get(&s)) return y - y0;
    static int open;                                      /* closed at first, so that the keys below stay near: a page of its own in the game */
    R(x, y, w, 58, 4, HEX(0x19171c, 225)); FR(x, y, w, 58, 4, 1, C_BOX_LINE);
    int bar = gs_get(&s) == 1;                            /* the bar's slots in a row, the grid's as a diamond */
    T(F_MED, 15, 0, x + 18, y + 10, C_PAPER, bar ? "Bar slots" : "Grid slots");
    T(F_REG, 12.5f, 0, x + 18, y + 32, C_DIM, bar ? "Choose the items on the bar and their order, and keep slots for items you don't have yet" : "Choose which item goes where in the grid, and keep slots for items you don't have yet");
    if (button(3319, x + w - 12 - 118, y + 13, 112, 32, open ? "Close" : "Customize", 0, !cap.kind)) { open = !open; box = -1; mclick = 0; }
    y += 66;
    if (!open) return y - y0;
    T(F_REG, 13, 0, x, y + 4, C_DIM, box < 0 ? bar ? "The bar from left to right; after 12 comes 1 again. Click a slot to choose its item. The grid uses the same slots." : "Click a slot to choose its item. The bar uses the same slots, in the order of their numbers." : "Now click the item for the lit slot. One that is in another slot trades places.");
    for (int i = 0; i < 12; i++) { snprintf(key, sizeof key, "ItemSlot%d", i + 1); v[i] = ini_geti(f, sec, key, 0); if (v[i] < 0 || v[i] > 38) v[i] = 0; }
    y += 32; float st = w / 5;
    for (int i = 0; bar && i < 12; i++) {
        char t[8]; snprintf(t, sizeof t, "%d", i + 1); float bw = w / 12 - 6, px = x + i * w / 12 + 3; int hv = !cap.kind && inside(px, y, bw, 58); if (hv) hot_id = 3320 + i;
        R(px, y, bw, 58, 3, i == box ? accd : hv ? C_BTN_HOV : C_BTN); FR(px, y, bw, 58, 3, 1, i == box ? acc : v[i] ? C_BTN_LINE_HOV : C_BTN_LINE);
        float tw = TW(F_MED, 15, 0, t); T(F_MED, 15, 0, px + (bw - tw) / 2, y + 8, i == box ? HEX(0xffffff, 255) : C_TEXT2, t);
        float sz = 12.5f; tw = TW(F_REG, sz, 0, names[v[i]]); while (tw > bw - 10 && sz > 8) { sz -= 0.5f; tw = TW(F_REG, sz, 0, names[v[i]]); }
        T(F_REG, sz, 0, px + (bw - tw) / 2, y + 32, i == box ? HEX(0xffffff, 255) : v[i] ? C_PAPER : C_DIM, names[v[i]]);
        if (hv && mclick) { box = box == i ? -1 : i; mclick = 0; }
    }
    for (int i = 0; !bar && i < 12; i++) {
        char t[48]; snprintf(t, sizeof t, "%d   %s", i + 1, names[v[i]]); float bw = st - 8, px = x + (at[i][0] + 2) * st + 4, py = y + (at[i][1] + 2) * 44; int hv = !cap.kind && inside(px, py, bw, 36); if (hv) hot_id = 3320 + i;
        R(px, py, bw, 36, 3, i == box ? accd : hv ? C_BTN_HOV : C_BTN); FR(px, py, bw, 36, 3, 1, i == box ? acc : v[i] ? C_BTN_LINE_HOV : C_BTN_LINE);
        float tw = TW(F_REG, 13.5f, 0, t); T(F_REG, 13.5f, 0, px + (bw - tw) / 2, py + 9, i == box ? HEX(0xffffff, 255) : v[i] ? C_PAPER : C_DIM, t);
        if (hv && mclick) { box = box == i ? -1 : i; mclick = 0; }
    }
    if (button(3318, bar ? x + 3 : x, y + (bar ? 68 : 4 * 44), st - 8, 36, "Reset slots", 0, !cap.kind)) { for (int i = 0; i < 12; i++) if (v[i]) { snprintf(key, sizeof key, "ItemSlot%d", i + 1); ini_seti(f, sec, key, 0); } box = -1; }
    y += bar ? 68 + 44 + 10 : 5 * 44 + 10;
    if (box >= 0) {
        int n = (int)sizeof by_name;
        for (int i = 0; i < n; i++) {
            int id = by_name[i]; float bw = st - 8, px = x + (i % 5) * st + 4, py = y + (i / 5) * 38; int on = v[box] == id, hv = !cap.kind && inside(px, py, bw, 32); if (hv) hot_id = 3340 + i;
            R(px, py, bw, 32, 3, on ? accd : hv ? C_BTN_HOV : C_BTN); FR(px, py, bw, 32, 3, 1, on ? acc : C_BTN_LINE);
            float tw = TW(F_REG, 13.5f, 0, names[id]); T(F_REG, 13.5f, 0, px + (bw - tw) / 2, py + 7, on ? HEX(0xffffff, 255) : C_TEXT2, names[id]);
            if (hv && mclick) {
                for (int k = 0; id && k < 12; k++) if (k != box && v[k] == id) { snprintf(key, sizeof key, "ItemSlot%d", k + 1); ini_seti(f, sec, key, v[box]); }
                snprintf(key, sizeof key, "ItemSlot%d", box + 1); if (!ini_seti(f, sec, key, id)) status("Couldn't write %s", f);
                box = -1; mclick = 0; break;
            }
        }
        y += (n + 4) / 5 * 38 + 10;
    }
    return y - y0;
}
static void audio_page(void) {
    static const char *const n_st[] = { "Mono", "Stereo" };
    static const GSet s[] = {
        { "Music volume", NULL, "game.ini", "Audio", "MusicVolume", GS_SLIDE, 128, 0, 255, 0 },
        { "Sfx volume", "Everything but the music", "game.ini", "Audio", "SfxVolume", GS_SLIDE, 128, 0, 255, 0 },
        { "Sound", NULL, "game.ini", "Audio", "Stereo", GS_PICK, 1, 0, 0, 0, v0123, n_st, 2 } };
    if (!gs_head("Audio", GS_APPLY)) return;
    float y = 160; for (int i = 0; i < 3; i++) y += gs_row(3000 + i * 4, 276, y, LW - 276 - 56, &s[i], 1);
}
static void rules_page(void) {
    static const char *const n_mp[] = { "Off", "Shots stun", "Shots hurt" };
    static const GSet s[] = {
        { "Party cameras", "Leave the group and get your own window", "coop.ini", "Coop", "PartyCameras", GS_SWITCH, 1 },
        { "Player markers", "Arrows point to heroes out of view", "coop.ini", "Coop", "PlayerMarkers", GS_SWITCH, 1 },
        { "Revive", "Stand by a fallen hero to bring them back", "coop.ini", "Coop", "Revive", GS_SWITCH, 0 },
        { "Shared loot", "Gold is split evenly between all heroes", "coop.ini", "Coop", "SharedLoot", GS_SWITCH, 0 },
        { "Shared XP", "XP from each kill is split evenly", "coop.ini", "Coop", "SharedXP", GS_SWITCH, 0 },
        { "Veteran mode", "More heroes, stronger foes, richer rewards", "coop.ini", "Coop", "VeteranMode", GS_SWITCH, 1 },
        { "Hero collision", "Off lets heroes walk through each other", "coop.ini", "Coop", "HeroCollision", GS_SWITCH, 1 },
        { "Friendly fire", "What your attacks do to other heroes", "coop.ini", "Coop", "MultiplayerMode", GS_PICK, 0, 0, 0, 0, v0123, n_mp, 3 } };
    if (!gs_head("Coop Rules", GS_APPLY " Online, the host's rules count.")) return;
    float y = 160; for (int i = 0; i < 8; i++) y += gs_row(3100 + i * 4, 276, y, LW - 276 - 56, &s[i], 1);
}
static void options_page(void) {
    static const char *const n_df[] = { "Easy", "Medium", "Hard" };
    static const GSet s[] = {
        { "Difficulty", NULL, "game.ini", "Game", "Difficulty", GS_PICK, 1, 0, 0, 0, v0123, n_df, 3 },
        { "Compass", "Shows the way in the levels", "game.ini", "Game", "Compass", GS_SWITCH, 0 } };
    static const char *const sec[] = { "Player1", "Player2", "Player3", "Player4", "Player5", "Player6", "Player7", "Player8" };
    GSet p[] = {
        { "Auto aim", NULL, "game.ini", NULL, "AutoAim", GS_SWITCH, 1 },
        { "Auto attack", NULL, "game.ini", NULL, "AutoAttack", GS_SWITCH, 1 } };
    float x = 276, w = LW - 276 - 56, y = 160;
    if (!gs_head("Game Options", GS_APPLY)) return;
    for (int i = 0; i < 2; i++) y += gs_row(3200 + i * 4, x, y, w, &s[i], 1);
    y += 16; eyebrow(x, y + 8, "EACH PLAYER'S OWN"); y += 30;
    y += player_tabs(3240, x, y, w);
    for (int i = 0; i < 2; i++) { p[i].sec = sec[g_who]; y += gs_row(3260 + i * 4, x, y, w, &p[i], 1); }
}
static void graphics_page(void) {
    static const char *const n_dm[] = { "Windowed", "Fullscreen" }, *const n_sc[] = { "Fit", "Pixel perfect", "Stretch" }, *const n_uf[] = { "Smooth", "Sharp" },
        *const n_ms[] = { "Off", "2x", "4x", "8x" }, *const n_tx[] = { "Original", "Smooth", "Smooth mipmaps" }, *const n_an[] = { "Off", "2x", "4x", "8x", "16x" },
        *const n_fr[] = { "30", "60", "90", "120", "144", "165", "240", "Unlimited" },
        *const n_mo[] = { "Main", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16" };
    static const int v_fr[] = { 30, 60, 90, 120, 144, 165, 240, 0 }, v_ui[] = { 50, 75, 100, 125, 150, 175, 200 }, v_rs[] = { 50, 75, 100, 150, 200, 250, 300, 400 },
        v_ms[] = { 0, 2, 4, 8 }, v_an[] = { 1, 2, 4, 8, 16 }, v_mo[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
#define G(label, key, kind, def, ...) { label, NULL, "graphics.ini", "Graphics", key, kind, def, __VA_ARGS__ }
    static GSet s[] = {
        G("Display mode", "DisplayMode", GS_PICK, 0, 0, 0, 0, v0123, n_dm, 2), G("Monitor", "Monitor", GS_STEP, 0, 0, 0, 0, v_mo, n_mo, 1),
        G("Window size", "WindowWidth", GS_SIZE, 1280, 0), G("Widescreen", "Widescreen", GS_SWITCH, 1, 0),
        G("Scaling", "ScaleMode", GS_PICK, 0, 0, 0, 0, v0123, n_sc, 3), G("Frame rate", "FrameRate", GS_STEP, 60, 0, 0, 0, v_fr, n_fr, 8),
        G("VSync", "VSync", GS_SWITCH, 0, 0), G("Show FPS", "ShowFPS", GS_SWITCH, 0, 0), G("UI scale", "UIScale", GS_STEP, 100, 0, 0, 0, v_ui, NULL, 7),
        G("Render scale", "RenderScale", GS_STEP, 100, 0, 0, 0, v_rs, NULL, 8), G("Scaling filter", "UpscaleFilter", GS_PICK, 0, 0, 0, 0, v0123, n_uf, 2),
        G("Anti-aliasing", "MSAA", GS_STEP, 0, 0, 0, 0, v_ms, n_ms, 4), G("Textures", "TextureFilter", GS_STEP, 0, 0, 0, 0, v0123, n_tx, 3),
        G("Anisotropic", "Anisotropy", GS_STEP, 1, 0, 0, 0, v_an, n_an, 5),
        G("Brightness", "Brightness", GS_SLIDE, 100, 50, 150, 5), G("Contrast", "Contrast", GS_SLIDE, 100, 50, 150, 5),
        G("Saturation", "Saturation", GS_SLIDE, 100, 0, 200, 10), G("Gamma", "Gamma", GS_SLIDE, 100, 50, 200, 5) };
#undef G
    enum { N = sizeof s / sizeof s[0], DISPLAY = 9 };
    float x = 276, w = LW - 276 - 56, cw = (w - 16) / 2, y = 160; int nm = plat_monitor_count(); if (nm > 16) nm = 16;
    if (!gs_head("Graphics", GS_APPLY)) return;
    s[1].n = nm + 1;
    int en[N]; for (int i = 0; i < N; i++) en[i] = 1;       /* as the game's pages: lines that do nothing with the others are greyed */
    en[1] = nm > 1; en[2] = gs_get(&s[0]) == 0; en[4] = !gs_get(&s[3]); en[10] = gs_get(&s[9]) < 100; en[13] = gs_get(&s[12]) == 2;
    eyebrow(x, y, "DISPLAY"); eyebrow(x + cw + 16, y, "PICTURE");
    if (button(3399, x + w - 150, 60, 150, 36, "Defaults", 0, 1)) {
        for (int i = 0; i < N; i++) gs_put(&s[i], s[i].def);
        GSet hh = s[2]; hh.key = "WindowHeight"; gs_put(&hh, 960);
        status("Graphics are back to the defaults.", 0); }
    for (int i = 0; i < N; i++) { int c = i >= DISPLAY; gs_row(3300 + i * 4, x + c * (cw + 16), y + 26 + (c ? i - DISPLAY : i) * 66, cw, &s[i], en[i]); }
}

/* ---- setup: the game built on this PC from the player's own disc (setup\setup.ps1 beside the launcher, in a release) ---- */
#ifdef LAUNCHER_LINUX
#define DISC_WHAT "GameCube disc"
#define SETUP_NOTE "The game folder then holds your disc's files: keep it to yourself and share this release instead."
#else
#define DISC_WHAT "GameCube disc (*.iso, *.gcm, *.ciso) or extracted disc (sys\\main.dol)"
#define SETUP_NOTE "The built game contains the game's own program: keep it to yourself and share this release instead."
#endif
static struct { int on, pct, code, done; char msg[256], left[64], err[400]; } su;
static int setup_have(void) { char p[PATHMAX + 64]; snprintf(p, sizeof p, "%s/" SETUP_FILE, g_root); return plat_exists(p); }
static void setup_open(void) { ui_select_game(0); ui_set_page(P_SETUP); }   /* Dark Legacy's, whichever game was selected */
static int setup_made(const char *dir) { char p[PATHMAX + 64]; snprintf(p, sizeof p, "%s/.made-by-setup", dir); return dir[0] && plat_exists(p); }
static void read_line(const char *dir, const char *rel, char *out, int cap) {
    char p[PATHMAX + 64]; snprintf(p, sizeof p, "%s/%s", dir, rel); out[0] = 0;
    FILE *f = fopen(p, "rb"); if (!f) return; if (!fgets(out, cap, f)) out[0] = 0; fclose(f);
    out[strcspn(out, "\r\n")] = 0; if (!strncmp(out, "\xEF\xBB\xBF", 3)) memmove(out, out + 3, strlen(out + 3) + 1);   /* (PowerShell's byte order mark) */
}
/* the game was built from another release than this launcher's (source\ is only in releases) */
static int setup_update(Game *g, char *have, char *want, int cap) {
    if (strcmp(g->id, "darklegacy") || g->state != G_READY || !setup_have() || !setup_made(g->install)) return 0;
    read_line(g->install, "version.txt", have, cap); read_line(g_root, VERSION_FILE, want, cap);
    return want[0] && strcmp(have, want);
}
/* the game goes into a folder beside the launcher unless the player picks another */
#ifdef LAUNCHER_MAC        /* beside its gldata: the app can be anywhere, also where it can't be written to */
static void setup_default_dir(char *out, int cap) { snprintf(out, cap, "%.*sGauntletDL-Native", (int)(strrchr(g_data, '/') + 1 - g_data), g_data); }
#else
static void setup_default_dir(char *out, int cap) { snprintf(out, cap, "%s%sGauntletDL-Native", g_root, strchr(g_root, '/') ? "/" : "\\"); }
#endif
/* Play's folder from now on; the launcher's pictures are taken from the game there again */
static void use_folder(Game *g, const char *dir) {
    char m[PATHMAX + 64]; snprintf(m, sizeof m, "%s/art/%s/" ART_MARK, g_data, g->id);
    game_set_install(g, dir); if (g->state == G_READY) remove(m);
    ui_select_game((int)(g - g_games));
}
static void setup_dir(Game *g, char *out, int cap) {
    if (g->state == G_READY) { snprintf(out, cap, "%s", g->install); return; }
    ini_gets(g_cfg, g->id, "SetupFolder", "", out, cap); if (!out[0]) setup_default_dir(out, cap);
}
/* progress lines are "[ 42%] text | time left", problems "error: text" */
static void setup_line(const char *l) {
    int p; if (!l[0]) return;
    if (!strncmp(l, "error:", 6)) { if (!su.err[0]) snprintf(su.err, sizeof su.err, "%s", l + 7); return; }
    if (l[0] == '[' && sscanf(l + 1, "%d%%", &p) == 1) { const char *b = strchr(l, ']'); su.pct = p < 0 ? 0 : p > 100 ? 100 : p; if (b && b[1]) snprintf(su.msg, sizeof su.msg, "%s", b + 2);
        char *e = strstr(su.msg, " | "); su.left[0] = 0; if (e) { snprintf(su.left, sizeof su.left, "%s", e + 3); *e = 0; } }
}
#ifdef LAUNCHER_LINUX
static const char *quoted(char *out, int cap, const char *s) {        /* one word for the shell, whatever is in it */
    int n = 0; out[n++] = '\''; for (; *s && n < cap - 6; s++) if (*s == '\'') { memcpy(out + n, "'\\''", 4); n += 4; } else out[n++] = *s;
    out[n++] = '\''; out[n] = 0; return out;
}
#endif
static void setup_start(Game *g, const char *disc, const char *dir) {
    char cmd[PATHMAX * 4], err[256], root[PATHMAX]; snprintf(root, sizeof root, "%s", g_root);
#ifdef _WIN32
    for (char *p = root; *p; p++) if (*p == '/') *p = '\\';
    snprintf(cmd, sizeof cmd, "powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"%s\\setup\\setup.ps1\" -Root \"%s\" -Data \"%s\" -Disc \"%s\"", root, root, dir, disc);
#elif defined LAUNCHER_LINUX
    char a[PATHMAX + 32], q[3][PATHMAX + 64]; snprintf(a, sizeof a, "%s/" SETUP_FILE, root);
    snprintf(cmd, sizeof cmd, "%s -setup %s -disc %s", quoted(q[0], sizeof q[0], a), quoted(q[1], sizeof q[1], dir), quoted(q[2], sizeof q[2], disc));
#else
    snprintf(cmd, sizeof cmd, "\"%s/setup/setup_test.sh\" \"%s\" \"%s\"", root, dir, disc);
#endif
    memset(&su, 0, sizeof su); snprintf(su.msg, sizeof su.msg, "Starting the setup...");
    if (!proc_start(cmd, g_root, err, sizeof err)) { status("%s", err); return; }
    ini_set(g_cfg, g->id, "SetupFolder", dir); su.on = 1;
}
/* the disc chosen here, or the one the game was made from */
static void setup_disc(Game *g, const char *dir, char *disc, int cap) {
    ini_gets(g_cfg, g->id, "Disc", "", disc, cap); if (!disc[0]) read_line(dir, "setup-files/disc.txt", disc, cap);
#if defined LAUNCHER_LINUX && !defined LAUNCHER_MAC    /* (a Mac would ask the player about each folder that is looked in) */
    static char found[PATHMAX]; static int looked;            /* a Steam Deck in Gaming Mode has no window to choose a file */
    if (!disc[0] && !looked) { looked = 1; if (!plat_find_disc(found, sizeof found)) found[0] = 0; }
    if (!disc[0]) snprintf(disc, cap, "%s", found);
#endif
}

/* ---- updates (setup\update.ps1): look for a newer release on GitHub, swap it in, restart, and run the setup ---- */
static struct { int on, quiet, pct; char msg[256], err[300], ver[40]; } up;      /* on: 1 looking, 2 installing */
static int update_have(void) { char p[PATHMAX + 64], v[64]; snprintf(p, sizeof p, "%s/" UPDATE_FILE, g_root); read_line(g_root, VERSION_FILE, v, sizeof v); return v[0] && plat_exists(p); }
static int update_run(const char *script, const char *what, char *err, int cap) {
    char cmd[PATHMAX * 3], root[PATHMAX]; snprintf(root, sizeof root, "%s", g_root);
#ifdef _WIN32
    for (char *q = root; *q; q++) if (*q == '/') *q = '\\';
    snprintf(cmd, sizeof cmd, "powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"%s\\%s\\update.ps1\" -Root \"%s\" %s", root, script, root, what);
#elif defined LAUNCHER_LINUX
    char a[PATHMAX + 32], q[2][PATHMAX + 64]; snprintf(a, sizeof a, "%s/%s/update.py", root, script);
    snprintf(cmd, sizeof cmd, "exec python3 -I %s --root %s %s", quoted(q[0], sizeof q[0], a), quoted(q[1], sizeof q[1], root), what);
#else
    snprintf(cmd, sizeof cmd, "\"%s/%s/update_test.sh\" %s", root, script, what);
#endif
    return proc_start(cmd, g_root, err, cap);
}
static void update_start(int install, int quiet) {   /* quiet: the look at the launcher's start says nothing unless there is a new version */
    char err[256];
    if (proc_running() || (install && hd_downloading())) { if (!quiet) status("Wait until the current task is done.", 0); return; }
    up.pct = 0; up.err[0] = 0; up.quiet = quiet; snprintf(up.msg, sizeof up.msg, "Starting the update...");
    if (!update_run("setup", install ? "-Install" : "-Check", err, sizeof err)) { if (!quiet) status("%s", err); return; }
    up.on = install ? 2 : 1; if (install) { su.done = 0; setup_open(); }
}
static void update_poll(void) {
    if (!up.on) return;
    int run = proc_running(), p; char l[600];
    while (proc_read_line(l, sizeof l)) {
        if (!strncmp(l, "error:", 6)) { if (!up.err[0]) snprintf(up.err, sizeof up.err, "%s", l + 7); }
        else if (!strncmp(l, "new: ", 5)) snprintf(up.ver, sizeof up.ver, "%s", l + 5);
        else if (!strcmp(l, "none")) up.ver[0] = 0;
        else if (l[0] == '[' && sscanf(l + 1, "%d%%", &p) == 1) { const char *b = strchr(l, ']'); up.pct = p < 0 ? 0 : p > 100 ? 100 : p; if (b && b[1]) snprintf(up.msg, sizeof up.msg, "%s", b + 2); }
    }
    if (run) return;
    int was = up.on, bad = proc_exit_code() || up.err[0]; up.on = 0;
    if (was == 1) {
        if (up.ver[0]) status("Version %s is available.", up.ver);
        else if (!up.quiet) status(!bad ? "You have the newest version." : up.err[0] ? up.err : "Couldn't look for updates.", 0);
        up.err[0] = 0; return; }
    if (bad) { if (!up.err[0]) snprintf(up.err, sizeof up.err, "The update was stopped."); return; }
    if (up.pct < 100) { status("You have the newest version.", 0); return; }          /* (taken back meanwhile) */
    char exe[PATHMAX + 64], err[256]; snprintf(exe, sizeof exe, "%s/" LAUNCHER_EXE, g_root);
    ini_seti(g_cfg, "Launcher", "AfterUpdate", 1);
    if (plat_run(exe, "", g_root, err, sizeof err)) g_quit = 1; else snprintf(up.err, sizeof up.err, "Updated. Close the launcher and start it again.");
}
static void setup_poll(void) {
    if (!su.on) return;
    int run = proc_running(); char l[600]; while (proc_read_line(l, sizeof l)) setup_line(l);
    if (run) return;
    su.on = 0; su.done = 1; su.code = proc_exit_code();
    Game *g = &g_games[0]; char dir[PATHMAX]; setup_dir(g, dir, sizeof dir);
    if (!su.code) { use_folder(g, dir); status("%s is ready to play.", g->title); }
    else if (!su.err[0]) snprintf(su.err, sizeof su.err, "The setup was stopped. Starting it again continues where it can.");
}
static void path_box(float x, float y, float w, const char *path, const char *none) {
    R(x, y, w, 44, 3, C_WELL); FR(x, y, w, 44, 3, 1, HEX(0x37333e, 255));
    gfx_clip((int)X(x + 8), (int)X(y), (int)X(w - 16), (int)X(44)); T(F_MONO, 13, 0, x + 14, y + 13, path[0] ? C_TEXT2 : C_DIM, path[0] ? path : none); gfx_noclip(C);
}
/* the one game folder: the setup builds there and Play starts the game from there. Picking a folder that holds a game uses it at
 * once; any other gets a GauntletDL-Native folder of its own for the setup to fill */
static void setup_folder(Game *g, float x, float y, float w, const char *dir) {
    int here = g->state == G_READY && !strcmp(dir, g->install);
    eyebrow(x + 24, y, "GAME FOLDER");
    path_box(x + 24, y + 26, w - 184, dir, "");
    T(F_REG, 14, 0, x + 24, y + 80, C_DIM, here ? "The game is here, and Play starts it from here." : "The game will be built here. Already have it on this PC? Choose its folder instead.");
    if (!button(601, x + w - 144, y + 26, 120, 44, "Change...", 0, !su.on && up.on != 2)) return;
    char f[PATHMAX - 24], d[PATHMAX]; if (!plat_pick_folder(f, sizeof f, "Choose the game's folder, or where a new one should go")) return;
    size_t L = strlen(f); while (L && (f[L - 1] == '\\' || f[L - 1] == '/')) f[--L] = 0;
    if (g->find_install(f) || setup_made(f) || (L > 17 && !strcmp(f + L - 17, "GauntletDL-Native"))) snprintf(d, sizeof d, "%s", f); else snprintf(d, sizeof d, "%s%sGauntletDL-Native", f, strchr(f, '/') ? "/" : "\\");
    ini_set(g_cfg, g->id, "SetupFolder", d); use_folder(g, d);
    status(g->state == G_READY ? "Found %s." : "No game there yet. The setup will build it.", g->title);
}
static void setup_page(void) {
    Game *g = &g_games[g_sel]; float x = 276, y = 44, w = LW - 276 - 56; char disc[PATHMAX], dir[PATHMAX], v0[64], v1[64];
    eyebrow(x, y, "DARK LEGACY  ·  SETUP"); T(F_BOLD, 40, 0, x, y + 22, C_PAPER, "Set up the game");
    if (!setup_have()) {
        TWRAP(F_REG, 16, 26, x, y + 78, 860, C_TEXT2, "The game will be built on this PC from your own disc (USA, GUNE5D): the setup extracts the disc, downloads the compiler once and compiles the game from its source code. It comes with the first release of the launcher.\n\nUntil then, choose a folder that already holds GauntletDL.exe and the game's files.");
        setup_dir(g, dir, sizeof dir); R(x, y + 270, w, 138, 4, HEX(0x19171c, 225)); FR(x, y + 270, w, 138, 4, 1, HEX(0x37333e, 255));
        setup_folder(g, x, y + 290, w, dir);
        return;
    }
#ifdef LAUNCHER_LINUX
    TWRAP(F_REG, 16, 26, x, y + 78, w, C_TEXT2, "The game needs the files of your own disc (USA, Revision 1). The setup copies them out of your disc image, which takes a minute or so and about 1.2 GB of space, and puts the game together. Saves and settings are kept when you run it again.");
#else
    TWRAP(F_REG, 16, 26, x, y + 78, w, C_TEXT2, "The game is built on this PC from your own disc (USA, Revision 1). It extracts the disc, downloads the compiler once (about 180 MB) and compiles the game from its source code: a few minutes on a fast PC, longer on a slow laptop, and about 2.5 GB of space. Saves and settings are kept when you run it again.");
#endif
    setup_dir(g, dir, sizeof dir); setup_disc(g, dir, disc, sizeof disc);
    float yy = y + 200;
    R(x, yy, w, 236, 4, HEX(0x19171c, 225)); FR(x, yy, w, 236, 4, 1, HEX(0x37333e, 255));
#ifdef LAUNCHER_LINUX
    eyebrow(x + 24, yy + 20, "YOUR DISC (.ISO, .GCM OR .CISO)");
#else
    eyebrow(x + 24, yy + 20, "YOUR DISC (.ISO, .GCM, .CISO, OR SYS\\MAIN.DOL OF AN EXTRACTED DISC)");
#endif
    path_box(x + 24, yy + 46, w - 184, disc, "No disc chosen");
    if (button(600, x + w - 144, yy + 46, 120, 44, "Browse...", 0, !su.on)) { char f[PATHMAX];
        if (plat_pick_file(f, sizeof f, "Choose your Gauntlet Dark Legacy (USA, Revision 1) disc", DISC_WHAT, DISC_FILES)) ini_set(g_cfg, g->id, "Disc", f); }
    setup_folder(g, x, yy + 118, w, dir);
    yy += 256;
    int upd = setup_update(g, v0, v1, sizeof v0);
    if (up.on == 2 || (up.err[0] && !up.on && !su.on)) {
        char lb[64]; snprintf(lb, sizeof lb, up.on ? "UPDATING  ·  %d%%" : "UPDATE NOT FINISHED", up.pct); eyebrow(x, yy + 4, lb);
        R(x, yy + 32, w - 220, 8, 4, C_WELL); if (up.pct > 0) RH(x, yy + 32, (w - 220) * up.pct / 100.f, 8, 4, acc2, acc);
        TWRAP(F_MONO, 12.5f, 20, x, yy + 54, w - 220, up.err[0] ? C_WARN : C_TEXT2, up.err[0] ? up.err : up.msg);
        if (!up.on && button(604, x + w - 190, yy, 190, 54, "OK", 0, 1)) up.err[0] = 0;
        return;
    }
    if (su.on) { if (button(603, x + w - 190, yy, 190, 54, "Stop", 0, 1)) proc_kill(); }
    else if (button(602, x + w - 190, yy, 190, 54, upd ? "UPDATE GAME" : setup_made(dir) && g->state == G_READY ? "RUN AGAIN" : "START SETUP", 1, (disc[0] || upd) && !proc_running())) setup_start(g, disc, dir);
    if (su.on || su.done) {
        char lb[64]; snprintf(lb, sizeof lb, su.on ? "WORKING  ·  %d%%" : su.code ? "STOPPED  ·  %d%%" : "FINISHED", su.pct); eyebrow(x, yy + 4, lb);
        if (su.on && su.left[0]) T(F_SEMI, 15, 0, x + w - 220 - TW(F_SEMI, 15, 0, su.left), yy + 2, C_PAPER, su.left);
        R(x, yy + 32, w - 220, 8, 4, C_WELL); if (su.pct > 0) RH(x, yy + 32, (w - 220) * su.pct / 100.f, 8, 4, acc2, acc);
        float eh = TWRAP(F_MONO, 12.5f, 20, x, yy + 54, w - 220, su.err[0] ? C_WARN : C_TEXT2, su.err[0] ? su.err : su.msg);
        if (su.done && su.code && upd) T(F_REG, 14, 0, x, yy + 66 + eh, C_DIM, "Your old version of the game still works.");
    } else if (upd) { char t[200]; snprintf(t, sizeof t, v0[0] ? "This launcher is version %s; your game was built from %s." : "Your game was built from an older version than %s.", v1, v0); T(F_MED, 15, 0, x, yy + 18, C_WARN, t); }
    else T(F_REG, 14, 0, x, yy + 18, C_DIM, SETUP_NOTE);
}
void ui_first_page(void) {
    Game *g = &g_games[0]; if (g->state != G_READY && setup_have()) setup_open();
    char v0[64], v1[64], dir[PATHMAX], disc[PATHMAX]; int after = ini_geti(g_cfg, "Launcher", "AfterUpdate", 0);
    if (after) ini_seti(g_cfg, "Launcher", "AfterUpdate", 0);
    if (after && setup_update(g, v0, v1, sizeof v0)) {              /* the game follows by itself */
        snprintf(dir, sizeof dir, "%s", g->install); setup_disc(g, dir, disc, sizeof disc);
        setup_open(); setup_start(g, disc, dir);
    } else if (update_have() && ini_geti(g_cfg, "Launcher", "CheckUpdates", 1)) update_start(0, 1);
}

/* ---- HD Extras: the HD interface art (hdpack.c): its switch, its folder, what is in it, and the download. The folder is
 * [Graphics] HDAssetsFolder in graphics.ini, which the game reads (port/host/hdart.c); without it, "HD Assets" in the game folder ---- */
static int extras_dir(Game *g, char *out, int cap) {     /* 1: a folder of the player's own */
    char f[PATHMAX + 64]; snprintf(f, sizeof f, "%s/graphics.ini", g->install); ini_gets(f, "Graphics", "HDAssetsFolder", "", out, cap);
    if (out[0]) return 1;
    snprintf(out, cap, "%s%s" HD_DIR, g->install, strchr(g->install, '/') ? "/" : "\\"); return 0;
}
static void extras_set(Game *g, const char *dir) {
    char f[PATHMAX + 64], d[PATHMAX + 64]; snprintf(f, sizeof f, "%s/graphics.ini", g->install);
    snprintf(d, sizeof d, "%s%s" HD_DIR, g->install, strchr(g->install, '/') ? "/" : "\\");
    if (!ini_set(f, "Graphics", "HDAssetsFolder", strcmp(d, dir) ? dir : "")) status("Couldn't write %s", f);
    hd_note_clear();
}
/* looks at the folder when the launcher starts, when the game folder or the art's folder changes, and now and then while the page is open */
static void extras_poll(void) {
    static char was[PATHMAX * 2 + 8]; static long long at; static int page = -1; Game *g = &g_games[0]; hd_poll();
    if (g->state != G_READY) return;
    int open = g_page == P_EXTRAS, came = open && page != g_page; page = g_page;
    if (was[0] && !open) return;
    char d[PATHMAX], now[PATHMAX * 2 + 8]; extras_dir(g, d, sizeof d); snprintf(now, sizeof now, "%s|%s", g->install, d);
    if (strcmp(now, was) || came || (open && plat_now_ms() - at > 5000 && hd_phase() == HD_IDLE)) { snprintf(was, sizeof was, "%s", now); at = plat_now_ms(); hd_check(d, g->install, 0); }
}
static int extras_bad(void) { const HdInfo *i = hd_info(); return i->state == HD_PARTIAL || i->state == HD_CHANGED; }
static void extras_page(void) {
    static const GSet sw = { "HD Interface", "Sharper letters, symbols, menus, level maps and loading pictures. Off: the original ones", "graphics.ini", "Graphics", "SharpText", GS_SWITCH, 1 };
    Game *g = &g_games[g_sel]; float x = 276, w = LW - 276 - 56, y = 160; char dir[PATHMAX], b[PATHMAX + 200], sz[32];
    if (!gs_head("HD Extras", "Optional upgrades, kept apart from the game. " GS_APPLY)) return;
    int own = extras_dir(g, dir, sizeof dir), ph = hd_phase(), dl = hd_downloading(), bad; const HdInfo *in = hd_info();
    snprintf(sz, sizeof sz, "%.0f MB", hd_size() / 1e6);
    eyebrow(x, y, "HD INTERFACE ART"); y += 26;
    R(x, y, w, 66 + 212, 4, HEX(0x19171c, 225)); FR(x, y, w, 66 + 212, 4, 1, C_BOX_LINE);     /* one panel: the switch, the folder, the download */
    gs_bare = 1; y += gs_row(3500, x + 6, y + 4, w - 12, &sw, 1); gs_bare = 0;
    gfx_line(C, X(x + 24), X(y), X(x + w - 24), X(y), 1, C_LINE);
    /* where it is */
    eyebrow(x + 24, y + 18, "FOLDER");
    float bx = x + w - 24 - 150, pw = bx - 12 - (x + 24) - (own ? 142 : 0);
    snprintf(b, sizeof b, "%s", dir);                    /* a long path loses its beginning, not its end */
    for (size_t cut = 0; TW(F_MONO, 13, 0, b) > pw - 32 && cut + 4 < strlen(dir); ) { cut += 2; while ((dir[cut] & 0xC0) == 0x80) cut++; snprintf(b, sizeof b, "...%s", dir + cut); }
    path_box(x + 24, y + 42, pw, b, "");
    if (own && button(3511, bx - 142, y + 42, 130, 44, "Use default", 0, !dl)) { extras_set(g, ""); return; }
    if (button(3510, bx, y + 42, 150, 44, "Choose folder", 0, !dl)) { char f[PATHMAX], d[PATHMAX];
        if (plat_pick_folder(f, sizeof f, "Where is the HD art, or where should it go?")) { hd_resolve(f, d, sizeof d);
            if (strlen(d) > 185) status("That folder's path is too long for the game. Choose a shorter one.", 0); else extras_set(g, d); }
        return; }
    /* what is in it */
    Color dot = C_DIM; const char *head = "Checking..."; b[0] = 0;
    if (in->state == HD_VALID) { dot = C_OK; head = "Valid"; snprintf(b, sizeof b, in->extra ? "All %d files are the original download, and there are %d other packs." : "All %d files are the original download.", in->ok, in->extra); }
    else if (in->state == HD_PARTIAL) { dot = C_WARN; head = "Incomplete"; snprintf(b, sizeof b, "%d of %d files are missing. The game shows its original pictures for those.", in->missing, hd_files()); }
    else if (in->state == HD_CHANGED) { dot = C_WARN; head = "Changed"; char m[48] = ""; if (in->missing) snprintf(m, sizeof m, ", and %d missing", in->missing);
        snprintf(b, sizeof b, "%d of %d files differ from the download%s. Fine if you changed them yourself: the game still uses them.", in->changed, hd_files(), m); }
    else if (in->state == HD_OWN) { dot = C_OK; head = "Your own art"; snprintf(b, sizeof b, "%d packs that aren't from the download. The game uses them.", in->extra); }
    else if (in->state == HD_NONE) { dot = C_WARN; head = "Not found"; snprintf(b, sizeof b, own && in->gone ? "This folder isn't there right now. Is its drive connected?" : "There is no HD art in this folder yet. Download it below, or choose the folder that has it."); }
    if (in->state != HD_NONE && in->where != HD_THERE) { char t[300]; snprintf(t, sizeof t, "%s", b); dot = C_WARN;
        snprintf(b, sizeof b, in->where == HD_LOOSE ? "Found beside " GAME_EXE " instead: %s" : in->gone ? "This folder isn't there right now, so the game uses the art in its own folder: %s" : "Nothing in this folder, so the game uses the art in its own folder: %s", t); }
    if (ph == HD_CHECKING) { long long dn, to; hd_progress(&dn, &to);    /* (reading the files; a look that finds nothing new says nothing) */
        if (to > 0) { dot = C_DIM; head = "Checking..."; snprintf(b, sizeof b, "%d%%", (int)(dn * 100 / to)); } }
    float sy = y + 102, hw = TW(F_SEMI, 15, 0, head);
    gfx_circle(C, X(x + 30), X(sy + 10), X(4.5f), dot); T(F_SEMI, 15, 0, x + 46, sy, C_PAPER, head);
    TWRAP(F_REG, 14, 20, x + 46 + hw + 16, sy + 1, w - 46 - hw - 16 - 24 - 162, C_TEXT2, b);
    if (button(3512, bx + 20, sy - 6, 130, 34, "Check again", 0, ph == HD_IDLE)) { hd_note_clear(); hd_check(dir, g->install, 1); }
    /* the download */
    gfx_line(C, X(x + 24), X(y + 146), X(x + w - 24), X(y + 146), 1, C_LINE);
    float dy = y + 157;
    if (dl) {
        static long long at, had; static float rate; long long dn, to, now = plat_now_ms(); hd_progress(&dn, &to);
        if (dn < had || !at || !dn || !had) {       /* (what an earlier download left is no speed) */
            at = now; had = dn; rate = 0; }
        else if (now - at >= 1000) { float r = (dn - had) * 1000.f / (now - at); rate = rate > 0 && r > 0 ? rate * .7f + r * .3f : r; at = now; had = dn; }
        if (ph == HD_STOPPING) snprintf(b, sizeof b, "Stopping...");
        else if (ph == HD_UNPACKING) snprintf(b, sizeof b, "Unpacking...");
        else if (ph == HD_VERIFYING) snprintf(b, sizeof b, "Putting the files in place...");
        else if (!dn) snprintf(b, sizeof b, "Connecting to the Internet Archive...");
        else { int n = snprintf(b, sizeof b, "Downloading  ·  %.0f of %.0f MB", dn / 1e6, to / 1e6);
            if (rate > 1000) { int left = (int)((to - dn) / rate) + 1; n += snprintf(b + n, sizeof b - n, "  ·  %.1f MB/s", rate / 1e6);
                snprintf(b + n, sizeof b - n, left > 90 ? "  ·  about %d minutes left" : "  ·  about %d seconds left", left > 90 ? (left + 30) / 60 : left); }
            else if (at && now - at < 900 && rate == 0 && had) snprintf(b + n, sizeof b - n, "  ·  waiting for the server"); }
        T(F_REG, 14, 0, x + 24, dy, C_TEXT2, b);
        float p = ph == HD_DOWNLOADING && to > 0 ? dn / (float)to : ph == HD_STOPPING ? 0 : 1;
        R(x + 24, dy + 28, w - 48 - 162, 8, 4, C_WELL); if (p > .004f) RH(x + 24, dy + 28, (w - 48 - 162) * p, 8, 4, acc2, acc);
        if (button(3520, bx, dy, 150, 44, "Cancel", 0, ph == HD_DOWNLOADING)) hd_cancel();
        return;
    }
    const char *note = hd_note(&bad); int have = in->state == HD_VALID && in->where == HD_THERE, fix = extras_bad() && in->where == HD_THERE;
    snprintf(b, sizeof b, have ? "Nothing to download." : fix ? "Repair downloads the %s again from the Internet Archive. Files you changed are kept beside the new ones." : "Downloads the art (%s) from the Internet Archive into this folder.", sz);
    if (!have && in->part > 0) snprintf(b, sizeof b, "Part of the download is here already (%.0f of %s). It goes on from there.", in->part / 1e6, sz);
    TWRAP(F_REG, 14, 20, x + 24, dy + (note[0] ? 2 : 12), w - 48 - 330, note[0] ? bad ? C_WARN : C_OK : C_TEXT2, note[0] ? note : b);
    if (button(3521, bx - 162, dy, 150, 44, "Web page", 0, 1)) plat_open_folder(HD_PAGE);
    snprintf(b, sizeof b, !have && in->part > 0 ? "Continue" : fix ? "Repair" : "Download");
    if (button(3522, bx, dy, 150, 44, b, !have, !have && in->state != HD_UNKNOWN && up.on != 2)) {
        if (!hd_download(dir, g->install)) status("Wait until the current task is done.", 0); }
}

/* ---- Save files: the heroes in the game's save folder, their backups, and putting one back (saves.c) ---- */
static void mp_load(void);
static struct { int rev; long long at; char open[64]; } sv;      /* open: the backup whose heroes are listed */
static int day_no(const int *v) { int y = v[0] - (v[1] <= 2), m = (v[1] + 9) % 12; return y * 365 + y / 4 - y / 100 + y / 400 + (m * 153 + 2) / 5 + v[2]; }
static char *sv_when(const int *v, char *out, int cap) {
    static const char *const mon[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    int now[6]; plat_local_time(0, now); int ago = day_no(now) - day_no(v);
    if (ago == 0 || ago == 1) snprintf(out, cap, "%s, %02d:%02d", ago ? "Yesterday" : "Today", v[3], v[4]);
    else snprintf(out, cap, "%d %s %d, %02d:%02d", v[2], mon[v[1] >= 1 && v[1] <= 12 ? v[1] - 1 : 0], v[0], v[3], v[4]);
    return out;
}
static char *sv_time(const SaveHero *h, char *out, int cap) { int v[6]; plat_local_time(h->time, v); return sv_when(v, out, cap); }
static char *sv_what(const SaveHero *h, char *out, int cap) {     /* "Level 14 Teal Valkyrie" */
    if (h->state != SV_OK) snprintf(out, cap, h->state == SV_NEWER ? "Saved by a newer version of the game" : "This file can't be read. The game lists it as Damaged.");
    else snprintf(out, cap, "Level %d %s %s", h->level, saves_color(h->color), saves_class(h->cls));
    return out;
}
static void sv_fit(int f, float px, float w, char *s) {           /* too long: ends in "..." */
    size_t n = strlen(s); if (TW(f, px, 0, s) <= w) return;
    while (n > 3 && TW(f, px, 0, s) > w) { n--; snprintf(s + n - 3, 4, "..."); }
}
static void sv_did(int ok, const char *msg) { (void)ok; status("%s", msg); sv.at = 0; text_size_load(); mp_load(); }   /* a restore can change the launcher's own settings */
/* a backup's hero: what it is, what it would replace, and the button. 0: pressed, the lists are new */
static int sv_backup_hero(Game *g, int id, float x, float y, float w, const SaveBackup *b, const SaveHero *h, int *replaces, int *can) {
    char t[160], u[64], line[400], msg[256]; const SaveHero *now = NULL; int num = h->state == SV_OK ? saves_target(h, &now) : -2;
    sv_what(h, t, sizeof t); sv_time(h, u, sizeof u); if (u[0] > '9') u[0] |= 32;      /* saved today, ... */
    if (h->state == SV_OK) snprintf(line, sizeof line, "%s  ·  %s  ·  %d gold  ·  saved %s", h->name, t, h->gold, u); else snprintf(line, sizeof line, "%s", t);
    T(F_REG, 14.5f, 0, x, y + 6, h->state == SV_OK ? C_PAPER : C_DIM, line);
    if (num == -1) snprintf(line, sizeof line, "The same as your save now.");
    else if (num >= 0 && now && now->state == SV_OK) { sv_what(now, t, sizeof t); sv_time(now, u, sizeof u); if (u[0] > '9') u[0] |= 32;
        snprintf(line, sizeof line, "Replaces %s, %s, %d gold, saved %s%s. A copy of that is kept.", now->name, t, now->gold, u, now->time > h->time ? " (newer)" : ""); }
    else if (num >= 0 && now) snprintf(line, sizeof line, "Replaces a file that can't be read. A copy of that is kept.");
    else if (num >= 0) snprintf(line, sizeof line, num == h->num ? "This hero isn't in your saves now." : "Comes back as one more hero. Nothing is replaced.");
    else snprintf(line, sizeof line, "It can't be restored.");
    T(F_REG, 13, 0, x, y + 29, now ? C_WARN : C_DIM, line);
    if (num >= 0) { ++*can; if (now) ++*replaces; }
    if (num >= 0 && button(id, x + w - 120, y + 7, 120, 36, now ? "Replace" : "Restore", 0, !saves_game_running())) { sv_did(saves_restore(g->install, b->id, h->num, sv.rev, msg, sizeof msg), msg); return 0; }
    return 1;
}
/* and its settings, as one line like a hero's */
static int sv_backup_settings(Game *g, int id, float x, float y, float w, const SaveBackup *b, int *replaces, int *can) {
    char what[160], line[300], msg[256]; int n = saves_settings_differ(b, what, sizeof what);
    T(F_REG, 14.5f, 0, x, y + 6, C_PAPER, "Settings of the game and the launcher");
    if (n) snprintf(line, sizeof line, "Changes back: %s. A copy of the settings you have now is kept.", what); else snprintf(line, sizeof line, "The same as your settings now.");
    T(F_REG, 13, 0, x, y + 29, n ? C_WARN : C_DIM, line);
    if (n) { ++*can; ++*replaces; }
    if (n && button(id, x + w - 120, y + 7, 120, 36, "Replace", 0, !saves_game_running())) { sv_did(saves_restore(g->install, b->id, SV_SETTINGS, sv.rev, msg, sizeof msg), msg); return 0; }
    return 1;
}
static void saves_page(void) {
    static float total; Game *g = &g_games[g_sel]; float x = 276, w = LW - 276 - 56, top = 150, view = LH - top - 30; char msg[256], p[PATHMAX + 64], t[400], u[64];
    if (!gs_head("Save files", "Your heroes, as the game last saved them. \"Back up all\" also keeps the settings of the game and the launcher.")) return;
    long long tick = plat_now_ms(); static char was[PATHMAX];
    if (!sv.at || tick - sv.at >= 2000 || strcmp(was, g->install)) { sv.rev = saves_look(g->install, 0); sv.at = tick; snprintf(was, sizeof was, "%s", g->install); }
    int nh, nb, run = saves_game_running(); const SaveHero *hs = saves_heroes(&nh);
    if (button(3600, x + w - 150, 72, 150, 44, "Open folder", 0, 1)) { snprintf(p, sizeof p, "%s/save", g->install);
        if (plat_exists(p)) plat_open_folder(p); else status("There is no save folder yet. The game makes it when it first saves.", 0); }
    if (button(3601, x + w - 312, 72, 150, 44, "Back up all", 0, 1)) { sv_did(saves_backup(g->install, SV_ALL, msg, sizeof msg), msg); return; }

    float maxs = total - view; if (maxs < 0) maxs = 0;
    if (inside(x, top, w, view) && wheel != 0) { scroll[g_page] -= wheel * 60; wheel = 0; }
    if (scroll[g_page] > maxs) scroll[g_page] = maxs; if (scroll[g_page] < 0) scroll[g_page] = 0;
    int click = mclick; if (!inside(x, top, w, view)) mclick = 0;
    gfx_clip((int)X(x - 4), (int)X(top), (int)X(w + 8), (int)X(view));
    float y = top - scroll[g_page], y0 = y;
    snprintf(t, sizeof t, nh == 1 ? "1 HERO" : "%d HEROES", nh); eyebrow(x, y + 8, nh ? t : "HEROES"); y += 34;
    if (!nh) { R(x, y, w, 66, 4, HEX(0x19171c, 225)); FR(x, y, w, 66, 4, 1, C_BOX_LINE);
        T(F_REG, 14.5f, 0, x + 20, y + 22, C_TEXT2, "No saved heroes yet. They appear here once the game has saved one."); y += 76; }
    for (int i = 0; i < nh; i++) {
        const SaveHero *h = &hs[i]; if (y > LH || y + 96 < top) { y += 96; continue; }
        R(x, y, w, 88, 4, HEX(0x19171c, 225)); FR(x, y, w, 88, 4, 1, C_BOX_LINE);
        const Image *im = h->state == SV_OK ? gdl_hero_picture(g->install, h->cls, h->color) : NULL;
        if (im) gfx_image(C, im, X(x + 1), X(y + 1), X(75), X(86), 1); else R(x + 1, y + 1, 75, 86, 3, C_WELL);
        float tx = x + 96, c1 = x + w - 560, c2 = x + w - 420;
        if (h->state == SV_OK) {
            float ty = y + (h->others[0] ? 11 : 19); T(F_SEMI, 19, 0, tx, ty, C_PAPER, h->name); T(F_REG, 14.5f, 0, tx, ty + 27, C_TEXT2, sv_what(h, t, sizeof t));
            if (h->others[0]) { snprintf(t, sizeof t, "Also played: %s", h->others); sv_fit(F_REG, 12.5f, c1 - tx - 20, t); T(F_REG, 12.5f, 0, tx, y + 61, C_DIM, t); }
            T(F_REG, 11, 2, c1, y + 21, C_DIM, "GOLD"); snprintf(t, sizeof t, "%d", h->gold); T(F_REG, 15.5f, 0, c1, y + 42, HEX(0xe4dccb, 255), t);
        } else { snprintf(t, sizeof t, "Hero file %d", h->num); T(F_SEMI, 19, 0, tx, y + 19, C_WARN, t); T(F_REG, 14.5f, 0, tx, y + 47, C_TEXT2, sv_what(h, t, sizeof t)); }
        T(F_REG, 11, 2, c2, y + 21, C_DIM, "LAST SAVED"); T(F_REG, 15.5f, 0, c2, y + 42, HEX(0xe4dccb, 255), sv_time(h, u, sizeof u));
        if (h->state == SV_OK && button(3700 + i, x + w - 140, y + 22, 120, 44, "Back up", 0, 1)) { sv_did(saves_backup(g->install, h->num, msg, sizeof msg), msg); goto done; }
        y += 96;
    }
    y += 14; eyebrow(x, y + 8, "BACKUPS"); y += 34;
    const SaveBackup *bs = saves_backups(&nb);
    if (run && nb) { T(F_REG, 14, 0, x, y, C_WARN, "The game is running. Close it to restore a backup."); y += 30; }
    if (!nb) { T(F_REG, 14.5f, 0, x, y, C_DIM, "None yet. A backup is a copy of your heroes and settings that you can put back later."); y += 30; }
    for (int i = 0; i < nb; i++) {
        const SaveBackup *b = &bs[i]; int on = !strcmp(sv.open, b->id), rows = b->n + (b->has != 0), many = rows > 1; float h = 58 + (on ? rows * 56 + 8 + many * 52 : 0);
        if (y > LH || y + h < top) { y += h + 8; continue; }
        R(x, y, w, h, 4, HEX(0x19171c, 225)); FR(x, y, w, h, 4, 1, on ? alpha(acc, 150) : C_BOX_LINE);
        T(F_MED, 15.5f, 0, x + 20, y + 19, C_PAPER, sv_when(b->when, u, sizeof u));
        size_t n = 0; t[0] = 0; for (int k = 0; k < b->n && n + 24 < sizeof t; k++) n += snprintf(t + n, sizeof t - n, "%s%s", k ? ", " : "", b->h[k].state == SV_OK ? b->h[k].name : "a file that can't be read");
        if (b->has && n + 24 < sizeof t) snprintf(t + n, sizeof t - n, "%s", n ? ", settings" : "Settings");
        sv_fit(F_REG, 14.5f, 440, t); T(F_REG, 14.5f, 0, x + 250, y + 20, C_TEXT2, t);
        if (b->kept) T(F_REG, 13, 0, x + 720, y + 21, C_DIM, b->kept == SV_DELETED ? "Deleted in the game" : "Replaced by a restore");
        if (button(3900 + i, x + w - 140, y + 9, 120, 40, on ? "Close" : "Restore...", 0, 1)) snprintf(sv.open, sizeof sv.open, "%s", on ? "" : b->id);
        else if (on) {
            int rep = 0, can = 0; float yy = y + 58; gfx_line(C, X(x + 20), X(yy), X(x + w - 20), X(yy), 1, C_LINE); yy += 4;
            for (int k = 0; k < b->n; k++) { if (!sv_backup_hero(g, 100000 + k, x + 20, yy, w - 40, b, &b->h[k], &rep, &can)) goto done; yy += 56; }
            if (b->has) { if (!sv_backup_settings(g, 3603, x + 20, yy, w - 40, b, &rep, &can)) goto done; yy += 56; }
            if (many) { char id[64]; snprintf(id, sizeof id, "%s", b->id); snprintf(t, sizeof t, rep ? "Restore all, replacing %d" : "Restore all", rep);
                if (button(3602, x + w - 20 - 240, yy + 6, 240, 36, t, 0, can > 0 && !run)) { sv_did(saves_restore(g->install, id, SV_ALL, sv.rev, msg, sizeof msg), msg); goto done; } }
        }
        y += h + 8;
    }
    total = y - y0 + 10;
done:
    mclick = click; gfx_noclip(C);
}

static void simple_page(const char *eb, const char *title, const char *body) {
    float x = 276, y = 44; eyebrow(x, y, eb); T(F_BOLD, 40, 0, x, y + 22, C_PAPER, title);
    TWRAP(F_REG, 16, 26, x, y + 78, 860, C_TEXT2, body);
}

static void log_page(void) {
    float x = 276, y = 44, w = LW - 276 - 56; eyebrow(x, y, "LOG"); T(F_BOLD, 40, 0, x, y + 22, C_PAPER, "Log");
    Game *g = &g_games[g_sel];
    static const Setting lg = { "Write log files", "If something goes wrong, send gdl.log from the game folder. After another start of the game it is called gdl_previous.log.", "Launcher", "Logs", S_TOGGLE, 1 };
    setting_row(1200, x, y + 84, w, &lg); y += 70;
    R(x, y + 90, w, LH - y - 140, 4, HEX(0x0e0d10, 235)); FR(x, y + 90, w, LH - y - 140, 4, 1, HEX(0x37333e, 255));
    if (g->state != G_READY) { T(F_MONO, 13, 0, x + 20, y + 110, C_DIM, "Choose the game folder on the Set up page first."); return; }
    char p[PATHMAX + 64]; snprintf(p, sizeof p, "%s/gdl.log", g->install);
    FILE *f = fopen(p, "rb"); if (!f) { T(F_MONO, 13, 0, x + 20, y + 110, C_DIM, "No log yet. The game writes one while the switch above is on."); return; }
    static char buf[16384]; fseek(f, 0, SEEK_END); long n = ftell(f); long st = n > 16000 ? n - 16000 : 0; fseek(f, st, SEEK_SET);
    size_t got = fread(buf, 1, 16000, f); buf[got] = 0; fclose(f);
    char *lines[64]; int nl = 0; char *s = buf; char *nlp;
    while ((nlp = strchr(s, '\n'))) { *nlp = 0; if (nl == 64) { memmove(lines, lines + 1, sizeof lines[0] * 63); nl--; } lines[nl++] = s; s = nlp + 1; }
    int show = (int)((LH - y - 180) / 19); int from = nl > show ? nl - show : 0;
    gfx_clip((int)X(x), (int)X(y + 90), (int)X(w - 10), (int)X(LH - y - 140));
    for (int i = from; i < nl; i++) { char *c = strchr(lines[i], '\r'); if (c) *c = 0; T(F_MONO, 12.5f, 0, x + 20, y + 108 + (i - from) * 19, C_TEXT2, lines[i]); }
    gfx_noclip(C);
}

/* ---- the music player at the bottom of the sidebar (music.c) ---- */
enum { MP_PREV = 30, MP_PLAY, MP_NEXT, MP_MUTE, MP_VOL };
static int mp_vol = 50, mp_mute, mp_changed;
static void mp_load(void) { mp_vol = ini_geti(g_cfg, "Music", "Volume", 50); mp_mute = ini_geti(g_cfg, "Music", "Mute", 0) != 0; mp_vol = mp_vol < 0 ? 0 : mp_vol > 100 ? 100 : mp_vol; music_volume(mp_vol, mp_mute); }
static int mp_start(void) { return ini_geti(g_cfg, "Music", "Play", 1); }
static void mp_tri(float x, float y, float w, float h, Color c) {      /* points right; left when w < 0 */
    float a = w < 0 ? -w : w; int n = (int)(X(a) + .5f); if (n < 1) n = 1;
    for (int i = 0; i < n; i++) { float k = (i + .5f) / n, hh = h * (w < 0 ? k : 1 - k); gfx_rect(C, X(x) + i, X(y - hh / 2), 1, X(hh) < 1 ? 1 : X(hh), 0, c); }
}
static int mp_button(int id, float x, float y, float w) {
    int hv = inside(x, y, w, 34); if (hv) hot_id = id;
    R(x, y, w, 34, 3, hv ? C_BTN_HOV : C_BTN); FR(x, y, w, 34, 3, 1, hv ? C_BTN_LINE_HOV : C_BTN_LINE);
    return hv && mclick;
}
static void music_player(void) {
    const Song *s = music_song(); if (!s) return;
    float x = 26, w = 168, y = 696; char t[80]; int at, len;
    gfx_line(C, X(22), X(y - 10), X(198), X(y - 10), 1, C_LINE);
    snprintf(t, sizeof t, "%s", s->title); sv_fit(F_SEMI, 15, w, t); T(F_SEMI, 15, 0, x, y, C_PAPER, t);
    snprintf(t, sizeof t, "%s", music_waiting() ? "Quiet while you play" : s->place); sv_fit(F_REG, 12.5f, w, t); T(F_REG, 12.5f, 0, x, y + 22, C_DIM, t);
    music_time(&at, &len);
    R(x, y + 46, w, 4, 2, C_WELL); if (len && at) RH(x, y + 46, w * at / len, 4, 2, acc2, acc);
    snprintf(t, sizeof t, "%d:%02d", at / 60, at % 60); T(F_REG, 11, 0, x, y + 56, C_DIM, t);
    if (len) { snprintf(t, sizeof t, "%d:%02d", len / 60, len % 60); T(F_REG, 11, 0, x + w - TW(F_REG, 11, 0, t), y + 56, C_DIM, t); }
    float by = y + 78, cy = by + 17; Color ink = HEX(0xdcd4c4, 255);
    if (mp_button(MP_PREV, x, by, 50)) music_step(-1);
    R(x + 18, cy - 6, 2, 12, 0, ink); mp_tri(x + 21, cy, -10, 12, ink);
    if (mp_button(MP_PLAY, x + 56, by, 56)) music_play(!music_on());
    if (music_on()) { R(x + 78, cy - 7, 4, 14, 0, ink); R(x + 86, cy - 7, 4, 14, 0, ink); } else mp_tri(x + 79, cy, 12, 15, ink);
    if (mp_button(MP_NEXT, x + 118, by, 50)) music_step(1);
    mp_tri(x + 137, cy, 10, 12, ink); R(x + 148, cy - 6, 2, 12, 0, ink);
    /* the speaker (mute) and the volume */
    float vy = by + 54, bx = x + 38, bw = w - 46; int hv = inside(x - 4, vy - 14, 32, 28), quiet = mp_mute || !mp_vol; Color c = hv ? HEX(0xffffff, 255) : quiet ? C_WARN : ink;
    if (hv) hot_id = MP_MUTE;
    R(x, vy - 3.5f, 5, 7, 0, c); mp_tri(x + 3, vy, -8, 15, c);
    if (quiet) { gfx_line(C, X(x + 15), X(vy - 4), X(x + 23), X(vy + 4), 1.8f * S, c); gfx_line(C, X(x + 15), X(vy + 4), X(x + 23), X(vy - 4), 1.8f * S, c); }
    else { R(x + 15, vy - 3, 2, 6, 1, c); if (mp_vol > 40) R(x + 19, vy - 6, 2, 12, 1, c); }
    if (hv && mclick) { mp_mute = !quiet; if (!mp_vol) mp_vol = 50; mp_changed = 1; }
    if (mpress && inside(bx - 8, vy - 14, bw + 16, 28)) active_id = MP_VOL;
    if (active_id == MP_VOL) { float p = (mx - bx) / bw; int v = (int)((p < 0 ? 0 : p > 1 ? 1 : p) * 100 + .5f); if (v != mp_vol || mp_mute) { mp_vol = v; mp_mute = 0; mp_changed = 1; } }
    if (wheel != 0 && inside(x - 4, vy - 14, w + 8, 28)) { mp_vol += wheel > 0 ? 5 : -5; mp_vol = mp_vol < 0 ? 0 : mp_vol > 100 ? 100 : mp_vol; mp_mute = 0; mp_changed = 1; }
    float p = mp_mute ? 0 : mp_vol / 100.f;
    R(bx, vy - 3, bw, 6, 3, C_WELL); FR(bx, vy - 3, bw, 6, 3, 1, C_BTN_LINE); if (p > 0) RH(bx, vy - 3, bw * p, 6, 3, acc2, acc);
    gfx_circle(C, X(bx + bw * p), X(vy), X(active_id == MP_VOL ? 8 : 7), HEX(0xf1eadb, 255));
    if (mp_changed) { music_volume(mp_vol, mp_mute); if (active_id != MP_VOL) { ini_seti(g_cfg, "Music", "Volume", mp_vol); ini_seti(g_cfg, "Music", "Mute", mp_mute); mp_changed = 0; } }
}

/* ---- sidebar and frame ---- */
static void emblem(float ex, float ey) {   /* an original sword through a ring */
    gfx_frame(C, X(ex + 3), X(ey + 6), X(32), X(32), X(16), 2 * S, C_GOLD);
    gfx_line(C, X(ex + 19), X(ey), X(ex + 19), X(ey + 36), 3.2f * S, acc);
    gfx_line(C, X(ex + 10), X(ey + 30), X(ex + 28), X(ey + 30), 3 * S, acc);
    gfx_circle(C, X(ex + 19), X(ey + 41), X(3), acc);
}
static void sidebar(void) {
    R(0, 0, 220, LH, 0, C_PANEL); gfx_line(C, X(220), 0, X(220), X(LH), 1, C_LINE);
    emblem(26, 26);
    T(F_SEMI, 19.5f, .4f, 26, 80, C_PAPER, "Gauntlet Launcher");
    T(F_REG, 12, 0, 26, 108, C_DIM, "version " LAUNCHER_VERSION);
    const Game *g = &g_games[g_sel]; char nm[64]; snprintf(nm, sizeof nm, "%s", g->title); upper(nm); eyebrow(28, 150, nm);
    float y = 176;
    for (int i = 0, grp = 0; i < P_COUNT; i++) {
        if (!page_on(g, i)) continue;
        int gi = i < P_SETUP ? 0 : i < P_LOG ? 1 : 2;
        if (gi != grp) { grp = gi; gfx_line(C, X(22), X(y + 8), X(198), X(y + 8), 1, C_LINE); y += 18; }
        int on = i == g_page, hov = inside(16, y, 188, 39);
        if (on) { RH(16, y, 188, 39, 4, accd, alpha(accd, 200)); R(16, y, 3, 39, 0, acc); }
        else if (hov) R(16, y, 188, 39, 4, HEX(0xffffff, 10));
        T(F_REG, 15, 0, 28, y + 10, on ? HEX(0xffffff, 255) : HEX(0xddd5c6, 255), page_names[i]);
        if (i == P_EXTRAS && extras_bad()) gfx_circle(C, X(188), X(y + 19.5f), X(3.5f), C_WARN);
        if (hov) { hot_id = 100 + i; if (mclick) ui_set_page(i); }
        y += 42;
    }
    music_player();
    if (update_have()) { char lb[64]; snprintf(lb, sizeof lb, up.on == 2 ? "Updating..." : up.on == 1 && !up.quiet ? "Checking..." : up.ver[0] ? "Get %s" : "Check for updates", up.ver);
      if (button(20, 26, 854, 166, 36, lb, up.ver[0] && !up.on, !up.on && !proc_running())) update_start(up.ver[0] != 0, 0); }
    T(F_REG, 12, 0, 26, 902, C_DIM, "Unofficial fan project."); T(F_REG, 12, 0, 26, 918, C_DIM, g->playable ? "Your own disc required." : "Your own copy required.");
}

static void background_draw(void) {
    Game *g = &g_games[g_sel];
    float x = 220, w = LW - 220;
    if (g->art_bg.w) {
        gfx_clip((int)X(x), 0, (int)X(w) + 1, (int)X(LH) + 1);
        gfx_image_cover(C, &g->art_bg, X(x), 0, X(w), X(LH), .9f);
        gfx_noclip(C);
        RH(x, 0, w, LH, 0, HEX(0x110f12, 235), HEX(0x110f12, 64));
        RV(x, LH * .55f, w, LH * .45f, 0, HEX(0x110f12, 0), HEX(0x110f12, 250));
        if (g_page != P_PLAY) R(x, 0, w, LH, 0, HEX(0x110f12, 150));
    } else {
        gfx_image(C, &g_default_bg, X(x), 0, X(w), X(LH), .55f);
        RH(x, 0, w, LH, 0, HEX(0x110f12, 200), HEX(0x110f12, 40));
        RV(x, LH * .5f, w, LH * .5f, 0, HEX(0x110f12, 0), HEX(0x110f12, 252));
        if (g_page != P_PLAY) R(x, 0, w, LH, 0, HEX(0x110f12, 150));
    }
}

static void background(void) {   /* the background is static: draw it once per game, page kind and size */
    int key = g_sel * 2 + (g_page != P_PLAY) + (int)(C->w) * 64;
    if (bg_key != key || bgcache.w != C->w || bgcache.h != C->h) {
        if (bgcache.w != C->w || bgcache.h != C->h) { img_free(&bgcache); bgcache = img_new(C->w, C->h); }
        Image *sv = C; C = &bgcache; gfx_noclip(C); gfx_clear(C, C_BG); background_draw(); C = sv; gfx_noclip(C); bg_key = key;
    }
    memcpy(C->px, bgcache.px, (size_t)C->w * C->h * 4);
}
void ui_invalidate_bg(void) { bg_key = -1; }

/* ---- public ---- */
void ui_select_game(int i) {
    if (i < 0 || i >= g_ngames) return;
    b_close(); g_sel = i; Game *g = &g_games[i];
    game_load_art(g, g_data);
    if (!page_on(g, g_page)) ui_set_page(P_PLAY);
    if (!g->playable || (g->state == G_READY && g->art_bg.w)) { acc = g->accent; acc2 = g->accent2; accd = g->accent_dark; }
    else { acc = A_DEF; acc2 = A_DEF2; accd = A_DEFD; }
    g_shot = 0; g_shot_t = 0; bg_key = -1;
    ini_set(g_cfg, "Launcher", "LastGame", g->id);
    music_select(g, mp_start());
}
void ui_set_page(int p) { if (p >= 0 && p < P_COUNT && page_on(&g_games[g_sel], p)) g_page = p; b_close(); }
int ui_should_quit(void) { return g_quit; }
int ui_busy(void) { return up.on != 1; }
int ui_binding(void) { return cap.kind ? cap.kind : try_held() ? 3 : 0; }
static int next_ms(int live) {   /* how long the window may sleep before the picture changes by itself */
    long long now = plat_now_ms(), best = -1;
    Game *g = &g_games[g_sel];
    if (g_page == P_PLAY && g->n_shots > 1 && g_shot_t) best = 5000 - (now - g_shot_t);
    if (g_status[0] && now - g_status_t < 5000) { long long s = 5000 - (now - g_status_t); if (best < 0 || s < best) best = s; }
    if (su.on || up.on || hd_phase() != HD_IDLE) { if (best < 0 || best > 200) best = 200; }
    if (live && b_note[0] && now - b_noted < 6000 && (best < 0 || best > 6000 - (now - b_noted))) best = 6000 - (now - b_noted);
    if (!live && b_try && g_page == P_CONTROLS && (best < 0 || best > 60)) best = 60;   /* the game is on its way */
    if (g_page == P_EXTRAS && (best < 0 || best > 5100)) best = 5100;      /* it looks at the folder again */
    if (g_page == P_SAVES && (best < 0 || best > 2000)) best = 2000;        /* and at the saves */
    { int m = music_next_ms(); if (m >= 0 && (best < 0 || best > m)) best = m; }
    if (best < 0) return -1; return best < 1 ? 1 : (int)best;
}
int ui_next_ms(void) { return next_ms(0); }

int ui_live(int part[4]) {
    int n, was = b_used, lit = 0, low; float x0 = lv.x, x1 = lv.x + lv.w;
    if (!lv.on || !b_try || g_page != P_CONTROLS || mclick || mpress || wheel || active_id || try_state() != TRY_LIVE || try_held() != lv.held) return -1;
    if (lv.until && plat_now_ms() >= lv.until) return -1;
    if ((n = try_shown()) == lv.seen || !part) return 0;
    for (int i = 0; i < PADART_PARTS; i++) lit |= b_lit.glow[i] > 0;
    for (int i = 0; i < 24; i++) lit |= b_lit.row[i] > 0;
    if (!b_listen()) { b_try_end(); return -1; }
    lv.seen = n;
    for (int i = 0; i < PADART_PARTS; i++) lit |= b_lit.glow[i] > 0;
    if (lit || was != b_used) { b_strip(); x0 = 276; x1 = LW - 56; low = (int)X(STRIP_Y + STRIP_H) + 1; } else low = (int)X(lv.y + lv.h);
    gfx_picture(C, try_picture(), X(lv.x), X(lv.y), X(lv.w), X(lv.h));
    part[0] = (int)X(x0); part[1] = (int)X(lv.y); part[2] = (int)X(x1) - part[0]; part[3] = low - part[1]; return 1;
}
int ui_quiet(const Event *e) {
    int was = lv.inside, in = lv.inside = b_in_window(mx, my);
    if (!lv.on || !b_try || g_page != P_CONTROLS || try_held() != lv.held) return 0;
    if (e->type == EV_MOVE) return was && in;
    return lv.held && (e->type == EV_KEY || e->type == EV_WHEEL || ((e->type == EV_DOWN || e->type == EV_UP) && in));   /* the game's: ui_live sees it */
}

void ui_init(const char *root, const char *data) {
    snprintf(g_root, sizeof g_root, "%s", root); snprintf(g_data, sizeof g_data, "%s", data);
    plat_mkdir(g_data);
    snprintf(g_cfg, sizeof g_cfg, "%s/gauntlet.ini", g_data);
    { char p[PATHMAX + 64], err[256]; snprintf(p, sizeof p, "%s/update/swap.txt", g_root);      /* an update was cut off: the old files go back first */
      if (plat_exists(p) && update_run("update", "-Recover", err, sizeof err)) while (proc_running()) plat_sleep(20); }
    static const char *fn[F_COUNT] = { "Inter-Regular.ttf", "Inter-Medium.ttf", "Inter-SemiBold.ttf", "Inter-Bold.ttf", "JetBrainsMono-Regular.ttf" };
    for (int i = 0; i < F_COUNT; i++) { char p[PATHMAX + 64]; snprintf(p, sizeof p, "%s/fonts/%s", g_root, fn[i]); if (!font_load(i, p)) fprintf(stderr, "font missing: %s\n", p); }
    text_size_load(); mp_load();
    games_init(g_data, g_cfg); hd_init(g_data); saves_init(g_cfg);
    make_default_bg();
    if (!g_games[0].install[0]) {   /* the launcher put in the game folder, or a set-up game beside it: find that game */
        char d[PATHMAX]; snprintf(d, sizeof d, "%s", g_root);
        if (!gdl_find_install(d)) setup_default_dir(d, sizeof d);
        if (gdl_find_install(d)) game_set_install(&g_games[0], d); }
    char last[64]; ini_gets(g_cfg, "Launcher", "LastGame", "darklegacy", last, sizeof last);
    int sel = 0; for (int i = 0; i < g_ngames; i++) if (!strcmp(g_games[i].id, last)) sel = i;
    ui_select_game(sel);
}

void ui_event(const Event *e) {
    static int eat_up;                                    /* the release of a mouse button that was bound, not a click */
    static long long spun = -1000; static float turned;   /* when the wheel was bound: the rest of that spin must not scroll the page */
    if (e->type == EV_WHEEL && cap.kind == 1) {
        if (turned * e->wheel < 0) turned = 0;
        turned += e->wheel;                               /* smooth wheels send parts of a notch */
        if (turned > -1 && turned < 1) return;
        ctl_assign(&g_games[g_sel], turned > 0 ? "256" : "257"); turned = 0; spun = plat_now_ms(); return; }
    if (e->type == EV_DOWN) turned = 0;
    if (try_held()) {                                     /* the player has the small window: keys are the game's */
        if (e->type == EV_KEY) { if (e->vk == 27) b_try_end(); return; }
        if (e->type == EV_WHEEL) { b_spun[e->wheel < 0] = plat_now_ms(); try_wheel(e->wheel); return; }
        if (e->type == EV_DOWN || e->type == EV_UP) { mx = e->x; my = e->y;
            if (b_in_window(mx, my)) { mdown = 0; return; }
            if (e->type == EV_DOWN) try_hold(0); } }
    if (e->type == EV_WHEEL && plat_now_ms() - spun < 250) { spun = plat_now_ms(); return; }
    if (e->type == EV_DOWN && cap.kind == 1) {            /* the left mouse button (the platform says which physical one) */
        char b[16]; snprintf(b, sizeof b, "%d", e->vk ? e->vk : 1); ctl_assign(&g_games[g_sel], b); eat_up = 1; return; }
    if (e->type == EV_UP && eat_up) { eat_up = 0; mdown = 0; return; }
    if (e->type == EV_MOVE || e->type == EV_DOWN || e->type == EV_UP) { mx = e->x; my = e->y; }
    if (e->type == EV_DOWN) { mdown = 1; mpress = 1; }
    if (e->type == EV_UP) { if (mdown) mclick = 1; mdown = 0; active_id = 0; }
    if (e->type == EV_WHEEL) wheel += e->wheel;
    if (e->type == EV_KEY && cap.kind) {                  /* the Controls page is waiting for an input */
        Game *g = &g_games[g_sel]; char b[16];
        if (e->vk == 27) cap.kind = 0;
        else if (e->vk == 8 || e->vk == 46) ctl_assign(g, "");
        else if (cap.kind == 1 && e->vk) { snprintf(b, sizeof b, "%d", e->vk); ctl_assign(g, b); }
        return;
    }
    if (e->type == EV_KEY && !e->key) return;
    if (e->type == EV_KEY) {
        if (e->key == K_ESC && b_open && g_page == P_CONTROLS) { if (b_try) b_try_end(); else b_close(); return; }
        if (e->key == K_ESC) { if ((proc_running() && ui_busy()) || hd_downloading()) status("Still working: stop it first, or close the window.", 0); else g_quit = 1; }
        if (e->key == K_DOWN || e->key == K_UP) { int p = g_page;
            do p = (p + (e->key == K_DOWN ? 1 : P_COUNT - 1)) % P_COUNT; while (!page_on(&g_games[g_sel], p));
            ui_set_page(p); }
        if (e->key == K_LEFT && g_page == P_PLAY) ui_select_game((g_sel + g_ngames - 1) % g_ngames);
        if (e->key == K_RIGHT && g_page == P_PLAY) ui_select_game((g_sel + 1) % g_ngames);
    }
}

int ui_frame(Image *canvas, float scale) {
    C = canvas; S = scale; gfx_noclip(C); lv.on = 0;
    gfx_clear(C, C_BG);
    hot_id = 0;
    background();
    setup_poll(); update_poll(); extras_poll(); music_poll();
    switch (g_page) {
    case P_PLAY: play_page(); break;
    case P_CONTROLS: controls_page(); break;
    case P_AUDIO: audio_page(); break;
    case P_GRAPHICS: graphics_page(); break;
    case P_RULES: rules_page(); break;
    case P_OPTIONS: options_page(); break;
    case P_EXTRAS: extras_page(); break;
    case P_SAVES: saves_page(); break;
    case P_SETUP: setup_page(); break;
    case P_LOG: log_page(); break;
    case P_LAUNCHER: {
        static const Setting ts = { "Text size", "How large the launcher's text is", "Launcher", "TextSize", S_CHOICE, 1, 0, 3, n_text };
        static const Setting cu = { "Look for updates at start", "Asks GitHub for a newer version when the launcher starts. Nothing is installed until you press the button.", "Launcher", "CheckUpdates", S_TOGGLE, 1 };
        setting_row(1300, 276, 300, LW - 276 - 56, &ts); text_size_load();
        if (update_have()) setting_row(1301, 276, 366, LW - 276 - 56, &cu);
        static const Setting mu = { "Play music", "A random song from your own game files when the launcher opens or you pick a game. It stops while the game runs.", "Music", "Play", S_TOGGLE, 1 };
        int had = mp_start(); setting_row(1302, 276, update_have() ? 432 : 366, LW - 276 - 56, &mu); if (mp_start() != had) music_play(!had);
        simple_page("LAUNCHER", "Launcher", "Gauntlet Launcher starts the native PC versions of the Gauntlet games. Its own settings and the art pulled from your game files are kept in " GLDATA_WHERE "; the game's saves are in the game folder.\n\nThis is an unofficial fan project, not affiliated with or endorsed by Warner Bros. Games, Midway or Nintendo. You need your own copy of each game."); break; }
    }
    sidebar();
    if (g_status[0] && plat_now_ms() - g_status_t < 5000) {
        float w = TW(F_REG, 14, 0, g_status) + 40;
        R(LW - 56 - w, 20, w, 40, 4, HEX(0x201e25, 240)); FR(LW - 56 - w, 20, w, 40, 4, 1, alpha(acc, 200));
        T(F_REG, 14, 0, LW - 56 - w + 20, 31, C_PAPER, g_status);
    }
    mclick = 0; mpress = 0; wheel = 0;
    Game *g = &g_games[g_sel];
    long long now = plat_now_ms();
    if (lv.on) { int ms = next_ms(1); lv.until = ms < 0 ? 0 : now + ms; }
    return (g_page == P_PLAY && g->n_shots > 1 && now - g_shot_t < 650) || active_id || cap.kind == 2 || try_state() == TRY_LIVE;
}
