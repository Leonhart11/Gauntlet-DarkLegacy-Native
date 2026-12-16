#include "types.h"
#include "game/player.h"
#include "game/leveldata.h"
#include "game/effect.h"
/* game/world/tower.c: 0x800a18e8-0x800a4870, merged from 20 single-function units. */

/* ---- shared declarations ---- */
/* ---- .data ---- */
s32 tower_boss_req[9] = { 0, 15, 100, 125, 150, 175, 200, 225, 250 };
char crystal_names[9][8] = { "TOWER", "ORANGE", "RED", "PURPLE", "BLUE", "GREEN", "YELLOW", "WHITE", "BLACK" };
s32 garg_item_totals[3] = { 12, 20, 28 };
char garg_item_names[3][14] = { "FANGS", "FEATHERS", "CLAWS" };
s32 crystal_order[14] = { 13, 7, 2, 1, 11, 4, 3, 9, 10, 5, 6, 8, 0, 0 };
s32 world_open_req[14] = { 0, 3, 2, 6, 5, 0, 0, 1, 0, 7, 8, 4, 0, 0 };
s32 gem_color[4] = { 6, 4, 2, 5 };
s32 max_garg_items[3] = { 12, 20, 28 };
s32 level_rune_ids[9] = { 10, 11, 9, 8, 16, 12, 15, 14, 13 };

/* ---- .sdata ---- */
s32 tower_start_pos = -1;
s32 sumner_pidx = -1;
s32 sumner_plyr_fxidx = -1;
s32 sumner_plyr_fxidx2 = -1;
s32 sumner_plyr_sidx = -1;

/* ---- .sbss (laid out in reverse definition order) ---- */
s32 sumner_anim_idx;
s32 sumner_wiz_anim;
u8 *sumner_event_showitem;
s32 sumner_event_shownode;
s32 sumner_event_timer;
s32 sumner_event_flag;
s32 sumner_delay;
s32 sumner_cam_active;
s32 sumner_speech_frame;
s32 sumner_speech_idx;
f32 sumner_speech_time;
u32 sumner_wiz_node;
s32 gSumnerReady;
f32 sumner_appear_time;
f32 sumner_hint_time;
s32 sumner_anim_oneshot;
u32 sSumnerObj;
s32 tower_enter_count;
f32 tower_haveall_mtime;

/* ---- .bss ---- */
static f32 tower_door_mtime[8];
static f32 tower_garg_mtime[3];
static char lbl_8028C2B4[0x20];
typedef struct LevelUp_800A3B94 {
    s32 levels[4];
    s32 *tex;
} LevelUp_800A3B94;
static LevelUp_800A3B94 sLevelUp_800A3B94;
static u8 sBssRest_8028C2E8[0xF0 - 0x60];

typedef struct {
    u8 _pad00[0x28];
    s32 nodeptr;
} WorldObjView;
extern WorldObjView *FindWORLDOBJ(char *);
extern void *FindLookoutParam(s32);
extern Player gPlayers[4];
extern level_data *gCurLevel;
extern char *player_sumner_desc;
extern u8 gIdentityMatrix[0x40];
extern f32 gGameTime;
extern f32 gClockTime;
extern f32 gClockFrameStep;
extern s32 gCurWorldIdx;
extern s32 gCurLevelIdx;
extern s32 sVisibleSumCoinCount;
extern s32 gGameMode;
extern s32 gGameBusy;
extern s32 gDemoMode;
extern s32 gFrameTicks;
extern s32 gTriggerCameraState;
extern s32 gScriptedCameraState;
extern s32 gSceneRoot;
extern s32 sGoodWizObj;
extern s32 tower_preload_id;
extern s32 gTriggerCameraTimer;
extern s32 gTriggerCameraHoldTimer;
extern s32 level_intro_state;
extern s32 gLevelBeatenLevel;
extern s32 gLevelBeatenWorld;
extern s32 gLastRealmWorld;
extern s32 lbl_80344A28;
extern s32 **sSpecialItem10;
extern s32 **sSpecialItem13;

s32 PlayerHasRune(s32, s32);
s32 PlayerHasShard(s32, s32);
s32 towerLevelStatus(s32, s32);
s32 sumnerCheckLevelUp(void);
void SumnerDoSpeech(void);
void SumnerSpeechEnd(void);
void TowerCheckMessages(s32);
s32 ClosestStartPos(f32 *);
void GetPlayerAvgPos(f32 *, f32 *, f32 *, s32);
void ResolveWorldData(s32);
s32 WorldNumLevels(s32);
s32 AudioGargSpeech(s32);
s32 AudioCrystalSpeech(s32);
s32 AudioGainedLevel(s32, s32, s32);
void AudioMissedLegend(void);
void AudioMissedRune(void);
void HideExits(void);
u8 *FindExit(s32);
s32 FindStringMessageListSub_8001FC4C(s32, char *);
void ControllerMessageBox(s32, s32, s32, s32);
s32 AnimateATree(void *, s32, s32);
u32 AtreeMatch(s32, char *, s32);
s32 *AtreeInit(u32, void *, s32, s32);
void AtreeDelete(void *);
void AtreeKillPsys(void *);
u32 MBNewNode(s32, void *, s32);
u32 MBRemoveNode(u32, s32);
void MBNodeSetParent(s32, u32);
void MBTreeClearFlags(s32, s32, s32);
void MBTreeSetAlpha(s32, s32, s32);
void MBTreeSetFlags(s32, s32, s32);
void CopyMat4(void *, u32);
void CaptionTextReset(void);
s32 CaptionText(s32, s32, s32, s32, s32);
s32 CaptionTextSub(char *, s32, s32, s32, f32);
s32 AudioSoundPlaying(s32);
void AudioTowerFX(s32);
void AudioRuneSpeech(s32);
void AudioShardSpeech(s32);
void DisablePlayerControls(void);
void EnablePlayerControls(void);
void ActivateSpecialTrigger(s32, s32);
void WindowCamActivate(s32);
void RuneCamActivate(s32);
void SumnerCamActivate(s32, s32);
void TriggerCameraEnd(void);
void SetPlayerStartPos(s32);
void HintMenu(void);
char *GetScrollText(s32, s32, s32, s32 *);
char *GetStringListText(s32, s32, s32, s32 *);
char *GetStringText(s32, s32, s32 *);
u8 *FindClosestWaypoint(f32 *, s32, f32);
s32 StartGemFX(s32, s32);
s32 StartLevelUpFX(s32, s32);
s32 StartFXSub(s32, void *, s32, s32, f32);
void SfxSetParent(s32, s32);
s32 InitCustomEffect(s32, char *, s32, s32);
void GetWorldMat(s32, void *, s32);
s32 ExpToLevel(s32);
void ErrorPrintf(char *, ...);
int sprintf(char *, char *, ...);

/* ===== auto/text_800A18E8.c ===== */
#pragma push
/* Functions from 0x800A18E8 to 0x800A194C, found by decomp-toolkit. */

void TowerInit(void) {
    f32 zero = 0.0f;
    tower_start_pos = -1;
    tower_enter_count = 0;
    sSumnerObj = 0;
    sumner_anim_oneshot = 0;
    sumner_hint_time = zero;
    sumner_appear_time = zero;
    gSumnerReady = 0;
    sumner_wiz_node = 0;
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
#pragma pop

/* ===== auto/text_800A194C.c ===== */
#pragma push
#pragma exceptions on
void towerUpdateCurWorldObj(void) {
    f32 sp8[3];

    if (tower_preload_id >= 0) {
        GetPlayerAvgPos(sp8, 0, 0, 0);
        tower_start_pos = ClosestStartPos(sp8);
    }
}
#pragma pop

/* ===== auto/text_800A1994.c ===== */
#pragma push
#pragma exceptions on


static inline s32 fn_800A1994_anyPlayerHasBit(s32 n) {
    s32 i;
    Player *p;
    for (i = 0; i < 4; i++) {
        p = gPlayers + i;
        if (p->state != 0 && (p->save.stuff[p->character].rune_near & (1 << n))) {
            return 1;
        }
    }
    return 0;
}

#pragma optimize_for_size on
void DoWaveEndAudio(void) {
    s32 *obj;
    if (gCurWorldIdx == 5 || gCurWorldIdx == 8) {
        return;
    }
    if (sSpecialItem13 != NULL && (obj = *sSpecialItem13, obj[0] == 1) && obj[1] == 0xD) {
        if (!fn_800A1994_anyPlayerHasBit(((s32 *)sSpecialItem13)[0xE0 / 4])) {
            AudioMissedLegend();
        }
    } else if (sSpecialItem10 != NULL) {
        obj = *sSpecialItem10;
        if (obj[0] == 1 && obj[1] == 0xA && PlayerHasShard(-1, *(s16 *)((u8 *)obj + 0x40)) == 0) {
            AudioMissedRune();
        }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800A1A9C.c ===== */
#pragma push
#pragma exceptions on


static inline s32 fn_800A1A9C_inline(s32 id) {
    s32 i;
    s32 max = 0;

    Player *p;

    for (i = 0; i < 4; i++) {
        p = (Player *)((u8 *)gPlayers + i * sizeof(Player));
        if (p->state != 0) {
            if (towerLevelStatus(i, id) != 0) {
                return 1;
            }
            max = (max > p->save.stuff[p->character].completion2[id]) ? max : p->save.stuff[p->character].completion2[id];
        }
    }
    if (max >= tower_boss_req[id]) {
        return 1;
    }
    return 0;
}

s32 WorldOpen(s32 arg0) {
    s32 result = 0;
    switch (arg0) {
    case 13:
        result = 1;
        break;
    case 5:
        if (PlayerHasRune(-1, 0x1FE) != 0) {
            result = 1;
        }
        break;
    case 6:
        if (PlayerHasRune(-1, 0x3FE) != 0 && PlayerHasShard(-1, 0xFFF) != 0) {
            result = 1;
        }
        break;
    case 8:
        if (PlayerHasRune(-1, 0x7FE) != 0) {
            result = 1;
        }
        break;
    default:
        if (fn_800A1A9C_inline(world_open_req[arg0])) {
            result = 1;
        }
        break;
    }
    return result;
}
#pragma pop

/* ===== auto/text_800A1C28.c ===== */
#pragma push
/* Functions from 0x800A1C28 to 0x800A1D30, found by decomp-toolkit. */

#pragma optimize_for_size on
s32 towerAwardWorldRunes(void) {
    s32 id = level_rune_ids[gCurLevelIdx];
    s32 ret = 0;
    s32 i;
    Player *p;
    f32 f;

    if (0 > id) {
        return 0;
    }
    f = 60.0f;
    for (i = 0; i < 4; i++) {
        p = gPlayers + i;
        if (p->state == 1) {
            p->got_count++;
            p->got_type = id + 0x200;
            p->got_timer = f;
            if (p->got_count >= sVisibleSumCoinCount) {
                ret = 1;
            }
        }
    }
    if (ret) {
        for (i = 0; i < 4; i++) {
            p = gPlayers + i;
            if (p->state == 1) {
                p->save.class_unlock |= 1 << (id - 8);
            }
        }
    }
    return ret;
}
#pragma optimize_for_size reset
s32 towerGetLevelFlag(Player *arg0, s32 arg1) {
    if (arg0->hidden_code == player_sumner_desc) {
        return -1;
    }
    return arg0->save.waves[arg0->character][arg1];
}
#pragma pop

/* ===== auto/text_800A1D30.c ===== */
#pragma push
#pragma exceptions on
#include "game/leveldata.h"

/* Player viewed from character * sizeof(PlayerCharSave) into it (matching shape). */
typedef struct PlayerView_800A1D30 {
    u8 pad0[0xDDC];
    u16 flagsA[2];
    u16 flagsB[2];
} PlayerView_800A1D30;

#pragma use_lmw_stmw on
#pragma optimization_level 3
#pragma optimize_for_size on
void towerRecordLevelBeaten(s32 arg0, s32 arg1) {
    s32 i;
    gLevelBeatenWorld = arg0;
    gLevelBeatenLevel = arg1;
    ResolveWorldData((arg0 << 8) | (arg1 & 0xFF));
    for (i = 0; i < 4; i++) {
        Player *p = &gPlayers[i];
        if (p->state == 1 || p->state == 4 || p->state == 5) {
            if (gCurLevel->rune > 0) {
                s32 n = gCurLevel->rune;
                PlayerView_800A1D30 *c = (PlayerView_800A1D30 *)((u8 *)p + p->character * 0xF0);
                u16 *flags = c->flagsA;
                if (*flags & (1 << (n - 1))) {
                    c->flagsA[1] |= 1 << (n - 1);
                } else {
                    *flags |= 1 << (n - 1);
                }
            }
            if (gCurLevel->legend > 0) {
                PlayerView_800A1D30 *c = (PlayerView_800A1D30 *)((u8 *)p + p->character * 0xF0);
                s32 n = gCurLevel->legend;
                s32 m = 1 << n;
                if (c->flagsB[0] & m) {
                    c->flagsB[1] |= m;
                } else {
                    ((PlayerView_800A1D30 *)((u8 *)p + p->character * 0xF0))->flagsB[0] |= (1 << n);
                }
            }
            p->save.waves[p->character][arg0] |= 1 << arg1;
        }
    }
}
#pragma pop

/* ===== auto/text_800A1E6C.c ===== */
#pragma push
#pragma exceptions on

#pragma push
#pragma optimize_for_size on
void playerGiveGargItem(s32 arg0, s32 arg1, s32 arg2) {
    Player *p = &gPlayers[arg0];

    if (arg2 == WorldNumLevels(arg1) - 1) {
        if (p->save_backup.stuff[p->character].boss_attempt1 & (1 << arg1)) {
            p->save_backup.stuff[p->character].boss_attempt2 |= 1 << arg1;
        } else {
            p->save_backup.stuff[p->character].boss_attempt1 |= 1 << arg1;
        }
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_800A1EF8.c ===== */
#pragma push
/* Functions from 0x800A1EF8 to 0x800A2758, found by decomp-toolkit. */


#pragma push
#pragma optimize_for_size on
s32 towerAllPlayersMetLevelReq(s32 arg0) {
    s32 i;
    Player *p;
    s32 max = 0;
    s32 v;
    s32 status;
    if (arg0 > 2) {
        arg0 = 2;
    }
    for (i = 0; i < 4; i++) {
        p = &gPlayers[i];
        if (p->state != 0) {
            if (p->state == 0) {
                status = 0;
            } else if (p->hidden_code == player_sumner_desc) {
                status = 2;
            } else {
                v = p->save.stuff[p->character].completion1[arg0];
                if (v < 0) {
                    status = 2;
                } else if (v == max_garg_items[arg0]) {
                    status = 1;
                } else {
                    status = 0;
                }
            }
            if (status != 0) {
                return 1;
            }
            v = p->save.stuff[p->character].completion1[arg0];
            if (max > v) {
                v = max;
            }
            max = v;
        }
    }
    if (max >= max_garg_items[arg0]) {
        return 1;
    }
    return 0;
}
#pragma pop

s16 towerGetLevelRecord(s32 arg0, s32 arg1) {
    Player *p = &gPlayers[arg0];
    return p->save.stuff[p->character].completion1[arg1];
}


#pragma push
#pragma optimize_for_size on
void towerAdvanceLevelRecord(s32 arg0, s32 arg1) {
    s32 i;
    s32 end;
    Player *p;
    if (arg0 < 0) {
        arg0 = 0;
        end = 3;
    } else {
        end = arg0;
    }
    for (i = arg0; i <= end; i++) {
        p = &gPlayers[i];
        if (p->state == 1 || p->state == 4) {
            if ((s32)p->save.stuff[p->character].completion1[arg1] >= 0 && p->save.stuff[p->character].completion1[arg1] < max_garg_items[arg1]) {
                p->save.stuff[p->character].completion1[arg1]++;
                if (gCurWorldIdx == 0xD) {
                    p->save_backup.stuff[p->character].completion1[arg1]++;
                }
            }
            p->got_type = arg1 + 0x100;
            p->got_timer = 3.0f;
        }
    }
}
#pragma pop

#pragma push
#pragma optimize_for_size on

s32 towerAllPlayersMetBossReq(s32 arg0) {
    s32 i;
    Player *p;
    s32 max = 0;
    s32 v;
    s32 status;
    for (i = 0; i < 4; i++) {
        p = &gPlayers[i];
        if (p->state != 0) {
            if (p->state == 0) {
                status = 0;
            } else if (p->hidden_code == player_sumner_desc) {
                status = 2;
            } else {
                v = p->save.stuff[p->character].completion2[arg0];
                if (v < 0) {
                    status = 2;
                } else if (v == tower_boss_req[arg0]) {
                    status = 1;
                } else {
                    status = 0;
                }
            }
            if (status != 0) {
                return 1;
            }
            v = p->save.stuff[p->character].completion2[arg0];
            if (max > v) {
                v = max;
            }
            max = v;
        }
    }
    if (max >= tower_boss_req[arg0]) {
        return 1;
    }
    return 0;
}

#pragma pop

s32 towerLevelStatus(s32 arg0, s32 arg1) {
    Player *p = &gPlayers[arg0];
    s32 v;
    if (p->state == 0) {
        return 0;
    }
    if (p->hidden_code == player_sumner_desc) {
        return 2;
    }
    v = p->save.stuff[p->character].completion2[arg1];
    if (v < 0) {
        return 2;
    }
    if (v == tower_boss_req[arg1]) {
        return 1;
    }
    return 0;
}

s32 towerBossStatus(s32 arg0, s32 arg1) {
    Player *p = &gPlayers[arg0];
    s32 v = p->save.stuff[p->character].completion2[arg1];
    s32 r = v;
    if (v < 0) {
        r = tower_boss_req[arg1];
    }
    return r;
}


#pragma push
#pragma optimize_for_size on

void towerAdvanceBossRecord(s32 arg0, s32 arg1) {
    s32 i;
    s32 end;
    Player *p;
    if (arg0 < 0) {
        arg0 = 0;
        end = 3;
    } else {
        end = arg0;
    }
    for (i = arg0; i <= end; i++) {
        p = &gPlayers[i];
        if (p->state == 1 || p->state == 4) {
            if ((s32)p->save.stuff[p->character].completion2[arg1] >= 0 && p->save.stuff[p->character].completion2[arg1] < tower_boss_req[arg1]) {
                p->save.stuff[p->character].completion2[arg1]++;
                if (gCurWorldIdx == 0xD) {
                    p->save_backup.stuff[p->character].completion2[arg1]++;
                }
            }
            p->got_type = arg1;
            p->got_timer = 3.0f;
        }
    }
}

void towerClearRuneNear(s32 arg0, s32 arg1) {
    s32 i;
    s32 end;
    Player *p;
    if (arg0 < 0) {
        arg0 = 0;
        end = 3;
    } else {
        end = arg0;
    }
    for (i = arg0; i <= end; i++) {
        p = &gPlayers[i];
        p->save.stuff[p->character].rune_near &= ~(1 << arg1);
    }
}

void towerSetRuneNear(s32 arg0, s32 arg1) {
    s32 i;
    s32 end;
    Player *p;
    if (arg0 < 0) {
        arg0 = 0;
        end = 3;
    } else {
        end = arg0;
    }
    for (i = arg0; i <= end; i++) {
        p = &gPlayers[i];
        if (p->state == 1 || p->state == 4) {
            p->save.stuff[p->character].rune_near |= 1 << arg1;
        }
    }
}

s32 towerGetRuneNearStat(s32 arg0, s32 arg1) {
    s32 i;
    s32 end;
    Player *p;
    if (arg0 < 0) {
        arg0 = 0;
        end = 3;
    } else {
        end = arg0;
    }
    for (i = arg0; i <= end; i++) {
        p = &gPlayers[i];
        if (p->state != 0 && (p->save.stuff[p->character].rune_near & (1 << arg1))) {
            return 1;
        }
    }
    return 0;
}

void PlayerGiveRune(s32 arg0, s32 arg1) {
    s32 i;
    s32 end;
    Player *p;
    if (arg0 < 0) {
        arg0 = 0;
        end = 3;
    } else {
        end = arg0;
    }
    for (i = arg0; i <= end; i++) {
        p = &gPlayers[i];
        if (p->state == 1) {
            p->runes |= 1 << arg1;
        }
    }
}

s32 PlayerHasRune(s32 arg0, s32 arg1) {
    s32 i;
    s32 end;
    Player *p;
    s32 mask = 0;
    u16 bit;
    if (arg0 < 0) {
        arg0 = 0;
        end = 3;
    } else {
        end = arg0;
    }
    for (i = arg0; i <= end; i++) {
        p = &gPlayers[i];
        if (p->state != 0) {
            mask |= p->save.stuff[p->character].rune_stones | p->runes;
        }
    }
    if (arg1 < 0) {
        return (u16)mask;
    }
    if (arg1 > 14) {
        bit = arg1;
    } else {
        bit = 1 << arg1;
    }
    if (bit == (bit & (u16)mask)) {
        return 1;
    }
    return 0;
}

void PlayerGiveShard(s32 arg0, s32 arg1) {
    s32 i;
    s32 end;
    Player *p;
    if (arg0 < 0) {
        arg0 = 0;
        end = 3;
    } else {
        end = arg0;
    }
    for (i = arg0; i <= end; i++) {
        p = &gPlayers[i];
        if (p->state == 1 || p->state == 4) {
            p->shards |= 1 << arg1;
        }
    }
}

s32 PlayerHasShard(s32 arg0, s32 arg1) {
    s32 i;
    s32 end;
    Player *p;
    s32 mask = 0;
    u16 bit;
    if (arg0 < 0) {
        arg0 = 0;
        end = 3;
    } else {
        end = arg0;
    }
    for (i = arg0; i <= end; i++) {
        p = &gPlayers[i];
        if (p->state != 0) {
            mask |= p->save.stuff[p->character].rune_stones2 | p->shards;
        }
    }
    if (arg1 < 0) {
        return (u16)mask;
    }
    if (arg1 > 13) {
        bit = arg1;
    } else {
        bit = 1 << arg1;
    }
    if (bit == (bit & (u16)mask)) {
        return 1;
    }
    return 0;
}
#pragma pop
#pragma pop

/* ===== auto/text_800A2758.c ===== */
#pragma push
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void TowerNeedGargItemsMsg(s32 arg0, s32 arg1) {
    f32 *p = &tower_garg_mtime[arg1];
    if (*p < gGameTime) {
        ControllerMessageBox(arg0, FindStringMessageListSub_8001FC4C(0, "NeedGargItems"), arg1, -1);
        *p = 10.0 + gGameTime;
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_800A27DC.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void TowerNeedCrystalsMsg(s32 arg0, s32 arg1) {
    f32 *p = &tower_door_mtime[arg1];
    if (*p < gGameTime) {
        if (gDemoMode != 0) {
            ControllerMessageBox(arg0, FindStringMessageListSub_8001FC4C(0, "DemoClosed"), 0, -1);
        } else {
            ControllerMessageBox(arg0, FindStringMessageListSub_8001FC4C(0, "NeedCrystals"), arg1, -1);
        }
        *p = 10.0 + gGameTime;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800A2894.c ===== */
#pragma push



static inline void loadWizard_800A2894(void) {
    u8 *bss = (u8 *)tower_door_mtime;
    u32 h;

    if (sumner_wiz_node == 0 && (h = AtreeMatch(sGoodWizObj, "WIZARD", 0)) != 0) {
        *(s32 **)(bss + 0x5C) = AtreeInit(h, bss + 0x5C, 0, 0xC00880);
        sumner_wiz_node = MBNewNode(gSceneRoot, gIdentityMatrix, 1);
        MBNodeSetParent(**(s32 **)(bss + 0x5C), sumner_wiz_node);
    }
}

#pragma exceptions on
#pragma optimize_for_size on
void TowerCheckMessages(s32 arg0) {
    u8 *bss = (u8 *)tower_door_mtime;
    s32 i;
    s32 j;

    if (gCurWorldIdx != 13) {
        return;
    }
    if (gGameMode == 0x4010) {
        SumnerDoSpeech();
        if (sSumnerObj != 0) {
            if (AnimateATree(bss + 0xA4, sumner_anim_idx, sumner_anim_oneshot ? 2 : 0)) {
                if (++sumner_anim_idx > 2) {
                    sumner_anim_idx = 0;
                }
                sumner_anim_oneshot = 0;
            }
        }
        if (sumner_wiz_node != 0) {
            AnimateATree(bss + 0x5C, sumner_wiz_anim, 0);
        }
    }
    if (gScriptedCameraState != 0 || level_intro_state != 0) {
        return;
    }
    {
        s32 state = sumner_event_flag;

        switch (state) {
        case 0:
            break;
        case 10:
            if (gTriggerCameraHoldTimer < 250) {
                AudioTowerFX(2);
                sumner_event_flag++;
                break;
            }
        case 11:
            if (gTriggerCameraTimer <= 4 && gTriggerCameraHoldTimer <= 4) {
                u8 *obj;

                WindowCamActivate(1);
                sumner_event_showitem = FindExit(0x500);
                MBTreeSetAlpha(*(s32 *)(sumner_event_showitem + 0x64), 0xFF, 1);
                obj = (u8 *)FindWORLDOBJ("L1XPLIGHTRAY01");
                if (obj != NULL) {
                    MBTreeClearFlags(*(s32 *)(obj + 0x28), 2, 0);
                }
                sumner_event_shownode = *(s32 *)(obj + 0x28);
                MBTreeSetAlpha(sumner_event_shownode, 0xFF, 1);
                sumner_event_timer = 180;
                sumner_event_flag = 116;
                AudioTowerFX(11);
            }
            break;
        case 14:
            if (gTriggerCameraHoldTimer < 250) {
                AudioTowerFX(2);
                sumner_event_flag++;
                break;
            }
        case 15:
        case 16:
            if (gTriggerCameraTimer <= 4 && gTriggerCameraHoldTimer <= 4) {
                sumner_speech_time = 2.0f;
                sumner_speech_idx = state;
                sumner_speech_frame = 0;
                sumner_event_flag = 0;
                CaptionTextReset();
            }
            break;
        case 21:
            sumner_event_showitem = FindExit(0x600);
            MBTreeSetAlpha(*(s32 *)(sumner_event_showitem + 0x64), 0xFF, 1);
            if (gTriggerCameraTimer <= 4 && gTriggerCameraHoldTimer <= 4) {
                RuneCamActivate(0);
                sumner_event_shownode = 0;
                sumner_event_timer = 180;
                sumner_event_flag = 126;
            }
            break;
        case 20:
        case 22:
        case 24:
            if (gTriggerCameraHoldTimer < 250) {
                AudioTowerFX(1);
                sumner_event_flag++;
            }
            break;
        case 30:
        case 32:
            if (gTriggerCameraHoldTimer < 220) {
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
            if (gTriggerCameraTimer <= 4 && gTriggerCameraHoldTimer <= 4) {
                sumner_speech_time = 2.0f;
                sumner_speech_idx = state + 100;
                sumner_speech_frame = 0;
                sumner_event_flag = 0;
                CaptionTextReset();
            }
            break;
        case 31:
            if (gTriggerCameraTimer <= 4 && gTriggerCameraHoldTimer <= 4) {
                RuneCamActivate(2);
                ActivateSpecialTrigger(0xFF, 0);
                sumner_event_showitem = FindExit(0x803);
                MBTreeSetAlpha(*(s32 *)(sumner_event_showitem + 0x64), 0xFF, 1);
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

                sumner_event_timer -= gFrameTicks;
                if (sumner_event_timer <= 0) {
                    sumner_event_timer = 0;
                    sumner_event_flag -= 100;
                }
                alpha = sumner_event_timer * 255 / 180;
                MBTreeSetAlpha(sumner_event_shownode, alpha, 1);
                if (sumner_event_showitem != NULL) {
                    MBTreeSetAlpha(*(s32 *)(sumner_event_showitem + 0x64), alpha, 1);
                }
            }
            break;
        }
    }
    if (gTriggerCameraState != 0 || gGameBusy != 0 || lbl_80344A28 != 0) {
        return;
    }
    sumnerCheckLevelUp();
    if (arg0 != 0) {
        u16 trig;
        u16 prev = 0;
        u16 held = 0;
        u16 prev2 = 0;
        u16 held2 = 0;
        u16 trig2;
        u32 k;

        for (i = 0; i < 4; i++) {
            Player *p = &gPlayers[i];
            if (p->state != 0 && p->hidden_code != player_sumner_desc) {
                held |= p->runes;
                prev |= p->save_backup.stuff[p->character].rune_stones;
                p->save.stuff[p->character].rune_stones |= p->runes;
                p->save_backup.stuff[p->character].rune_stones |= p->runes;
            }
        }
        trig = held & (held ^ prev);
        for (k = 1; k < 9; k++) {
            if (trig & (1 << k)) {
                loadWizard_800A2894();
                sumner_speech_idx = k;
                sumner_speech_time = 3.0f;
                sumner_speech_frame = 0;
                DisablePlayerControls();
                sumner_wiz_anim = 0;
                CaptionTextReset();
                break;
            }
        }
        for (j = 0; j < 4; j++) {
            Player *p = &gPlayers[j];
            if (p->state != 0 && p->hidden_code != player_sumner_desc) {
                held2 |= p->shards;
                prev2 |= p->save_backup.stuff[p->character].rune_stones2;
                p->save.stuff[p->character].rune_stones2 |= p->shards;
                p->save_backup.stuff[p->character].rune_stones2 |= p->shards;
            }
        }
        trig2 = held2 & (held2 ^ prev2);
        for (j = 0; j < 13; j++) {
            if (trig2 & (1 << j)) {
                loadWizard_800A2894();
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
            if (gLevelBeatenWorld == 8 && gLevelBeatenLevel == 2 && !(prev2 & 0x1000)) {
                loadWizard_800A2894();
                sumner_speech_idx = 113;
                sumner_speech_time = 3.0f;
                sumner_speech_frame = 0;
                DisablePlayerControls();
                sumner_wiz_anim = 0;
                CaptionTextReset();
                gLevelBeatenWorld = -1;
                gLevelBeatenLevel = -1;
            }
            if ((prev2 & 0xFFF) == 0xFFF && (trig & 0x200)) {
                loadWizard_800A2894();
                sumner_speech_idx = 114;
                sumner_speech_time = 0.0f;
                SumnerSpeechEnd();
                DisablePlayerControls();
                sumner_wiz_anim = 0;
                CaptionTextReset();
            }
        }
    }
    if (gGameTime - tower_haveall_mtime < 3.0) {
        return;
    }
    {
        s32 best[3];
        s32 best2[8];
        s32 n;

        for (j = 0; j < 3; j++) {
            best[j] = 0;
            for (n = 0; n < 4; n++) {
                Player *p = &gPlayers[n];
                if (p->state != 0 && p->hidden_code != player_sumner_desc) {
                    s32 v = p->save.stuff[p->character].completion1[j];
                    s32 cur = best[j];
                    if (cur >= 0 && (v < 0 || v > cur)) {
                        best[j] = v;
                    }
                }
            }
            if (best[j] == garg_item_totals[j]) {
                s32 h = FindStringMessageListSub_8001FC4C(0, "UnlockSection");

                ControllerMessageBox(-1, h, j, AudioGargSpeech(j));
                for (n = 0; n < 4; n++) {
                    Player *p = &gPlayers[n];
                    if (p->save.stuff[p->character].completion1[j] == garg_item_totals[j]) {
                        p->save.stuff[p->character].completion1[j] = -1;
                        p->save_backup.stuff[p->character].completion1[j] = -1;
                    }
                }
                tower_haveall_mtime = gGameTime;
            }
        }
        for (j = 0; j < 8; j++) {
            if (tower_boss_req[j] != 0) {
                best2[j] = 0;
                for (n = 0; n < 4; n++) {
                    Player *p = &gPlayers[n];
                    if (p->state != 0 && p->hidden_code != player_sumner_desc) {
                        s32 v = p->save.stuff[p->character].completion2[j];
                        s32 cur = best2[j];
                        if (cur >= 0 && (v < 0 || v > cur)) {
                            best2[j] = v;
                        }
                    }
                }
                if (best2[j] == tower_boss_req[j]) {
                    s32 h = FindStringMessageListSub_8001FC4C(0, "UnlockLevel");

                    ControllerMessageBox(-1, h, j, AudioCrystalSpeech(j));
                    for (n = 0; n < 4; n++) {
                        Player *p = &gPlayers[n];
                        if (p->save.stuff[p->character].completion2[j] == tower_boss_req[j]) {
                            p->save.stuff[p->character].completion2[j] = -1;
                            p->save_backup.stuff[p->character].completion2[j] = -1;
                        }
                    }
                    tower_haveall_mtime = gGameTime;
                }
            }
        }
    }
}
#pragma optimize_for_size reset
#pragma exceptions reset
#pragma pop

/* ===== auto/text_800A3378.c ===== */
#pragma push
#pragma exceptions on
extern Effect Effects[];

static inline void ClearTimers(void) {
    s32 i;
    for (i = 0; i < 8; i++) {
        tower_door_mtime[i] = 0.0f;
    }
    for (i = 0; i < 3; i++) {
        tower_garg_mtime[i] = 0.0f;
    }
}

static inline s32 FindLevel(s32 v) {
    s32 i;
    for (i = 0; i < 14; i++) {
        if (v == crystal_order[i]) {
            return i;
        }
    }
    return 0;
}

static inline s32 ShardState(Player *p, s32 i, s32 v) {
    s32 x;
    if (p->state == 0) {
        return 0;
    }
    if (p->hidden_code == player_sumner_desc) {
        return 2;
    }
    x = p->save.stuff[p->character].completion2[i];
    if (x < 0) {
        return 2;
    }
    if (x == v) {
        return 1;
    }
    return 0;
}

static inline s32 ShardStateOf(s32 j, s32 i, s32 v) {
    Player *p = &gPlayers[j];
    s32 x;
    if (p->state == 0) {
        return 0;
    }
    if (p->hidden_code == player_sumner_desc) {
        return 2;
    }
    x = p->save.stuff[p->character].completion2[i];
    if (x < 0) {
        return 2;
    }
    if (x == v) {
        return 1;
    }
    return 0;
}

static inline s32 ItemStateAt(Player *p, s32 i) {
    s32 x;
    if (p->state == 0) {
        return 0;
    }
    if (p->hidden_code == player_sumner_desc) {
        return 2;
    }
    x = p->save.stuff[p->character].completion1[i];
    if (x < 0) {
        return 2;
    }
    if (x == max_garg_items[i]) {
        return 1;
    }
    return 0;
}

static inline s32 ItemStateOf(s32 j, s32 i) {
    Player *p = &gPlayers[j];
    s32 x;
    if (p->state == 0) {
        return 0;
    }
    if (p->hidden_code == player_sumner_desc) {
        return 2;
    }
    x = p->save.stuff[p->character].completion1[i];
    if (x < 0) {
        return 2;
    }
    if (x == max_garg_items[i]) {
        return 1;
    }
    return 0;
}

static inline s32 ItemStateV(s32 j, s32 i, s32 v) {
    Player *p = &gPlayers[j];
    s32 x;
    if (p->state == 0) {
        return 0;
    }
    if (p->hidden_code == player_sumner_desc) {
        return 2;
    }
    x = p->save.stuff[p->character].completion1[i];
    if (x < 0) {
        return 2;
    }
    if (x == v) {
        return 1;
    }
    return 0;
}

static inline void AwardItemsV(void) {
    s32 i;
    s32 j;
    s32 n;
    for (i = 0; i < 3; i++) {
        s32 v = max_garg_items[i];
        n = 0;
        for (j = 0; j < 4; j++) {
            if (gDemoMode != 0) {
                break;
            }
            if (ItemStateV(j, i, v) == 2) {
                break;
            }
            n++;
        }
        if (n < 4) {
            ActivateSpecialTrigger(i + 0x65, 1);
            if (i == 2) {
                ActivateSpecialTrigger(0x68, 1);
                ActivateSpecialTrigger(0xC7, 1);
            }
        }
    }
}

static inline s32 ItemState(Player *p, s32 i, s32 v) {
    s32 x;
    if (p->state == 0) {
        return 0;
    }
    if (p->hidden_code == player_sumner_desc) {
        return 2;
    }
    x = p->save.stuff[p->character].completion1[i];
    if (x < 0) {
        return 2;
    }
    if (x == v) {
        return 1;
    }
    return 0;
}

static inline void AwardItems2(void) {
    s32 i;
    s32 j;
    s32 n;
    for (i = 0; i < 3; i++) {
        s32 t = max_garg_items[i];
        n = 0;
        for (j = 0; j < 4; j++) {
            if (gDemoMode != 0) {
                break;
            }
            if (ItemState(&gPlayers[j], i, t) == 2) {
                break;
            }
            n++;
        }
        if (n < 4) {
            ActivateSpecialTrigger(i + 0x65, 1);
            if (i == 2) {
                ActivateSpecialTrigger(0x68, 1);
                ActivateSpecialTrigger(0xC7, 1);
            }
        }
    }
}

static inline void AwardAll(void) {
    s32 i;
    s32 j;
    s32 n;
    for (i = 0; i < 3; i++) {
        n = 0;
        for (j = 0; j < 4; j++) {
            if (gDemoMode != 0) {
                break;
            }
            if (ItemState(&gPlayers[j], i, max_garg_items[i]) == 2) {
                break;
            }
            n++;
        }
        if (n < 4) {
            ActivateSpecialTrigger(i + 0x65, 1);
            if (i == 2) {
                ActivateSpecialTrigger(0x68, 1);
                ActivateSpecialTrigger(0xC7, 1);
            }
        }
    }
    for (i = 0; i < 8; i++) {
        s32 t = tower_boss_req[i];
        s32 lv = crystal_order[i];
        if (t != 0) {
            n = 0;
            for (j = 0; j < 4; j++) {
                if (gDemoMode != 0 && (lv == 7 || lv == 10 || lv == 11)) {
                    break;
                }
                if (ShardState(&gPlayers[j], i, t) == 2) {
                    break;
                }
                n++;
            }
            if (n < 4) {
                ActivateSpecialTrigger(i, 1);
            }
        }
    }
}

static inline s32 CurLevel(void) {
    s32 i;
    if (tower_start_pos >= 0) {
        return tower_start_pos;
    }
    for (i = 0; i < 14; i++) {
        if (gLastRealmWorld == crystal_order[i]) {
            return i;
        }
    }
    return 0;
}

static inline u16 ShardMask(void) {
    s32 j;
    s32 m = 0;
    for (j = 0; j < 4; j++) {
        Player *p = &gPlayers[j];
        if (p->state != 0) {
            if (p->hidden_code == player_sumner_desc) {
                m = 0x7FE;
                break;
            }
            m |= p->save_backup.stuff[p->character].rune_stones;
        }
    }
    return m;
}

static inline u16 ItemMask(void) {
    s32 j;
    s32 m = 0;
    for (j = 0; j < 4; j++) {
        Player *p = &gPlayers[j];
        if (p->state != 0) {
            if (p->hidden_code == player_sumner_desc) {
                m = 0x1FFF;
            } else {
                m |= p->save_backup.stuff[p->character].rune_stones2;
            }
        }
    }
    return m;
}

static inline void PlaceSlot(animinfo *s) {
    s->starttime = gClockTime - 0.0333333333 * s->numframes;
    s->frame = s->numframes;
}

static inline s32 AddIcon(WorldObjView *obj, const char *name, void *info) {
    s32 h = InitCustomEffect(0, (char *)name, 0, 0);
    if (obj != NULL && h >= 0) {
        s32 idx = StartFXSub(h, info, 0x80000, 0x800, 0.0f);
        Effect *e;
        SfxSetParent(idx, gSceneRoot);
        e = &Effects[idx];
        PlaceSlot(&e->atree.animinfo);
        return idx;
    }
    return -1;
}

static inline void AddShardIcon(WorldObjView *obj, const char *name, void *info) {
    s32 h = InitCustomEffect(0, (char *)name, 0, 0);
    if (obj != NULL && h >= 0) {
        s32 idx = StartFXSub(h, info, 0x80000, 0x800, 0.0f);
        Effect *s;
        SfxSetParent(idx, gSceneRoot);
        s = &Effects[idx];
        PlaceSlot(&s->atree.animinfo);
        AtreeKillPsys(&s->atree);
    }
}

static inline void SpawnShardIcon(WorldObjView *obj, const char *name, void *info) {
    AddShardIcon(obj, name, info);
}
static inline void SpawnRuneIcon(WorldObjView *obj, const char *name, void *info) {
    AddIcon(obj, name, info);
}

static inline void AwardItems(void) {
    s32 i;
    s32 j;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 4; j++) {
            if (gDemoMode != 0) {
                break;
            }
            if (ItemStateOf(j, i) == 2) {
                break;
            }
        }
        if (j < 4) {
            ActivateSpecialTrigger(i + 0x65, 1);
            if (i == 2) {
                ActivateSpecialTrigger(0x68, 1);
                ActivateSpecialTrigger(0xC7, 1);
            }
        }
    }
}

static inline void AwardShards(void) {
    s32 i;
    s32 j;
    s32 n;
    for (i = 0; i < 8; i++) {
        s32 t = tower_boss_req[i];
        s32 lv = crystal_order[i];
        if (t != 0) {
            n = 0;
            for (j = 0; j < 4; j++) {
                if (gDemoMode != 0 && (lv == 7 || lv == 10 || lv == 11)) {
                    break;
                }
                if (ShardState(&gPlayers[j], i, t) == 2) {
                    break;
                }
                n++;
            }
            if (n < 4) {
                ActivateSpecialTrigger(i, 1);
            }
        }
    }
}

static inline void ShowShards2(u16 mask, void *info, void *buf) {
    if (mask != 0) {
        WorldObjView *obj = FindWORLDOBJ("L1WINDOWFRAME");
        if (obj != NULL) {
            s32 i;
            GetWorldMat(obj->nodeptr, buf, 0);
            for (i = 1; i < 9; i++) {
                if (mask & (1 << i)) {
                    sprintf(lbl_8028C2B4, "SHARD%d", i);
                    AddShardIcon(obj, lbl_8028C2B4, info);
                }
            }
        } else {
            ErrorPrintf("No object: WINDOWFRAME");
        }
    }
}

static inline void ShowShards(u16 mask, void *info, void *buf) {
    if (mask != 0) {
        WorldObjView *obj = FindWORLDOBJ("L1WINDOWFRAME");
        if (obj != NULL) {
            s32 i;
            GetWorldMat(obj->nodeptr, buf, 0);
            for (i = 1; i < 9; i++) {
                if (mask & (1 << i)) {
                    s32 h;
                    sprintf(lbl_8028C2B4, "SHARD%d", i);
                    h = InitCustomEffect(0, lbl_8028C2B4, 0, 0);
                    if (obj != NULL && h >= 0) {
                        s32 idx = StartFXSub(h, info, 0x80000, 0x800, 0.0f);
                        SfxSetParent(idx, gSceneRoot);
                        PlaceSlot(&Effects[idx].atree.animinfo);
                        AtreeKillPsys(&Effects[idx].atree);
                    }
                }
            }
        } else {
            ErrorPrintf("No object: WINDOWFRAME");
        }
    }
}

static inline void ShowRuneIcons(WorldObjView *obj, u16 mask, void *info) {
    s32 i;
    for (i = 0; i < 12; i++) {
        if (mask & (1 << i)) {
            s32 h;
            sprintf(lbl_8028C2B4, "RUNE%d", i + 1);
            h = InitCustomEffect(0, lbl_8028C2B4, 0, 0);
            if (obj != NULL && h >= 0) {
                s32 idx = StartFXSub(h, info, 0x80000, 0x800, 0.0f);
                SfxSetParent(idx, gSceneRoot);
                PlaceSlot(&Effects[idx].atree.animinfo);
            }
        }
    }
}

static inline void ShowRunes(WorldObjView *obj, u16 mask, void *info) {
    s32 k;
    for (k = 0; k < 12; k++) {
        if (mask & (1 << k)) {
            sprintf(lbl_8028C2B4, "RUNE%d", k + 1);
            AddIcon(obj, lbl_8028C2B4, info);
        }
    }
}

static inline s32 ShardBits(void) {
    s32 j;
    s32 m = 0;
    for (j = 0; j < 4; j++) {
        Player *p = &gPlayers[j];
        if (p->state != 0) {
            if (p->hidden_code == player_sumner_desc) {
                m = 0x7FE;
            } else {
                m |= p->save_backup.stuff[p->character].rune_stones;
            }
        }
    }
    return m;
}

static inline s32 ItemCount(s32 i) {
    s32 j;
    for (j = 0; j < 4; j++) {
        if (gDemoMode != 0) {
            break;
        }
        if (ItemStateOf(j, i) == 2) {
            break;
        }
    }
    return j;
}

static inline s32 ShardCount(s32 i, s32 t, s32 lv) {
    s32 j;
    for (j = 0; j < 4; j++) {
        if (gDemoMode != 0 && (lv == 7 || lv == 10 || lv == 11)) {
            break;
        }
        if (ShardState(&gPlayers[j], i, t) == 2) {
            break;
        }
    }
    return j;
}

#pragma optimize_for_size on
#pragma inline_depth(8)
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

    tower_enter_count++;
    sumner_hint_time = 0.0f;
    v = tower_start_pos;
    if (v >= 0) {
        level = v;
    } else {
        v = gLastRealmWorld;
        level = FindLevel(v);
    }
    SetPlayerStartPos(level);
    tower_start_pos = -1;
    tower_haveall_mtime = 1.0 + gGameTime;
    ClearTimers();

    {
        s32 k;
        for (k = 0; k < 3; k++) {
            for (j = 0; j < 4; j++) {
                if (gDemoMode != 0) {
                    break;
                }
                if (ItemStateOf(j, k) == 2) {
                    break;
                }
            }
            if (j < 4) {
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
            s32 t = tower_boss_req[k];
            s32 n;
            s32 lv = crystal_order[k];
            if (t != 0) {
                for (n = 0; n < 4; n++) {
                    if (gDemoMode != 0 && (lv == 7 || lv == 10 || lv == 11)) {
                        break;
                    }
                    if (ShardStateOf(n, k, t) == 2) {
                        break;
                    }
                }
                if (n < 4) {
                    ActivateSpecialTrigger(k, 1);
                }
            }
        }
    }

    m = 0;
    {
        s32 q;
        for (q = 0; q < 4; q++) {
            Player *p = &gPlayers[q];
            if (p->state != 0) {
                if (p->hidden_code == player_sumner_desc) {
                    m = 0x7FE;
                } else {
                    m |= p->save_backup.stuff[p->character].rune_stones;
                }
            }
        }
    }
    if ((u16)m != 0) {
        WorldObjView *obj = FindWORLDOBJ("L1WINDOWFRAME");
        if (obj != NULL) {
            GetWorldMat(obj->nodeptr, buf, 0);
            pinfo = info;
            for (i = 1; i < 9; i++) {
                if ((u16)m & (1 << i)) {
                    sprintf(lbl_8028C2B4, "SHARD%d", i);
                    SpawnShardIcon(obj, lbl_8028C2B4, pinfo);
                }
            }
        } else {
            ErrorPrintf("No object: WINDOWFRAME");
        }
    }
    if ((m & 0x1FE) != 0x1FE) {
        MBTreeSetFlags(FindWORLDOBJ("L1XPLIGHTRAY01")->nodeptr, 2, 0);
    }

    m = 0;
    for (j = 0; j < 4; j++) {
        Player *p = &gPlayers[j];
        if (p->state != 0) {
            if (p->hidden_code == player_sumner_desc) {
                m = 0x1FFF;
            } else {
                m |= p->save_backup.stuff[p->character].rune_stones2;
            }
        }
    }
    m = (u16)m;
    if (m != 0) {
        WorldObjView *obj;
        f = m & 0x1000;
        if (f != 0) {
            ActivateSpecialTrigger(0xFF, 1);
        }
        if ((obj = FindWORLDOBJ("L1RUNEPLACE")) != NULL) {
            GetWorldMat(obj->nodeptr, buf, 0);
            pinfo2 = info;
            {
                s32 q;
                for (q = 0; q < 12; q++) {
                    if (m & (1 << q)) {
                        sprintf(lbl_8028C2B4, "RUNE%d", q + 1);
                        SpawnRuneIcon(obj, lbl_8028C2B4, pinfo2);
                    }
                }
            }
        } else {
            ErrorPrintf("No object: RUNEPLACE");
        }
        obj = FindWORLDOBJ("L1RUNE13");
        if (obj != NULL) {
            if (f != 0) {
                GetWorldMat(obj->nodeptr, buf, 0);
                AddIcon(obj, "RUNE13", info);
            }
        } else {
            ErrorPrintf("No object: RUNE13");
        }
    }
    HideExits();
    TowerCheckMessages(1);
}
#pragma pop

/* ===== auto/text_800A3A90.c ===== */
#pragma push
/* Functions from 0x800A3A90 to 0x800A3B94, found by decomp-toolkit. */


#pragma push
#pragma optimize_for_size on
void sumnerUpdatePresence(void) {
    s32 i;
    s32 j;
    Player *p;

    if (tower_enter_count == 0) {
        gSumnerReady = 1;
        for (i = 0; i < 4; i++) {
            p = gPlayers + i;
            if (p->state != 0) {
                for (j = 0; j < 16; j++) {
                    if (p->save.atts[j].exp > 0) {
                        gSumnerReady = 0;
                    }
                }
            }
        }
    } else {
        gSumnerReady = 0;
    }
    if (gSumnerReady != 0) {
        sumner_appear_time = 0.0f;
    } else {
        sumner_appear_time = -1.0f;
    }
}

s32 GetWorldOrder(s32 arg0) {
    s32 i;

    for (i = 0; i < 14; i++) {
        if (arg0 == crystal_order[i]) {
            return i;
        }
    }
    return 0;
}
#pragma pop

s32 sumnerSpeechActive(void) {
    if (sumner_speech_time > 0.0f) {
        return 1;
    }
    return 0;
}
#pragma pop

/* ===== auto/text_800A3B94.c ===== */
#pragma push
typedef struct {
    u8 pad0[0x4C];
    s32 _pad4C[4];
    s32 *wiz_atree;
} SumnerBlockView_800A3B94;


static inline s32 showLine_800A3B94(s32 snd, s32 line, s32 time) {
    if (snd >= 0) {
        s32 y = time >> 1;
        return CaptionText(0, snd, line, y, 0x138);
    }
    return 1;
}

#pragma exceptions on
#pragma optimize_for_size on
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
    u8 *obj;
    s32 kind;
    s32 sp118;
    char buf[0x100];
    f32 pos[4];
    f32 scale;

    snd = -1;
    line = 0;
    flag = 0;
    if (sumner_speech_time <= 0.0f || gScriptedCameraState != 0 || level_intro_state != 0) {
        return;
    }
    if (sumner_delay > 0) {
        sumner_delay -= gFrameTicks;
        return;
    }
    if (sumner_pidx >= 0) {
        for (i = 0; i < 4; i++) {
            if (sLevelUp_800A3B94.levels[i] > 0) {
                flag = 1;
            }
        }
    }
    if (sumner_cam_active == 0) {
        u32 h;

        if (sumner_wiz_node == 0 && (h = AtreeMatch(sGoodWizObj, "WIZARD", 0)) != 0) {
            SumnerBlockView_800A3B94 *data = (SumnerBlockView_800A3B94 *)tower_door_mtime;

            data->wiz_atree = AtreeInit(h, &data->wiz_atree, 0, 0xC00880);
            sumner_wiz_node = MBNewNode(gSceneRoot, gIdentityMatrix, 1);
            MBNodeSetParent(*data->wiz_atree, sumner_wiz_node);
        }
        GetPlayerAvgPos(pos, 0, 0, 0);
        obj = FindClosestWaypoint(pos, 1, 100000.0f);
        if (obj != NULL) {
            kind = 0;
            CopyMat4(obj, sumner_wiz_node);
            if (flag != 0) {
                kind = 0;
            } else if (sumner_speech_idx >= 100) {
                kind = 2;
            } else if (sumner_speech_idx >= 0) {
                kind = 1;
            }
            SumnerCamActivate(kind, *(s16 *)(obj + 0x6A));
        }
        sumner_cam_active = 1;
    }
    for (i = 0, p = gPlayers; i < 4; i++, p++) {
        p->timer_idle1 = 0;
        p->timer_idle2 = 0;
    }
    sumner_speech_frame += gFrameTicks;
    time = i = sumner_speech_frame - 120;
    if (i >= 0) {
        if (sumner_pidx >= 0) {
            scale = 0.667f;
            while ((i = sumner_pidx) < 4) {
                if (sLevelUp_800A3B94.levels[i] > 0) {
                    char *name3;
                    s32 level;

                    p = &gPlayers[i];
                    fmt = GetScrollText(-1, 0x18, 0, &sp118);
                    name = GetStringText(0x16, p->class_id, 0);
                    name2 = GetStringText(0x17, p->character, 0);
                    level = p->level / 10;
                    if (p->level == 99) {
                        name3 = GetStringText(0x15, 0, 0);
                    } else {
                        name3 = GetStringListText(0, p->character, level >> 1, 0);
                    }
                    sprintf(buf, fmt, name, name2, p->level, name3);
                    done = CaptionTextSub(buf, 6, time >> 1, 0x138, scale);
                    if (sumner_plyr_sidx < 0) {
                        sumner_plyr_sidx = AudioGainedLevel(sumner_pidx, p->character, p->level);
                    }
                    if (sumner_plyr_fxidx < 0 && time >= 240) {
                        sumner_plyr_fxidx = StartLevelUpFX(0, p->class_id);
                        SfxSetParent(sumner_plyr_fxidx, (s32)p->node);
                    }
                    if (sumner_plyr_fxidx2 < 0 && time >= 270) {
                        sumner_plyr_fxidx2 = StartGemFX(0, gem_color[p->class_id]);
                        SfxSetParent(sumner_plyr_fxidx2, (s32)p->node);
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
            if (sumner_pidx == 4) {
                sumner_pidx = -1;
            }
        } else {
            if (sumner_speech_idx >= 100) {
                s32 n = sumner_speech_idx - 100;

                line = n;
                if (n < 13) {
                    snd = FindStringMessageListSub_8001FC4C(0, "NewRunes");
                    line = 0;
                    if (sumner_plyr_sidx < 1) {
                        AudioRuneSpeech(0);
                        sumner_plyr_sidx = 1;
                    }
                } else if (n == 13) {
                    snd = FindStringMessageListSub_8001FC4C(0, "Rune13No");
                    line = -1;
                } else if (n == 25) {
                    snd = FindStringMessageListSub_8001FC4C(0, "All12RunesNo");
                    line = -1;
                } else if (n == 26) {
                    snd = FindStringMessageListSub_8001FC4C(0, "All12RunesYes");
                    line = -1;
                } else if (n == 36) {
                    snd = FindStringMessageListSub_8001FC4C(0, "Rune13Yes");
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
                    snd = FindStringMessageListSub_8001FC4C(0, "NewShards");
                    if (sumner_plyr_sidx < 1) {
                        AudioShardSpeech(line);
                        sumner_plyr_sidx = 1;
                    }
                } else if (sumner_speech_idx == 15) {
                    snd = FindStringMessageListSub_8001FC4C(0, "MoreShards");
                    line = -1;
                } else if (sumner_speech_idx == 16) {
                    snd = FindStringMessageListSub_8001FC4C(0, "AllShards");
                    line = -1;
                }
                if (snd >= 0 && line == -1 && sumner_plyr_sidx < 2) {
                    AudioShardSpeech(n);
                    sumner_plyr_sidx = 2;
                }
            }
            if (showLine_800A3B94(snd, line, time)) {
                sumner_speech_time -= gClockFrameStep;
            }
            if (sumner_speech_time <= 0.0f) {
                SumnerSpeechEnd();
            }
        }
    }
}
#pragma optimize_for_size reset
#pragma exceptions reset
#pragma pop

/* ===== auto/text_800A4194.c ===== */
#pragma push
#pragma exceptions on
typedef struct {
    u8 pad0[0x2C];
    char name[0x30];
    u8 wiz_atree[4];
} SumnerBlockView_800A4194;

#pragma optimize_for_size on
void SumnerSpeechEnd(void) {
    SumnerBlockView_800A4194 *data = (SumnerBlockView_800A4194 *)tower_door_mtime;
    s32 n;
    void *obj;
    s32 h;
    u8 info[0x18];
    u8 buf[0x30];

    if (sumner_wiz_node != 0) {
        AtreeDelete(data->wiz_atree);
        sumner_wiz_node = MBRemoveNode(sumner_wiz_node, 1);
    }
    TriggerCameraEnd();
    sumner_cam_active = 0;
    EnablePlayerControls();
    n = sumner_speech_idx;
    if (n == 0x70) {
        if ((obj = FindWORLDOBJ("L1RUNE13")) != NULL) {
            GetWorldMat(*(s32 *)((u8 *)obj + 0x28), buf, 0);
            h = InitCustomEffect(0, "RUNE13", 0, 0);
            if (obj != NULL && h >= 0) {
                SfxSetParent(StartFXSub(h, info, 0x80000, 0x800, 0.0f), gSceneRoot);
            }
            RuneCamActivate(1);
            MBTreeSetAlpha(*(s32 *)((u8 *)FindExit(0x803) + 0x64), 0xFF, 1);
            if (PlayerHasShard(-1, 0x1FFF)) {
                sumner_event_flag = 0x1E;
            } else {
                sumner_event_flag = 0x20;
            }
        } else {
            ErrorPrintf("No object: RUNE13");
        }
    } else if (n >= 0x64) {
        n -= 0x64;
        if (n <= 0xE && (obj = FindWORLDOBJ("L1RUNEPLACE")) != NULL) {
            if (n < 0xD) {
                GetWorldMat(*(s32 *)((u8 *)obj + 0x28), buf, 0);
                sprintf(data->name, "RUNE%d", n + 1);
                h = InitCustomEffect(0, data->name, 0, 0);
                if (obj != NULL && h >= 0) {
                    SfxSetParent(StartFXSub(h, info, 0x80000, 0x800, 0.0f), gSceneRoot);
                }
                RuneCamActivate(0);
                AudioTowerFX(0x15);
            }
            if (PlayerHasRune(-1, 0x3FE) && PlayerHasShard(-1, 0xFFF)) {
                if (n < 0xD) {
                    sumner_event_flag = 0x14;
                } else if (!PlayerHasRune(-1, 0x7FE)) {
                    sumner_event_flag = 0x15;
                } else {
                    sumner_event_flag = 0;
                }
            } else if (PlayerHasShard(-1, 0xFFF)) {
                sumner_event_flag = 0x18;
            } else {
                sumner_event_flag = 0x16;
            }
            if (sumner_event_flag != 0) {
                MBTreeSetAlpha(*(s32 *)((u8 *)FindExit(0x600) + 0x64), 0xFF, 1);
            }
        } else if (n < 0xD) {
            ErrorPrintf("No object: RUNEPLACE");
        }
    } else if (n >= 0) {
        if (n < 9 && (obj = FindWORLDOBJ("L1WINDOWFRAME")) != NULL) {
            GetWorldMat(*(s32 *)((u8 *)obj + 0x28), buf, 0);
            sprintf(data->name, "SHARD%d", n);
            h = InitCustomEffect(0, data->name, 0, 0);
            if (obj != NULL && h >= 0) {
                SfxSetParent(StartFXSub(h, info, 0x80000, 0x800, 0.0f), gSceneRoot);
            }
            WindowCamActivate(0);
            if ((obj = FindWORLDOBJ("L1XPLIGHTRAY01")) != NULL) {
                MBTreeSetFlags(*(s32 *)((u8 *)obj + 0x28), 2, 0);
            }
            if (PlayerHasRune(-1, 0x1FE)) {
                MBTreeSetAlpha(*(s32 *)((u8 *)FindExit(0x500) + 0x64), 0xFF, 1);
                sumner_event_flag = 0xA;
                AudioTowerFX(0xA);
            } else {
                sumner_event_flag = 0xE;
                AudioTowerFX(0xE);
            }
        } else if (n < 9) {
            ErrorPrintf("No object: WINDOWFRAME");
        }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800A4548.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
s32 sumnerCheckLevelUp(void) {
    u8 *base = (u8 *)tower_door_mtime;
    s32 count = 0;
    s32 i;
    Player *p;
    s32 old;
    s32 *slot;
    s32 cur;
    u32 h;

    if (sumner_pidx < 0) {
        return 0;
    }
    if (sumner_speech_time > 0.0) {
        return 0;
    }
    p = gPlayers;
    for (i = 0; i < 4; i++, p++) {
        slot = (s32 *)(base + 0x4C) + i;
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
    if (sumner_wiz_node == 0 && (h = AtreeMatch(sGoodWizObj, "WIZARD", 0)) != 0) {
        *(s32 **)(base + 0x5C) = AtreeInit(h, base + 0x5C, 0, 0xC00880);
        sumner_wiz_node = MBNewNode(gSceneRoot, gIdentityMatrix, 1);
        MBNodeSetParent(**(s32 **)(base + 0x5C), sumner_wiz_node);
    }
    sumner_speech_frame = 0;
    sumner_speech_time = 0.5f;
    DisablePlayerControls();
    sumner_wiz_anim = 0;
    CaptionTextReset();
    return count;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800A4708.c ===== */
#pragma push
/* Functions from 0x800A4708 to 0x800A471C, found by decomp-toolkit. */

void SumnerHintsActivate(void) {
    sumner_anim_idx = 4;
    sumner_anim_oneshot = 1;
}
#pragma pop

/* ===== auto/text_800A471C.c ===== */
#pragma push
#pragma exceptions on
s32 SumnerAnimate(void) {
    if (0.0 == sumner_hint_time) {
        sumner_anim_idx = 3;
        sumner_anim_oneshot = 1;
        sumner_hint_time = 2.0 + gGameTime;
        return 0;
    }
    if (gGameTime < sumner_hint_time) {
        return 0;
    }
    HintMenu();
    sumner_hint_time = 0.0f;
    return 1;
}
#pragma pop

/* ===== auto/text_800A4798.c ===== */
#pragma push
/* Functions from 0x800A4798 to 0x800A47A8, found by decomp-toolkit. */

void SumnerEnd(void) {
        sSumnerObj = 0;
    sumner_wiz_node = 0;
}
#pragma pop

/* ===== auto/text_800A47A8.c ===== */
#pragma push
#pragma exceptions on

void SumnerInit(void) {
    u8 *base = (u8 *)tower_door_mtime;
    void *h;

    *(s32 **)(base + 0xA4) = AtreeInit(AtreeMatch(sGoodWizObj, "GWIZ", 0), base + 0xA4, 0, 0x800);
    sSumnerObj = MBNewNode(gSceneRoot, gIdentityMatrix, 1);
    MBNodeSetParent(**(s32 **)(base + 0xA4), sSumnerObj);
    if ((h = FindLookoutParam(0)) != 0) {
        CopyMat4(h, sSumnerObj);
    }
    sumner_anim_idx = 0;
    sumner_anim_oneshot = 0;
    sumner_wiz_node = 0;
    sumner_cam_active = 0;
    sumner_pidx = 0;
    sumner_plyr_fxidx = -1;
    sumner_plyr_fxidx2 = -1;
    sumner_plyr_sidx = -1;
    sumner_delay = 0x3C;
    sumner_speech_idx = -1;
    sumner_event_flag = 0;
}
#pragma pop
