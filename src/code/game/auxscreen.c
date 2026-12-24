/* code/game/auxscreen.c: 0x80019090-0x8001a960 */
#include "types.h"
#include "code/game/auxscreen.h"
#include "game/gamemode.h"
#include "code/game/player.h"
#include "game/atree.h"
#include "code/mb/ml_fmath.h"
#include "code/game/main.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_blit.h"
#include "code/game/atree.h"
#include "code/game/audio.h"
#include "code/game/sounds.h"
#include "code/game/glue.h"
#include "code/game/camera.h"
#include "code/game/gauntworld.h"
#include "code/game/items.h"
#include "code/game/sfx.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/boss.h"
#include "gc/movieplayer.h"
#ifdef PLATFORM_PC
#include "../../../port/host/net_game.h"
#endif
#include "code/game/btext.h"
#include "code/game/options.h"
#include "code/game/attract.h"
#include "code/game/select.h"
#include "code/game/gamemain.h"
#include "code/game/gamedefs.h"
#include "code/mb/vsprintf.h"
#include "game/libc.h"

/* attract.c; not in attract.h because gamemain.c has its own static screenblitxy */
extern ScreenQuadPos screenblitxy[4];

/* View of the whole bss block: the map/caption statics below (same order and
 * sizes as in symbols.txt), then the wizard state. DoGoodWizard passes
 * hide_rune_stones the address tempbuf + 0x40; hide_rune_stones ignores it. */
typedef struct AuxScene {
    char tbuf[0x40];
    void *mapblit[4];
    void *mapblit2[4];
    void *map_dash_blit[8];
    char textbuf[0x400];
    char tempbuf[0x108];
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
/* AuxScene views these as one block: GC_ORDERED_BSS keeps that layout on the PC. */
GC_ORDERED_BSS(gdlaux, 01) static char tbuf[0x40];
GC_ORDERED_BSS(gdlaux, 02) static void *mapblit[4];
GC_ORDERED_BSS(gdlaux, 03) static void *mapblit2[4];
GC_ORDERED_BSS(gdlaux, 04) static void *map_dash_blit[8];
GC_ORDERED_BSS(gdlaux, 05) static char textbuf[0x400];
GC_ORDERED_BSS(gdlaux, 06) static char tempbuf[0x108];
GC_ORDERED_BSS(gdlaux, 07) AuxWiz gGoodWiz;
#ifdef PLATFORM_PC
void OSPanic(const char* file, int line, const char* msg, ...);
__attribute__((constructor)) static void pc_check_aux_block(void) {
    if (!GC_AT_OFFSET(tbuf, offsetof(AuxScene, wiz), &gGoodWiz))
        OSPanic("auxscreen.c", 0, "auxscreen block layout differs from the GameCube");
}
#endif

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
s32 GoodWizard;
s32 good_wiz_plyr_attn;
f32 good_wiz_yaw;
s32 good_wiz_speech_pause;
s32 good_wiz_speech_frame;
s32 good_wiz_speech_idx;
s32 good_wiz_alpha;
f32 good_wiz_timer;
s32 all_rune_stones;
s32 kill_gamemovie;
s32 movietype;
s32 movieactive;
s32 caption_delay;
s32 caption_startframe;
s32 caption_msgidx;
s32 map2_alpha;
s32 map_glow_timer;
s32 maploaddone;
s32 maploaddelay;
s32 maptime;
s32 maptimeleft;
s32 mapmodel;
void *map_glow_blit;

/* MSL string.c; game/libc.h does not declare them. */

void delete_map_blits(void);
s32 CaptionTextSub(char *, s32, s32, s32, f32);
void calc_wizard_pos(f32 *);
s32 hide_rune_stones(void *);
s32 CaptionText(s32, s32, s32, s32, s32);
void calc_good_wiz_attn(s32, s32);

static inline void NextPage(void) {
    GoodWizard++;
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
    return level_data->mapdata != NULL ? &((MapPosList *)level_data->mapdata)->pos[i] : NULL;
}

static inline MapPos *GetStartPos(void) {
    MapPosList *list = (MapPosList *)level_data->mapdata;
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
    f32 tpos[3];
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
    mbnode **obj;

    mask2 = 0;
    mask = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].state == 1) {
            mask |= players[i].save.stuff[players[i].character].runes;
            mask2 |= players[i].save.stuff[players[i].character].shards;
        }
    }
    bits = GetBossRunes(CurWorld);
    c = GetBossNumRunes(CurWorld);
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

    switch (GoodWizard) {
    case 1:
        if (BossType == 0x2A || BossType == 0x2C) {
            good_wiz_timer = 10.0 + Time;
        } else {
            good_wiz_timer = 5.0 + Time;
        }
        GoodWizard++;
    case 2:
        if (Time >= good_wiz_timer) {
            GoodWizard++;
        }
        break;
    case 3:
        menu->wiz.tree.root = AtreeInit(AtreeMatch(item_anim2, "WIZARD", 1), &menu->wiz.tree, 0, 0x881880);
        menu->wiz.tree.animinfo.repeat = 1;
        *(obj = &menu->wiz.node) = (void *)MBNewNode(SfxParentNode, unitmat, 1);
        MBNodeSetParent(menu->wiz.tree.root->node, menu->wiz.node);
        menu->wiz.flags = 0;
        if (BossType == 0x2A || BossType == 0x2B) {
            tpos[0] = 0.0f;
            tpos[1] = -12.0f;
            tpos[2] = 6.0f;
        } else {
            calc_wizard_pos(tpos);
            tpos[1] += 3.0;
        }
        (*obj)->mat[3][0] = tpos[0];
        (*obj)->mat[3][1] = tpos[1];
        (*obj)->mat[3][2] = tpos[2];
        CopyMat4((f32 *)*obj, menu->wiz.worldmat);
        menu->wiz.attn_pos[0] = (*obj)->mat[3][0];
        menu->wiz.attn_pos[1] = (*obj)->mat[3][1];
        menu->wiz.attn_pos[2] = (*obj)->mat[3][2];
        menu->wiz.attn_pos[1] += 10.0;
        menu->wiz.coll_pos[0] = menu->wiz.attn_pos[0];
        menu->wiz.coll_pos[1] = menu->wiz.attn_pos[1];
        menu->wiz.coll_pos[2] = menu->wiz.attn_pos[2];
        if (BossType < 0x2A) {
            add_target(menu->wiz.worldmat);
        }
        good_wiz_yaw = 0.0f;
        good_wiz_plyr_attn = CurWorld % 4;
        calc_good_wiz_attn(1, 1);
        all_rune_stones = 0;
        if (BossType == 0x2A) {
            all_rune_stones = hide_rune_stones(&menu->tempbuf[0x40]);
        }
        good_wiz_alpha = 0xFF;
        GoodWizard++;
    case 4:
        if (good_wiz_alpha > 0) {
            good_wiz_alpha -= 4;
        }
        if (good_wiz_alpha < 0) {
            good_wiz_alpha = 0;
        }
        MBTreeSetAlpha(menu->wiz.tree.root->node, good_wiz_alpha, 1);
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        if (good_wiz_alpha != 0) {
            break;
        }
        NextPage();
        if (BossType >= 0x2A) {
            AudioGoodWizard(BossType, all_rune_stones);
        } else {
            AudioGoodWizard(BossType, 0);
        }
    case 5:
        line = good_wiz_speech_idx;
        good_wiz_speech_frame += vb_elapsed;
        if (line >= 0) {
            time = good_wiz_speech_frame >> 1;
            switch (BossType) {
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
                        good_wiz_speech_pause += vb_elapsed;
                    } else {
                        good_wiz_speech_idx++;
                        good_wiz_speech_pause = 0;
                        good_wiz_speech_frame = 0;
                        calc_good_wiz_attn(0, 1);
                    }
                } else if (r < 0) {
                    good_wiz_speech_idx = -1;
                    good_wiz_timer = 0.5 + Time;
                }
            } else {
                good_wiz_speech_idx = -1;
                good_wiz_timer = Time;
            }
        } else if (Time >= good_wiz_timer) {
            NextPage();
            if (BossType < 0x2A) {
                AudioGoodWizard(BossType, rank + 1);
            }
        }
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        break;
    case 6:
        line = good_wiz_speech_idx;
        good_wiz_speech_frame += vb_elapsed;
        if (line >= 0) {
            time = good_wiz_speech_frame >> 1;
            id = GoodWizSpeechRank(BossType, rank);
            if (id >= 0) {
                r = CaptionText(-1, id, line, time, 0x10);
                if (r > 0) {
                    if (good_wiz_speech_pause < 60) {
                        good_wiz_speech_pause += vb_elapsed;
                    } else {
                        good_wiz_speech_idx++;
                        good_wiz_speech_pause = 0;
                        good_wiz_speech_frame = 0;
                        calc_good_wiz_attn(0, 1);
                    }
                } else if (r < 0) {
                    good_wiz_speech_idx = -1;
                    good_wiz_timer = 1.0 + Time;
                }
            } else {
                good_wiz_speech_idx = -1;
                good_wiz_timer = Time;
            }
        } else if (Time >= good_wiz_timer) {
            NextPage();
            time = BossType;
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
        good_wiz_speech_frame += vb_elapsed;
        if (good_wiz_speech_idx >= 0) {
            good_wiz_speech_idx = -1;
            good_wiz_timer = Time;
        } else if (Time >= good_wiz_timer) {
            NextPage();
        }
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        break;
    case 8:
        if (IsGoldActive() != 0 || all_rune_stones != 0) {
            auto_exit_timer = WizDelayGoldLeft;
        } else {
            auto_exit_timer = WizDelayNoGold;
        }
        GoodWizard++;
    case 9:
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        if (AudioStillPlaying(1) == 0) {
            GoodWizard++;
        }
        break;
    case 10:
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        if (auto_exit_timer <= EXIT_SKIN_TIME) {
            for (i = 0; i < MAX_PLAYERS; i++) {
                if (players[i].state == 1) {
                    SetSkinFX(&players[i].skinfx, TextureExit, 10, 1, 0.5f);
                }
            }
            GoodWizard++;
        }
        break;
    case 11:
        AnimateATree(&menu->wiz.tree, 0, 0);
        calc_good_wiz_attn(0, 0);
        break;
    default:
        optmenu_disable = 0;
        break;
    }
    if (GoodWizard >= 9 && IsGoldActive() == 0) {
        auto_exit_timer = WizDelayNoGold < auto_exit_timer ? WizDelayNoGold : auto_exit_timer;
    }
}

void StartGoodWizard(void) {
    GoodWizard = 1;
    optmenu_disable = 1;
}

s32 hide_rune_stones(void *atree) {
    Player *p;
    s32 i;
    s32 j;
    s32 mask;
    s32 result;

    result = 1;
    mask = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        p = &players[i];
        if (p->state == 1) {
            mask |= p->save.stuff[p->character].runes;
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

void calc_good_wiz_attn(s32 init, s32 newattn) {
    f32 delta;
    f32 maxdyaw;
    s32 i;
    f32 pad[3];
    f32 pyr[4];
    f32 d[3];
    Player *p;

    if (newattn != 0 || good_wiz_plyr_attn < 0 || players[good_wiz_plyr_attn].state != 1) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (++good_wiz_plyr_attn >= MAX_PLAYERS) {
                good_wiz_plyr_attn = 0;
            }
            if (players[good_wiz_plyr_attn].state == 1) {
                break;
            }
        }
        if (i == 4) {
            return;
        }
    }
    p = players;
    p += good_wiz_plyr_attn;
    d[0] = p->pos[0] - gGoodWiz.worldmat[12];
    d[1] = p->pos[1] - gGoodWiz.worldmat[13];
    d[2] = p->pos[2] - gGoodWiz.worldmat[14];
    delta = atan2(d[0], d[2]) - good_wiz_yaw;
    if (init == 0) {
        maxdyaw = 1.570796327 * SPF;
        if (delta > maxdyaw) {
            delta = maxdyaw;
        }
        if (delta < -maxdyaw) {
            delta = -maxdyaw;
        }
    }
    good_wiz_yaw += delta;
    pyr[0] = 0.0f;
    pyr[1] = good_wiz_yaw;
    pyr[2] = 0.0f;
    CreatePYRMatrix(gGoodWiz.worldmat, pyr);
    UpdateObjWorldMat((OBJGRP*)gGoodWiz.worldmat);
}

void calc_wizard_pos(f32 *pos) {
    f32 count = 1.0f;
    s32 i;

    pos[0] = BossStartPos[0];
    pos[1] = BossStartPos[1];
    pos[2] = BossStartPos[2];
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].state == 1 || players[i].state == 8) {
            pos[0] += players[i].pos[0];
            pos[1] += players[i].pos[1];
            pos[2] += players[i].pos[2];
            if (1.0 == count) {
                pos[1] = 2.0 * players[i].pos[1];
            }
            count += 1.0;
        }
    }
    for (i = 0; i < 3; i++) {
        f32 *o = &pos[i];
        *o = *o / count;
    }
}

s32 do_gamemovie(void) {
    if ((s32) movieactive == 0) {
        return movietype;
    }
    if ((active_player_edge(0x02000000) != 0) && ((s32) movietype == 1)) {
        kill_gamemovie = 1;
    }
    if ((s32) kill_gamemovie != 0) {
        movieactive = 0;
    }
    if ((s32) movieactive != 0) {
        movieactive = 0;
    }
    if ((s32) movieactive == 0) {
        return movietype;
    }
    return 0;
}

s32 init_gamemovie(s32 flag) {
    game_mode = 0x400E;
    movieactive = 0;
    BGMusicStop();
    AudioStopAll();
    MBOX_ResetUnlockedModels(2);
    delete_map_blits();
    movietype = 1;
#ifdef PLATFORM_PC
    if (attract_skip == 0 && !(AuxLevels & 0x10) && (skip_wave == 0 || net_movie_called())) {
#else
    if (attract_skip == 0 && !(AuxLevels & 0x10) && skip_wave == 0) {
#endif
        if (flag == 0x2C) {
            PlayVQMovie("victory");
            movieactive = 0;
            movietype = 2;
        } else if (flag == 0x2B) {
            PlayVQMovie("garm");
            movieactive = 0;
            movietype = 2;
        } else if (level_data->movie[0] != 0) {
            PlayVQMovie(level_data->movie);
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
    for (j = 0; j < MAX_PLAYERS; j++) {
        del_player_blits(j);
    }
}

void CaptionTextReset(void) {
    caption_msgidx = 0;
    caption_startframe = 0;
    caption_delay = 0x3C;
}

s32 CaptionText(s32 sidx, s32 msg, s32 msgidx, s32 iframe, s32 y) {
    s32 font;
    f32 scale;
    char *ptr;
    s32 n;
    s32 result;

    scale = 0.667f;
    if (msgidx >= 0) {
        caption_msgidx = msgidx;
        caption_startframe = 0;
    }
    ptr = GetScrollText(sidx, msg, caption_msgidx, &font);
    scale *= GetScrollScale(sidx, msg, caption_msgidx);
    result = CaptionTextSub(ptr, font, iframe, y, scale);
    if (result != 0 && msgidx < 0) {
        n = ScrollTextNum(sidx, msg);
        if (caption_msgidx + 1 < n) {
            caption_delay -= vb_elapsed_ctl;
            if (caption_delay <= 0) {
                caption_msgidx = caption_msgidx + 1;
                caption_startframe = iframe;
                caption_delay = 60;
            }
            result = 0;
        }
    }
    return result;
}

s32 CaptionTextSub(char *text, s32 font, s32 iframe, s32 y, f32 scale)
{
  s32 n = 0;
  s32 done = 0;
  char c;
  char *start;
  char *p;
  f32 dy = 32.0f;
  f32 frame = iframe - caption_startframe;
  f32 dframe = 1.75f;
  if (text == ((void *) 0))
  {
    return -1;
  }
  if (frame < 0.0)
  {
    frame = 0.0f;
  }
  if (language == 1)
  {
    dframe = 5.5f;
  }
  dy *= scale;
  tempbuf[0] = 0;
  strcpy(textbuf, text);
  p = textbuf;
  start = p;
  FontSetShadowColor(0);
  while ((game_mode != 0x8002) && (frame > 0.0))
  {
    char *q = p;
    c = *(q++);
    switch (c)
    {
      case '\r':
        frame -= 30.0;
        tempbuf[n] = 0;
        if (frame < 0.0f)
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
          DrawTextScaled(0x100 - (FontStringWidth(tempbuf, font, scale) >> 1), y, font | 0x100, 0xFFFFFF, scale, tempbuf);
        }
        y = y + dy;
        start = q;
        n = 0;
        tempbuf[0] = 0;
        break;

      case '\t':
        frame -= 5.0;
        break;

      case ',':
      case '.':
        frame -= 2.0f;

      default:
        frame -= dframe;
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
    DrawTextScaled(0x100 - (FontStringWidth(start, font, scale) >> 1), y, font | 0x100, 0xFFFFFF, scale, tempbuf);
  }
  return done;
}

static inline s32 ClampInt(s32 v, s32 lo, s32 hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

#ifdef PLATFORM_PC
static s32 pc_map_shown;   /* the world's map comes first, then the loading picture over the whole screen */
int pc_loading_picture(void) {
    return pc_map_shown && map_glow_timer > mapglow_tottime;
}
#endif

s32 do_mapscreen(s32 comeback) {
    s32 done = 1;
    s32 i;
    MapPos *pos;
    s32 t;
    s32 tex;

    switch (maploaddone) {
    case 0:
        if (comeback == 0) {
            AudioEnterNextStage();
        }
        maploaddone++;
        break;
    case 1:
        if (maploaddelay != 0) {
            maploaddelay--;
        } else if (LoadGauntWorldDone(1, 0) != 0) {
            maploaddone++;
        }
        break;
    case 2:
        if (AudioStillPlaying(10) == 0) {
            maploaddone++;
        }
        break;
    case 3:
        AudioLoadStage((char *)level_data->audio, 1);
        maploaddone++;
        break;
    case 4:
        if (AudioStillLoading(10) == 0) {
            maploaddone++;
        }
        break;
    default:
        maploaddone = 0x63;
        break;
    }
    maptime += vb_elapsed;
    if (comeback == 0 && level_data->mapdata != NULL) {
        for (i = 0; i < 8; i++) {
            pos = GetMapPos(i);
            if (pos == NULL || pos->x < 0.0f) {
                i = 8;
                break;
            }
            if (map_dash_blit[i] == NULL) {
                if (maptime <= i * 30) {
                    break;
                }
                sprintf(tbuf, "dash_%s_%d", level_data->name, i + 1);
                tex = MBOX_FindTexture_Sub(tbuf, 0, mapmodel, mapmodel, 1);
                map_dash_blit[i] = MBNewBlit(0, tex, pos->x, pos->y, -1, -1);
                MBBlitSetZ(map_dash_blit[i], 64060.0f);
                AudioMapDot();
            }
        }
        if (map_glow_blit != NULL && i == 8) {
            map_glow_timer += vb_elapsed;
            if (map_glow_timer > mapglow_tottime) {
                t = map_glow_timer - mapglow_tottime;
                if (t < map2_tottime) {
                    done = 0;
                }
                map2_alpha = t * 4;
                map2_alpha = ClampInt(map2_alpha, 0, 255);
                MBBlitSetAlpha(map_glow_blit, map2_alpha);
                for (i = 0; i < 4; i++) {
                    MBBlitSetAlpha(mapblit2[i], 255 - map2_alpha);
                }
                if (map2_alpha == 255) {
                    DrawGlowText(1.0f, 0x154, 0x140, "Loading...");
                } else {
                    maptimeleft = 60;
                }
            } else {
                t = map_glow_timer % (mapglow_fade_hold + mapglow_fade * 2);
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
                maptimeleft = 60;
            }
        } else {
            maptimeleft = 60;
        }
    }
    maptimeleft -= vb_elapsed;
#ifdef PLATFORM_PC
    if (!net_all_loaded(paused == 0 && maploaddone == 0x63 && done && maptimeleft <= 0)) {
        return 0;   /* online everybody starts together */
    }
#endif
    if (paused == 0 && maploaddone == 0x63 && done && maptimeleft <= 0) {
        MapMusicEnd();
        return 1;
    }
    return 0;
}

s32 init_mapscreen(s32 time, s32 comeback) {
    s32 i;
    s32 ret;
    s32 id;
    MapPos *pos;

    AudioGameVolume();
    MapMusicStart();
    next_world();
    id = game_wave;
    game_mode = 0x400F;
    ResetModels(-2, 1, -1);
    for (i = 0; i < MAX_PLAYERS; i++) {
        setup_player_display(i);
    }
    ret = LoadGauntWorldStart(id);
#ifdef PLATFORM_PC
    pc_map_shown = comeback == 0 && level_data->mapdata != NULL;
#endif
    if (comeback == 0 && level_data->mapdata != NULL) {
        sprintf(tbuf, "maps/level%s", level_data->name);
        mapmodel = LoadModel(tbuf, 0, 0, -1);
        for (i = 0; i < 4; i++) {
            sprintf(tbuf, "map_%s_%02d", level_data->name, i);
            mapblit[i] = MBOX_NewBlit(tbuf, screenblitxy[i].x, screenblitxy[i].y);
            MBBlitSetZ(mapblit[i], 64100.0f);
            sprintf(tbuf, "ldmap_%s_%02d", level_data->name, i);
            mapblit2[i] = MBOX_NewBlit(tbuf, screenblitxy[i].x, screenblitxy[i].y);
            MBBlitSetZ(mapblit2[i], 63950.0f);
            MBBlitSetAlpha(mapblit2[i], 0xFF);
        }
    } else {
        mapblit[0] = MBNewBlit(0, MBOX_FindTexture("TRANSITION_SCREEN", 0), 0, 0, 0x200, 0x140);
        MBBlitSetZ(mapblit[0], 64100.0f);
        mapblit[3] = 0;
        mapblit[2] = 0;
        mapblit[1] = 0;
        mapblit2[3] = 0;
        mapblit2[2] = 0;
        mapblit2[1] = 0;
        mapblit2[0] = 0;
    }
    maptimeleft = time;
    maptime = 0;
    maploaddelay = 2;
    maploaddone = 0;
    map_glow_blit = 0;
    map_glow_timer = 0;
    map2_alpha = 0;
    pos = GetStartPos();
    if (comeback == 0 && pos != NULL && pos->x >= 0.0f) {
        sprintf(tbuf, "map_%s", level_data->name);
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
