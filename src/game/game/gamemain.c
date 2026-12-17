#include "types.h"
#include "game/game/gamedefs.h"
#include "game/game/controls.h"
#include "game/enemy/critter.h"
#include "game/enemy/enemy.h"
#include "game/gamemode.h"
#include "game/world/items.h"
#include "game/sfx/sfx.h"
#include "game/leveldata.h"
#include "game/mbobject.h"
#include "game/worldinfo.h"
#include "game/game/player.h"
#include "game/world/camera.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/ml_mem.h"
#include "game/sys/recorder.h"
#include "game/sys/memcard.h"
#include "game/sys/main.h"
#include "game/mb/mb_window.h"
#include "game/mb/mb_objects.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_font.h"
#include "game/mb/mb_blit.h"
#include "game/pb/view.h"
#include "game/g3d/auxanim.h"
#include "game/anim/anim.h"
#include "game/anim/atree.h"
#include "game/audio/audio.h"
#include "game/sound/sounds.h"
#include "game/world/lights.h"
#include "game/world/dynobjgrid.h"
#include "game/world/dyngrid.h"
#include "game/world/world.h"
#include "game/world/newcam.h"
#include "game/world/tower.h"
#include "game/world/gauntworld.h"
#include "game/sfx/psfx.h"
#include "game/game/timing.h"
#include "game/game/clock.h"
#include "game/game/combat.h"
#include "game/boss/boss.h"
#include "game/boss/bosscam.h"
#include "game/shop/shop.h"
#include "game/ui/btext.h"
#include "game/ui/tutorial.h"
#include "game/ui/message.h"
#include "game/ui/options.h"
#include "game/ui/attract.h"
#include "game/ui/auxscreen.h"
#include "game/ui/select.h"
#include "game/crt/vsprintf.h"
#include "game/game/stats.h"

/*
 * game/game/gamemain.c (Xbox GAMEMAIN.OBJ): the per-frame game-mode
 * dispatcher (game_main), level start (init_next_level, GameDataInit),
 * exit routing (next_world), the end-of-game FINAL STATS display, the game
 * over screen, and the HUD wave timer (sandglass), proximity meter
 * (thermometer), compass and transition-screen blits.
 *
 * .text [0x80052134, 0x80055CB8) (splits.txt), between gamedefs.c and
 * gauntworld.c. Built with -inline auto,deferred: MWCC then emits the
 * functions in reverse source order, so they are defined here in reverse
 * address order.
 */

/* Descriptive names, not recovered identifiers. TEXT_RGB_WHITE is the packed
 * RGB colour passed to the text calls; WORLD_LOAD_TIMEOUT_ERROR is FatalError's
 * error code in LoadTowerAndSelect; WORLD_RANDOM_SEED is GameDataInit's
 * Randomize seed. next_world stores a start wave from the options as
 * level_exit_code = wave + WORLD_OVERRIDE_BASE, above the exit-code range
 * that is_level_transition tests. */
enum {
    TEXT_RGB_WHITE = 0xFFFFFF,
    WORLD_LOAD_TIMEOUT_ERROR = 0x8000,
    WORLD_OVERRIDE_BASE = 0x10000,
    WORLD_RANDOM_SEED = 0x12D687
};


extern f64   __frsqrte(f64 x);


/* World ids: Xbox enum WAVETYPE (misc.h). The WRLD chunk's first word (LE) in
 * each of the 14 Gauntlet/WDATA/*.WAD files on the disc holds the same value
 * (MOUNT.WAD 2 = MOUNTAIN, TEMPLE.WAD 5 = BOSSWAVE). ResolveWorldData stores
 * the world id (wave >> 8) in gCurWorldIdx, which these values are compared
 * with. */
enum WAVETYPE {
    TESTWAVE = 0,
    CASTLE = 1,
    MOUNTAIN = 2,
    DESERT = 3,
    FOREST = 4,
    BOSSWAVE = 5,
    HELL = 6,
    TOWN = 7,
    BATTLE = 8,
    ICE = 9,
    DREAM = 10,
    SKY = 11,
    SECRET = 12,
    TOWER = 13,
    NUMWORLDS = 14
};

/* DrawStringText (btext.c) returns the MBTextMsg that MBDrawText queued; its
 * text pointer (+0x10) addresses a copy in mb_font's message character buffer,
 * so do_over's truncation does not touch the string resource. Its message
 * number and index are its fifth and sixth fixed parameters; varargs follow. */

extern s32  strcmp(const char* a, const char* b);
struct MBBLIT;

/* Names from Xbox GAMEMAIN.OBJ (screenblitxy, stats_bg_blit, tbuf_*, stat_*);
 * the Xbox address spacing agrees with the array sizes here. */
static int screenblitxy[4][2] = {{0, 359}, {256, 359}, {0, 103}, {256, 103}};
/* The first 0x5C bytes of this file's .rodata (0x80112538). Descriptive
 * names. Nothing here reads the last two, and GC frees stats_bg_blit but never
 * fills it. The Xbox PDB has a GAMEMAIN.OBJ init_stats_display (0x114 bytes,
 * one local char tbuf[0x20]) that GC lacks; the retail Xbox XBE also lacks it
 * and keeps "bosstats"/"TALBOARD%02d" unreferenced, so nothing shows their use. */
static const char stats_title[] = "FINAL STATS";
static const char stats_generators_label[] = "GENERATORS";
static const char stats_treasures_label[] = "TREASURES";
static const char stats_playtime_label[] = "PLAYTIME";
static const char stats_playtime_format[] = "%3d:%02d:%02d";
static const char stats_boss_texture[] = "bosstats";
static const char stats_tally_texture_format[] = "TALBOARD%02d";

static void* stats_bg_blit[4];
static int tbuf_treasures[4];
static int tbuf_enemies[4];
static int tbuf_generators[4];
static int tbuf_playtime[4];
static int tbuf_timer[4];
static int tbuf_step[4];
/* Names and types from the Xbox PDB's global symbol stream as recorded by the
 * sibling project (tools/gdl/pdb_globals.py; the PDB itself is not available
 * here, and functions_by_module.txt does not list them). symbols.txt sizes
 * agree: 0x10, 0x10, 0x30. */
f32 restore_pos[4][3];
s32 soft_reset[4];
void* SandglassBlit[4];
static int stat_lx[4] = {0, 0, 256, 256};
static int stat_cx[4] = {128, 128, 384, 384};
static int stat_rx[4] = {245, 245, 501, 501};
static int stat_ty[4] = {33, 177, 33, 177};
static int stat_yoff[7] = {4, 26, 46, 66, 86, 106, 126};

/* This file's .sdata (0x80343C00..0x80343C28). Xbox GAMEMAIN.OBJ lists
 * CompassPos, CompassScale, CompassZ and CompassAlpha as separate objects;
 * CompassPos is read as two shorts by MBWindowTo3D. The last 4 bytes of the
 * range are padding after CompassAlpha. */
s32 game_preload_model = -1;
s32 game_preload_wave = -1;
f32 therm_dist_scale = 1.0f;
s32 oldfps = 30;
s32 tower_preload_id = -1;
s16 CompassPos[2] = {64, 128};
f32 CompassScale = 1.5f;
f32 CompassZ = 10.0f;
s32 CompassAlpha = 128;

#define CHAR_STAT(p) ((p)->save.stats[(p)->character])

extern void* ThermBlit[2];        /* proximity-meter (thermometer) blits */
/* The sized ThermBlit declaration must come before the header's unsized one:
 * without it main.dol changes. */
#include "game/game/gamemain.h"



static inline int tally_treasures(Player* pp)
{
    int amount = tbuf_step[pp->index];

    if (gGameBusy != 0) {
        return 0;
    }
    if (PlayerControl[pp->index].levels & 0x0F000000) {
        amount *= 6;
    }
    tbuf_treasures[pp->index] += amount;
    if (tbuf_treasures[pp->index] < CHAR_STAT(pp).gold_found) {
        return 0;
    }
    tbuf_treasures[pp->index] = CHAR_STAT(pp).gold_found;
    return 1;
}


static inline int tally_enemies(Player* pp)
{
    int amount = tbuf_step[pp->index];

    if (gGameBusy != 0) {
        return 0;
    }
    if (PlayerControl[pp->index].levels & 0x0F000000) {
        amount *= 6;
    }
    tbuf_enemies[pp->index] += amount;
    if (tbuf_enemies[pp->index] < CHAR_STAT(pp).enemies_killed) {
        return 0;
    }
    tbuf_enemies[pp->index] = CHAR_STAT(pp).enemies_killed;
    return 1;
}


static inline int tally_generators(Player* pp)
{
    int amount = tbuf_step[pp->index];

    if (gGameBusy != 0) {
        return 0;
    }
    if (PlayerControl[pp->index].levels & 0x0F000000) {
        amount *= 6;
    }
    tbuf_generators[pp->index] += amount;
    if (tbuf_generators[pp->index] < CHAR_STAT(pp).generators_destroyed) {
        return 0;
    }
    tbuf_generators[pp->index] = CHAR_STAT(pp).generators_destroyed;
    return 1;
}


static inline int tally_playtime(Player* pp)
{
    int amount = tbuf_step[pp->index];

    if (gGameBusy != 0) {
        return 0;
    }
    if (PlayerControl[pp->index].levels & 0x0F000000) {
        amount *= 6;
    }
    tbuf_playtime[pp->index] += amount;
    if (tbuf_playtime[pp->index] < CHAR_STAT(pp).total_playtime) {
        return 0;
    }
    tbuf_playtime[pp->index] = CHAR_STAT(pp).total_playtime;
    return 1;
}


static inline void disp_pname(Player* pp)
{
    char buf[16];

    sprintf(buf, "%s", pp->save.name);
    if (strcmp(buf, "___") == 0) {
        strcpy(buf, "NO NAME");
    }
    DrawTextKeepScale(-stat_cx[pp->index],
                      stat_yoff[0] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, 0.6f, buf);
}


static inline void disp_enemies(Player* pp)
{
    char buf[16];
    int width;

    DrawTextKeepScale(stat_lx[pp->index] + 7,
                      stat_yoff[1] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, 0.5f, "ENEMIES");
    sprintf(buf, "%d", tbuf_enemies[pp->index]);
    width = DrawNormalText(buf, 7, 0.5f);
    DrawTextKeepScale(stat_rx[pp->index] - width,
                      stat_yoff[1] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, 0.5f, buf);
}


static inline void disp_generators(Player* pp)
{
    char buf[16];
    int width;

    DrawTextKeepScale(stat_lx[pp->index] + 7,
                      stat_yoff[2] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, 0.5f, stats_generators_label);
    sprintf(buf, "%d", tbuf_generators[pp->index]);
    width = DrawNormalText(buf, 7, 0.5f);
    DrawTextKeepScale(stat_rx[pp->index] - width,
                      stat_yoff[2] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, 0.5f, buf);
}


static inline void disp_treasures(Player* pp)
{
    char buf[16];
    int width;

    DrawTextKeepScale(stat_lx[pp->index] + 7,
                      stat_yoff[3] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, 0.5f, stats_treasures_label);
    sprintf(buf, "%d", tbuf_treasures[pp->index]);
    width = DrawNormalText(buf, 7, 0.5f);
    DrawTextKeepScale(stat_rx[pp->index] - width,
                      stat_yoff[3] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, 0.5f, buf);
}


static inline void disp_playtime(Player* pp)
{
    char buf[16];
    int width;
    int time = tbuf_playtime[pp->index] / 60;
    int seconds = time % 60;
    int minutes;
    time /= 60;
    minutes = time % 60;
    time /= 60;

    DrawTextKeepScale(stat_lx[pp->index] + 7,
                      stat_yoff[5] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, 0.5f, stats_playtime_label);
    sprintf(buf, stats_playtime_format, time, minutes, seconds);
    width = DrawNormalText(buf, 7, 0.5f);
    DrawTextKeepScale(stat_rx[pp->index] - width,
                      stat_yoff[5] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, 0.5f, buf);
}

/* Exit-code test used by next_world, game_main and init_next_level.
 * Descriptive name; no Xbox function matches it. */
static inline s32 is_level_transition(s32 state)
{
    s32 transitioning = 0;
    if (state >= 13 && state < WORLD_OVERRIDE_BASE) {
        transitioning = 1;
    }
    return transitioning;
}

/* Same body as sqrtf_accurate in MSL math_ppc.h (four Newton steps; the
 * sibling project's copy, not in this repository). Used by init_thermometer
 * and modify_thermometer. */
static inline f32 sqrtf_accurate(f32 value)
{
    // lint-allow-next-line FM003: volatile needed: without it the float store/reload goes and main.dol changes.
    volatile f32 rounded;
    if (value > 0.0f) {
        f64 guess = __frsqrte(value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        rounded = (f32)(value * guess);
        value = rounded;
    }
    return value;
}

/* Used for good_wiz_exit_timer (game_main) and game_mode_timer (do_over).
 * Descriptive name. Needed as an inline: writing
 * `(good_wiz_exit_timer -= gFrameTicks) <= 0` in game_main changes main.dol. */
static inline s32 countdown_ticks(s32* timer, s32 ticks)
{
    return *timer -= ticks;
}

/* Path hint. Unless the milestone arrows are shown already (ShowMilestones),
 * from 1200 ticks into a level and while no boss is active, each time
 * show_path_timer reaches the period (600 the first time, then 420) show the
 * milestone arrows, posting message 29 the first time. show_path_cancel (set
 * when a player damages a generator or enemy, or when no player is active)
 * hides them at the next period instead. */
void do_show_path(void)
{
    // lint-allow-next-line FM003: frame space: without it the frame shrinks from 56 to 24 bytes and main.dol changes.
    u8 unrecovered_stack[32];
    s32 i;
    MILESTONE* ms;
    s32 n;
    s32 limit;

    if (ShowMilestones(-1) != 0) {
        return;
    }
    if (level_play_ticks < 1200) {
        return;
    }
    switch (show_path_count) {
    case 0:
        limit = 600;
        break;
    default:
        limit = 420;
        break;
    }
    n = 0;
    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state == ACTIVE) {
            break;
        }
        n++;
    }
    if (n == 4) {
        show_path_timer = limit;
        show_path_cancel = 1;
    }
    if (gGameBusy != 0) {
        return;
    }
    if (gBossType >= 0) {
        return;
    }
    if (show_path_cancel != 0) {
        show_path = 0;
    }
    n = show_path_timer + gFrameTicks;
    show_path_timer = n;
    if (n < limit) {
        return;
    }
    if (show_path != 0) {
        ms = sMilestones;
        i = 0;
        while (i < sNumMilestones) {
            MILESTONE* mp = &ms[i];
            MBTreeClearFlags(mp->objgrp.node, 2, 0);
            i++;
        }
        if (sNumMilestones > 0 && show_path_old == 0) {
            NewHelp(29, -1, 0);
        }
        show_path_count = show_path_count + 1;
    } else {
        ms = sMilestones;
        i = 0;
        while (i < sNumMilestones) {
            MILESTONE* mp = &ms[i];
            MBTreeSetFlags(mp->objgrp.node, 2, 0);
            i++;
        }
    }
    show_path_old = show_path;
    show_path = 1;
    show_path_timer = show_path_timer - limit;
}


void init_thermometer(void)
{
    void** blits;
    s32 player;
    s32 enabled;
    u32 texture;
    f32 length;
    f32 x;
    f32 yCoord;
    f32 z;

    enabled = 1;
    hot_voice2 = hot_voice1 = 0;
    if ((gGameMode & MODE_GROUP_GAME) != 0 && sSpecialItem10 != 0) {
        player = 0;
        do {
            Player* playerData = &gPlayers[player];
            if (PlayerHasShard(player, sSpecialItem10->info->item.value) != 0) {
                enabled = 1;
                break;
            }
            if (gCurWorldIdx == BATTLE) {
                s32 charIdx = playerData->character;
                if ((playerData->save.waves[charIdx][BATTLE] & 4) != 0) {
                    enabled = 0;
                }
            } else if (PlayerHasRune(player, GetWorldOrder(5)) != 0) {
                enabled = 0;
            }
            player++;
        } while (player < 4);
    }

    ThermBlit[0] = MBCreateBlit(0, 0, 392, -1, -1, -1);
    *(blits = &ThermBlit[1]) = MBCreateBlit(0, 0, 392, -1, -1, -1);
    MBBlitSetZ(ThermBlit[0], 63912.0f);
    MBBlitSetZ(*blits, 63911.0f);
    MBBlitSetHide(ThermBlit[0], enabled);
    MBBlitSetHide(*blits, enabled);
    texture = MBOX_FindTexture_Err("THERMBASE", 0, 1);
    MBBlitSetTex(ThermBlit[0], texture, 0);
    MBBlitSetTex(*blits, MBOX_FindTexture_Err("THERMCOL", 0, 1), 0);
    MBBlitSetCrop(*blits, -1.0f, -1.0f,
                     0.7890625f, 1.0f);
    MBBlitSetSize(*blits, 0, 27);

    x = gWorldInfo.worldsize[0];
    yCoord = gWorldInfo.worldsize[1];
    z = gWorldInfo.worldsize[2];
    length = sqrtf_accurate(x * x + yCoord * yCoord + z * z);
    therm_dist_scale = (f32)(1.0 / (0.7 * length));
}

/* Update the proximity-meter (thermometer) blits from the distance between
 * the two points, and play the "closer"/"near" voices once each. */
void modify_thermometer(f32* a, f32* b)
{
    f32 d;
    f32 dx;
    f32 dy;
    f32 dz;

    if (MBBlitGetHide(ThermBlit[0]) != 0 || sSpecialItem10 == 0) {
        MBBlitSetHide(ThermBlit[0], 1);
        MBBlitSetHide(ThermBlit[1], 1);
    } else {
        dx = a[0] - b[0];
        dy = a[1] - b[1];
        dz = a[2] - b[2];
        d = sqrtf_accurate(dx * dx + dy * dy + dz * dz);
        d = (f32)(d - 8.0);
        d = d * therm_dist_scale;
        {
            f64 clamped = d < 0.0f ? 0.0 : d > 1.0 ? 1.0 : d;
            d = (f32)clamped;
        }
        d = (f32)(1.0 - (1.0 - d) * (1.0 - d));
        if (hot_voice1 == 0 && d < 0.25) {
            hot_voice1 = 1;
            AudioRuneGetCloser(b);
        } else if (hot_voice2 == 0 && d < 0.025) {
            hot_voice2 = 1;
            AudioRuneIsNear(b);
        }
        d = (f32)(1.0 - d);
        MBBlitSetCrop(ThermBlit[1], -1.0f, -1.0f,
                         (f32)((101.0 - 73.0 * d) / 128.0),
                         -1.0f);
        MBBlitSetSize(ThermBlit[1], 0, Round((f32)(73.0 * d)) + 27);
        MBBlitSetY(ThermBlit[1], 102 - Round((f32)(73.0 * d)));
    }
}

/* Set the wave time from the level, then create the four wave-timer
 * (sandglass) blits: TIMER frame, two TIMER_SAND halves and SAND_ANIM. */
void init_wave_timer(void)
{
    s32 i;
    s32 hide;
    s32 texture;

    if ((gCurLevel->flags & 4) != 0) {
        if ((AuxLevels & 0x10) != 0) {
            wave_time_total = 100.99f;
        } else {
            wave_time_total =
                (f32)(0.99 + (f64)gCurLevel->wavetime);
        }
        wave_time_left = wave_time_total;
    }

    wave_timer_muted = 0;
    SandglassBlit[0] = MBCreateBlit(0, 0, 1, 1, -1, -1);
    SandglassBlit[1] = MBCreateBlit(0, 0, 1, 24, -1, -1);
    SandglassBlit[2] = MBCreateBlit(0, 0, 1, 106, -1, -1);
    SandglassBlit[3] = MBCreateBlit(0, 0, 63, 58, -1, -1);

    MBBlitSetZ(SandglassBlit[0], 63913.0f);
    MBBlitSetZ(SandglassBlit[1], 63911.0f);
    MBBlitSetZ(SandglassBlit[2], 63911.0f);
    MBBlitSetZ(SandglassBlit[3], 63912.0f);

    if ((AuxLevels & 0x10) == 0) {
        if ((gCurLevel->flags & 4) != 0) {
            hide = 0;
        } else {
            hide = 1;
        }
    } else {
        hide = 1;
    }
    for (i = 0; i < 4; i++) {
        MBBlitSetHide(SandglassBlit[i], hide);
    }
    MBBlitSetHide(SandglassBlit[3], 1);

    texture = MBOX_FindTexture_Err("TIMER", 0, 1);
    MBBlitSetTex(SandglassBlit[0], texture, 0);
    MBBlitSetTex(SandglassBlit[1],
                    MBOX_FindTexture_Err("TIMER_SAND", 0, 1), 0);
    MBBlitSetTex(SandglassBlit[2],
                    MBOX_FindTexture_Err("TIMER_SAND", 0, 1), 0);
    MBBlitSetTex(SandglassBlit[3],
                    MBOX_FindTexture_Err("SAND_ANIM", 0, 1), 0);

    MBBlitSetCrop(SandglassBlit[1], -1.0f, -1.0f,
                     0.1796875f, 0.5f);
    MBBlitSetSize(SandglassBlit[1], 0, 41);
    MBBlitSetCrop(SandglassBlit[2], -1.0f, -1.0f,
                     0.8203125f, 1.0f);
    MBBlitSetSize(SandglassBlit[2], 0, 23);
}

/* Resize the two TIMER_SAND halves of the wave-timer sandglass from the
 * fraction of time remaining. */
void modify_sandglass(f32 total, f32 current)
{
    f32 remaining = total - current;
    f32 progress = remaining / total;
    MBBlitSetCrop(SandglassBlit[1], -1.0f, -1.0f,
                     (f32)((41.0 * progress + 23.0) / 128.0), -1.0f);
    MBBlitSetSize(SandglassBlit[1], 0, 41 - Round((f32)(39.0 * progress)));
    MBBlitSetY(SandglassBlit[1], Round((f32)(39.0 * progress)) + 24);
    MBBlitSetCrop(SandglassBlit[2], -1.0f, -1.0f,
                     (f32)((105.0 - 38.0 * progress) / 128.0), -1.0f);
    MBBlitSetSize(SandglassBlit[2], 0, Round((f32)(38.0 * progress)) + 23);
    MBBlitSetY(SandglassBlit[2], 106 - Round((f32)(38.0 * progress)));
}


void do_wave_timer(void)
{
    s32 active;
    s32 i;

    if (level_intro_state != 0) {
        active = 0;
    } else {
        active = 1;
    }

    if ((AuxLevels & 0x10) == 0) {
        if (active != 0 && (gCurLevel->flags & 4) &&
            SandglassBlit[3] != 0) {
            MBBlitSetHide(SandglassBlit[3], 0);
        }
        if (wave_time_left >
            1.0f + (f32)gCurLevel->wavetime) {
            wave_time_total = 5.0f;
            wave_time_left = 5.0f;
        }
    }

    if ((gCurLevel->flags & 4) &&
        (gGameBusy | gGameplayPauseTimer) == 0 &&
        (AuxLevels & 4) == 0 && active != 0) {
        f32 nt;
        s32 oldi;

        oldi = (s32)wave_time_left;
        wave_time_left -= gClockFrameStep;
        nt = wave_time_left;
        if (nt <= 0.0) {
            for (i = 0; i < 4; i++) {
                if (SandglassBlit[i] != 0) {
                    MBRemoveBlit(SandglassBlit[i]);
                    SandglassBlit[i] = 0;
                }
            }
            wave_time_left = 0.0f;
            active = 0;
            if ((AuxLevels & 0x10) != 0 &&
                (gGameOptions.startwave >> 8) == 12) {
                s32 player_index;
                Player* player;

                level_exit_code = 2;
                player = gPlayers;
                for (player_index = 0; player_index < 4;
                     player_index++, player++) {
                    if (player->state != INACTIVE) {
                        restore_pos[player_index][0] = player->pos[0];
                        restore_pos[player_index][1] = player->pos[1];
                        restore_pos[player_index][2] = player->pos[2];
                    }
                }
            } else {
                level_exit_code = 13;
            }
            init_got_it();
        } else if (wave_timer_muted == 0) {
            s32 n = (s32)nt;
            if (oldi != (s32)nt) {
                AudioFootstep(n);
                if (n == 8) {
                    AudioTimeRunsOut();
                } else if (n <= 5 && level_exit_code == 0) {
                    DoAudioTallySFX(n);
                }
            }
        }

        if (active != 0) {
            modify_sandglass((f32)(60.0 * wave_time_total),
                         (f32)(60.0 * wave_time_left));

            if ((AuxLevels & 0x10) != 0) {
                DrawText(-256, 8, 6, TEXT_RGB_WHITE, "%.1f",
                         wave_time_total - wave_time_left);
            } else if ((AuxLevels & 0x10) != 0) {
                DrawText(-256, 8, 6, TEXT_RGB_WHITE, "%.1f", wave_time_left);
            }
        }
    }
}

/* Store the value in oldfps and return the previous one. */
s32 SetMaxFPS(s32 fps)
{
    s32 old = oldfps;
    oldfps = fps;
    return old;
}


s32 next_world(void)
{
    s32 world;
    s32 forced;
    s32 transitioning;
    s32 state = level_exit_code;
    s32 t2;
    register s32 selected;

    transitioning = is_level_transition(state);
    if (transitioning != 0) {
        t2 = 1;
    } else {
        t2 = 0;
    }
    forced = 0;
    if (state >= 2) {
        forced = 1;
    }
    if (t2) {
        world = gRecordWorldLevel;
        forced = 1;
    } else if (sLastWorldLevel < 0) {
        selected = gGameOptions.startwave;
        world = selected;
        if ((selected >> 8) >= NUMWORLDS) {
            world = sFirstWorldId;
        }
        level_exit_code = world + WORLD_OVERRIDE_BASE;
        forced = 1;
    } else {
        s32 i;

        world = -1;
        for (i = 0; i < 4; i++) {
            Player* player;
            state = (player = &gPlayers[i])->state;
            if (state != 0 && state != 2) {
                state = player->exit_dest;
                if (world < state) {
                    world = state;
                }
            }
        }
        if (world < 0) {
            world = sWorldDataConst;
        }
        if ((world >> 8) >= NUMWORLDS) {
            world = sFirstWorldId;
        }
    }
    ResolveWorldData(world);
    if (!forced && ((gCurLevel->enabled & 1) == 0)) {
        world = NextWorldLevel(1);
        ResolveWorldData(world);
    }
    return world;
}

/* Set gSoftResetPending if any soft_reset[i] exceeds 120 (no writer of
 * soft_reset found by name); return gSoftResetPending. */
s32 CheckSoftReset(void)
{
    s32 i;

    for (i = 0; i < 4; i++) {
        if (soft_reset[i] > 120) {
            gSoftResetPending = 1;
        }
    }
    return gSoftResetPending;
}

/* game_main keeps a loop over active_player_mask that calls nothing: an empty
 * call per active player whose argument is read through a Player pointer
 * (main.dol matches with any int field of Player, not with i or a constant;
 * removing the loop changes it). Xbox PDB STATS.OBJ has empty one-int stubs of
 * that shape (HistHero(int hero), HistSessionCredits(int credits)), but the
 * retail Xbox game_main has no call here, so the callee is not known. */
static inline void EmptyPlayerCall(int value) {}

/* Per-frame game-mode dispatcher. */
void game_main(void)
{
    s32 i;
    s32 v;
    s32 mapLoadTime;
    s32 reset_player;
    s32 cond;
    s32 flag;
    s32 lvl;
    s32 next;
    s32 all;
    s32 c;

    game_frame_count++;
    if (gGameMode & MODE_GROUP_GAME) {
        for (i = 0; i < 4; i++) {
            if (soft_reset[i] > 120) {
                gSoftResetPending = 1;
            }
        }
    }
    if (opt_quit_request && OptionsDone()) {
        opt_quit_request = 0;
        gGameMode = MG_OVER;
        gGameBusy = 0;
        AudioStopSelect();
        AudioSelectReset();
        AudioEndGame();
        game_over_timer = 0;
        game_mode_timer = 240;
        for (i = 0; i < 4; i++) {
            abort_player(i);
        }
        active_player_mask = 0;
        TriggerCameraEnd();
    }
    if (opt_restart_request) {
        if (gGameMode == MG_PLAY && gCurWorldIdx != 13) {
            if (OptionsDone()) {
                for (i = 0; i < 4; i++) {
                    kill_player(i);
                }
            }
        } else {
            opt_restart_request = 0;
        }
    }
    if (gGameMode & MODE_GROUP_ATTRACT) {
        if (AuxLevels & 4) {
            if (!assigned_controller(0)) {
                assign_controller(0);
            }
        }
    }
    if (gSoftResetPending && gGameMode != MG_GAMEMOVIE) {
        while (!LoadGauntWorldDone(0, 1)) {
            serve_busy(-1);
        }
        while (!MBOX_BGLoadModelDone()) {
            serve_busy(-1);
        }
        while (FileSystemBusy()) {
            serve_busy(-1);
        }
        while (AudioSysUpdate(10)) {
            serve_busy(-1);
        }
        while (FileSystemBusy()) {
            serve_busy(-1);
        }
        bulletproof_printf("Audio Stop\n");
        AudioStopSelect();
        AudioSelectReset();
        bulletproof_printf("Reinit stuff\n");
        player_windows_on = 0;
        load_options();
        StatCloseAll();
        init_targets();
        gSoftResetPending = 0;
        options_state = 0;
        end_all_optmenus();
        FireScrollReset();
        TriggerCameraEnd();
        TowerInit();
        for (reset_player = 0; reset_player < 4; reset_player++) {
            abort_player(reset_player);
        }
        bulletproof_printf("Reset Models\n");
        GameDataInit(-1, 0, -1);
        bulletproof_printf("Init attract\n");
        tower_preload_id = -1;
        select_model = -1;
        title_model = -1;
        AudioStopSelect();
        gLevelBeatenWorld = -1;
        gLevelBeatenLevel = -1;
        while (!MBOX_BGLoadModelDone()) {
        }
        init_attract_mode(MA_TITLESCREEN);
    }
    cond = is_level_transition(c = level_exit_code);
    flag = cond ? 1 : 0;
    SetPlayerVars();
    if (shrink_scale > old_shrink_scale && gGameMode == MG_PLAY) {
        AudioUnshrink();
    }
    c = gGameMode;
    switch (c) {
    case MA_CREDITS:
    case MA_TITLEMOVIE:
    case MA_MOVIE:
    case MA_INSTRUCT:
    case MA_SCREEN2D:
    case MA_CONTEST:
    case MA_DEMO:
    case MA_HSTABLE:
    case MA_FLYBY:
    case MA_TITLESCREEN:
        {
            switch (c) {
            default:
            case MA_CREDITS:
            case MA_HSTABLE:
                do_credits();
                goto attract_tail;
            case MA_SCREEN2D:
            case MA_CONTEST:
                if (!prefs_initted) {
                    prefs_initted = 1;
                    check_prefs_loaded();
                }
                do_screen2d();
                goto attract_tail;
            case MA_TITLEMOVIE:
            case MA_MOVIE:
                do_movie();
                goto attract_tail;
            case MA_TITLESCREEN:
                do_titlescreen();
                goto attract_tail;
            case MA_INSTRUCT:
            case MA_DEMO:
            case MA_FLYBY:
                world_update();
                do_items();
                do_enemies();
                enemy_update();
                do_flyby();
            attract_tail:
        if (gGameMode != MA_TITLESCREEN && gGameMode != MG_PLAYER_SELECT && screen2d_shown > 1) {
            v = new_start(-1);
            if (gGameMode & MODE_GROUP_ATTRACT) {
                if (AuxLevels & 4) {
                    if (assigned_controller(0)) {
                        v = 1;
                    }
                }
            }
            if (v) {
                exit_attract_pending = 1;
            }
        }
                if (exit_attract_pending) {
                    if (ExitAttract()) {
                        exit_attract_pending = 0;
                        init_titlescreen();
                    }
                }
                break;
            }
        }
        break;
    case MG_PLAYER_SELECT:
        if (!(gGameOptions.skip & 1)) {
            WritePlayerInfo(-1);
        }
        if (gGameBusy) {
            break;
        }
        do_players();
        if (gGameMode == MA_TITLESCREEN) {
            break;
        }
        if (!do_player_select()) {
            break;
        }
        if (AudioSysUpdate(100000)) {
            break;
        }
        /* Empty loop needed for main.dol; see EmptyPlayerCall. */
        {
            Player* player = gPlayers;
            for (i = 0; i < 4; i++, player++) {
                if (active_player_mask & (1 << i)) {
                    EmptyPlayerCall(player->character);
                }
            }
        }
        init_next_level();
        break;
    case MG_MAPSCREEN:
        WritePlayerInfo(-1);
        if (do_mapscreen(flag) && !AudioSysUpdate(100000)) {
            ResolveWorldData(game_preload_wave);
            if (!init_gamemovie(flag)) {
                init_next_level();
            }
        } else {
            do_players();
        }
        break;
    case MG_GAMEMOVIE:
        c = do_gamemovie();
        if (c == 2) {
            init_shop(0);
        } else if (c) {
            init_next_level();
        }
        break;
    case MG_ROUND_START:
        gGameMode = MG_PLAY;
        WritePlayerInfo(-1);
        AudioMusicVolUpdate();
        if (!gGameBusy && gCurWorldIdx != 12) {
            level_play_ticks += gFrameTicks;
        }
        SetPlayerWindows(0);
        break;
    case MG_PLAY:
        show_path_cancel = 0;
        if (!(gGameBusy | gGameplayPauseTimer | gScriptedCameraState)) {
            if (good_wiz_exit_timer > 0) {
                if (countdown_ticks(&good_wiz_exit_timer, gFrameTicks) <= 0) {
                    good_wiz_exit_now = 1;
                }
            }
        }
        do_wave_timer();
        modify_thermometer(gThermometerPos, gCameras[0].attn);
        if (!level_intro_state) {
            StartCompass();
        }
        if (gCurWorldIdx == 13 && !options_state && !level_intro_state) {
            if (check_active_players()) {
                init_player_select(1);
                break;
            }
        }
        AudioMusicVolUpdate();
        if (!gGameBusy && gCurWorldIdx != 12) {
            level_play_ticks += gFrameTicks;
        }
        if (!active_player_mask) {
            gGameMode = MG_OVER;
            gGameBusy = 0;
            AudioStopSelect();
            AudioSelectReset();
            AudioEndGame();
            game_over_timer = 0;
            game_mode_timer = 240;
            for (i = 0; i < 4; i++) {
                abort_player(i);
            }
            active_player_mask = 0;
            TriggerCameraEnd();
            break;
        }
        world_update();
        do_items();
        do_enemies();
        enemy_update();
        if (do_players() && !AudioStillPlaying(1)) {
            s32 flag2;
            lvl = (gLoadedWorld << 8) | (gLoadedLevel & 0xFF);
            if (!active_player_mask) {
                gGameMode = MG_OVER;
                gGameBusy = 0;
                AudioStopSelect();
                AudioSelectReset();
                AudioEndGame();
                game_over_timer = 0;
                game_mode_timer = 240;
                for (i = 0; i < 4; i++) {
                    abort_player(i);
                }
                active_player_mask = 0;
                TriggerCameraEnd();
                break;
            }
            AudioExitAnim(2, 0);
            if (lvl == sWorldDataConst) {
                tower_preload_id = -1;
                select_model = -1;
                title_model = -1;
                AudioStopSelect();
                gLevelBeatenWorld = -1;
                gLevelBeatenLevel = -1;
                game_preload_wave = next_world();
                ResolveWorldData(game_preload_wave);
                game_preload_model = init_mapscreen(120, 0);
                break;
            }
            next = -1;
            c = level_exit_code;
            cond = is_level_transition(c);
            /* Normalized again; without this line main.dol changes. */
            cond = cond ? 1 : 0;
            flag2 = cond;
            all = 1;
            for (i = 0; i < 4; i++) {
                v = gPlayers[i].state;
                if (v != 0 && v != 11) {
                    all = 0;
                }
            }
            if (all) {
                next = sWorldDataConst;
            } else if (cond) {
                next = gRecordWorldLevel;
            } else if (opt_restart_request) {
                next = sWorldDataConst;
            } else if (c == 0 || c == 12) {
                if (gBossType == E_GARM) {
                    init_gamemovie(E_GARM);
                    sLastWorldLevel = sWorldDataConst;
                    next = -2;
                } else if (gBossType == E_SKORNE2) {
                    init_gamemovie(E_SKORNE2);
                    sLastWorldLevel = sWorldDataConst;
                    next = -2;
                } else if ((s32)gLoadedWorld == 12) {
                    next = lvl + 1;
                } else if ((s32)gLoadedWorld == 5 && gLoadedLevel == 0) {
                    next = lvl + 1;
                } else if ((s32)gLoadedWorld == 6 && gLoadedLevel == 0) {
                    next = lvl + 1;
                } else {
                    next = sWorldDataConst;
                }
            }
            if (!all) {
                towerRecordLevelBeaten(gLoadedWorld, gLoadedLevel);
            }
            if (next != -2) {
                if (next == sWorldDataConst) {
                    init_shop(0);
                } else {
                    if (next >= 0) {
                        game_preload_wave = next;
                        ResolveWorldData(game_preload_wave);
                    } else {
                        game_preload_wave = sLastWorldLevel;
                    }
                    mapLoadTime = 120;
                    game_preload_model = init_mapscreen(mapLoadTime, flag2);
                }
            }
        } else {
            ProcessEffects();
            do_show_path();
        }
        break;
    case MG_SHOP:
        c = do_shop();
        if (c) {
            if (c == 2 && !shop_skip_players) {
                init_player_select(2);
            } else {
                init_next_level();
            }
        } else {
            do_players();
        }
        break;
    case MG_OVER:
        world_update();
        do_items();
        do_enemies();
        do_players();
        do_over();
        break;
    case MG_STATS:
        if (do_stats_display()) {
            init_gamemovie(E_GARM);
        } else {
            do_players();
        }
        break;
    case MA_VIEWMENU:
        if (MainMenu() == 2) {
            gGameMode = old_game_mode;
        }
        break;
    default:
        break;
    }
}

/* Count players by state for SetNumPlayers; set playing_player_mask,
 * time_stop_active (player flag 0x8) and shrink_scale (x0.667 per player
 * with flag 0x200 when no boss is active); clear each player's hud_flags2. */
void SetPlayerVars(void)
{
    s32 bossType = gBossType;
    s32 count1 = 0;
    s32 count2 = 0;
    s32 count3 = 0;
    Player* e;
    s32 i;
    s32 type;
    s32 playerFlags;

    old_shrink_scale = shrink_scale;
    time_stop_active = 0;
    shrink_scale = 1.0f;
    playing_player_mask = 0;
    for (i = 0; i < 4; i++) {
        type = (e = &gPlayers[i])->state;
        if (type != 0) {
            count1++;
            if (type != 2 && type != 3) {
                count2++;
            }
        }
        if (type == 1 || type == 5) {
            playing_player_mask |= (1 << i);
            count3++;
        }
        if (type == 1) {
            playerFlags = e->flags;
            if (playerFlags & 0x8) {
                time_stop_active = 1;
            }
            if (bossType < 0 && (playerFlags & 0x200)) {
                shrink_scale *= 0.667;
            }
        }
        e->hud_flags2 = 0;
    }
    SetNumPlayers(count1, count2, count3);
}

/* Load a wave, store its heap use in world_mem_used, then reset the path
 * hint, world, players, enemies, items, controls, boss and cameras. */
s32 reset_game_data(s32 wave, s32 unused, s32 loadResult)
{
    s32 free;

    world_mem_used = BytesFree();
    gCurWorldIdx = -1;
    if (wave == sWorldDataConst) {
        LoadValidWave(sWorldDataConst, 0);
    } else if (wave >= 0) {
        loadResult = GauntLoadWorld(wave, loadResult);
    }
    free = BytesFree();
    world_mem_used = world_mem_used - free;
    show_path_cancel = 0;
    show_path = 0;
    lbl_803447F0 = 0;
    show_path_timer = 0;
    ResetWorlds(0);
    reset_players();
    ResetEnemies();
    ResetItems();
    ResetPlayerControls();
    BossInit();
    GameCameraInit();
    BossCameraInit();
    return loadResult;
}

/* Lock the models (MBOX_LockModels), then the atree lists. */
void LockModels(s32 slot)
{
    MBOX_LockModels(slot);
    AtreeListLock(slot);
}

/* Tear down the current front-end/world state, load a wave
 * (reset_game_data) and look up the HUD textures. */
s32 GameDataInit(s32 wave, s32 mode, s32 loadResult)
{
    s32 result;
    f32 zero;

    EndFireScroll();
    DeleteOptionBlits();
    Compass = 0;
    SumnerEnd();
    AudioStopSelect();
    good_wiz_enabled = 0;
    Randomize(WORLD_RANDOM_SEED);
    good_wiz_state = 0;
    ResetPlayerMissiles();
    ClearAllPlyrData();
    InitializeClockIRQ();
    vibrators_off();

    if ((AuxLevels & 0x10) != 0) {
        LoadWorldData();
    }

    if (tower_preload_id >= 0) {
        WorldRestoreInitState();
        MBOX_ResetUnlockedModels(2);
        AtreeInitLists(2);
        ResetTexmods();
        result = reset_game_data(wave, mode, loadResult);
    } else if (loadResult < 0) {
        bulletproof_printf("Starting wave %d... MEM=%d\n", wave, BytesFree());
        if (wave >= 0 && wave != sWorldDataConst) {
            result = -1;
            tower_preload_id = result;
            select_model = result;
            title_model = result;
            AudioStopSelect();
            gLevelBeatenWorld = result;
            gLevelBeatenLevel = result;
        }

        InitErrors(2, -1);
        if (wave == sWorldDataConst && (gGameMode & MODE_GROUP_ATTRACT) == 0) {
            MBOX_ResetUnlockedModels(2);
            AtreeInitLists(2);
        } else {
            MBOX_ResetUnlockedModels(1);
            AtreeInitLists(1);
        }

        zero = 0.0f;
        MBCompVertScaleAddUV(0, 0, zero, zero, zero, zero, zero);
        ResetTexmods();
        bulletproof_printf("  Worlds... MEM=%d\n", BytesFree());
        InitWorlds();
        bulletproof_printf("  Enemies... MEM=%d\n", BytesFree());
        InitEnemies();
        bulletproof_printf("  Items... MEM=%d\n", BytesFree());
        InitItems();
        bulletproof_printf("  Critters... MEM=%d\n", BytesFree());
        CritterInit();
        bulletproof_printf("  Game... MEM=%d\n", BytesFree());
        result = reset_game_data(wave, mode, -1);
        bulletproof_printf("  Done. MEM=%d\n", BytesFree());
    } else {
        MBOX_ResetUnlockedModels(2);
        AtreeInitLists(2);
        zero = 0.0f;
        MBCompVertScaleAddUV(0, 0, zero, zero, zero, zero, zero);
        ResetTexmods();
        result = reset_game_data(wave, mode, loadResult);
    }

    transition_blit = 0;
    white_texture = (void *)MBOX_FindTexture("AAAWHITE", 0);
    glow_tex = (s32)MBOX_FindTexture("FONT32_GLOW", 0);
    button_x_tex = MBOX_FindTexture("BUTTON_X", 0);
    button_tri_tex = MBOX_FindTexture("BUTTON_TRI", 0);
    button_sq_tex = MBOX_FindTexture("BUTTON_SQ", 0);
    button_o_tex = MBOX_FindTexture("BUTTON_O", 0);
    button_l_tex = MBOX_FindTexture("BUTTON_L", 0);
    button_r_tex = MBOX_FindTexture("BUTTON_R", 0);
    button_u_tex = MBOX_FindTexture("BUTTON_U", 0);
    button_d_tex = MBOX_FindTexture("BUTTON_D", 0);
    InitGameTimers();
    InitLighting(0);
    return result;
}

/* Pick the AtreeAlloc sizes from the current game mode. */
void AllocMBMem(void)
{
    switch (gGameMode) {
    case MA_MOVIE:
    case MG_MAPSCREEN:
    case MA_SCREEN2D:
        AtreeAlloc(64, 64);
        break;
    case MG_SHOP:
    case MA_TITLESCREEN:
        AtreeAlloc(3584, 3072);
        break;
    default:
        AtreeAlloc(-1, -1);
        break;
    }
}

/* If the player-select data is not loaded, load it (blocking; FatalError
 * after 900 pbLoad ticks). If the tower is not preloaded, load the shop data
 * and start the background load of the tower wave (0xD00). */
void LoadTowerAndSelect(void)
{
    u32 timeout = pbLoad + 900;

    if (select_model < 0) {
        GameDataInit(-1, 0, -1);
        SelectLoadStart();
        while (SelectLoadDone() == 0) {
            if (pbLoad > timeout) {
                FatalError("LoadTowerAndSelect Timeout", WORLD_LOAD_TIMEOUT_ERROR);
            }
        }
    }
    if (tower_preload_id < 0) {
        GameDataInit(sWorldDataConst, 1, -1);
        FontInitSpecial("shopatt9", 8);
        ShopLoadData();
        LoadItems();
        tower_preload_id = LoadGauntWorldStart(sWorldDataConst);
        if (gDemoMode == 0) {
            opt_force_player = 0;
        }
    } else {
        GameDataInit(-1, 1, -1);
    }
}

/* Step the background world load (LoadGauntWorldDone(1, 0); the 1 is not
 * read); returns 1 when it has finished. */
s32 ShowLoading(void)
{
    return LoadGauntWorldDone(1, 0);
}

/* Forget the preloaded tower/select/title models and the beaten level, and
 * stop the select audio. */
void EndTower(void)
{
    tower_preload_id = -1;
    select_model = -1;
    title_model = -1;
    AudioStopSelect();
    gLevelBeatenWorld = -1;
    gLevelBeatenLevel = -1;
}

/* Create (once) and show the TRANSITION_SCREEN blit: 512x384 at depth 100
 * when fullScreen is set, else 512x320 at depth 64100. */
void TransitionBlitShow(s32 fullScreen)
{
    f32 coord;
    s32 sz;

    if (fullScreen != 0) {
        coord = 100.0f;
        sz = 384;
    } else {
        sz = 320;
        coord = 64100.0f;
    }
    if (transition_blit == 0) {
        void* tex = (void *)MBOX_FindTexture("TRANSITION_SCREEN", 0);
        transition_blit = MBCreateBlit(0, (s32)tex, 0, 0, 512, sz);
    }
    MBBlitSetSize(transition_blit, 0, sz);
    MBBlitSetZ(transition_blit, coord);
    MBBlitSetAlpha(transition_blit, 0);
    MBBlitSetHide(transition_blit, 0);
}

/* Hide transition_blit if it exists. */
void TransitionBlitHide(void)
{
    if (transition_blit != 0) {
        MBBlitSetHide(transition_blit, 1);
    }
}

/* Mark all 25 enemies inactive and drop their nodes. */
void init_moving_objects(s32 unused) /* not read; attract.c's only call passes 1 */
{
    Enemy* e = gEnemies;
    s32 i;

    for (i = 0; i < 25; i++, e++) {
        e->state = INACTIVE;
        e->objgrp.node = 0;
    }
}


void init_next_level(void)
{
    s32 t;
    s32 state = level_exit_code;
    s32 inTower;
    s32 isSelect;
    s32 i;
    Player* p;

    t = is_level_transition(state);
    if (t != 0) {
        inTower = 1;
    } else {
        inTower = 0;
    }
    if (state == 2) {
        isSelect = 1;
    } else {
        isSelect = 0;
    }

    opt_restart_request = 0;
    AudioReset(0);
    ClearErrors();
    gGameMode = MG_ROUND_START;
    gGameBusy = 0;
    good_wiz_exit_timer = 0;
    good_wiz_exit_now = 0;
    players_must_stop = 0;
    show_path_count = 0;
    show_path_old = 0;
    old_shrink_scale = 1.0f;
    shrink_scale = 1.0f;
    lbl_803447C8 = 0;
    lbl_803447C4 = 0;

    if (tower_preload_id < 0) {
        next_world();
        if (game_preload_wave != sLastWorldLevel) {
            game_preload_model = -1;
        }
        level_exit_code = 0;
        GameDataInit(sLastWorldLevel, 1, game_preload_model);
        AllocMBMem();
    } else {
        GameDataInit(sWorldDataConst, 1, tower_preload_id);
        AllocMBMem();
    }

    InitLighting(1);
    gNextLevelWorld = gCurWorldIdx;
    gNextLevelLevel = gCurLevelIdx;
    game_preload_model = -1;
    SetScrollLevelMsgList(0, gCurLevel->name);
    {
        Enemy* e = gEnemies;
        for (i = 0; i < 25; i++, e++) {
            e->state = 0;
            e->objgrp.node = 0;
        }
    }
    sumnerUpdatePresence();
    GauntWorldInit();
    SetupDynGrid();
    CreateDynobjGrid();

    if (gCurWorldIdx == 13) {
        s32 one = 1;
        for (i = 0, p = gPlayers; i < 4; i++, p++) {
            Player* player = p;
            s32 st = player->state;
            if (st == 1) {
                player_store_in_save(p);
            } else if (st == 11) {
                PlayerRestoreState(i);
                player->state = one;
            }
        }
        EnterTower();
    }

    if (gCurWorldIdx != 12 && inTower == 0) {
        level_play_ticks = 0;
    }

    InitCamera(0);
    {
        for (i = 0, p = gPlayers; i < 4; i++, p++) {
            p->exit_dest = sLastWorldLevel;
            p->node = 0;
            p->atree.root = 0;
            if ((active_player_mask & (1 << i)) && p->state != INTOWER) {
                Player* player = p;
                player->state = ACTIVE;
                load_player(i);
                add_target(player->mat);
                LoadPlyrData(i, player->character, 1);
                if (isSelect != 0) {
                    f32* v;
                    CopyMat3(gIdentityMatrix, player->mat);
                    v = restore_pos[i];
                    player->pos[0] = v[0];
                    player->pos[1] = v[1];
                    player->pos[2] = v[2];
                    UpdatePlayerWorldMat(player, 0);
                }
            }
            setup_player_display(i);
        }
    }

    if (inTower == 0) {
        for (i = 0; i < 4; i++) {
            Player* player = &gPlayers[i];
            if (player->state != INACTIVE) {
                if (gCurWorldIdx == 13) {
                    PlayerSaveState(i, 0);
                } else if (gCurWorldIdx != 12) {
                    PlayerSaveState(i, 1);
                }
                {
                    s32* experience;
                    /* Taking the address first is needed:
                     * `if (player->exp == 0) player->exp = 1;` changes main.dol. */
                    if (*(experience = &player->exp) == 0) {
                        *experience = 1;
                        player->save.saved = 0;
                    }
                }
            }
        }
        camera_mode_level(0);
        exit_progress = 0;
        GetRightPath();
    } else {
        LoadAllRecords();
        gRecordWorldLevel = -1;
    }

    BGMusicStart();
    SetPlayerWindows(0);
    StdCamInit(inTower);
    do_items();
    do_enemies();
    init_wave_timer();
    init_thermometer();
    AudioMusicVolUpdate();
    {
        s32 mt = gCurWorldIdx;
        if (mt != 12) {
            welcome_timer = 300;
        }
        if (mt == 13) {
            for (i = 0, p = gPlayers; i < 4; i++, p++) {
                if (p->state == ACTIVE) {
                    p->save_backup = p->save;
                }
            }
        }
    }
}

/* Second-stage init after game_init_once (main calls it): controls, atree
 * lists, game globals, attract state, then load the audio. */
void game_init_data(void)
{
    // lint-allow-next-line FM003: frame space: without it the frame shrinks from 24 to 16 bytes and main.dol changes.
    u8 unrecovered_stack[8];

    InitPlayerControls();
    ControlsUpdate();
    AnimInit();
    AtreeInitLists(0);
    InitGameTimers();
    StatInitFlags();
    InitGameTimers();
    game_frame_count = 0;
    lbl_803447C0 = 0;
    gLanguageId = 0;
    lbl_80344830 = 99999;
    sfx_alt_sounds = 0;
    hidden_chars_allowed = 1;
    ControlsUpdate();
    InitLighting(0);
    gSoftResetPending = 0;
    gGameMode = MA_MOVIE;
    lbl_80344758 = 0;
    gRecordWorldLevel = -1;
    reset_sel_menu();
    player_windows_on = 0;
    reset_attract_mode();
    ControlsUpdate();
    bulletproof_printf("Initializing Audio...\n");
    AudioInit();
    bulletproof_printf("Loading Audio...\n");
    while (AudioSysUpdate(1) != 0) {
        serve_busy(-1);
    }
    bulletproof_printf("Loading Game.\n");
    ControlsUpdate();
    ResetCount = 0;
}

/* Reload player data and models, powerups, weapons and the world data. */
void ResetModels(void)
{
    init_players();
    LoadPdataFile();
    setup_player_models();
    UnloadWeaponsPowerups();
    LoadPowerups(0);
    LoadWeapons();
    LoadWorldData();
}


s32 do_stats_display(void)
{
    Player* p;
    int i;
    int stalled = 0;
    int done = 1;

    DrawTextKeepScale(-256, 0, 7, TEXT_RGB_WHITE, 0.75f, stats_title);
    for (i = 0, p = gPlayers; i < 4; i++, p++) {
        if (p->state != 1 && p->state != 5 && p->state != 4) {
            continue;
        }
        disp_pname(p);

        switch (p->shop_x) {
        case 0:
            tbuf_enemies[i] = tbuf_generators[i] = tbuf_treasures[i] =
                (tbuf_playtime[i] == 0);
            tbuf_timer[i] = 480;
            p->shop_x++;
            tbuf_step[i] = CHAR_STAT(p).enemies_killed / 60;
            if (tbuf_step[i] < 1) {
                tbuf_step[i] = 1;
            }
        case 1:
            done = 0;
            if (tally_enemies(p)) {
                p->shop_x++;
                tbuf_step[i] = CHAR_STAT(p).generators_destroyed / 60;
                if (tbuf_step[i] < 1) {
                    tbuf_step[i] = 1;
                }
            } else {
                stalled = 1;
            }
            disp_enemies(p);
            break;
        case 2:
            done = 0;
            disp_enemies(p);
            if (tally_generators(p)) {
                p->shop_x++;
                tbuf_step[i] = CHAR_STAT(p).gold_found / 60;
                if (tbuf_step[i] < 1) {
                    tbuf_step[i] = 1;
                }
            } else {
                stalled = 1;
            }
            disp_generators(p);
            break;
        case 3:
            done = 0;
            disp_enemies(p);
            disp_generators(p);
            if (tally_treasures(p)) {
                p->shop_x++;
                tbuf_step[i] = (int)(CHAR_STAT(p).total_playtime / 60.0f);
                if (tbuf_step[i] < 60) {
                    tbuf_step[i] = 60;
                }
                if (tbuf_step[i] < 1) {
                    tbuf_step[i] = 1;
                }
            } else {
                stalled = 1;
            }
            disp_treasures(p);
            break;
        case 4:
            p->shop_x++;
        case 5:
            done = 0;
            disp_enemies(p);
            disp_generators(p);
            disp_treasures(p);
            if (tally_playtime(p)) {
                p->shop_x++;
            } else {
                stalled = 1;
            }
            disp_playtime(p);
            break;
        case 6:
            done = 0;
            disp_enemies(p);
            disp_generators(p);
            disp_treasures(p);
            disp_playtime(p);
            if ((tbuf_timer[i] -= gFrameTicks) <= 0) {
                p->shop_x++;
            }
            break;
        default:
            disp_enemies(p);
            disp_generators(p);
            disp_treasures(p);
            disp_playtime(p);
            break;
        }
    }
    WritePlayerInfo(-1);
    AudioCountDown(stalled);
    if (done) {
        for (i = 0; i < 4; i++) {
            MBRemoveBlit(stats_bg_blit[i]);
        }
        AudioStopMusicA();
    }
    return done;
}

/* Game over: reveal message 169 one character per 8 ticks after 60 ticks
 * (AudioGameOver at 60), and when game_mode_timer runs out return to
 * attract (MA_MOVIE). */
void do_over(void)
{
    s32 idx;
    s32 flag = gGameBusy;
    s32 oldTimer = game_over_timer;
    s32 newTimer;
    MBTextMsg* txt;
    char* textData;

    game_over_timer = oldTimer + gFrameTicks;
    newTimer = game_over_timer;
    idx = (newTimer - 60) >> 3;
    if (oldTimer < 60 && newTimer >= 60) {
        AudioGameOver();
    }
    if (idx < 0) {
        idx = 0;
    } else if (idx > 9) {
        idx = 9;
    }
    SetDrawStringScale(2.0f);
    txt = (MBTextMsg*)DrawStringText(-256, 120, 6, TEXT_RGB_WHITE, 169, 0);
    RestoreDrawStringScale();
    textData = txt->text;
    textData[idx] = 0;
    if (flag != 0) {
        return;
    }
    {
        s32 remaining = countdown_ticks(&game_mode_timer, gFrameTicks);
        if (remaining > 0) {
            return;
        }
    }
    tower_preload_id = -1;
    select_model = -1;
    title_model = -1;
    AudioStopSelect();
    gLevelBeatenWorld = -1;
    gLevelBeatenLevel = -1;
    attract_after_game = 1;
    init_attract_mode(MA_MOVIE);
}

/* Hide the COMPASS object while options are open or option data[6] is 0;
 * otherwise place it at CompassPos/CompassZ with CompassScale and
 * CompassAlpha. */
void UpdateCompass(void)
{
    s32 i;

    if (Compass != 0) {
        if (options_state != 0 ||
            optionsAudioAndPrefs30.compass == 0) {
            MBTreeSetFlags(Compass, 1, 0);
        } else {
            MBTreeClearFlags(Compass, 1, 0);
            MBWindowTo3D(CompassPos, &gMBCurWindow->worldcammat,
                         ((mbnode*)Compass)->mat[3], CompassZ);
            for (i = 0; i < 3; i++) {
                ((mbnode*)Compass)->scale[i] = CompassScale;
            }
            MBTreeSetAlpha(Compass, CompassAlpha, 0);
        }
    }
}

/* A function on Xbox (GAMEMAIN.OBJ). Here its only call, in game_main, is
 * inlined; gamemain.o still has the out-of-line copy, but the linker drops
 * it (no StartCompass in symbols.txt). */
void StartCompass(void)
{
    if (Compass == 0) {
        Compass = MBOX_NewObject("COMPASS", 0, gMBOverlayDistObjNode, 8);
    }
}

/* This file's .sbss (0x80344760..0x80344838), in reverse address order:
 * MWCC allocates it in reverse order of definition. */
s32 lbl_80344830;
s32 sfx_alt_sounds;
s32 hidden_chars_allowed;
u32 active_player_mask;
s32 sLastWorldLevel;
s32 level_exit_code;
f32 wave_time_left;
f32 wave_time_total;
s32 wave_timer_muted;
s32 good_wiz_exit_timer;
s32 good_wiz_exit_now;
s32 players_must_stop;
s32 game_frame_count;
s32 lbl_803447FC;
s32 lbl_803447F8;
s32 show_path_timer;
s32 lbl_803447F0;
s32 show_path;
s32 show_path_count;
s32 show_path_cancel;
s32 playing_player_mask;
s32 time_stop_active;
f32 shrink_scale;
f32 old_shrink_scale;
s32 exit_progress;
s32 level_play_ticks;
s32 lbl_803447C8;
s32 lbl_803447C4;
s32 lbl_803447C0;
s32 gScriptedCameraState;
s32 level_intro_state;
s32 wave_end_state;
void* transition_blit;
void* ThermBlit[2];
s32 world_mem_used;
void* white_texture;
void* Compass;
u8 prefs_initted;
s32 exit_attract_pending;
s32 hot_voice1;
s32 hot_voice2;
s32 old_game_mode;
s32 ResetCount;
s32 show_path_old;
s32 gGameMode;
s32 game_mode_timer;
s32 game_over_timer;
s32 gGameplayPauseTimer;
s32 num_joined_players;
s32 num_live_players;
s32 gNumPlayers;
s32 num_playing_players;
