/* The game list. Each entry carries its theme, how to find an install, how to pull its art from the player's own
 * disc files, and how to start it. Art never ships with the launcher: it is extracted into the data folder at first run. */
#include "app.h"
#include <stdio.h>
#include <string.h>

Game g_games[] = {
    { "darklegacy", "Dark Legacy", "Gauntlet", "GameCube", "2002", "GUNE5D",
      "Fight through the realms of Skorne with up to seven friends at your side. Running natively on your PC, "
      "built from the game's own source code and your own disc.",
      "1-8, co-op", "8 to choose from",
      HEX(0x7cc443, 255), HEX(0x4f8f26, 255), HEX(0x1f3414, 255), 1,
      gdl_find_install, gdl_extract_art, GAME_EXE, gdl_songs, gdl_song_seconds, gdl_song_load },
    { "legends", "Legends", "Gauntlet", "Nintendo 64", "1999", "",
      "The game Dark Legacy grew from. Not supported yet: this slot is ready for when a native build exists.",
      "1-4, co-op", "",
      HEX(0x5a8fd0, 255), HEX(0x41709f, 255), HEX(0x1c2c44, 255), 0 },
    { "sevensorrows", "Seven Sorrows", "Gauntlet", "PlayStation 2", "2005", "",
      "The 2005 follow-up. Not supported yet: this slot is ready for when a native build exists.",
      "1-4, co-op", "",
      HEX(0xc45a4a, 255), HEX(0x9a4236, 255), HEX(0x441e1a, 255), 0 },
};
int g_ngames = sizeof g_games / sizeof g_games[0];

static char g_cfg[PATHMAX];

void games_init(const char *datadir, const char *cfg) {
    (void)datadir;
    snprintf(g_cfg, sizeof g_cfg, "%s", cfg);
    for (int i = 0; i < g_ngames; i++) {
        Game *g = &g_games[i];
        if (!g->playable) { g->state = G_PLANNED; continue; }
        ini_gets(cfg, g->id, "Install", "", g->install, sizeof g->install);
        g->state = g->install[0] && g->find_install && g->find_install(g->install) ? G_READY : G_NEEDS_FOLDER;
    }
}

void game_set_install(Game *g, const char *folder) {
    snprintf(g->install, sizeof g->install, "%s", folder);
    ini_set(g_cfg, g->id, "Install", folder);
    g->state = g->find_install && g->find_install(folder) ? G_READY : G_NEEDS_FOLDER;
    g->art_loaded = 0;
}

static void free_art(Game *g) {
    img_free(&g->art_bg); img_free(&g->art_logo); img_free(&g->art_tile);
    for (int i = 0; i < g->n_shots; i++) img_free(&g->art_shots[i]);
    g->n_shots = 0;
}

void game_load_art(Game *g, const char *datadir) {
    if (g->art_loaded) return;
    g->art_loaded = 1; free_art(g);
    if (g->state != G_READY || !g->extract_art) return;
    char dir[PATHMAX], p[PATHMAX + 64], mark[PATHMAX + 64], err[256];
    snprintf(dir, sizeof dir, "%s/art/%s", datadir, g->id);
    snprintf(mark, sizeof mark, "%s/" ART_MARK, dir);
    if (!plat_exists(mark)) {
        char art[PATHMAX]; snprintf(art, sizeof art, "%s/art", datadir); plat_mkdir(datadir); plat_mkdir(art); plat_mkdir(dir);
        if (!g->extract_art(g->install, dir, err, sizeof err)) { fprintf(stderr, "art: %s\n", err); return; }
    }
    snprintf(p, sizeof p, "%s/bg.png", dir); g->art_bg = img_load(p);
    snprintf(p, sizeof p, "%s/logo.png", dir); g->art_logo = img_load(p);
    snprintf(p, sizeof p, "%s/tile.png", dir); g->art_tile = img_load(p);
    static char caps[MAXSHOTS][64];
    for (int i = 0; i < MAXSHOTS; i++) {
        snprintf(p, sizeof p, "%s/shot%d.png", dir, i); Image im = img_load(p);
        if (!im.w) break;
        g->art_shots[g->n_shots] = im;
        char k[16]; snprintf(p, sizeof p, "%s/shots.ini", dir); snprintf(k, sizeof k, "%d", i);
        ini_gets(p, "Captions", k, "", caps[i], sizeof caps[i]);
        g->shot_caps[g->n_shots] = caps[i];
        g->n_shots++;
    }
}

/* the game's own switches from the launcher: -log while the Log page's switch is on */
int game_launch(Game *g, const char *args, char *err, int errcap) {
    if (g->state != G_READY) { snprintf(err, errcap, "Choose the game folder first."); return 0; }
    char exe[PATHMAX + 64];
    snprintf(exe, sizeof exe, "%s/%s", g->install, g->exe_rel);
    return plat_run(exe, args, g->install, err, errcap);
}
