#include "types.h"
#include "code/game/tower.h"
#include "code/game/player.h"
#include "game/leveldata.h"
#include "code/game/sfx.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/bosscam.h"
#include "code/game/btext.h"
#include "code/game/message.h"
#include "code/game/auxscreen.h"
#include "code/game/gamemain.h"
#include "code/mb/vsprintf.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/game/main.h"
#include "code/mb/mb_util.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_tree.h"
#include "code/game/atree.h"
#include "code/game/audio.h"
#include "code/game/sounds.h"
#include "code/game/world.h"
#include "code/game/newcam.h"
#include "code/game/gauntworld.h"
#include "code/game/items.h"
#include "code/game/options.h"
#include "code/game/gamedefs.h"
#include "code/game/menu.h"
#ifdef PLATFORM_PC
#include "../../../port/host/net_game.h"
#endif
/* code/game/tower.c (Xbox TOWER.OBJ), .text 0x800A18E8-0x800A4870: the tower hub and
 * Sumner's speeches. */

/* ---- .data ---- */
s32 MAX_CRYSTALS[9] = { 0, 15, 100, 125, 150, 175, 200, 225, 250 };
char CrystalDesc[9][8] = { "TOWER", "ORANGE", "RED", "PURPLE", "BLUE", "GREEN", "YELLOW", "WHITE", "BLACK" };
s32 MAX_GARG_ITEMS[3] = { 12, 20, 28 };
char GargItemDesc[3][14] = { "FANGS", "FEATHERS", "CLAWS" };
s32 WorldOrder[14] = { 13, 7, 2, 1, 11, 4, 3, 9, 10, 5, 6, 8, 0, 0 };
s32 WorldCrystal[14] = { 0, 3, 2, 6, 5, 0, 0, 1, 0, 7, 8, 4, 0, 0 };
s32 gem_color[4] = { 6, 4, 2, 5 };
#ifdef PLATFORM_PC
static const char *const pc_color_name[4] = { "Teal", "Purple", "Orange", "White" };
#endif
s32 max_garg_items[3] = { 12, 20, 28 };
s32 secret_char[9] = { 10, 11, 9, 8, 16, 12, 15, 14, 13 };

/* ---- .sdata ---- */
s32 TowerStartPos = -1;
s32 sumner_pidx = -1;
s32 sumner_plyr_fxidx = -1;
s32 sumner_plyr_fxidx2 = -1;
s32 sumner_plyr_sidx = -1;

/* ---- .sbss (laid out in reverse definition order) ---- */
s32 sumner_anim_idx;
s32 sumner_wiz_anim;
u8 *sumner_event_showitem;
sptr sumner_event_shownode;
s32 sumner_event_timer;
s32 sumner_event_flag;
s32 sumner_delay;
s32 sumner_cam_active;
s32 sumner_speech_frame;
s32 sumner_speech_idx;
f32 sumner_speech_time;
uptr SumnerGhostNode;
s32 TowerNewPlayer;
f32 CrystalActiveTime;
f32 SumnerHintTime;
s32 SumnerAnimNow;
uptr SumnerNode;
s32 TowerCounter;
f32 tower_haveall_mtime;

/* ---- .bss ---- */
#ifdef PLATFORM_PC
static f32 tower_door_mtime[9];   /* the last realm's gate is number 8: with 8 places its time went over Sumner's model (a crash) */
#else
static f32 tower_door_mtime[8];
#endif
static f32 tower_garg_mtime[3];
static char tbuf[0x20]; /* "RUNE%d" / "SHARD%d" scratch */
static s32 sumner_plyr_newlevel[MAX_PLAYERS];           /* per player: the new level if it crossed a multiple of 10 or reached 99, else 0 */
static atree SumnerGhostAtree;           /* the "WIZARD" atree shown during the level-up speech */
static atree SumnerAtree;        /* Sumner (the "GWIZ" atree) */

#ifdef PLATFORM_PC
/* online: what somebody of the match found or did goes to this hero too, for good: a hero who falls later keeps it */
void pc_hero_gains(s32 pidx, s32 kind, s32 idx) {
    Player *p = &players[pidx];
    PlayerCharSave *c = &p->save.stuff[p->character], *b = &p->save_backup.stuff[p->character];
    s32 show = p->state == 1 || p->state == 4;
    if (p->character == 2 && p->hidden_code == player_sumner_desc) {
        return;
    }
    switch (kind) {
    case NET_GAIN_CRYSTAL:
        if (c->crystals[idx] >= 0 && c->crystals[idx] < MAX_CRYSTALS[idx]) {
            b->crystals[idx] = ++c->crystals[idx];
        }
        break;
    case NET_GAIN_GARG:
        if (c->garg_items[idx] >= 0 && c->garg_items[idx] < max_garg_items[idx]) {
            b->garg_items[idx] = ++c->garg_items[idx];
        }
        break;
    case NET_GAIN_RUNE:
        if (show && !((p->runes | c->runes) & (1 << idx))) {
            add_got_it(pidx, 10, idx);
        }
        p->runes |= 1 << idx;
        c->runes |= 1 << idx;
        b->runes |= 1 << idx;
        break;
    case NET_GAIN_SHARD:
        p->shards |= 1 << idx;
        c->shards |= 1 << idx;
        b->shards |= 1 << idx;
        break;
    case NET_GAIN_LEGEND:
        if (show && !(c->legend_items & (1 << idx))) {
            add_got_it(pidx, 13, idx);
        }
        c->legend_items |= 1 << idx;
        b->legend_items |= 1 << idx;
        break;
    case NET_GAIN_WAVE:
        p->save.waves[p->character][idx >> 8] |= 1 << (idx & 0xFF);
        p->save_backup.waves[p->character][idx >> 8] |= 1 << (idx & 0xFF);
        break;
    }
    if ((kind == NET_GAIN_CRYSTAL || kind == NET_GAIN_GARG) && show) {
        add_got_it(pidx, kind == NET_GAIN_GARG ? 16 : 15, idx);
        p->got_type = kind == NET_GAIN_GARG ? idx + 0x100 : idx;
        p->got_timer = 3.0f;
    }
}
#endif

s32 PlayerHasShard(s32 pidx, s32 wldidx);
s32 PlayerHasRune(s32 pidx, s32 runeidx);
s32 PlayerHasAllCrystals(s32 pidx, s32 idx);
s32 SumnerLevelSpeechStart(void);
void SumnerDoSpeech(void);
void SumnerSpeechEnd(void);
void TowerCheckMessages(s32 start);

/* PS2 TowerAbort: the same global resets, called from game_main's restart path as here. */
void TowerAbort(void) {
    f32 zero = 0.0f;
    TowerStartPos = -1;
    TowerCounter = 0;
    SumnerNode = 0;
    SumnerAnimNow = 0;
    SumnerHintTime = zero;
    CrystalActiveTime = zero;
    TowerNewPlayer = 0;
    SumnerGhostNode = 0;
    sumner_speech_time = zero;
    sumner_speech_idx = 0;
    sumner_speech_frame = 0;
    sumner_cam_active = 0;
    sumner_delay = 0;
    sumner_pidx = -1;
    sumner_plyr_fxidx = -1;
    sumner_plyr_fxidx2 = -1;
    sumner_plyr_sidx = -1;
    sumner_event_flag = 0;
    sumner_event_timer = 0;
    sumner_event_shownode = 0;
    sumner_event_showitem = 0;
}

void TowerSetStartPos(void) {
    f32 avgpos[3];

    if (tower_model >= 0) {
        GetPlayerAvgPos(avgpos, 0, 0, 0);
        TowerStartPos = ClosestStartPos(avgpos);
    }
}


/* PlayerHasLegendItem(-1, wldidx) (PS2 DoWaveEndAudio calls it here); the full copy with the pidx
 * parameter changes the code. */
static inline s32 PlayerHasLegendItemCopy(s32 wldidx) {
    s32 i;
    Player *p;
#ifdef PLATFORM_PC
    if (net_progress() != NULL) {   /* online: the whole party's */
        return (net_progress()->legend_items & (1 << wldidx)) != 0;
    }
#endif
    for (i = 0; i < MAX_PLAYERS; i++) {
        p = players + i;
        if (p->state != 0 && (p->save.stuff[p->character].legend_items & (1 << wldidx))) {
            return 1;
        }
    }
    return 0;
}

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

void DoWaveEndAudio(void) {
    s32 *obj;
    if (CurWorld == 5 || CurWorld == 8) {
        return;
    }
    if (QuestItem != NULL && (obj = *(s32 **)QuestItem, obj[0] == 1) && obj[1] == 0xD) {
        if (!PlayerHasLegendItemCopy(((s32 *)QuestItem)[offsetof(Item, data.powerup.value) / 4])) {
            AudioMissedLegend();
        }
    } else if (RuneItem != NULL) {
        obj = *(s32 **)RuneItem;
        if (obj[0] == 1 && obj[1] == 0xA && PlayerHasRune(-1, ((iteminfo *)obj)->info.value) == 0) {
            AudioMissedRune();
        }
    }
}


static inline s32 AnyPlayerHasAllCrystalsCopy(s32 id) {
    s32 i;
    s32 max = 0;

    Player *p;

#ifdef PLATFORM_PC
    if (net_progress() != NULL) {   /* online: the whole party's */
        s32 n = net_progress()->crystals[id];
        return n < 0 || n >= MAX_CRYSTALS[id];
    }
#endif
    for (i = 0; i < MAX_PLAYERS; i++) {
        p = &players[i];
        if (p->state != 0) {
            if (PlayerHasAllCrystals(i, id) != 0) {
                return 1;
            }
            max = (max > p->save.stuff[p->character].crystals[id]) ? max : p->save.stuff[p->character].crystals[id];
        }
    }
    if (max >= MAX_CRYSTALS[id]) {
        return 1;
    }
    return 0;
}

s32 WorldOpen(s32 wld) {
    s32 result = 0;
    switch (wld) {
    case 13:
        result = 1;
        break;
    case 5:
        if (PlayerHasShard(-1, 0x1FE) != 0) {
            result = 1;
        }
        break;
    case 6:
        if (PlayerHasShard(-1, 0x3FE) != 0 && PlayerHasRune(-1, 0xFFF) != 0) {
            result = 1;
        }
        break;
    case 8:
        if (PlayerHasShard(-1, 0x7FE) != 0) {
            result = 1;
        }
        break;
    default:
        if (AnyPlayerHasAllCrystalsCopy(WorldCrystal[wld])) {
            result = 1;
        }
        break;
    }
    return result;
}


s32 PlayersGiveSecretCoin(void) {
    s32 id = secret_char[CurLevel];
    s32 unlock = 0;
    s32 i;
    Player *p;
    f32 f;

    if (0 > id) {
        return 0;
    }
    f = 60.0f;
    for (i = 0; i < MAX_PLAYERS; i++) {
        p = players + i;
        if (p->state == 1) {
            p->got_count++;
            p->got_type = id + 0x200;
            p->got_timer = f;
            if (p->got_count >= MaxLevelCoins) {
                unlock = 1;
            }
        }
    }
    if (unlock) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            p = players + i;
            if (p->state == 1) {
                p->save.class_unlock |= 1 << (id - 8);
            }
        }
    }
    return unlock;
}
s32 PlayerWaves(Player *pp, s32 wld) {
    if (pp->hidden_code == player_sumner_desc) {
        return -1;
    }
    return pp->save.waves[pp->character][wld];
}

#include "game/leveldata.h"

void PlayersSetWaveFinished(s32 wld, s32 lvl) {
    s32 i;
    LastFinishedWorld = wld;
    LastFinishedLevel = lvl;
    LoadWorldData((wld << 8) | (lvl & 0xFF));
    for (i = 0; i < MAX_PLAYERS; i++) {
        Player *p = &players[i];
#ifdef PLATFORM_PC
        if (p->state == 1 || p->state == 4 || p->state == 5 || p->state == 0xB) {   /* whoever fell gets the level too */
#else
        if (p->state == 1 || p->state == 4 || p->state == 5) {
#endif
            if (level_data->rune > 0) {
                s32 n = level_data->rune;
                Player *c = (Player *)((u8 *)p + p->character * sizeof(PlayerCharSave));
                u16 *flags = &c->save.stuff[0].rune_attempt1;
                if (*flags & (1 << (n - 1))) {
                    c->save.stuff[0].rune_attempt2 |= 1 << (n - 1);
                } else {
                    *flags |= 1 << (n - 1);
                }
            }
            if (level_data->legend > 0) {
                Player *c = (Player *)((u8 *)p + p->character * sizeof(PlayerCharSave));
                s32 n = level_data->legend;
                s32 m = 1 << n;
                if (c->save.stuff[0].legend_attempt1 & m) {
                    c->save.stuff[0].legend_attempt2 |= m;
                } else {
                    ((Player *)((u8 *)p + p->character * sizeof(PlayerCharSave)))->save.stuff[0].legend_attempt1 |= (1 << n);
                }
            }
            p->save.waves[p->character][wld] |= 1 << lvl;
        }
    }
#ifdef PLATFORM_PC
    net_wave_finished(wld, lvl);
#endif
}


void PlayersSetWaveDied(s32 pidx, s32 wld, s32 lvl) {
    Player *p = &players[pidx];

    if (lvl == WorldNumLevels(wld) - 1) {
        if (p->save_backup.stuff[p->character].boss_attempt1 & (1 << wld)) {
            p->save_backup.stuff[p->character].boss_attempt2 |= 1 << wld;
        } else {
            p->save_backup.stuff[p->character].boss_attempt1 |= 1 << wld;
        }
    }
}



s32 AnyPlayerHasAllGargItems(s32 idx) {
    s32 i;
    Player *p;
    s32 max = 0;
    s32 v;
    s32 status;
    if (idx > 2) {
        idx = 2;
    }
#ifdef PLATFORM_PC
    if (net_progress() != NULL) {   /* online: the whole party's */
        v = net_progress()->garg_items[idx];
        return v < 0 || v >= max_garg_items[idx];
    }
#endif
    for (i = 0; i < MAX_PLAYERS; i++) {
        p = &players[i];
        if (p->state != 0) {
            if (p->state == 0) {
                status = 0;
            } else if (p->hidden_code == player_sumner_desc) {
                status = 2;
            } else {
                v = p->save.stuff[p->character].garg_items[idx];
                if (v < 0) {
                    status = 2;
                } else if (v == max_garg_items[idx]) {
                    status = 1;
                } else {
                    status = 0;
                }
            }
            if (status != 0) {
                return 1;
            }
            v = p->save.stuff[p->character].garg_items[idx];
            if (max > v) {
                v = max;
            }
            max = v;
        }
    }
    if (max >= max_garg_items[idx]) {
        return 1;
    }
    return 0;
}

s32 PlayerNumGargItems(s32 pidx, s32 idx) {
    Player *p = &players[pidx];
    return p->save.stuff[p->character].garg_items[idx];
}


void PlayerGiveGargItem(s32 pidx, s32 idx) {
    s32 i;
    s32 end;
    Player *p;
#ifdef PLATFORM_PC
    if (net_gain(NET_GAIN_GARG, idx)) {   /* online: for every hero of the match */
        return;
    }
#endif
    if (pidx < 0) {
        pidx = 0;
        end = MAX_PLAYERS - 1;
    } else {
        end = pidx;
    }
    for (i = pidx; i <= end; i++) {
        p = &players[i];
        if (p->state == 1 || p->state == 4) {
            if ((s32)p->save.stuff[p->character].garg_items[idx] >= 0 && p->save.stuff[p->character].garg_items[idx] < max_garg_items[idx]) {
                p->save.stuff[p->character].garg_items[idx]++;
                if (CurWorld == 0xD) {
                    p->save_backup.stuff[p->character].garg_items[idx]++;
                }
            }
            p->got_type = idx + 0x100;
            p->got_timer = 3.0f;
#ifdef PLATFORM_PC
            add_got_it(i, 16, idx);   /* above every hero, not only the finder */
#endif
        }
    }
}


s32 AnyPlayerHasAllCrystals(s32 idx) {
    s32 i;
    Player *p;
    s32 max = 0;
    s32 v;
    s32 status;
#ifdef PLATFORM_PC
    if (net_progress() != NULL) {   /* online: the whole party's */
        v = net_progress()->crystals[idx];
        return v < 0 || v >= MAX_CRYSTALS[idx];
    }
#endif
    for (i = 0; i < MAX_PLAYERS; i++) {
        p = &players[i];
        if (p->state != 0) {
            if (p->state == 0) {
                status = 0;
            } else if (p->hidden_code == player_sumner_desc) {
                status = 2;
            } else {
                v = p->save.stuff[p->character].crystals[idx];
                if (v < 0) {
                    status = 2;
                } else if (v == MAX_CRYSTALS[idx]) {
                    status = 1;
                } else {
                    status = 0;
                }
            }
            if (status != 0) {
                return 1;
            }
            v = p->save.stuff[p->character].crystals[idx];
            if (max > v) {
                v = max;
            }
            max = v;
        }
    }
    if (max >= MAX_CRYSTALS[idx]) {
        return 1;
    }
    return 0;
}


s32 PlayerHasAllCrystals(s32 pidx, s32 idx) {
    Player *p = &players[pidx];
    s32 v;
    if (p->state == 0) {
        return 0;
    }
    if (p->hidden_code == player_sumner_desc) {
        return 2;
    }
    v = p->save.stuff[p->character].crystals[idx];
    if (v < 0) {
        return 2;
    }
    if (v == MAX_CRYSTALS[idx]) {
        return 1;
    }
    return 0;
}

s32 PlayerNumCrystals(s32 pidx, s32 idx) {
    Player *p = &players[pidx];
    s32 v = p->save.stuff[p->character].crystals[idx];
    s32 r = v;
    if (v < 0) {
        r = MAX_CRYSTALS[idx];
    }
    return r;
}


void PlayerGiveCrystal(s32 pidx, s32 idx) {
    s32 i;
    s32 end;
    Player *p;
#ifdef PLATFORM_PC
    if (net_gain(NET_GAIN_CRYSTAL, idx)) {   /* online: for every hero of the match */
        return;
    }
#endif
    if (pidx < 0) {
        pidx = 0;
        end = MAX_PLAYERS - 1;
    } else {
        end = pidx;
    }
    for (i = pidx; i <= end; i++) {
        p = &players[i];
        if (p->state == 1 || p->state == 4) {
            if ((s32)p->save.stuff[p->character].crystals[idx] >= 0 && p->save.stuff[p->character].crystals[idx] < MAX_CRYSTALS[idx]) {
                p->save.stuff[p->character].crystals[idx]++;
                if (CurWorld == 0xD) {
                    p->save_backup.stuff[p->character].crystals[idx]++;
                }
            }
            p->got_type = idx;
            p->got_timer = 3.0f;
#ifdef PLATFORM_PC
            add_got_it(i, 15, idx);   /* above every hero, not only the finder */
#endif
        }
    }
}

void PlayerUseLegendItem(s32 pidx, s32 wldidx) {
    s32 i;
    s32 end;
    Player *p;
    if (pidx < 0) {
        pidx = 0;
        end = MAX_PLAYERS - 1;
    } else {
        end = pidx;
    }
    for (i = pidx; i <= end; i++) {
        p = &players[i];
        p->save.stuff[p->character].legend_items &= ~(1 << wldidx);
    }
}

void PlayerGiveLegendItem(s32 pidx, s32 wldidx) {
    s32 i;
    s32 end;
    Player *p;
#ifdef PLATFORM_PC
    if (net_gain(NET_GAIN_LEGEND, wldidx)) {   /* online: for every hero of the match */
        return;
    }
#endif
    if (pidx < 0) {
        pidx = 0;
        end = MAX_PLAYERS - 1;
    } else {
        end = pidx;
    }
    for (i = pidx; i <= end; i++) {
        p = &players[i];
        if (p->state == 1 || p->state == 4) {
            p->save.stuff[p->character].legend_items |= 1 << wldidx;
        }
    }
}

s32 PlayerHasLegendItem(s32 pidx, s32 wldidx) {
    s32 i;
    s32 end;
    Player *p;
#ifdef PLATFORM_PC
    if (pidx < 0 && net_progress() != NULL) {
        return (net_progress()->legend_items & (1 << wldidx)) != 0;
    }
#endif
    if (pidx < 0) {
        pidx = 0;
        end = MAX_PLAYERS - 1;
    } else {
        end = pidx;
    }
    for (i = pidx; i <= end; i++) {
        p = &players[i];
        if (p->state != 0 && (p->save.stuff[p->character].legend_items & (1 << wldidx))) {
            return 1;
        }
    }
    return 0;
}

/* Shards (first halfword, bit per world, boss kills) and runes (second, bit
 * per rune stone, pickups); PS2 order Has/GiveRune, Has/GiveShard, GC emits
 * them reversed. As on PS2: GiveShard needs state 1, GiveRune state 1 or 4;
 * HasShard takes a mask above index 14, HasRune above 13; PS2 BossDeath calls
 * PlayerGiveShard, GrabPowerup PlayerHasRune/PlayerGiveRune. */
void PlayerGiveShard(s32 pidx, s32 wldidx) {
    s32 i;
    s32 end;
    Player *p;
#ifdef PLATFORM_PC
    if (net_gain(NET_GAIN_SHARD, wldidx)) {   /* online: for every hero of the match */
        return;
    }
#endif
    if (pidx < 0) {
        pidx = 0;
        end = MAX_PLAYERS - 1;
    } else {
        end = pidx;
    }
    for (i = pidx; i <= end; i++) {
        p = &players[i];
        if (p->state == 1) {
            p->shards |= 1 << wldidx;
        }
    }
}

s32 PlayerHasShard(s32 pidx, s32 wldidx) {
    s32 i;
    s32 end;
    Player *p;
    s32 mask = 0;
    u16 bit;
#ifdef PLATFORM_PC
    s32 net_all = pidx < 0;
#endif
    if (pidx < 0) {
        pidx = 0;
        end = MAX_PLAYERS - 1;
    } else {
        end = pidx;
    }
    for (i = pidx; i <= end; i++) {
        p = &players[i];
        if (p->state != 0) {
            mask |= p->save.stuff[p->character].shards | p->shards;
        }
    }
#ifdef PLATFORM_PC
    if (net_all && net_progress() != NULL) {
        mask = net_progress()->shards;
    }
#endif
    if (wldidx < 0) {
        return (u16)mask;
    }
    if (wldidx > 14) {
        bit = wldidx;
    } else {
        bit = 1 << wldidx;
    }
    if (bit == (bit & (u16)mask)) {
        return 1;
    }
    return 0;
}

void PlayerGiveRune(s32 pidx, s32 runeidx) {
    s32 i;
    s32 end;
    Player *p;
#ifdef PLATFORM_PC
    if (net_gain(NET_GAIN_RUNE, runeidx)) {   /* online: for every hero of the match */
        return;
    }
#endif
    if (pidx < 0) {
        pidx = 0;
        end = MAX_PLAYERS - 1;
    } else {
        end = pidx;
    }
    for (i = pidx; i <= end; i++) {
        p = &players[i];
        if (p->state == 1 || p->state == 4) {
#ifdef PLATFORM_PC
            if (!((p->runes | p->save.stuff[p->character].runes) & (1 << runeidx))) {
                add_got_it(i, 10, runeidx);   /* above every hero who did not have it */
            }
#endif
            p->runes |= 1 << runeidx;
        }
    }
}

s32 PlayerHasRune(s32 pidx, s32 runeidx) {
    s32 i;
    s32 end;
    Player *p;
    s32 mask = 0;
    u16 bit;
#ifdef PLATFORM_PC
    s32 net_all = pidx < 0;
#endif
    if (pidx < 0) {
        pidx = 0;
        end = MAX_PLAYERS - 1;
    } else {
        end = pidx;
    }
    for (i = pidx; i <= end; i++) {
        p = &players[i];
        if (p->state != 0) {
            mask |= p->save.stuff[p->character].runes | p->runes;
        }
    }
#ifdef PLATFORM_PC
    if (net_all && net_progress() != NULL) {
        mask = net_progress()->runes;
    }
#endif
    if (runeidx < 0) {
        return (u16)mask;
    }
    if (runeidx > 13) {
        bit = runeidx;
    } else {
        bit = 1 << runeidx;
    }
    if (bit == (bit & (u16)mask)) {
        return 1;
    }
    return 0;
}

void TowerNeedGargItemsMsg(s32 pmask, s32 garg) {
    f32 *p = &tower_garg_mtime[garg];
    if (*p < Time) {
        ScrollMessageBox(pmask, FindScrollMessage(0, "NeedGargItems"), garg, -1);
        *p = 10.0 + Time;
    }
}

void TowerNeedCrystalsMsg(s32 pmask, s32 idx) {
    f32 *p = &tower_door_mtime[idx];
    if (*p < Time) {
        if (DemoMode != 0) {
            ScrollMessageBox(pmask, FindScrollMessage(0, "DemoClosed"), 0, -1);
        } else {
            ScrollMessageBox(pmask, FindScrollMessage(0, "NeedCrystals"), idx, -1);
        }
        *p = 10.0 + Time;
    }
}


static inline void SumnerGhostStart(void) {
    uptr h;

    if (SumnerGhostNode == 0 && (h = (uptr)AtreeMatch(item_anim, "WIZARD", 0)) != 0) {
        SumnerGhostAtree.root = (anode *)AtreeInit((atreeheader *)h, &SumnerGhostAtree, 0, 0xC00880);
        SumnerGhostNode = (uptr)MBNewNode((mbnode *)(sptr)MBObjectParentNode, unitmat, 1);
        MBNodeSetParent((mbnode *)SumnerGhostAtree.root->node, (mbnode *)SumnerGhostNode);
    }
}

#ifdef PLATFORM_PC
static NetProgress pc_tower_shown;   /* online: what the tower shows of the party's progress (pc_tower_follow) */
#endif

void TowerCheckMessages(s32 start) {
    s32 i;
    s32 j;

    if (CurWorld != 13) {
        return;
    }
    if (game_mode == 0x4010) {
        SumnerDoSpeech();
        if (SumnerNode != 0) {
            if (AnimateATree(&SumnerAtree, sumner_anim_idx, SumnerAnimNow ? 2 : 0)) {
                if (++sumner_anim_idx > 2) {
                    sumner_anim_idx = 0;
                }
                SumnerAnimNow = 0;
            }
        }
        if (SumnerGhostNode != 0) {
            AnimateATree(&SumnerGhostAtree, sumner_wiz_anim, 0);
        }
    }
    if (cam_wait != 0 || start_of_stage != 0) {
        return;
    }
    {
        s32 state = sumner_event_flag;

        switch (state) {
        case 0:
            break;
        case 10:
            if (trig_cam_hold < 250) {
                AudioTowerFX(2);
                sumner_event_flag++;
                break;
            }
        case 11:
            if (trig_cam_delay <= 4 && trig_cam_hold <= 4) {
                worldobj *obj;

                WindowCamActivate(1);
                sumner_event_showitem = (u8 *)FindExit(0x500);
                MBTreeSetAlpha((mbnode *)(sptr)((Item *)sumner_event_showitem)->objgrp.node, 0xFF, 1);
                obj = (worldobj *)(u8 *)FindWorldObject("L1XPLIGHTRAY01");
                if (obj != NULL) {
                    MBTreeClearFlags((mbnode *)(sptr)obj->nodeptr, 2, 0);
                }
                sumner_event_shownode = (sptr)obj->nodeptr;
                MBTreeSetAlpha((mbnode *)sumner_event_shownode, 0xFF, 1);
                sumner_event_timer = 180;
                sumner_event_flag = 116;
                AudioTowerFX(11);
            }
            break;
        case 14:
            if (trig_cam_hold < 250) {
                AudioTowerFX(2);
                sumner_event_flag++;
                break;
            }
        case 15:
        case 16:
            if (trig_cam_delay <= 4 && trig_cam_hold <= 4) {
                sumner_speech_time = 2.0f;
                sumner_speech_idx = state;
                sumner_speech_frame = 0;
                sumner_event_flag = 0;
                CaptionTextReset();
            }
            break;
        case 21:
            sumner_event_showitem = (u8 *)FindExit(0x600);
            MBTreeSetAlpha((mbnode *)(sptr)((Item *)sumner_event_showitem)->objgrp.node, 0xFF, 1);
            if (trig_cam_delay <= 4 && trig_cam_hold <= 4) {
                RuneCamActivate(0);
                sumner_event_shownode = 0;
                sumner_event_timer = 180;
                sumner_event_flag = 126;
            }
            break;
        case 20:
        case 22:
        case 24:
            if (trig_cam_hold < 250) {
                AudioTowerFX(1);
                sumner_event_flag++;
            }
            break;
        case 30:
        case 32:
            if (trig_cam_hold < 220) {
                AudioTowerFX(1);
                sumner_event_flag++;
            }
            break;
        case 23:
        case 33:
            sumner_event_flag = 0;
            break;
        case 25:
        case 26:
        case 36:
            if (trig_cam_delay <= 4 && trig_cam_hold <= 4) {
                sumner_speech_time = 2.0f;
                sumner_speech_idx = state + 100;
                sumner_speech_frame = 0;
                sumner_event_flag = 0;
                CaptionTextReset();
            }
            break;
        case 31:
            if (trig_cam_delay <= 4 && trig_cam_hold <= 4) {
                RuneCamActivate(2);
                ActivateSpecialTrigger(0xFF, 0);
                sumner_event_showitem = (u8 *)FindExit(0x803);
                MBTreeSetAlpha((mbnode *)(sptr)((Item *)sumner_event_showitem)->objgrp.node, 0xFF, 1);
                sumner_event_shownode = 0;
                sumner_event_timer = 180;
                sumner_event_flag = 136;
            }
            break;
        default:
            if (state < 0) {
                sumner_event_flag = 0;
            } else {
                s32 alpha;

                sumner_event_timer -= vb_elapsed;
                if (sumner_event_timer <= 0) {
                    sumner_event_timer = 0;
                    sumner_event_flag -= 100;
                }
                alpha = sumner_event_timer * 255 / 180;
                MBTreeSetAlpha((mbnode *)sumner_event_shownode, alpha, 1);
                if (sumner_event_showitem != NULL) {
                    MBTreeSetAlpha((mbnode *)(sptr)((Item *)sumner_event_showitem)->objgrp.node, alpha, 1);
                }
            }
            break;
        }
    }
    if (trig_cam_active != 0 || paused != 0 || menu_on != 0) {
        return;
    }
    SumnerLevelSpeechStart();
    if (start != 0) {
        u16 trig;
        u16 prev = 0;
        u16 held = 0;
        u16 prev2 = 0;
        u16 held2 = 0;
        u16 trig2;
        u32 k;

        for (i = 0; i < MAX_PLAYERS; i++) {
            Player *p = &players[i];
            if (p->state != 0 && p->hidden_code != player_sumner_desc) {
                held |= p->shards;
                prev |= p->save_backup.stuff[p->character].shards;
                p->save.stuff[p->character].shards |= p->shards;
                p->save_backup.stuff[p->character].shards |= p->shards;
            }
        }
#ifdef PLATFORM_PC
        if (net_progress() != NULL) {
            held = net_progress()->shards;
            prev = net_progress()->shards_seen;
            net_progress()->shards_seen |= held;
            pc_tower_shown.shards_seen |= held;
        }
#endif
        trig = held & (held ^ prev);
        for (k = 1; k < 9; k++) {
            if (trig & (1 << k)) {
                SumnerGhostStart();
                sumner_speech_idx = k;
                sumner_speech_time = 3.0f;
                sumner_speech_frame = 0;
                DisablePlayerControls();
                sumner_wiz_anim = 0;
                CaptionTextReset();
                break;
            }
        }
        for (j = 0; j < MAX_PLAYERS; j++) {
            Player *p = &players[j];
            if (p->state != 0 && p->hidden_code != player_sumner_desc) {
                held2 |= p->runes;
                prev2 |= p->save_backup.stuff[p->character].runes;
                p->save.stuff[p->character].runes |= p->runes;
                p->save_backup.stuff[p->character].runes |= p->runes;
            }
        }
#ifdef PLATFORM_PC
        if (net_progress() != NULL) {
            held2 = net_progress()->runes;
            prev2 = net_progress()->runes_seen;
            net_progress()->runes_seen |= held2;
            pc_tower_shown.runes_seen |= held2;
        }
#endif
        trig2 = held2 & (held2 ^ prev2);
        for (j = 0; j < 13; j++) {
            if (trig2 & (1 << j)) {
                SumnerGhostStart();
                if (j <= 13) {
                    sumner_speech_idx = j + 100;
                    sumner_speech_time = 3.0f;
                    sumner_speech_frame = 0;
                } else {
                    sumner_speech_idx = j + 100;
                    sumner_speech_time = 0.0f;
                    SumnerSpeechEnd();
                }
                DisablePlayerControls();
                sumner_wiz_anim = 0;
                CaptionTextReset();
                break;
            }
        }
        if (j == 13) {
            if (LastFinishedWorld == 8 && LastFinishedLevel == 2 && !(prev2 & 0x1000)) {
                SumnerGhostStart();
                sumner_speech_idx = 113;
                sumner_speech_time = 3.0f;
                sumner_speech_frame = 0;
                DisablePlayerControls();
                sumner_wiz_anim = 0;
                CaptionTextReset();
                LastFinishedWorld = -1;
                LastFinishedLevel = -1;
            }
            if ((prev2 & 0xFFF) == 0xFFF && (trig & 0x200)) {
                SumnerGhostStart();
                sumner_speech_idx = 114;
                sumner_speech_time = 0.0f;
                SumnerSpeechEnd();
                DisablePlayerControls();
                sumner_wiz_anim = 0;
                CaptionTextReset();
            }
        }
    }
    if (Time - tower_haveall_mtime < 3.0) {
        return;
    }
    {
        s32 num_garg_items[3];
        s32 num_crystals[8];
        s32 n;

        for (j = 0; j < 3; j++) {
            num_garg_items[j] = 0;
            for (n = 0; n < MAX_PLAYERS; n++) {
                Player *p = &players[n];
                if (p->state != 0 && p->hidden_code != player_sumner_desc) {
                    s32 v = p->save.stuff[p->character].garg_items[j];
                    s32 cur = num_garg_items[j];
                    if (cur >= 0 && (v < 0 || v > cur)) {
                        num_garg_items[j] = v;
                    }
                }
            }
#ifdef PLATFORM_PC
            if (net_progress() != NULL) {
                num_garg_items[j] = net_progress()->garg_items[j];
                if (num_garg_items[j] == MAX_GARG_ITEMS[j]) {
                    net_progress()->garg_items[j] = -1;
                    pc_tower_shown.garg_items[j] = -1;   /* it opens when a hero comes to it */
                }
            }
#endif
            if (num_garg_items[j] == MAX_GARG_ITEMS[j]) {
                s32 h = FindScrollMessage(0, "UnlockSection");

                ScrollMessageBox(-1, h, j, AudioGargSpeech(j));
                for (n = 0; n < MAX_PLAYERS; n++) {
                    Player *p = &players[n];
                    if (p->save.stuff[p->character].garg_items[j] == MAX_GARG_ITEMS[j]) {
                        p->save.stuff[p->character].garg_items[j] = -1;
                        p->save_backup.stuff[p->character].garg_items[j] = -1;
                    }
                }
                tower_haveall_mtime = Time;
            }
        }
        for (j = 0; j < 8; j++) {
            if (MAX_CRYSTALS[j] != 0) {
                num_crystals[j] = 0;
                for (n = 0; n < MAX_PLAYERS; n++) {
                    Player *p = &players[n];
                    if (p->state != 0 && p->hidden_code != player_sumner_desc) {
                        s32 v = p->save.stuff[p->character].crystals[j];
                        s32 cur = num_crystals[j];
                        if (cur >= 0 && (v < 0 || v > cur)) {
                            num_crystals[j] = v;
                        }
                    }
                }
#ifdef PLATFORM_PC
                if (net_progress() != NULL) {
                    num_crystals[j] = net_progress()->crystals[j];
                    if (num_crystals[j] == MAX_CRYSTALS[j]) {
                        net_progress()->crystals[j] = -1;
                        pc_tower_shown.crystals[j] = -1;
                    }
                }
#endif
                if (num_crystals[j] == MAX_CRYSTALS[j]) {
                    s32 h = FindScrollMessage(0, "UnlockLevel");

                    ScrollMessageBox(-1, h, j, AudioCrystalSpeech(j));
                    for (n = 0; n < MAX_PLAYERS; n++) {
                        Player *p = &players[n];
                        if (p->save.stuff[p->character].crystals[j] == MAX_CRYSTALS[j]) {
                            p->save.stuff[p->character].crystals[j] = -1;
                            p->save_backup.stuff[p->character].crystals[j] = -1;
                        }
                    }
                    tower_haveall_mtime = Time;
                }
            }
        }
    }
}


static inline void ClearTimers(void) {
    s32 i;
    for (i = 0; i < (s32)(sizeof(tower_door_mtime) / sizeof(tower_door_mtime[0])); i++) {
        tower_door_mtime[i] = 0.0f;
    }
    for (i = 0; i < 3; i++) {
        tower_garg_mtime[i] = 0.0f;
    }
}

/* Inlined copies for EnterTower, where PS2 calls GetWorldOrder, PlayerHasAllGargItems (a PS2/Xbox static
 * with no GC body of its own; same body as PS2) and PlayerHasAllCrystals. */
static inline s32 GetWorldOrderCopy(s32 wld) {
    s32 i;
    for (i = 0; i < 14; i++) {
        if (wld == WorldOrder[i]) {
            return i;
        }
    }
    return 0;
}

static inline s32 PlayerHasAllCrystalsCopy(s32 pidx, s32 idx, s32 max) {
    Player *p = &players[pidx];
    s32 x;
    if (p->state == 0) {
        return 0;
    }
    if (p->hidden_code == player_sumner_desc) {
        return 2;
    }
    x = p->save.stuff[p->character].crystals[idx];
    if (x < 0) {
        return 2;
    }
    if (x == max) {
        return 1;
    }
    return 0;
}

static inline s32 PlayerHasAllGargItems(s32 pidx, s32 idx) {
    Player *p = &players[pidx];
    s32 x;
    if (p->state == 0) {
        return 0;
    }
    if (p->hidden_code == player_sumner_desc) {
        return 2;
    }
    x = p->save.stuff[p->character].garg_items[idx];
    if (x < 0) {
        return 2;
    }
    if (x == max_garg_items[idx]) {
        return 1;
    }
    return 0;
}

static inline void PlaceSlot(animinfo *s) {
    s->starttime = ATime - 0.0333333333 * s->numframes;
    s->frame = s->numframes;
}

static inline s32 AddIcon(worldobj *obj, const char *name, void *info) {
    s32 h = InitCustomEffect(NULL, (char *)name, 0, 0);
    if (obj != NULL && h >= 0) {
        s32 idx = StartFXSub(h, info, 0x80000, 0x800, 0.0f);
        Effect *e;
        SfxSetParent(idx, MBObjectParentNode);
        e = &Effects[idx];
        PlaceSlot(&e->atree.animinfo);
        return idx;
    }
    return -1;
}

static inline void AddShardIcon(worldobj *obj, const char *name, void *info) {
    s32 h = InitCustomEffect(NULL, (char *)name, 0, 0);
    if (obj != NULL && h >= 0) {
        s32 idx = StartFXSub(h, info, 0x80000, 0x800, 0.0f);
        Effect *s;
        SfxSetParent(idx, MBObjectParentNode);
        s = &Effects[idx];
        PlaceSlot(&s->atree.animinfo);
        AtreeKillPsys(&s->atree);
    }
}

static inline void SpawnShardIcon(worldobj *obj, const char *name, void *info) {
    AddShardIcon(obj, name, info);
}
static inline void SpawnRuneIcon(worldobj *obj, const char *name, void *info) {
    AddIcon(obj, name, info);
}

#ifdef PLATFORM_PC
void pc_show_exits(void);   /* items.c */
/* the tower was entered with this progress, before it was the party's (net_game.c take_tower) */
void pc_tower_shows(const NetProgress *own) {
    pc_tower_shown = *own;
}
/* online, every frame in the tower (net_game.c): a guest who came in brought more than the party had. What it opens is
 * opened here as EnterTower would have */
void pc_tower_follow(void) {
    static u8 info[0x10];
    const NetProgress *n = net_progress();
    worldobj *w;
    s32 k, more;
    if (n == NULL || CurWorld != 13 || DemoMode != 0 || memcmp(n, &pc_tower_shown, sizeof *n) == 0) {
        return;
    }
    for (k = 0; k < 3; k++) {
        if (n->garg_items[k] < 0 && pc_tower_shown.garg_items[k] >= 0) {
            ActivateSpecialTrigger(k + 0x65, 1);
            if (k == 2) {
                ActivateSpecialTrigger(0x68, 1);
                ActivateSpecialTrigger(0xC7, 1);
            }
        }
    }
    for (k = 0; k < 8; k++) {
        if (MAX_CRYSTALS[k] != 0 && n->crystals[k] < 0 && pc_tower_shown.crystals[k] >= 0) {
            ActivateSpecialTrigger(k, 1);
        }
    }
    more = n->shards_seen & ~pc_tower_shown.shards_seen;
    if (more != 0 && (w = FindWorldObject("L1WINDOWFRAME")) != NULL) {
        for (k = 1; k < 9; k++) {
            if (more & (1 << k)) {
                sprintf(tbuf, "SHARD%d", k);
                SpawnShardIcon(w, tbuf, info);
            }
        }
    }
    if ((n->shards_seen & 0x1FE) == 0x1FE && (w = FindWorldObject("L1XPLIGHTRAY01")) != NULL) {
        MBTreeClearFlags((mbnode *)w->nodeptr, 2, 0);
    }
    more = n->runes_seen & ~pc_tower_shown.runes_seen;
    if (more != 0 && (w = FindWorldObject("L1RUNEPLACE")) != NULL) {
        for (k = 0; k < 12; k++) {
            if (more & (1 << k)) {
                sprintf(tbuf, "RUNE%d", k + 1);
                SpawnRuneIcon(w, tbuf, info);
            }
        }
    }
    if (more & 0x1000) {
        ActivateSpecialTrigger(0xFF, 1);
        if ((w = FindWorldObject("L1RUNE13")) != NULL) {
            SpawnRuneIcon(w, "RUNE13", info);
        }
    }
    pc_show_exits();
    HideExits();
    pc_tower_shown = *n;
}
#endif

void EnterTower(void) {
    s32 level;
    u8 info[0x10];
    u8 buf[0x30];
    u8 *pinfo;
    s32 m;
    s32 f;
    u8 *pinfo2;
    s32 j;
    s32 i;
    s32 v;

    TowerCounter++;
    SumnerHintTime = 0.0f;
    v = TowerStartPos;
    if (v >= 0) {
        level = v;
    } else {
        v = LastWorldPlayed;
        level = GetWorldOrderCopy(v);
    }
    SetPlayerStartPos(level);
    TowerStartPos = -1;
    tower_haveall_mtime = 1.0 + Time;
    ClearTimers();

    {
        s32 k;
        for (k = 0; k < 3; k++) {
            for (j = 0; j < MAX_PLAYERS; j++) {
                if (DemoMode != 0) {
                    break;
                }
                if (PlayerHasAllGargItems(j, k) == 2) {
                    break;
                }
            }
#ifdef PLATFORM_PC
            if (net_progress() != NULL && DemoMode == 0) {
                j = net_progress()->garg_items[k] < 0 ? 0 : MAX_PLAYERS;
            }
#endif
            if (j < MAX_PLAYERS) {
                ActivateSpecialTrigger(k + 0x65, 1);
                if (k == 2) {
                    ActivateSpecialTrigger(0x68, 1);
                    ActivateSpecialTrigger(0xC7, 1);
                }
            }
        }
    }
    {
        s32 k;
        for (k = 0; k < 8; k++) {
            s32 t = MAX_CRYSTALS[k];
            s32 n;
            s32 lv = WorldOrder[k];
            if (t != 0) {
                for (n = 0; n < MAX_PLAYERS; n++) {
                    if (DemoMode != 0 && (lv == 7 || lv == 10 || lv == 11)) {
                        break;
                    }
                    if (PlayerHasAllCrystalsCopy(n, k, t) == 2) {
                        break;
                    }
                }
#ifdef PLATFORM_PC
                if (net_progress() != NULL && DemoMode == 0) {
                    n = net_progress()->crystals[k] < 0 ? 0 : MAX_PLAYERS;
                }
#endif
                if (n < MAX_PLAYERS) {
                    ActivateSpecialTrigger(k, 1);
                }
            }
        }
    }

    m = 0;
    {
        s32 q;
        for (q = 0; q < MAX_PLAYERS; q++) {
            Player *p = &players[q];
            if (p->state != 0) {
                if (p->hidden_code == player_sumner_desc) {
                    m = 0x7FE;
                } else {
                    m |= p->save_backup.stuff[p->character].shards;
                }
            }
        }
    }
#ifdef PLATFORM_PC
    if (net_progress() != NULL) {
        m = net_progress()->shards_seen;
    }
#endif
    if ((u16)m != 0) {
        worldobj *obj = FindWorldObject("L1WINDOWFRAME");
        if (obj != NULL) {
            GetWorldMat(obj->nodeptr, (f32 *)buf, 0);
            pinfo = info;
            for (i = 1; i < 9; i++) {
                if ((u16)m & (1 << i)) {
                    sprintf(tbuf, "SHARD%d", i);
                    SpawnShardIcon(obj, tbuf, pinfo);
                }
            }
        } else {
            Errorf("No object: WINDOWFRAME");
        }
    }
    if ((m & 0x1FE) != 0x1FE) {
        MBTreeSetFlags((mbnode *)FindWorldObject("L1XPLIGHTRAY01")->nodeptr, 2, 0);
    }

    m = 0;
    for (j = 0; j < MAX_PLAYERS; j++) {
        Player *p = &players[j];
        if (p->state != 0) {
            if (p->hidden_code == player_sumner_desc) {
                m = 0x1FFF;
            } else {
                m |= p->save_backup.stuff[p->character].runes;
            }
        }
    }
#ifdef PLATFORM_PC
    if (net_progress() != NULL) {
        m = net_progress()->runes_seen;
    }
#endif
    m = (u16)m;
    if (m != 0) {
        worldobj *obj;
        f = m & 0x1000;
        if (f != 0) {
            ActivateSpecialTrigger(0xFF, 1);
        }
        if ((obj = FindWorldObject("L1RUNEPLACE")) != NULL) {
            GetWorldMat(obj->nodeptr, (f32 *)buf, 0);
            pinfo2 = info;
            {
                s32 q;
                for (q = 0; q < 12; q++) {
                    if (m & (1 << q)) {
                        sprintf(tbuf, "RUNE%d", q + 1);
                        SpawnRuneIcon(obj, tbuf, pinfo2);
                    }
                }
            }
        } else {
            Errorf("No object: RUNEPLACE");
        }
        obj = FindWorldObject("L1RUNE13");
        if (obj != NULL) {
            if (f != 0) {
                GetWorldMat(obj->nodeptr, (f32 *)buf, 0);
                AddIcon(obj, "RUNE13", info);
            }
        } else {
            Errorf("No object: RUNE13");
        }
    }
    HideExits();
#ifdef PLATFORM_PC
    if (net_progress() != NULL) {
        pc_tower_shown = *net_progress();
    }
#endif
    TowerCheckMessages(1);
}



/* PS2 TowerInit: same body (TowerNewPlayer from the players' experience, then
 * CrystalActiveTime), called from init_next_level as here. */
void TowerInit(void) {
    s32 i;
    s32 j;
    Player *p;

    if (TowerCounter == 0) {
        TowerNewPlayer = 1;
        for (i = 0; i < MAX_PLAYERS; i++) {
            p = players + i;
            if (p->state != 0) {
                for (j = 0; j < 16; j++) {
                    if (p->save.atts[j].exp > 0) {
                        TowerNewPlayer = 0;
                    }
                }
            }
        }
#ifdef PLATFORM_PC
        if (net_progress() != NULL && net_progress()->veterans) {
            TowerNewPlayer = 0;
        }
#endif
    } else {
        TowerNewPlayer = 0;
    }
    if (TowerNewPlayer != 0) {
        CrystalActiveTime = 0.0f;
    } else {
        CrystalActiveTime = -1.0f;
    }
}

s32 GetWorldOrder(s32 wld) {
    s32 i;

    for (i = 0; i < 14; i++) {
        if (wld == WorldOrder[i]) {
            return i;
        }
    }
    return 0;
}

s32 SumnerActive(void) {
    if (sumner_speech_time > 0.0f) {
        return 1;
    }
    return 0;
}


static inline s32 showLine(s32 snd, s32 line, s32 time) {
    if (snd >= 0) {
        s32 y = time >> 1;
        return CaptionText(0, snd, line, y, 0x138);
    }
    return 1;
}

void SumnerDoSpeech(void) {
    s32 line;
    s32 snd;
    s32 flag;
    s32 i;
    s32 time;
    Player *p;
    char *fmt;
    char *name;
    char *name2;
    s32 done;
    LOOKOUT *obj;
    s32 kind;
    s32 font;
    char tstring[0x100];
    f32 avgpos[4];
    f32 scale;

    snd = -1;
    line = 0;
    flag = 0;
    if (sumner_speech_time <= 0.0f || cam_wait != 0 || start_of_stage != 0) {
        return;
    }
    if (sumner_delay > 0) {
        sumner_delay -= vb_elapsed;
        return;
    }
    if (sumner_pidx >= 0) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (sumner_plyr_newlevel[i] > 0) {
                flag = 1;
            }
        }
    }
    if (sumner_cam_active == 0) {
        SumnerGhostStart();
        GetPlayerAvgPos(avgpos, 0, 0, 0);
        obj = (LOOKOUT *)(u8 *)FindClosestWaypoint(100000.0f, avgpos, 1);
        if (obj != NULL) {
            kind = 0;
            CopyMat4((f32 *)obj, (f32 *)SumnerGhostNode);
            if (flag != 0) {
                kind = 0;
            } else if (sumner_speech_idx >= 100) {
                kind = 2;
            } else if (sumner_speech_idx >= 0) {
                kind = 1;
            }
            SumnerCamActivate(kind, obj->param);
        }
        sumner_cam_active = 1;
    }
    for (i = 0, p = players; i < MAX_PLAYERS; i++, p++) {
        p->timer_idle1 = 0;
        p->timer_idle2 = 0;
    }
    sumner_speech_frame += vb_elapsed;
    time = i = sumner_speech_frame - 120;
    if (i >= 0) {
        if (sumner_pidx >= 0) {
            scale = 0.667f;
            while ((i = sumner_pidx) < MAX_PLAYERS) {
                if (sumner_plyr_newlevel[i] > 0) {
                    char *name3;
                    s32 level;

                    p = &players[i];
                    fmt = GetScrollText(-1, 0x18, 0, &font);
#ifdef PLATFORM_PC
                    name = p->class_id < 4 ? GetStringText(0x16, p->class_id, 0) : (char *)pc_color_name[p->class_id - 4];
#else
                    name = GetStringText(0x16, p->class_id, 0);
#endif
                    name2 = GetStringText(0x17, p->character, 0);
                    level = p->level / 10;
                    if (p->level == 99) {
                        name3 = GetStringText(0x15, 0, 0);
                    } else {
                        name3 = GetStringListText(0, p->character, level >> 1, 0);
                    }
                    sprintf(tstring, fmt, name, name2, p->level, name3);
                    done = CaptionTextSub(tstring, 6, time >> 1, 0x138, scale);
                    if (sumner_plyr_sidx < 0) {
                        sumner_plyr_sidx = AudioExp(sumner_pidx, p->character, p->level);
                    }
                    if (sumner_plyr_fxidx < 0 && time >= 240) {
                        sumner_plyr_fxidx = StartLevelUpFX(0, p->class_id);
                        SfxSetParent(sumner_plyr_fxidx, p->node);
                    }
                    if (sumner_plyr_fxidx2 < 0 && time >= 270) {
                        sumner_plyr_fxidx2 = StartGemFX(0, gem_color[BASE_COLOR(p->class_id)]);
                        SfxSetParent(sumner_plyr_fxidx2, p->node);
                    }
                    if (done != 0 && time >= 360 && AudioSoundPlaying(sumner_plyr_sidx) == 0) {
                        CaptionTextReset();
                        sumner_pidx++;
                        time = 0;
                        sumner_speech_frame = 120;
                        sumner_plyr_fxidx = -1;
                        sumner_plyr_fxidx2 = -1;
                        sumner_plyr_sidx = -1;
                    } else {
                        break;
                    }
                } else {
                    sumner_pidx++;
                }
            }
            if (sumner_pidx == MAX_PLAYERS) {
                sumner_pidx = -1;
            }
        } else {
            if (sumner_speech_idx >= 100) {
                s32 n = sumner_speech_idx - 100;

                line = n;
                if (n < 13) {
                    snd = FindScrollMessage(0, "NewRunes");
                    line = 0;
                    if (sumner_plyr_sidx < 1) {
                        AudioRuneSpeech(0);
                        sumner_plyr_sidx = 1;
                    }
                } else if (n == 13) {
                    snd = FindScrollMessage(0, "Rune13No");
                    line = -1;
                } else if (n == 25) {
                    snd = FindScrollMessage(0, "All12RunesNo");
                    line = -1;
                } else if (n == 26) {
                    snd = FindScrollMessage(0, "All12RunesYes");
                    line = -1;
                } else if (n == 36) {
                    snd = FindScrollMessage(0, "Rune13Yes");
                    line = -1;
                }
                if (snd >= 0 && line == -1 && sumner_plyr_sidx < 2) {
                    AudioRuneSpeech(n);
                    sumner_plyr_sidx = 2;
                }
            } else if (sumner_speech_idx >= 0) {
                s32 n = sumner_speech_idx;

                line = sumner_speech_idx;
                if (sumner_speech_idx < 9) {
                    snd = FindScrollMessage(0, "NewShards");
                    if (sumner_plyr_sidx < 1) {
                        AudioShardSpeech(line);
                        sumner_plyr_sidx = 1;
                    }
                } else if (sumner_speech_idx == 15) {
                    snd = FindScrollMessage(0, "MoreShards");
                    line = -1;
                } else if (sumner_speech_idx == 16) {
                    snd = FindScrollMessage(0, "AllShards");
                    line = -1;
                }
                if (snd >= 0 && line == -1 && sumner_plyr_sidx < 2) {
                    AudioShardSpeech(n);
                    sumner_plyr_sidx = 2;
                }
            }
            if (showLine(snd, line, time)) {
                sumner_speech_time -= SPF;
            }
            if (sumner_speech_time <= 0.0f) {
                SumnerSpeechEnd();
            }
        }
    }
}

void SumnerSpeechEnd(void) {
    s32 n;
    worldobj *obj;
    s32 h;
    u8 info[0x18];
    u8 buf[0x30];

    if (SumnerGhostNode != 0) {
        AtreeDelete(&SumnerGhostAtree);
        SumnerGhostNode = (uptr)MBRemoveNode((mbnode *)SumnerGhostNode, 1);
    }
    TriggerCameraEnd();
    sumner_cam_active = 0;
    EnablePlayerControls();
    n = sumner_speech_idx;
    if (n == 0x70) {
        if ((obj = (worldobj *)FindWorldObject("L1RUNE13")) != NULL) {
            GetWorldMat(obj->nodeptr, (f32 *)buf, 0);
            h = InitCustomEffect(NULL, "RUNE13", 0, 0);
            if (obj != NULL && h >= 0) {
                SfxSetParent(StartFXSub(h, (f32 *)info, 0x80000, 0x800, 0.0f), MBObjectParentNode);
            }
            RuneCamActivate(1);
            MBTreeSetAlpha(((Item *)FindExit(0x803))->objgrp.node, 0xFF, 1);
            if (PlayerHasRune(-1, 0x1FFF)) {
                sumner_event_flag = 0x1E;
            } else {
                sumner_event_flag = 0x20;
            }
        } else {
            Errorf("No object: RUNE13");
        }
    } else if (n >= 0x64) {
        n -= 0x64;
        if (n <= 0xE && (obj = (worldobj *)FindWorldObject("L1RUNEPLACE")) != NULL) {
            if (n < 0xD) {
                GetWorldMat(obj->nodeptr, (f32 *)buf, 0);
                sprintf(tbuf, "RUNE%d", n + 1);
                h = InitCustomEffect(NULL, tbuf, 0, 0);
                if (obj != NULL && h >= 0) {
                    SfxSetParent(StartFXSub(h, (f32 *)info, 0x80000, 0x800, 0.0f), MBObjectParentNode);
                }
                RuneCamActivate(0);
                AudioTowerFX(0x15);
            }
            if (PlayerHasShard(-1, 0x3FE) && PlayerHasRune(-1, 0xFFF)) {
                if (n < 0xD) {
                    sumner_event_flag = 0x14;
                } else if (!PlayerHasShard(-1, 0x7FE)) {
                    sumner_event_flag = 0x15;
                } else {
                    sumner_event_flag = 0;
                }
            } else if (PlayerHasRune(-1, 0xFFF)) {
                sumner_event_flag = 0x18;
            } else {
                sumner_event_flag = 0x16;
            }
            if (sumner_event_flag != 0) {
                MBTreeSetAlpha(((Item *)FindExit(0x600))->objgrp.node, 0xFF, 1);
            }
        } else if (n < 0xD) {
            Errorf("No object: RUNEPLACE");
        }
    } else if (n >= 0) {
        if (n < 9 && (obj = (worldobj *)FindWorldObject("L1WINDOWFRAME")) != NULL) {
            GetWorldMat(obj->nodeptr, (f32 *)buf, 0);
            sprintf(tbuf, "SHARD%d", n);
            h = InitCustomEffect(NULL, tbuf, 0, 0);
            if (obj != NULL && h >= 0) {
                SfxSetParent(StartFXSub(h, (f32 *)info, 0x80000, 0x800, 0.0f), MBObjectParentNode);
            }
            WindowCamActivate(0);
            if ((obj = (worldobj *)FindWorldObject("L1XPLIGHTRAY01")) != NULL) {
                MBTreeSetFlags((mbnode *)(sptr)obj->nodeptr, 2, 0);
            }
            if (PlayerHasShard(-1, 0x1FE)) {
                MBTreeSetAlpha(((Item *)FindExit(0x500))->objgrp.node, 0xFF, 1);
                sumner_event_flag = 0xA;
                AudioTowerFX(0xA);
            } else {
                sumner_event_flag = 0xE;
                AudioTowerFX(0xE);
            }
        } else if (n < 9) {
            Errorf("No object: WINDOWFRAME");
        }
    }
}


s32 SumnerLevelSpeechStart(void) {
    s32 count = 0;
    s32 i;
    Player *p;
    s32 old;
    s32 *slot;
    s32 cur;

    if (sumner_pidx < 0) {
        return 0;
    }
    if (sumner_speech_time > 0.0) {
        return 0;
    }
    p = players;
    for (i = 0; i < MAX_PLAYERS; i++, p++) {
        slot = &sumner_plyr_newlevel[i];
        *slot = 0;
        if (p->state != 0 && p->hidden_code != player_sumner_desc) {
            old = ExpToLevel(p->save_backup.atts[p->character].exp);
            cur = ExpToLevel(p->exp);
            if (cur >= 99 && old < 99) {
                *slot = cur;
                count++;
            } else if (old / 10 != cur / 10) {
                *slot = cur;
                count++;
            }
            p->save_backup.atts[p->character].exp = p->exp;
            p->save.atts[p->character].exp = p->exp;
        }
    }
    if (count == 0) {
        return 0;
    }
    SumnerGhostStart();
    sumner_speech_frame = 0;
    sumner_speech_time = 0.5f;
    DisablePlayerControls();
    sumner_wiz_anim = 0;
    CaptionTextReset();
    return count;
}


void SumnerHintsDeActivate(s32 pidx) {
    sumner_anim_idx = 4;
    SumnerAnimNow = 1;
}

s32 SumnerHintsActivate(s32 pidx) {
    if (0.0 == SumnerHintTime) {
        sumner_anim_idx = 3;
        SumnerAnimNow = 1;
        SumnerHintTime = 2.0 + Time;
        return 0;
    }
    if (Time < SumnerHintTime) {
        return 0;
    }
    HintMenu(pidx); /* r3 still holds pidx here; no instruction sets it */
    SumnerHintTime = 0.0f;
    return 1;
}


void SumnerEnd(void) {
        SumnerNode = 0;
    SumnerGhostNode = 0;
}


void SumnerInit(void) {
    void *h;

    SumnerAtree.root = (anode *)AtreeInit(AtreeMatch(item_anim, "GWIZ", 0), &SumnerAtree, 0, 0x800);
    SumnerNode = (uptr)MBNewNode((mbnode *)(sptr)MBObjectParentNode, unitmat, 1);
    MBNodeSetParent((mbnode *)SumnerAtree.root->node, (mbnode *)SumnerNode);
    if ((h = FindLookoutParam(0)) != 0) {
        CopyMat4((f32 *)h, (f32 *)SumnerNode);
    }
    sumner_anim_idx = 0;
    SumnerAnimNow = 0;
    SumnerGhostNode = 0;
    sumner_cam_active = 0;
    sumner_pidx = 0;
    sumner_plyr_fxidx = -1;
    sumner_plyr_fxidx2 = -1;
    sumner_plyr_sidx = -1;
    sumner_delay = 0x3C;
    sumner_speech_idx = -1;
    sumner_event_flag = 0;
}
