/* game/ui/auxscreen.c: 0x80019090-0x8001a960 */
#include "types.h"
#include "game/ui/auxscreen.h"
#include "game/gamemode.h"
#include "game/game/player.h"
#include "game/atree.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/main.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_blit.h"
#include "game/anim/atree.h"
#include "game/audio/audio.h"
#include "game/sound/sounds.h"
#include "game/world/glue.h"
#include "game/world/camera.h"
#include "game/world/gauntworld.h"
#include "game/world/items.h"
#include "game/sfx/sfx.h"
#include "game/game/clock.h"
#include "game/game/controls.h"
#include "game/boss/boss.h"
#include "game/movie/movieplayer.h"
#include "game/ui/btext.h"
#include "game/ui/options.h"
#include "game/ui/attract.h"
#include "game/ui/select.h"
#include "game/game/gamemain.h"
#include "game/crt/vsprintf.h"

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





/* .bss. Xbox auxscreen.obj names, by use in the retail Xbox XBE (its .bss is
 * the PDB's minus 0x108 here): tbuf 0x40 takes the init_mapscreen sprintf
 * names; mapblit gets the "map_%s_%02d" blits and mapblit2 the "ldmap_%s_%02d"
 * ones (0x68 apart, as in the PDB); textbuf (strcpy) and tempbuf (line
 * buffer) are CaptionTextSub's. Xbox tempbuf is 0x40, GC's is 0x108. */
static char tbuf[0x40];
static void *mapblit[4];
static void *mapblit2[4];
static void *map_dash_blit[8];
static char textbuf[0x400];
static char tempbuf[0x108];
AuxWiz gGoodWiz;

/* .sdata: Xbox auxscreen.obj names in the same order (glow pulse fade/hold, glow time,
 * map2 crossfade time, wizard exit time). */
s32 mapglow_fade = 60;
s32 mapglow_fade_hold = 10;
s32 mapglow_tottime = 210;
s32 map2_tottime = 180;
s32 EXIT_SKIN_TIME = 35;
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
s32 mapmodel;
void *map_glow_blit;



f32 atan2(f32, f32);
void delete_map_blits(void);
s32 CaptionTextSub(char *, s32, s32, s32, f32);
char *strcpy(char *, const char *);
char *strcat(char *, const char *);
char *strchr(const char *, int);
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
    return gCurLevel->mapdata != NULL ? &((MapPosList *)gCurLevel->mapdata)->pos[i] : NULL;
}

static inline MapPos *GetStartPos(void) {
    MapPosList *list = (MapPosList *)gCurLevel->mapdata;
    MapPos *ret = list != NULL ? &list->start : NULL;
    return ret;
}


static inline s32 GoodWizSpeechRank(s32 boss, s32 rank) {
    s32 id;

    switch (boss) {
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
    return id;
}

void DoGoodWizard(void) {
    AuxScene *menu = (AuxScene *)tbuf;
    f32 pos[3];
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
        menu->wiz.tree.root = AtreeInit(AtreeMatch((atreelist *)sItemFile1Buf, "WIZARD", 1), &menu->wiz.tree, 0, 0x881880);
        menu->wiz.tree.animinfo.repeat = 1;
        *(obj = &menu->wiz.node) = (void *)MBNewNode(gFxNodeRoot, gIdentityMatrix, 1);
        MBNodeSetParent((mbnode *)menu->wiz.tree.root->obj, (mbnode *)menu->wiz.node);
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
        CopyMat4((f32 *)*obj, (f32 *)menu->wiz.worldmat);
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
            id = GoodWizSpeechRank(gBossType, rank);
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
        if (AudioStillPlaying(1) == 0) {
            good_wiz_state++;
        }
        break;
    case 10:
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        if (good_wiz_exit_timer <= EXIT_SKIN_TIME) {
            for (i = 0; i < 4; i++) {
                if (gPlayers[i].state == 1) {
                    SetSkinFX(&gPlayers[i].skinfx, gDeathLightFx, 10, 1, 0.5f);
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

void StartGoodWizard(void) {
    good_wiz_state = 1;
    good_wiz_enabled = 1;
}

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

void calc_good_wiz_attn(s32 snap, s32 next) {
    f32 delta;
    f32 max;
    s32 i;
    f32 pad[4];
    f32 v[3];
    f32 d[3];
    Player *p;

    if (next != 0 || good_wiz_plyr_attn < 0 || gPlayers[good_wiz_plyr_attn].state != 1) {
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
    d[0] = p->pos[0] - gGoodWiz.worldmat[12];
    d[1] = p->pos[1] - gGoodWiz.worldmat[13];
    d[2] = p->pos[2] - gGoodWiz.worldmat[14];
    delta = atan2(d[0], d[2]) - good_wiz_yaw;
    if (snap == 0) {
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
    UpdateObjWorldMat((OBJGRP*)gGoodWiz.worldmat);
}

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

s32 init_gamemovie(s32 event) {
    gGameMode = 0x400E;
    movieactive = 0;
    AudioStopSelect();
    AudioSelectReset();
    MBOX_ResetUnlockedModels(2);
    delete_map_blits();
    movie_state = 1;
    if (attract_skip == 0 && !(AuxLevels & 0x10) && level_exit_code == 0) {
        if (event == 0x2C) {
            PlayVQMovie("victory");
            movieactive = 0;
            movie_state = 2;
        } else if (event == 0x2B) {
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

void delete_map_blits(void) {
    s32 j;
    s32 i;

    for (i = 0; i < 4; i++) {
        if (mapblit[i] != NULL) {
            MBRemoveBlit(mapblit[i]);
            MBRemoveBlit(mapblit2[i]);
        }
        mapblit[i] = NULL;
        mapblit2[i] = NULL;
    }
    freeHandle(&map_glow_blit);
    for (i = 0; i < 8; i++) {
        freeHandle(&map_dash_blit[i]);
    }
    for (j = 0; j < 4; j++) {
        del_player_blits(j);
    }
}

void CaptionTextReset(void) {
    caption_line = 0;
    caption_page = 0;
    caption_timer = 0x3C;
}

s32 CaptionText(s32 list, s32 msg, s32 line, s32 time, s32 y) {
    s32 msgFont;
    f32 scale;
    char *ptr;
    s32 n;
    s32 result;

    scale = 0.667f;
    if (line >= 0) {
        caption_line = line;
        caption_page = 0;
    }
    ptr = GetScrollText(list, msg, caption_line, &msgFont);
    scale *= GetScrollScale(list, msg, caption_line);
    result = CaptionTextSub(ptr, msgFont, time, y, scale);
    if (result != 0 && line < 0) {
        n = ScrollTextNum(list, msg);
        if (caption_line + 1 < n) {
            caption_timer -= gClockStepTicks;
            if (caption_timer <= 0) {
                caption_line = caption_line + 1;
                caption_page = time;
                caption_timer = 60;
            }
            result = 0;
        }
    }
    return result;
}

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
  tempbuf[0] = 0;
  strcpy(textbuf, str);
  p = textbuf;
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
        tempbuf[n] = 0;
        if (room < 0.0f)
        {
          break;
        }
        tempbuf[0] = 0;
        n = 0;
        if ((*q) == '\n')
        {
          q++;
        }
        start = q;
        break;

      case '\n':
      case '\0':
        tempbuf[n] = 0;
        if (n > 0)
        {
          DrawTextKeepScale(0x100 - (DrawNormalText(tempbuf, font, scale) >> 1), y, font | 0x100, 0xFFFFFF, scale, tempbuf);
        }
        y = y + lineh;
        start = q;
        n = 0;
        tempbuf[0] = 0;
        break;

      case '\t':
        room -= 5.0;
        break;

      case ',':
      case '.':
        room -= 2.0f;

      default:
        room -= charw;
        tempbuf[n++] = c;
        break;
    }

    if (c == 0)
    {
      done = 1;
      break;
    }
    p = q;
  }

  tempbuf[n] = 0;
  if (n > 0)
  {
    char *nl = strchr(start, '\n');
    if (nl != ((void *) 0))
    {
      *nl = 0;
    }
    DrawTextKeepScale(0x100 - (DrawNormalText(start, font, scale) >> 1), y, font | 0x100, 0xFFFFFF, scale, tempbuf);
  }
  return done;
}

static inline s32 ClampInt(s32 v, s32 lo, s32 hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

s32 do_mapscreen(s32 noMap) {
    s32 done = 1;
    s32 i;
    MapPos *pos;
    s32 t;
    s32 tex;

    switch (map_load_state) {
    case 0:
        if (noMap == 0) {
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
        if (AudioStillPlaying(10) == 0) {
            map_load_state++;
        }
        break;
    case 3:
        AudioRegisterNameBanks((char *)gCurLevel->audio, 1);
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
    if (noMap == 0 && gCurLevel->mapdata != NULL) {
        for (i = 0; i < 8; i++) {
            pos = GetMapPos(i);
            if (pos == NULL || pos->x < 0.0f) {
                i = 8;
                break;
            }
            if (map_dash_blit[i] == NULL) {
                if (map_load_progress <= i * 30) {
                    break;
                }
                sprintf(tbuf, "dash_%s_%d", gCurLevel->name, i + 1);
                tex = MBOX_FindTexture_Sub(tbuf, 0, mapmodel, mapmodel, 1);
                map_dash_blit[i] = MBCreateBlit(0, tex, pos->x, pos->y, -1, -1);
                MBBlitSetZ(map_dash_blit[i], 64060.0f);
                AudioMapDot();
            }
        }
        if (map_glow_blit != NULL && i == 8) {
            map_fade_frame += gFrameTicks;
            if (map_fade_frame > mapglow_tottime) {
                t = map_fade_frame - mapglow_tottime;
                if (t < map2_tottime) {
                    done = 0;
                }
                map_fade_alpha = t * 4;
                map_fade_alpha = ClampInt(map_fade_alpha, 0, 255);
                MBBlitSetAlpha(map_glow_blit, map_fade_alpha);
                for (i = 0; i < 4; i++) {
                    MBBlitSetAlpha(mapblit2[i], 255 - map_fade_alpha);
                }
                if (map_fade_alpha == 255) {
                    DrawGlowText(1.0f, 0x154, 0x140, "Loading...");
                } else {
                    map_load_timer = 60;
                }
            } else {
                t = map_fade_frame % (mapglow_fade_hold + mapglow_fade * 2);
                if (t > mapglow_fade * 2) {
                    t = 0;
                } else if (t > mapglow_fade) {
                    t = mapglow_fade * 2 - t;
                }
                t = (t * 255 + mapglow_fade - 1) / mapglow_fade;
                t = t < 4 ? 4 : (t > 250 ? 250 : t);
                i = 255 - t;
                MBBlitSetHide(map_glow_blit, 0);
                MBBlitSetAlpha(map_glow_blit, i);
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

s32 init_mapscreen(s32 loadTime, s32 noMap) {
    s32 i;
    s32 ret;
    s32 id;
    MapPos *pos;

    AudioGameVolume();
    MapMusicStart();
    next_world();
    id = sLastWorldLevel;
    gGameMode = 0x400F;
    GameDataInit(-2, 1, -1);
    for (i = 0; i < 4; i++) {
        setup_player_display(i);
    }
    ret = LoadGauntWorldStart(id);
    if (noMap == 0 && gCurLevel->mapdata != NULL) {
        sprintf(tbuf, "maps/level%s", gCurLevel->name);
        mapmodel = LoadModel(tbuf, 0, 0, -1);
        for (i = 0; i < 4; i++) {
            sprintf(tbuf, "map_%s_%02d", gCurLevel->name, i);
            mapblit[i] = MBOX_NewBlit(tbuf, screen_quad_pos[i].x, screen_quad_pos[i].y);
            MBBlitSetZ(mapblit[i], 64100.0f);
            sprintf(tbuf, "ldmap_%s_%02d", gCurLevel->name, i);
            mapblit2[i] = MBOX_NewBlit(tbuf, screen_quad_pos[i].x, screen_quad_pos[i].y);
            MBBlitSetZ(mapblit2[i], 63950.0f);
            MBBlitSetAlpha(mapblit2[i], 0xFF);
        }
    } else {
        mapblit[0] = MBCreateBlit(0, MBOX_FindTexture("TRANSITION_SCREEN", 0), 0, 0, 0x200, 0x140);
        MBBlitSetZ(mapblit[0], 64100.0f);
        mapblit[3] = 0;
        mapblit[2] = 0;
        mapblit[1] = 0;
        mapblit2[3] = 0;
        mapblit2[2] = 0;
        mapblit2[1] = 0;
        mapblit2[0] = 0;
    }
    map_load_timer = loadTime;
    map_load_progress = 0;
    map_load_delay = 2;
    map_load_state = 0;
    map_glow_blit = 0;
    map_fade_frame = 0;
    map_fade_alpha = 0;
    pos = GetStartPos();
    if (noMap == 0 && pos != NULL && pos->x >= 0.0f) {
        sprintf(tbuf, "map_%s", gCurLevel->name);
        strcat(tbuf, "glow");
        map_glow_blit = MBOX_NewBlit(tbuf, pos->x, pos->y);
        if ((void *)map_glow_blit != NULL) {
            MBBlitSetHide(map_glow_blit, 1);
        }
        MBBlitSetAlpha(map_glow_blit, 0xFF);
        MBBlitSetZ(map_glow_blit, 64080.0f);
    }
    for (i = 0; i < 8; i++) {
        map_dash_blit[i] = 0;
    }
    AllocMBMem();
    return ret;
}
