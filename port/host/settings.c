/* Graphics settings: read from and written to graphics.ini beside the program (format in settings.h). */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "settings.h"
#include "coop.h"
#include "net_game.h"
#include "tryout.h"

GfxSettings g_gfx;

typedef struct { const char* key; size_t off; int def, lo, hi; } Key;
#define K(name, field, def, lo, hi) {name, offsetof(GfxSettings, field), def, lo, hi}
static const Key s_keys[] = {
    K("DisplayMode", display_mode, 0, 0, 1),   K("Monitor", monitor, 0, 0, 16),
    K("WindowWidth", win_w, 1280, 320, 16384), K("WindowHeight", win_h, 960, 240, 16384),
    K("ScaleMode", scale_mode, 0, 0, 2),       K("UpscaleFilter", upscale_filter, 0, 0, 1),
    K("RenderScale", render_scale, 100, 25, 400), K("MSAA", msaa, 0, 0, 8),
    K("TextureFilter", tex_filter, 0, 0, 2),   K("Anisotropy", aniso, 1, 1, 16),
    K("SharpText", sharp_text, 1, 0, 1),       K("VSync", vsync, 0, 0, 1),
    K("Brightness", brightness, 100, 50, 150), K("Contrast", contrast, 100, 50, 150),
    K("Saturation", saturation, 100, 0, 200),  K("Gamma", gamma, 100, 50, 200),
    K("ShowFPS", show_fps, 0, 0, 1),         K("Widescreen", widescreen, 1, 0, 1),
    K("FrameRate", frame_rate, 60, 0, 1000),  K("UIScale", ui_scale, 100, 50, 200),
    K("Cursor", cursor, 0, 0, 3),
};
#define NKEYS (int)(sizeof s_keys / sizeof s_keys[0])
#define FIELD(s, k) (*(int*)((char*)(s) + (k)->off))

static void ini_path(char* out, int size) {
    host_exe_dir(out, size);
    strncat(out, "graphics.ini", size - strlen(out) - 1);
}

void gfx_settings_clamp(GfxSettings* s) {
    int i;
    for (i = 0; i < NKEYS; i++) {
        int* v = &FIELD(s, &s_keys[i]);
        if (*v < s_keys[i].lo) *v = s_keys[i].lo;
        if (*v > s_keys[i].hi) *v = s_keys[i].hi;
    }
    s->msaa = s->msaa >= 8 ? 8 : s->msaa >= 4 ? 4 : s->msaa >= 2 ? 2 : 0;
    if (s->frame_rate > 0 && s->frame_rate < 30) s->frame_rate = 30;
    s->aniso = s->aniso >= 16 ? 16 : s->aniso >= 8 ? 8 : s->aniso >= 4 ? 4 : s->aniso >= 2 ? 2 : 1;
}

static void set_key(const char* name, int value) {
    int i;
    for (i = 0; i < NKEYS; i++)
        if (!_stricmp(name, s_keys[i].key)) { FIELD(&g_gfx, &s_keys[i]) = value; return; }
    host_log("gfx settings: unknown key %s\n", name);
}

void gfx_settings_load(void) {
    char path[MAX_PATH], line[600], *p;
    int i;
    ini_path(path, sizeof path);
    for (i = 0; i < NKEYS; i++)
        FIELD(&g_gfx, &s_keys[i]) = GetPrivateProfileIntA("Graphics", s_keys[i].key, s_keys[i].def, path);
    /* -gfx "RenderScale=200,MSAA=4": test overrides */
    strncpy(line, g_host.gfx, sizeof line - 1);
    line[sizeof line - 1] = 0;
    for (p = strtok(line, ", "); p; p = strtok(NULL, ", ")) {
        char* eq = strchr(p, '=');
        if (!eq) continue;
        *eq = 0;
        set_key(p, atoi(eq + 1));
    }
    if (g_host.text_original) g_gfx.sharp_text = 0;
    gfx_settings_clamp(&g_gfx);
    if (pc_tryout()) g_gfx.frame_rate = tryout_fps(g_gfx.frame_rate);
    host_log("gfx settings: mode %d monitor %d window %dx%d scale mode %d filter %d render %d%% msaa %d tex %d aniso %d "
             "sharp text %d vsync %d bright %d contrast %d sat %d gamma %d fps %d wide %d rate %d ui %d%%\n",
             g_gfx.display_mode, g_gfx.monitor, g_gfx.win_w, g_gfx.win_h, g_gfx.scale_mode, g_gfx.upscale_filter,
             g_gfx.render_scale, g_gfx.msaa, g_gfx.tex_filter, g_gfx.aniso, g_gfx.sharp_text, g_gfx.vsync,
             g_gfx.brightness, g_gfx.contrast, g_gfx.saturation, g_gfx.gamma, g_gfx.show_fps, g_gfx.widescreen, g_gfx.frame_rate, g_gfx.ui_scale);
}

void gfx_settings_defaults(void) {
    int i;
    for (i = 0; i < NKEYS; i++) FIELD(&g_gfx, &s_keys[i]) = s_keys[i].def;
}

int gfx_monitor_count(void) {
    int n = GetSystemMetrics(SM_CMONITORS);
    return n > 0 ? n : 1;
}

void gfx_settings_save(void) {
    char path[MAX_PATH], v[16];
    int i;
    if (g_host.headless) return;   /* tests never change the player's file */
    ini_path(path, sizeof path);
    for (i = 0; i < NKEYS; i++) {
        snprintf(v, sizeof v, "%d", FIELD(&g_gfx, &s_keys[i]));
        WritePrivateProfileStringA("Graphics", s_keys[i].key, v, path);
    }
    WritePrivateProfileStringA(NULL, NULL, NULL, path);   /* flush */
}

/* ---- coop.ini (coop.h) ---- */
CoopSettings g_coop;
int g_coop_test_fall, g_coop_test_watch, g_coop_test_kill, g_coop_test_loot, g_coop_test_go, g_coop_test_next, g_coop_test_wave, g_coop_test_party, g_coop_test_god, g_coop_test_tour, g_coop_test_join, g_coop_test_exit, g_coop_test_movies, g_coop_test_far, g_coop_test_level, g_coop_test_class, g_coop_test_find, g_coop_test_quit, g_coop_test_boss, g_coop_test_weak, g_coop_test_secret, g_coop_test_door, g_coop_test_open, g_coop_test_scroll, g_coop_test_prompts, g_coop_test_slow, g_coop_test_item, g_coop_test_sounds, g_coop_test_combo;
static const struct { const char* key; int* v; int hi; } s_coop_keys[] = {   /* hi 0: a switch */
    {"Revive", &g_coop.revive}, {"SharedLoot", &g_coop.shared_loot}, {"SharedXP", &g_coop.shared_xp},
    {"VeteranMode", &g_coop.veteran},   /* "Veteran" and "Scaling" were its keys while it was off by default: not read any more */
    {"PartyCameras", &g_coop.party_cameras}, {"PlayerMarkers", &g_coop.player_markers},
    {"HeroCollision", &g_coop.hero_collision}, {"MultiplayerMode", &g_coop.multiplayer, 2},
};
#define NCOOP (int)(sizeof s_coop_keys / sizeof s_coop_keys[0])
static int coop_default(const int* v) { return v == &g_coop.party_cameras || v == &g_coop.player_markers || v == &g_coop.veteran || v == &g_coop.hero_collision; }

static int coop_value(int i, int v) {
    if (!s_coop_keys[i].hi) return v != 0;
    return v < 0 ? 0 : v > s_coop_keys[i].hi ? s_coop_keys[i].hi : v;
}

static void coop_path(char* out, int size) {
    host_exe_dir(out, size);
    strncat(out, "coop.ini", size - strlen(out) - 1);
}

void coop_settings_load(void) {
    char path[MAX_PATH], line[256], *p;
    int i;
    coop_path(path, sizeof path);
    for (i = 0; i < NCOOP; i++) *s_coop_keys[i].v = coop_value(i, GetPrivateProfileIntA("Coop", s_coop_keys[i].key, coop_default(s_coop_keys[i].v), path));
    strncpy(line, g_host.coop, sizeof line - 1);   /* -coop "Revive=1,SharedLoot=1": test overrides */
    line[sizeof line - 1] = 0;
    for (p = strtok(line, ", "); p; p = strtok(NULL, ", ")) {
        char* eq = strchr(p, '=');
        if (!eq) continue;
        *eq = 0;
        if (g_host.headless) {
            int v = (int)strtol(eq + 1, NULL, 0);
            if (!_stricmp(p, "TestKill")) g_coop_test_kill = v;
            if (!_stricmp(p, "TestWatch")) g_coop_test_watch = v;
            if (!_stricmp(p, "TestFall")) g_coop_test_fall = v;
            if (!_stricmp(p, "TestLoot")) g_coop_test_loot = v;
            if (!_stricmp(p, "TestGo")) g_coop_test_go = v;
            if (!_stricmp(p, "TestNext")) g_coop_test_next = v;
            if (!_stricmp(p, "TestWave")) g_coop_test_wave = v;
            if (!_stricmp(p, "TestParty")) g_coop_test_party = v;
            if (!_stricmp(p, "TestPrompts")) g_coop_test_prompts = v;
            if (!_stricmp(p, "TestScroll")) g_coop_test_scroll = v;
            if (!_stricmp(p, "TestGod")) g_coop_test_god = v;
            if (!_stricmp(p, "TestTour")) g_coop_test_tour = v;
            if (!_stricmp(p, "TestJoin")) g_coop_test_join = v;
            if (!_stricmp(p, "TestDoor")) g_coop_test_door = v;
            if (!_stricmp(p, "TestOpen")) g_coop_test_open = v;
            if (!_stricmp(p, "TestExit")) g_coop_test_exit = v;
            if (!_stricmp(p, "TestMovies")) g_coop_test_movies = v;
            if (!_stricmp(p, "TestFar")) g_coop_test_far = v;
            if (!_stricmp(p, "TestClass")) g_coop_test_class = v;
            if (!_stricmp(p, "TestLevel")) g_coop_test_level = v;
            if (!_stricmp(p, "TestFind")) g_coop_test_find = v;
            if (!_stricmp(p, "TestBoss")) g_coop_test_boss = v;
            if (!_stricmp(p, "TestSounds")) g_coop_test_sounds = v;
            if (!_stricmp(p, "TestSlow")) g_coop_test_slow = v;
            if (!_stricmp(p, "TestItem")) g_coop_test_item = v;
            if (!_stricmp(p, "TestCombo")) g_coop_test_combo = v;
            if (!_stricmp(p, "TestSecret")) g_coop_test_secret = v;
            if (!_stricmp(p, "TestWeak")) g_coop_test_weak = v;
            if (!_stricmp(p, "TestQuit")) g_coop_test_quit = v;
        }
        for (i = 0; i < NCOOP; i++)
            if (!_stricmp(p, s_coop_keys[i].key) || (!_stricmp(p, "Veteran") && s_coop_keys[i].v == &g_coop.veteran)) *s_coop_keys[i].v = coop_value(i, atoi(eq + 1));
    }
    host_log("coop rules: revive %d loot %d xp %d veteran %d party cameras %d hero collision %d multiplayer mode %d\n", g_coop.revive, g_coop.shared_loot,
             g_coop.shared_xp, g_coop.veteran, g_coop.party_cameras, g_coop.hero_collision, g_coop.multiplayer);
}

void coop_settings_save(void) {
    char path[MAX_PATH], v[16];
    int i;
    if (g_host.headless) return;
    coop_path(path, sizeof path);
    for (i = 0; i < NCOOP; i++)
        if (!net_guest() || s_coop_keys[i].v == &g_coop.party_cameras || s_coop_keys[i].v == &g_coop.player_markers)   /* the rest are the host's rules */
        {
            snprintf(v, sizeof v, "%d", *s_coop_keys[i].v);
            WritePrivateProfileStringA("Coop", s_coop_keys[i].key, v, path);
        }
    WritePrivateProfileStringA(NULL, NULL, NULL, path);
}

/* ---- game.ini (settings.h) ---- */
#define P1 {1, 1, 1, 1, 1}
GameSettings g_game = {128, 128, 1, 1, 0, 0, 8, 186, 210, 104, {P1, P1, P1, P1, P1, P1, P1, P1}};
#undef P1
#define PKEYS(n) {"Player" #n, "Rumble", &g_game.player[n - 1].rumble, 1}, \
    {"Player" #n, "AutoAim", &g_game.player[n - 1].auto_aim, 1}, {"Player" #n, "AutoAttack", &g_game.player[n - 1].auto_attack, 1}, \
    {"Player" #n, "ItemsKeyboard", &g_game.player[n - 1].items_kb, 2}, \
    {"Player" #n, "ItemsController", &g_game.player[n - 1].items_pad, 2}, \
    PSLOT(n, 1), PSLOT(n, 2), PSLOT(n, 3), PSLOT(n, 4), PSLOT(n, 5), PSLOT(n, 6), \
    PSLOT(n, 7), PSLOT(n, 8), PSLOT(n, 9), PSLOT(n, 10), PSLOT(n, 11), PSLOT(n, 12)
#define PSLOT(n, s) {"Player" #n, "ItemSlot" #s, &g_game.player[n - 1].slot[s - 1], 38}
static const struct { const char *sect, *key; int* v; int hi; } s_game_keys[] = {
    {"Audio", "MusicVolume", &g_game.music, 255}, {"Audio", "SfxVolume", &g_game.sfx, 255}, {"Audio", "Stereo", &g_game.stereo, 1},
    {"Game", "Difficulty", &g_game.difficulty, 2}, {"Game", "Compass", &g_game.compass, 1},
    {"Game", "ControlsSeen", &g_game.controls_seen, 1},
    {"Chat", "Left", &g_game.chat_x, 4000}, {"Chat", "Top", &g_game.chat_y, 384},
    {"Chat", "Width", &g_game.chat_w, 4000}, {"Chat", "Height", &g_game.chat_h, 384},
    PKEYS(1), PKEYS(2), PKEYS(3), PKEYS(4), PKEYS(5), PKEYS(6), PKEYS(7), PKEYS(8),
};
#define NGAME (int)(sizeof s_game_keys / sizeof s_game_keys[0])
static int s_game_saved[NGAME], s_game_known[NGAME], s_game_loaded;

static void game_path(char* out, int size) {
    host_exe_dir(out, size);
    strncat(out, "game.ini", size - strlen(out) - 1);
}

void game_settings_load(void) {
    char path[MAX_PATH];
    int i, v;
    if (s_game_loaded) return;
    s_game_loaded = 1;
    game_path(path, sizeof path);
    for (i = 0; i < NGAME; i++) {
        v = (int)GetPrivateProfileIntA(s_game_keys[i].sect, s_game_keys[i].key, -1, path);
        if (v < 0 && strncmp(s_game_keys[i].key, "Items", 5) == 0) v = (int)GetPrivateProfileIntA(s_game_keys[i].sect, "Items", -1, path);   /* was one for both */
        if (v >= 0 && v <= s_game_keys[i].hi) {
            *s_game_keys[i].v = v;
            s_game_known[i] = 1;
        }
        s_game_saved[i] = *s_game_keys[i].v;
    }
    host_log("game options: music %d sfx %d stereo %d difficulty %d compass %d, player 1 rumble %d aim %d attack %d\n",
             g_game.music, g_game.sfx, g_game.stereo, g_game.difficulty, g_game.compass, g_game.player[0].rumble,
             g_game.player[0].auto_aim, g_game.player[0].auto_attack);
}

int game_setting_known(const int* field) {
    int i;
    for (i = 0; i < NGAME; i++)
        if (s_game_keys[i].v == field) return s_game_known[i];
    return 0;
}

void game_settings_save(void) {
    char path[MAX_PATH], v[16];
    int i;
    if (!s_game_loaded) return;
    game_path(path, sizeof path);
    for (i = 0; i < NGAME; i++) {
        if (*s_game_keys[i].v == s_game_saved[i]) continue;
        s_game_saved[i] = *s_game_keys[i].v;
        s_game_known[i] = 1;
        host_log("game.ini: [%s] %s=%d\n", s_game_keys[i].sect, s_game_keys[i].key, s_game_saved[i]);
        if (g_host.headless) continue;   /* tests never change the player's file */
        snprintf(v, sizeof v, "%d", s_game_saved[i]);
        WritePrivateProfileStringA(s_game_keys[i].sect, s_game_keys[i].key, v, path);
    }
}
