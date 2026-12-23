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
int g_coop_test_kill, g_coop_test_loot, g_coop_test_go, g_coop_test_next, g_coop_test_wave, g_coop_test_party, g_coop_test_god, g_coop_test_tour, g_coop_test_join, g_coop_test_exit, g_coop_test_far, g_coop_test_find, g_coop_test_quit, g_coop_test_boss, g_coop_test_weak, g_coop_test_secret, g_coop_test_door, g_coop_test_open;
static const struct { const char* key; int* v; } s_coop_keys[] = {
    {"Revive", &g_coop.revive}, {"SharedLoot", &g_coop.shared_loot}, {"SharedXP", &g_coop.shared_xp},
    {"VeteranMode", &g_coop.veteran},   /* "Veteran" and "Scaling" were its keys while it was off by default: not read any more */
    {"PartyCameras", &g_coop.party_cameras}, {"PlayerMarkers", &g_coop.player_markers},
};
#define NCOOP (int)(sizeof s_coop_keys / sizeof s_coop_keys[0])
static int coop_default(const int* v) { return v == &g_coop.party_cameras || v == &g_coop.player_markers || v == &g_coop.veteran; }

static void coop_path(char* out, int size) {
    host_exe_dir(out, size);
    strncat(out, "coop.ini", size - strlen(out) - 1);
}

void coop_settings_load(void) {
    char path[MAX_PATH], line[256], *p;
    int i;
    coop_path(path, sizeof path);
    for (i = 0; i < NCOOP; i++) *s_coop_keys[i].v = GetPrivateProfileIntA("Coop", s_coop_keys[i].key, coop_default(s_coop_keys[i].v), path) != 0;
    strncpy(line, g_host.coop, sizeof line - 1);   /* -coop "Revive=1,SharedLoot=1": test overrides */
    line[sizeof line - 1] = 0;
    for (p = strtok(line, ", "); p; p = strtok(NULL, ", ")) {
        char* eq = strchr(p, '=');
        if (!eq) continue;
        *eq = 0;
        if (g_host.headless) {
            int v = (int)strtol(eq + 1, NULL, 0);
            if (!_stricmp(p, "TestKill")) g_coop_test_kill = v;
            if (!_stricmp(p, "TestLoot")) g_coop_test_loot = v;
            if (!_stricmp(p, "TestGo")) g_coop_test_go = v;
            if (!_stricmp(p, "TestNext")) g_coop_test_next = v;
            if (!_stricmp(p, "TestWave")) g_coop_test_wave = v;
            if (!_stricmp(p, "TestParty")) g_coop_test_party = v;
            if (!_stricmp(p, "TestGod")) g_coop_test_god = v;
            if (!_stricmp(p, "TestTour")) g_coop_test_tour = v;
            if (!_stricmp(p, "TestJoin")) g_coop_test_join = v;
            if (!_stricmp(p, "TestDoor")) g_coop_test_door = v;
            if (!_stricmp(p, "TestOpen")) g_coop_test_open = v;
            if (!_stricmp(p, "TestExit")) g_coop_test_exit = v;
            if (!_stricmp(p, "TestFar")) g_coop_test_far = v;
            if (!_stricmp(p, "TestFind")) g_coop_test_find = v;
            if (!_stricmp(p, "TestBoss")) g_coop_test_boss = v;
            if (!_stricmp(p, "TestSecret")) g_coop_test_secret = v;
            if (!_stricmp(p, "TestWeak")) g_coop_test_weak = v;
            if (!_stricmp(p, "TestQuit")) g_coop_test_quit = v;
        }
        for (i = 0; i < NCOOP; i++)
            if (!_stricmp(p, s_coop_keys[i].key) || (!_stricmp(p, "Veteran") && s_coop_keys[i].v == &g_coop.veteran)) *s_coop_keys[i].v = atoi(eq + 1) != 0;
    }
    host_log("coop rules: revive %d loot %d xp %d veteran %d party cameras %d\n", g_coop.revive, g_coop.shared_loot,
             g_coop.shared_xp, g_coop.veteran, g_coop.party_cameras);
}

void coop_settings_save(void) {
    char path[MAX_PATH];
    int i;
    if (g_host.headless) return;
    coop_path(path, sizeof path);
    for (i = 0; i < NCOOP; i++)
        if (!net_guest() || s_coop_keys[i].v == &g_coop.party_cameras || s_coop_keys[i].v == &g_coop.player_markers)   /* the rest are the host's rules */
            WritePrivateProfileStringA("Coop", s_coop_keys[i].key, *s_coop_keys[i].v ? "1" : "0", path);
    WritePrivateProfileStringA(NULL, NULL, NULL, path);
}
