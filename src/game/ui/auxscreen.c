/* game/ui/auxscreen.c: 0x80019090-0x8001a960 */
#include "types.h"
#include "game/gamemode.h"
#include "game/player.h"
#include "game/atree.h"

typedef struct AuxObj {
    u8 _pad00[0x30];
    f32 mat_pos[3];
} AuxObj;

/* The good-wizard model state (gGoodWiz), laid out right behind AuxScene. */
typedef struct AuxWiz {
    f32 worldmat[16];
    f32 attn_pos[3];
    u8 _pad4C[4];
    f32 coll_pos[3];
    u8 _pad5C[4];
    AuxObj *node;
    s32 flags;
    atree tree;
} AuxWiz;

/* View of the whole bss block: the map/caption statics below, then the wizard
 * state. */
typedef struct AuxScene {
    u8 pad0[0x4C0];
    char captionTail[0x588 - 0x4C0];
    AuxWiz wiz;
} AuxScene;





typedef struct MapPos {
    f32 x;
    f32 y;
} MapPos;

typedef struct MapPosList {
    MapPos start;
    MapPos pos[8];
} MapPosList;

/* Active level descriptor (gCurLevel). */
typedef struct AuxLevel {
    u8 _pad00[8];
    char name[0x2C];
    char movie[0x30];
    s32 audio;
    MapPosList *mapdata;
} AuxLevel;

typedef struct BlitPair {
    s32 a;
    s32 b;
} BlitPair;

extern Player gPlayers[4];
extern AuxLevel *gCurLevel;
extern BlitPair screen_quad_pos[];
extern f32 gBossPos[3];
extern char gIdentityMatrix[];

extern s32 good_wiz_enabled;
extern s32 good_wiz_exit_timer;
extern s32 gBossType;
extern s32 gFrameTicks;
extern s32 gClockStepTicks;
extern f32 gClockFrameStep;
extern f32 gGameTime;
extern s32 gCurWorldIdx;
extern void *sItemFile1Buf;
extern s32 gFxNodeRoot;
extern s32 gDeathLightFx;
extern s32 attract_skip;
extern s32 level_exit_code;
extern u64 gControllerButtons;
extern s32 gGameMode;
extern s32 gGameBusy;
extern s32 gLanguageId;
extern s32 sLastWorldLevel;


/* .bss */
static char sMapBuf[0x40];
static void *sBlit40[4];
static void *sBlit50[4];
static void *sBlit60[8];
static char sCaptionText[0x400];
static char sCaptionLine[0x108];
AuxWiz gGoodWiz;

/* .sdata */
s32 map_fade_a = 60;
s32 map_fade_b = 10;
s32 map_load_len = 210;
s32 map_load_step = 180;
s32 wiz_exit_min = 35;
s32 WizDelayGoldLeft = 600;
s32 WizDelayNoGold = 120;

/* .sbss */
s32 good_wiz_state;
s32 good_wiz_plyr_attn;
f32 good_wiz_yaw;
s32 good_wiz_speech_pause;
s32 good_wiz_speech_frame;
s32 good_wiz_speech_idx;
s32 good_wiz_alpha;
f32 good_wiz_timer;
s32 all_rune_stones;
s32 kill_gamemovie;
s32 movie_state;
s32 movieactive;
volatile s32 caption_timer;
s32 caption_page;
s32 caption_line;
s32 map_fade_alpha;
s32 map_fade_frame;
s32 map_load_state;
s32 map_load_delay;
s32 map_load_progress;
s32 map_load_timer;
s32 map_bg_blit;
void *map_route_blit;



s32 GetBossBeatFlag(s32);
s32 GetBossNumRunes(s32);
void *AtreeMatch(void *, char *, s32);
anode *AtreeInit(void *, atree *, s32, u32);
AuxObj *MBNewNode(s32, void *, s32);
void MBNodeSetParent(void *, void *);
void CopyMat4(void *, void *);
void add_target(void *);
void MBTreeSetAlpha(void *, s32, s32);
void AnimateATree(void *, s32, s32);
void AudioGoodWizard(s32, s32);
s32 IsGoldActive(void);
s32 sndFxUpdate(s32);
void SetSkinFX(void *, s32, f32, s32, s32);
f32 atan2(f32, f32);
void CreatePYRMatrix(void *, void *);
void UpdateObjWorldMat(void *);
s32 active_player_edge(s32);
void delete_map_blits(void);
void AudioStopSelect(void);
void AudioSelectReset(void);
void MBOX_ResetUnlockedModels(s32);
void PlayVQMovie(char *);
void MBRemoveBlit(void *);
void del_player_blits(s32);
s32 CaptionTextSub(char *, s32, s32, s32, f32);
s32 ScrollTextNum(s32, s32);
f32 GetScrollScale(s32, s32, s32);
char *GetScrollText(s32, s32, s32, s32 *);
char *strcpy(char *, const char *);
char *strcat(char *, const char *);
char *strchr(const char *, int);
s32 DrawNormalText(char *, s32, f32);
void DrawTextKeepScale(s32, s32, s32, s32, char *, f32);
void FontSetShadowColor(s32);
void DrawGlowText(s32, s32, char *, f32);
s32 AudioSysUpdate(s32);
s32 LoadGauntWorldDone(s32, s32);
void AudioMapDot(void);
void AudioEnterNextStage(void);
void AudioStopMusicB(void);
void AudioRegisterNameBanks(s32, s32);
void MBBlitSetAlpha(void *, s32);
void mbBlitCvtCoord(void *, f32);
void mbBlitInit3414(void *, s32);
void *MBCreateBlit(s32, s32, s32, s32, s32, s32);
void *MBNewBlit(char *, s32, s32);
s32 MBOX_FindTexture(char *, s32);
s32 MBOX_FindTexture_Sub(char *, s32, s32, s32, s32);
s32 LoadModel(char *, s32, s32, s32);
int sprintf(char *, char *, ...);
void AudioEmptyCb2(void);
void AllocMBMem(void);
void GameDataInit(s32, s32, s32);
void next_world(void);
s32 LoadGauntWorldStart(s32);
void setup_player_display(s32);
void MapMusicStart(void);
void calc_wizard_pos(f32 *);
s32 hide_rune_stones(void *);
s32 CaptionText(s32, s32, s32, s32, s32);
void calc_good_wiz_attn(s32, s32);

static inline void NextPage(void) {
    good_wiz_state++;
    good_wiz_speech_idx = 0;
    good_wiz_speech_frame = 0;
    good_wiz_speech_pause = 0;
}

static inline void freeHandle(void **p) {
    if (*p != NULL) {
        MBRemoveBlit(*p);
    }
    *p = NULL;
}

static inline MapPos *GetMapPos(s32 i) {
    return gCurLevel->mapdata != NULL ? &gCurLevel->mapdata->pos[i] : NULL;
}

static inline MapPos *GetStartPos(void) {
    MapPosList *list = gCurLevel->mapdata;
    return list != NULL ? &list->start : NULL;
}


#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void DoGoodWizard(void) {
    AuxScene *menu = (AuxScene *)sMapBuf;
    f32 pos[3];
    s32 unused[2];
    s32 mask;
    s32 rank;
    s32 mask2;
    s32 bits;
    s32 c;
    s32 level;
    s32 i;
    s32 id;
    s32 time;
    s32 line;
    s32 r;
    AuxObj **obj;

    mask2 = 0;
    mask = 0;
    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state == 1) {
            mask |= gPlayers[i].save.stuff[gPlayers[i].character].rune_stones2;
            mask2 |= gPlayers[i].save.stuff[gPlayers[i].character].rune_stones;
        }
    }
    bits = GetBossBeatFlag(gCurWorldIdx);
    c = GetBossNumRunes(gCurWorldIdx);
    if (bits == (bits & mask)) {
        if (c > 1) {
            rank = 3;
        } else {
            rank = 2;
        }
    } else if (mask & bits) {
        rank = 1;
    } else {
        rank = 0;
    }

    switch (good_wiz_state) {
    case 1:
        if (gBossType == 0x2A || gBossType == 0x2C) {
            good_wiz_timer = 10.0 + gGameTime;
        } else {
            good_wiz_timer = 5.0 + gGameTime;
        }
        good_wiz_state++;
    case 2:
        if (gGameTime >= good_wiz_timer) {
            good_wiz_state++;
        }
        break;
    case 3:
        menu->wiz.tree.root = AtreeInit(AtreeMatch(sItemFile1Buf, "WIZARD", 1), &menu->wiz.tree, 0, 0x881880);
        menu->wiz.tree.animinfo.repeat = 1;
        *(obj = &menu->wiz.node) = MBNewNode(gFxNodeRoot, gIdentityMatrix, 1);
        MBNodeSetParent(menu->wiz.tree.root->obj, menu->wiz.node);
        menu->wiz.flags = 0;
        if (gBossType == 0x2A || gBossType == 0x2B) {
            pos[0] = 0.0f;
            pos[1] = -12.0f;
            pos[2] = 6.0f;
        } else {
            calc_wizard_pos(pos);
            pos[1] += 3.0;
        }
        (*obj)->mat_pos[0] = pos[0];
        (*obj)->mat_pos[1] = pos[1];
        (*obj)->mat_pos[2] = pos[2];
        CopyMat4(*obj, menu->wiz.worldmat);
        menu->wiz.attn_pos[0] = (*obj)->mat_pos[0];
        menu->wiz.attn_pos[1] = (*obj)->mat_pos[1];
        menu->wiz.attn_pos[2] = (*obj)->mat_pos[2];
        menu->wiz.attn_pos[1] += 10.0;
        menu->wiz.coll_pos[0] = menu->wiz.attn_pos[0];
        menu->wiz.coll_pos[1] = menu->wiz.attn_pos[1];
        menu->wiz.coll_pos[2] = menu->wiz.attn_pos[2];
        if (gBossType < 0x2A) {
            add_target(menu->wiz.worldmat);
        }
        good_wiz_yaw = 0.0f;
        good_wiz_plyr_attn = gCurWorldIdx % 4;
        calc_good_wiz_attn(1, 1);
        all_rune_stones = 0;
        if (gBossType == 0x2A) {
            all_rune_stones = hide_rune_stones(menu->captionTail);
        }
        good_wiz_alpha = 0xFF;
        good_wiz_state++;
    case 4:
        if (good_wiz_alpha > 0) {
            good_wiz_alpha -= 4;
        }
        if (good_wiz_alpha < 0) {
            good_wiz_alpha = 0;
        }
        MBTreeSetAlpha(menu->wiz.tree.root->obj, good_wiz_alpha, 1);
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        if (good_wiz_alpha != 0) {
            break;
        }
        NextPage();
        if (gBossType >= 0x2A) {
            AudioGoodWizard(gBossType, all_rune_stones);
        } else {
            AudioGoodWizard(gBossType, 0);
        }
    case 5:
        line = good_wiz_speech_idx;
        good_wiz_speech_frame += gFrameTicks;
        if (line >= 0) {
            time = good_wiz_speech_frame >> 1;
            switch (gBossType) {
            case 0x23:
                id = 0x93;
                break;
            case 0x22:
                id = 0x94;
                break;
            case 0x24:
                id = 0x95;
                break;
            case 0x25:
                id = 0x96;
                break;
            case 0x29:
                id = 0x99;
                break;
            case 0x27:
                id = 0x97;
                break;
            case 0x28:
                id = 0x9A;
                break;
            case 0x26:
                id = 0x98;
                break;
            case 0x2A:
                id = 0x9F;
                break;
            case 0x2B:
                id = 0xA2;
                break;
            case 0x2C:
                id = 0xA3;
                break;
            default:
                id = -1;
                break;
            }
            if (id >= 0) {
                r = CaptionText(-1, id, line, time, 0x10);
                if (r > 0) {
                    if (good_wiz_speech_pause < 60) {
                        good_wiz_speech_pause += gFrameTicks;
                    } else {
                        good_wiz_speech_idx++;
                        good_wiz_speech_pause = 0;
                        good_wiz_speech_frame = 0;
                        calc_good_wiz_attn(0, 1);
                    }
                } else if (r < 0) {
                    good_wiz_speech_idx = -1;
                    good_wiz_timer = 0.5 + gGameTime;
                }
            } else {
                good_wiz_speech_idx = -1;
                good_wiz_timer = gGameTime;
            }
        } else if (gGameTime >= good_wiz_timer) {
            NextPage();
            if (gBossType < 0x2A) {
                AudioGoodWizard(gBossType, rank + 1);
            }
        }
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        break;
    case 6:
        line = good_wiz_speech_idx;
        good_wiz_speech_frame += gFrameTicks;
        if (line >= 0) {
            time = good_wiz_speech_frame >> 1;
            switch (gBossType) {
            case 0x22:
            case 0x23:
            case 0x24:
            case 0x25:
            case 0x26:
            case 0x27:
            case 0x28:
            case 0x29:
                if (rank == 0) {
                    id = 0x9B;
                } else if (rank == 1) {
                    id = 0x9C;
                } else if (rank == 2) {
                    id = 0x9D;
                } else {
                    id = 0x9E;
                }
                break;
            case 0x2A:
                if (all_rune_stones != 0) {
                    id = 0xA0;
                } else {
                    id = 0xA1;
                }
                break;
            default:
                id = -1;
                break;
            }
            if (id >= 0) {
                r = CaptionText(-1, id, line, time, 0x10);
                if (r > 0) {
                    if (good_wiz_speech_pause < 60) {
                        good_wiz_speech_pause += gFrameTicks;
                    } else {
                        good_wiz_speech_idx++;
                        good_wiz_speech_pause = 0;
                        good_wiz_speech_frame = 0;
                        calc_good_wiz_attn(0, 1);
                    }
                } else if (r < 0) {
                    good_wiz_speech_idx = -1;
                    good_wiz_timer = 1.0 + gGameTime;
                }
            } else {
                good_wiz_speech_idx = -1;
                good_wiz_timer = gGameTime;
            }
        } else if (gGameTime >= good_wiz_timer) {
            NextPage();
            time = gBossType;
            if (time < 0x2A) {
                id = 5;
                if ((mask2 & 0x3FE) == 0x3FE && mask == 0xFFF) {
                    id = 7;
                } else if ((mask2 & 0x1FE) == 0x1FE) {
                    id = 6;
                }
                AudioGoodWizard(time, id);
            }
        }
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        break;
    case 7:
        good_wiz_speech_frame += gFrameTicks;
        if (good_wiz_speech_idx >= 0) {
            good_wiz_speech_idx = -1;
            good_wiz_timer = gGameTime;
        } else if (gGameTime >= good_wiz_timer) {
            NextPage();
        }
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        break;
    case 8:
        if (IsGoldActive() != 0 || all_rune_stones != 0) {
            good_wiz_exit_timer = WizDelayGoldLeft;
        } else {
            good_wiz_exit_timer = WizDelayNoGold;
        }
        good_wiz_state++;
    case 9:
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        if (sndFxUpdate(1) == 0) {
            good_wiz_state++;
        }
        break;
    case 10:
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        if (good_wiz_exit_timer <= wiz_exit_min) {
            for (i = 0; i < 4; i++) {
                if (gPlayers[i].state == 1) {
                    SetSkinFX(&gPlayers[i].skinfx_timer, gDeathLightFx, 0.5f, 10, 1);
                }
            }
            good_wiz_state++;
        }
        break;
    case 11:
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        break;
    default:
        good_wiz_enabled = 0;
        break;
    }
    if (good_wiz_state >= 9 && IsGoldActive() == 0) {
        good_wiz_exit_timer = WizDelayNoGold < good_wiz_exit_timer ? WizDelayNoGold : good_wiz_exit_timer;
    }
}
#pragma pop

#pragma push
void StartGoodWizard(void) {
    extern s32 good_wiz_state;
    extern s32 good_wiz_enabled;
    good_wiz_state = 1;
    good_wiz_enabled = 1;
}
#pragma pop

#pragma push
#pragma optimize_for_size on
s32 hide_rune_stones(void *arg) {
    Player *p;
    s32 i;
    s32 j;
    s32 mask;
    s32 result;

    result = 1;
    mask = 0;
    for (i = 0; i < 4; i++) {
        p = &gPlayers[i];
        if (p->state == 1) {
            mask |= p->save.stuff[p->character].rune_stones2;
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 3; j++) {
            if (!(mask & (1 << (j + i * 3)))) {
                result = 0;
            }
        }
    }
    return result;
}
#pragma pop

#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void calc_good_wiz_attn(s32 arg0, s32 arg1) {
        f32 delta;
    f32 max;
    s32 i;
    f32 m[4];
    f32 v[3];
    f32 v2[4];
    Player *p;

    if (arg1 != 0 || good_wiz_plyr_attn < 0 || gPlayers[good_wiz_plyr_attn].state != 1) {
        for (i = 0; i < 4; i++) {
            if (++good_wiz_plyr_attn >= 4) {
                good_wiz_plyr_attn = 0;
            }
            if (gPlayers[good_wiz_plyr_attn].state == 1) {
                break;
            }
        }
        if (i == 4) {
            return;
        }
    }
    p = gPlayers;
    p += good_wiz_plyr_attn;
    delta = atan2(p->pos[0] - gGoodWiz.worldmat[12], p->pos[2] - gGoodWiz.worldmat[14]) - good_wiz_yaw;
    if (arg0 == 0) {
        max = 1.570796327 * gClockFrameStep;
        if (delta > max) {
            delta = max;
        }
        if (delta < -max) {
            delta = -max;
        }
    }
    good_wiz_yaw += delta;
    v[0] = 0.0f;
    v[1] = good_wiz_yaw;
    v[2] = 0.0f;
    CreatePYRMatrix(gGoodWiz.worldmat, v);
    UpdateObjWorldMat(gGoodWiz.worldmat);
}
#pragma pop

#pragma push
#pragma optimize_for_size on
void calc_wizard_pos(f32 *out) {
    f32 count = 1.0f;
    s32 i;

    out[0] = gBossPos[0];
    out[1] = gBossPos[1];
    out[2] = gBossPos[2];
    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state == 1 || gPlayers[i].state == 8) {
            out[0] += gPlayers[i].pos[0];
            out[1] += gPlayers[i].pos[1];
            out[2] += gPlayers[i].pos[2];
            if (1.0 == count) {
                out[1] = 2.0 * gPlayers[i].pos[1];
            }
            count += 1.0;
        }
    }
    for (i = 0; i < 3; i++) {
        f32 *o = &out[i];
        *o = *o / count;
    }
}
#pragma pop

#pragma push
s32 do_gamemovie(void) {
    if ((s32) movieactive == 0) {
        return movie_state;
    }
    if ((active_player_edge(0x02000000) != 0) && ((s32) movie_state == 1)) {
        kill_gamemovie = 1;
    }
    if ((s32) kill_gamemovie != 0) {
        movieactive = 0;
    }
    if ((s32) movieactive != 0) {
        movieactive = 0;
    }
    if ((s32) movieactive == 0) {
        return movie_state;
    }
    return 0;
}
#pragma pop

#pragma push
#pragma exceptions on
#pragma optimize_for_size on
s32 init_gamemovie(s32 arg0) {
    gGameMode = 0x400E;
    movieactive = 0;
    AudioStopSelect();
    AudioSelectReset();
    MBOX_ResetUnlockedModels(2);
    delete_map_blits();
    movie_state = 1;
    if (attract_skip == 0 && !(gControllerButtons & 0x10) && level_exit_code == 0) {
        if (arg0 == 0x2C) {
            PlayVQMovie("victory");
            movieactive = 0;
            movie_state = 2;
        } else if (arg0 == 0x2B) {
            PlayVQMovie("garm");
            movieactive = 0;
            movie_state = 2;
        } else if (gCurLevel->movie[0] != 0) {
            PlayVQMovie(gCurLevel->movie);
            movieactive = 0;
        }
    }
    kill_gamemovie = 0;
    return movieactive;
}
#pragma pop

#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void delete_map_blits(void) {
    s32 j;
    s32 i;

    for (i = 0; i < 4; i++) {
        if (sBlit40[i] != NULL) {
            MBRemoveBlit(sBlit40[i]);
            MBRemoveBlit(sBlit50[i]);
        }
        sBlit40[i] = NULL;
        sBlit50[i] = NULL;
    }
    freeHandle(&map_route_blit);
    for (i = 0; i < 8; i++) {
        freeHandle(&sBlit60[i]);
    }
    for (j = 0; j < 4; j++) {
        del_player_blits(j);
    }
}
#pragma pop

#pragma push
void CaptionTextReset(void) {
    caption_line = 0;
    caption_page = 0;
    caption_timer = 0x3C;
}
#pragma pop

#pragma push
#pragma exceptions on
s32 CaptionText(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4) {
    s32 sp1C;
    f32 scale;
    char *ptr;
    s32 n;
    s32 result;

    scale = 0.667f;
    if (arg2 >= 0) {
        caption_line = arg2;
        caption_page = 0;
    }
    ptr = GetScrollText(arg0, arg1, caption_line, &sp1C);
    scale *= GetScrollScale(arg0, arg1, caption_line);
    result = CaptionTextSub(ptr, sp1C, arg3, arg4, scale);
    if (result != 0 && arg2 < 0) {
        n = ScrollTextNum(arg0, arg1);
        if (caption_line + 1 < n) {
            caption_timer -= gClockStepTicks;
            if (caption_timer <= 0) {
                caption_line = caption_line + 1;
                caption_page = arg3;
                caption_timer = 60;
            }
            result = 0;
        }
    }
    return result;
}
#pragma pop

#pragma push
#pragma exceptions on
s32 CaptionTextSub(char *str, s32 font, s32 height, s32 y, f32 scale)
{
  s32 n = 0;
  s32 done = 0;
  char c;
  char *start;
  char *p;
  f32 lineh = 32.0f;
  f32 room = height - caption_page;
  f32 charw = 1.75f;
  if (str == ((void *) 0))
  {
    return -1;
  }
  if (room < 0.0)
  {
    room = 0.0f;
  }
  if (gLanguageId == 1)
  {
    charw = 5.5f;
  }
  lineh *= scale;
  sCaptionLine[0] = 0;
  strcpy(sCaptionText, str);
  p = sCaptionText;
  start = p;
  FontSetShadowColor(0);
  while ((gGameMode != 0x8002) && (room > 0.0))
  {
    char *q = p;
    c = *(q++);
    switch (c)
    {
      case '\r':
        room -= 30.0;
        sCaptionLine[n] = 0;
        if (room < 0.0f)
        {
          break;
        }
        sCaptionLine[0] = 0;
        n = 0;
        if ((*q) == '\n')
        {
          q++;
        }
        start = q;
        break;

      case '\n':
      case '\0':
        sCaptionLine[n] = 0;
        if (n > 0)
        {
          DrawTextKeepScale(0x100 - (DrawNormalText(sCaptionLine, font, scale) >> 1), y, font | 0x100, 0xFFFFFF, sCaptionLine, scale);
        }
        y = y + lineh;
        start = q;
        n = 0;
        sCaptionLine[0] = 0;
        break;

      case '\t':
        room -= 5.0;
        break;

      case ',':
      case '.':
        room -= 2.0f;

      default:
        room -= charw;
        sCaptionLine[n++] = c;
        break;
    }

    if (c == 0)
    {
      done = 1;
      break;
    }
    p = q;
  }

  sCaptionLine[n] = 0;
  if (n > 0)
  {
    char *nl = strchr(start, '\n');
    if (nl != ((void *) 0))
    {
      *nl = 0;
    }
    DrawTextKeepScale(0x100 - (DrawNormalText(start, font, scale) >> 1), y, font | 0x100, 0xFFFFFF, sCaptionLine, scale);
  }
  return done;
}
#pragma pop

#pragma push
#pragma exceptions on
#pragma optimize_for_size on
s32 do_mapscreen(s32 arg0) {
    s32 done = 1;
    s32 i;
    MapPos *pos;
    s32 t;
    s32 tex;
    s32 unused[2];

    switch (map_load_state) {
    case 0:
        if (arg0 == 0) {
            AudioEnterNextStage();
        }
        map_load_state++;
        break;
    case 1:
        if (map_load_delay != 0) {
            map_load_delay--;
        } else if (LoadGauntWorldDone(1, 0) != 0) {
            map_load_state++;
        }
        break;
    case 2:
        if (sndFxUpdate(10) == 0) {
            map_load_state++;
        }
        break;
    case 3:
        AudioRegisterNameBanks(gCurLevel->audio, 1);
        map_load_state++;
        break;
    case 4:
        if (AudioSysUpdate(10) == 0) {
            map_load_state++;
        }
        break;
    default:
        map_load_state = 0x63;
        break;
    }
    map_load_progress += gFrameTicks;
    if (arg0 == 0 && gCurLevel->mapdata != NULL) {
        for (i = 0; i < 8; i++) {
            pos = GetMapPos(i);
            if (pos == NULL || pos->x < 0.0f) {
                i = 8;
                break;
            }
            if (sBlit60[i] == NULL) {
                if (map_load_progress <= i * 30) {
                    break;
                }
                sprintf(sMapBuf, "dash_%s_%d", gCurLevel->name, i + 1);
                tex = MBOX_FindTexture_Sub(sMapBuf, 0, map_bg_blit, map_bg_blit, 1);
                sBlit60[i] = MBCreateBlit(0, tex, pos->x, pos->y, -1, -1);
                mbBlitCvtCoord(sBlit60[i], 64060.0f);
                AudioMapDot();
            }
        }
        if (map_route_blit != NULL && i == 8) {
            map_fade_frame += gFrameTicks;
            if (map_fade_frame > map_load_len) {
                t = map_fade_frame - map_load_len;
                if (t < map_load_step) {
                    done = 0;
                }
                map_fade_alpha = t * 4;
                map_fade_alpha = map_fade_alpha < 0 ? 0 : (map_fade_alpha > 255 ? 255 : map_fade_alpha);
                MBBlitSetAlpha(map_route_blit, map_fade_alpha);
                for (i = 0; i < 4; i++) {
                    MBBlitSetAlpha(sBlit50[i], 255 - map_fade_alpha);
                }
                if (map_fade_alpha == 255) {
                    DrawGlowText(0x154, 0x140, "Loading...", 1.0f);
                } else {
                    map_load_timer = 60;
                }
            } else {
                t = map_fade_frame % (map_fade_b + map_fade_a * 2);
                if (t > map_fade_a * 2) {
                    t = 0;
                } else if (t > map_fade_a) {
                    t = map_fade_a * 2 - t;
                }
                t = (t * 255 + map_fade_a - 1) / map_fade_a;
                t = t < 4 ? 4 : (t > 250 ? 250 : t);
                i = 255 - t;
                mbBlitInit3414(map_route_blit, 0);
                MBBlitSetAlpha(map_route_blit, i);
                map_load_timer = 60;
            }
        } else {
            map_load_timer = 60;
        }
    }
    map_load_timer -= gFrameTicks;
    if (gGameBusy == 0 && map_load_state == 0x63 && done && map_load_timer <= 0) {
        AudioStopMusicB();
        return 1;
    }
    return 0;
}
#pragma pop

#pragma push
#pragma exceptions on
#pragma optimize_for_size on
s32 init_mapscreen(s32 arg0, s32 arg1) {
    s32 i;
    s32 ret;
    s32 id;
    MapPos *pos;
    s32 unused[2];

    AudioEmptyCb2();
    MapMusicStart();
    next_world();
    id = sLastWorldLevel;
    gGameMode = 0x400F;
    GameDataInit(-2, 1, -1);
    for (i = 0; i < 4; i++) {
        setup_player_display(i);
    }
    ret = LoadGauntWorldStart(id);
    if (arg1 == 0 && gCurLevel->mapdata != NULL) {
        sprintf(sMapBuf, "maps/level%s", gCurLevel->name);
        map_bg_blit = LoadModel(sMapBuf, 0, 0, -1);
        for (i = 0; i < 4; i++) {
            sprintf(sMapBuf, "map_%s_%02d", gCurLevel->name, i);
            sBlit40[i] = MBNewBlit(sMapBuf, screen_quad_pos[i].a, screen_quad_pos[i].b);
            mbBlitCvtCoord(sBlit40[i], 64100.0f);
            sprintf(sMapBuf, "ldmap_%s_%02d", gCurLevel->name, i);
            sBlit50[i] = MBNewBlit(sMapBuf, screen_quad_pos[i].a, screen_quad_pos[i].b);
            mbBlitCvtCoord(sBlit50[i], 63950.0f);
            MBBlitSetAlpha(sBlit50[i], 0xFF);
        }
    } else {
        sBlit40[0] = MBCreateBlit(0, MBOX_FindTexture("TRANSITION_SCREEN", 0), 0, 0, 0x200, 0x140);
        mbBlitCvtCoord(sBlit40[0], 64100.0f);
        sBlit40[3] = 0;
        sBlit40[2] = 0;
        sBlit40[1] = 0;
        sBlit50[3] = 0;
        sBlit50[2] = 0;
        sBlit50[1] = 0;
        sBlit50[0] = 0;
    }
    map_load_timer = arg0;
    map_load_progress = 0;
    map_load_delay = 2;
    map_load_state = 0;
    map_route_blit = 0;
    map_fade_frame = 0;
    map_fade_alpha = 0;
    pos = GetStartPos();
    if (arg1 == 0 && pos != NULL && pos->x >= 0.0f) {
        sprintf(sMapBuf, "map_%s", gCurLevel->name);
        strcat(sMapBuf, "glow");
        map_route_blit = MBNewBlit(sMapBuf, pos->x, pos->y);
        if ((void *)map_route_blit != NULL) {
            mbBlitInit3414(map_route_blit, 1);
        }
        MBBlitSetAlpha(map_route_blit, 0xFF);
        mbBlitCvtCoord(map_route_blit, 64080.0f);
    }
    for (i = 0; i < 8; i++) {
        sBlit60[i] = 0;
    }
    AllocMBMem();
    return ret;
}
#pragma pop
