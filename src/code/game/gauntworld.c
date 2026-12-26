/* code/game/gauntworld.c: 0x80055CB8-0x8005A1EC. */
#include "common.h"
#include "code/game/gauntworld.h"
#include "types.h"
#include "game/worldinfo.h"
#include "game/leveldata.h"
#include "game/worlddata.h"
#include "game/worldobj.h"
#include "game/mbnode.h"
#include "code/mb/ml_text.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/ml_mem.h"
#include "code/game/main.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_blit.h"
#include "code/game/anim_play.h"
#include "code/game/atree.h"
#include "code/game/audio.h"
#include "code/game/sounds.h"
#include "code/game/lights.h"
#include "code/game/dynobjgrid.h"
#include "code/game/glue.h"
#include "code/game/dyngrid.h"
#include "code/game/world.h"
#include "code/game/newcam.h"
#include "code/game/tower.h"
#include "code/game/items.h"
#include "code/game/critter.h"
#include "code/game/enemy.h"
#include "code/game/sfx.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/player.h"
#include "code/game/boss.h"
#include "code/game/bosscam.h"
#include "code/game/options.h"
#include "code/game/auxscreen.h"
#include "code/game/gamemain.h"
#include "code/mb/vsprintf.h"
#include "game/libc.h"
#ifdef PLATFORM_PC
#include "../../../port/host/net_game.h"
#endif

struct map_data {
    f32 offset[2];
    f32 dash[8][2];
};


/* ---- world animation: the part of Xbox animheader (0x1C) used here; worldinfo.h
 * only forward-declares it ---- */
struct animheader {
    /* 0x00 */ sptr CompressAng;
    /* 0x04 */ sptr CompressPos;
    /* 0x08 */ sptr CompressUnit;
    /* 0x0C */ u8 *blocks;
};








/* ---- .data.  No code names new_waves; the functions address the .data
 * objects after it from the section start, where it sits. ---- */
s32 new_waves[0x3A] = {
    0, 0x100, 0x101, 0x102, 0x103, 0x104,
    0x105, 0x200, 0x201, 0x202, 0x203, 0x204,
    0x205, 0x300, 0x301, 0x302, 0x303, 0x304,
    0x400, 0x401, 0x402, 0x403, 0x404, 0x500,
    0x501, 0x600, 0x601, 0x700, 0x701, 0x702,
    0x703, 0x704, 0x800, 0x801, 0x802, 0x803,
    0x804, 0x900, 0x901, 0x902, 0x903, 0x904,
    0xA00, 0xA01, 0xA02, 0xA03, 0xA04, 0xB00,
    0xB01, 0xB02, 0xB03, 0xB04, 0xC00, 0xC01,
    0xC02, 0xC03, 0xC04, 0,
};

WorldType worlddatas[14] = {
    { 1, "castle\0\0\0\0\0A", 0, { -1, 0, "powerups", 0 } },
    { 2, "mount\0\0\0\0\0\0B", 0, { -1, -1, "powerups", 0 } },
    { 3, "desert\0\0\0\0\0C", 0, { -1, 1, "powerups", 0 } },
    { 4, "forest\0\0\0\0\0D", 0, { -1, 0, "powerups", 0 } },
    { 5, "temple\0\0\0\0\0E", 0, { -1, 2, "powerups", 0 } },
    { 6, "hell\0\0\0\0\0\0\0F", 0, { -1, 2, "powerups", 0 } },
    { 7, "town\0\0\0\0\0\0\0G", 0, { -1, 0, "powerups", 0 } },
    { 8, "battle\0\0\0\0\0H", 0, { -1, 1, "powerups", 0 } },
    { 9, "ice\0\0\0\0\0\0\0\0I", 0, { -1, 0, "powerups", 0 } },
    { 10, "dream\0\0\0\0\0\0J", 0, { -1, 1, "powerups", 0 } },
    { 11, "sky\0\0\0\0\0\0\0\0K", 0, { -1, -1, "powerups", 0 } },
    { 13, "tower\0\0\0\0\0\0L", 0, { -1, 0, "powerups", 0 } },
    { 12, "secret\0\0\0\0\0S", 0, { -1, 0, "powerups", 0 } },
    { 0, "test\0\0\0\0\0\0\0T", 0, { -1, 0, "powerups", 0 } },
};

void *sWorldDataBufs[14] = { 0 };

f32 diff_mul_tab[3] = { 0.667f, 1.0f, 1.5f };

/* ---- .bss 0x80257680..0x802577F0 ----
 * Seven file statics in definition order, then four globals that other files
 * use (critter.c, enemy.c, sounds.c), in order of first reference (see
 * LoadGauntWorldDone). */
static char tbuf[0x40];
static MBWAD world_data_wad;
static worldobj *lightning_wobj[4];
static f32 lightning_time[4];
static char lightning_desc[0x20];
static s32 enemy_mem_size[8];
static char load_world_dir[0x40];
enemy_data *gLevelEnemyDesc[8];
s32 gLevelEnemyVariant[8];
s32 gEnemyTypeToId[8];
s32 gLevelEnemyIds[9];

/* Used before its definition, which sits with the .sbss block at the end of
 * the file; defining it here changes main.dol (P9). */
extern MLFILE *load_model_read;
/* this file's .sdata (0x80343C28..0x80343C38) */
s32 world_data_type = -1;
s32 first_wave = -1;
s32 load_model_state = -1;

/* ---- functions defined in this file ---- */
s32 LoadGauntWorldDone(s32 p, s32 abort);
void BGLoadFile();
s32 LoadGauntWorldStart(s32 wave);
void world_update(void);
void GetEnemyTypes(void);
s32 GetEnemySubtype(u32 type);
s32 NextWorldLevel(s32 enabledonly);
s32 LoadValidWave(s32 wave, s32 enabledonly);
void LoadWorldData(s32 wave);
void ResolveWorldData(void);
void DoWorldAnimation(void);
void PrintWorldMemSizes(void);

struct worldanim *FindWobjWanim(sptr wobj) {
    s32 i;
    struct worldanim *entry;
    s32 idx = (wobj - (sptr)WorldInfo.wobjs) / (s32)sizeof(worldobj);

    for (i = 0; i < WorldInfo.nworldanims; i++) {
        entry = &WorldInfo.worldanims[i];
        if (entry->wobjidx == idx) {
            return entry;
        }
    }
    return NULL;
}

void DoWorldAnimation(void) {
    WORLDINFO *p;
    s32 *count;
    struct animheader *hdr;
    s32 i;
    u8 *arg;

    if (WorldInfo.atreelist != NULL) {
        DoTexMods(WorldInfo.atreelist);
    }
    if ((NumInGamePlayers > 0 || (game_mode & 0x8000)) &&
        (trig_cam_delay <= 10 || trig_cam_delay >= 100000)) {
        p = &WorldInfo;
        count = &p->nworldanims;
        if (*count != 0 && (hdr = p->animheader) != NULL) {
            arg = hdr->blocks;
            CompressAng = (f32 *)hdr->CompressAng;
            CompressPos = (f32 *)hdr->CompressPos;
            CompressUnit = (f32 *)hdr->CompressUnit;
            for (i = 0; i < *count; i++) {
                if (p->worldanims[i].seqinfo != NULL) {
                    DoWorldAnimSub(&p->worldanims[i], (void **)(p->animdata + i), arg);
                }
            }
        }
    }
}

void WorldObjectExplode(worldobj *wobj, f32 *colp) {
    WorldExplosion(colp);
    while (wobj != NULL) {
        MBTreeSetFlags(wobj->nodeptr, 2, 0);
        wobj->flags |= 0x10000000;
        wobj = wobj->parent;
    }
}

s32 WorldExplosion(f32 *pos) {
    s32 handle;
    s32 flags;
    f32 rad;
    f32 scale;
    s32 sound;

    scale = 1.0f;
    switch (CurWorld) {
    case 9:
    case 11:
        rad = 6.0f;
        sound = 0x5E;
        flags = 0x800;
        break;
    case 10:
    default:
        rad = 5.0f;
        sound = -1;
        scale = 1.5f;
        flags = 0;
        break;
    }
    if (sound < 0 || EffectHeaders[sound].atree == NULL) {
        sound = 0x16;
        flags = 0x21;
    }
    handle = StartFXMissile(sound, (sptr)pos, NULL, 0x2B, 0, 4, 0, 0.0f);
    SfxSetDamage(handle, flags, 0, 50.0f, rad, 0.0f);
    ScaleFX(handle, scale, 1.0f, scale);
    AudioWorldExplosion(pos);
    return handle;
}

s32 LoadGauntWorldDone(s32 p, s32 abort) {
    s32 id;
    char tdir[0x108];
    s32 slot;
    s32 ret;

    /* Layout only: these globals take their .bss places in order of first
     * reference; without these three statements main.dol changes. */
    (void)gLevelEnemyDesc;
    (void)gLevelEnemyVariant;
    (void)gEnemyTypeToId;

    if (load_model_state < 0) {
        return -1;
    }
    if (abort < 0) {
        if (load_model_state != 0) {
            return 0;
        }
        return 1;
    }
    switch (load_model_state) {
    case 0:
        WorldLoadModelStart(load_world_dir);
        load_model_state = 1;
        break;
    case 1:
        if (WorldLoadModelDone() != 0) {
            load_model_state = abort ? 100 : 2;
            load_model_time = pbLoad;
        }
        break;
    case 2:
        if (LoadWorldDone(abort) != 0) {
            load_model_state = abort ? 100 : 3;
            load_model_time = pbLoad;
        }
        break;
    case 3:
        if (StartLoadWorldAnim(load_world_dir) != 0) {
            load_model_state = 4;
        } else {
            load_model_state = 5;
        }
        break;
    case 4:
        if (FinishLoadWorldAnim() != 0) {
            load_model_state = 5;
            load_model_time = pbLoad;
        }
        break;
    case 5:
        load_model_state = 10;
    case 10:
        slot = gLevelEnemyIds[enemy_typeidx];
        id = slot;
        if (slot >= 0) {
            GetEnemyDir(tdir, id, gLevelEnemyVariant[enemy_typeidx]);
            MBOX_BGLoadModelStart(tdir, (s32)enemy_model[id]);
            load_model_state = 11;
        } else {
            load_model_state = 14;
        }
        break;
    case 11:
        if (MBOX_BGLoadModelDone() != 0) {
            load_model_state = abort ? 100 : 12;
            load_model_time = pbLoad;
        }
        break;
    case 12: {
        uptr *res = &enemy_anim[gLevelEnemyIds[enemy_typeidx]];
        if (*res != 0) {
            GetEnemyDir(tdir, gLevelEnemyIds[enemy_typeidx], gLevelEnemyVariant[enemy_typeidx]);
            load_model_read = StartFileRead(tdir, "anim", 0, FileSize(tdir, "anim"), (void *)*res, BGLoadFile);
            load_model_state = 13;
        } else {
            load_model_state = 14;
        }
        break;
    }
    case 13:
        if (load_model_read->done != 0) {
            load_model_read->done = -1;
            id = gLevelEnemyIds[enemy_typeidx];
            SetupAtreeList((atreelist *)enemy_anim[id], (s32)enemy_model[id], -1);
            load_model_state = abort ? 100 : 14;
            load_model_time = pbLoad;
        }
        break;
    case 14:
        if (gLevelEnemyIds[enemy_typeidx] >= 0) {
            FinishEnemyLoad(gLevelEnemyIds[enemy_typeidx]);
        }
        if (++enemy_typeidx >= 8) {
            load_model_state = 20;
        } else {
            load_model_state = 10;
        }
        break;
    case 20:
        if (CritterLoadStartNext() != 0) {
            load_model_state = 21;
        } else {
            load_model_state = 30;
        }
        break;
    case 21:
        if (CritterLoadDone(0) != 0) {
            load_model_state = abort ? 100 : 20;
            load_model_time = pbLoad;
        }
        break;
    case 30:
        load_model_state = 100;
        break;
    case 100:
    default:
        load_model_state = -1;
        return 1;
    }
    return 0;
}

void BGLoadFile(MLFILE *finfo) {
    if (finfo->done != 2) {
        finfo->destbuf += finfo->destbufsize;
    }
}


s32 LoadGauntWorldStart(s32 wave) {
    s32 i;
    s32 ret;
    s32 clear;
    s32 id;
    char tbuf[0x10];

    load_model_time = pbLoad;
    if (wave < 0) {
        StartWorldLoad(0);
        load_model_state = -1;
        return -1;
    }
    LoadWorldData(wave);
    PrevWorld = CurWorld;
    PrevLevel = CurLevel;
    if (CurWorld != 0xD) {
        LastWorldPlayed = CurWorld;
        LastLevelPlayed = CurLevel;
    }
    sprintf(load_world_dir, "levels/level%s", level_data->name);
    load_model_state = 0;
    other_mem_size = mem_count;
    ret = StartWorldLoad(load_world_dir);
    GetEnemyTypes();
    if (Options.gen_active < 2 && BossType < 0 && wave != TowerWave && generator_model < 0) {
        generator_model = LoadModel("gen", 0, 0, -1);
    }
    for (i = 0; i < 8; i++) {
        id = gLevelEnemyIds[i];
        enemy_mem_size[i] = 0;
        clear = 1;
        switch (id) {
        case 0x22:
            CritterLoadFile("critter", "dragon.wad");
            break;
        case 0x23:
            CritterLoadFile("critter", "chimera.wad");
            break;
        case 0x24:
            CritterLoadFile("critter", "djinn.wad");
            break;
        case 0x25:
            CritterLoadFile("critter", "drider.wad");
            break;
        case 0x26:
            CritterLoadFile("critter", "pboss.wad");
            break;
        case 0x27:
            CritterLoadFile("critter", "yeti.wad");
            break;
        case 0x29:
            CritterLoadFile("critter", "lich.wad");
            break;
        case 0x28:
            CritterLoadFile("critter", "wraith.wad");
            break;
        case 0x2A:
            CritterLoadFile("critter", "skorne1.wad");
            break;
        case 0x2B:
            CritterLoadFile("critter", "skorne2.wad");
            break;
        case 0x2C:
            CritterLoadFile("critter", "garm.wad");
            break;
        case 0x1D:
            if (CurWorld == 9) {
                CritterLoadFile("critter", "golemI.wad");
            } else if (CurWorld == 6) {
                CritterLoadFile("critter", "golemF.wad");
            } else {
                CritterLoadFile("critter", "golem.wad");
            }
            break;
        case 0x21:
            CritterLoadFile("critter", "general.wad");
            break;
        case 0x20:
            sprintf(tbuf, "gar_%s.wad", (char *)gLevelEnemyDesc[i] + 0x10);
            CritterLoadFile("critter", tbuf);
            break;
        default:
            clear = 0;
            if (id >= 0) {
                enemy_mem_size[i] = BytesFree();
                AllocEnemy(id, gLevelEnemyVariant[i]);
                enemy_mem_size[i] -= BytesFree();
            }
            break;
        }
        if (clear) {
            gLevelEnemyIds[i] = -1;
        }
    }
    CritterLoadAllTypes(0);
    enemy_typeidx = 0;
    if (wave != TowerWave) {
        InitItems();
    }
    weap_mem_size = 0;
    LockModels(2);
    return ret;
}

s32 GauntLoadWorld(s32 wld, s32 preload_model) {
    s32 total = 0;

    LoadWorldData(wld);
    if (preload_model < 0) {
        LoadGauntWorldStart(wld);
        while (LoadGauntWorldDone(0, 0) == 0) {
            serve_busy(-1);
        }
    }
    if (WorldHeader != NULL) {
        total += ((s32 *)WorldHeader)[0] + ((s32 *)WorldHeader)[0x50 / 4] * 3;
        total += ((s32 *)WorldHeader)[0x58 / 4];
    }
    if (ColWorldHeader != NULL) {
        total += ((s32 *)ColWorldHeader)[0];
        total += ((s32 *)ColWorldHeader)[0x50 / 4] * 2;
        total += ((s32 *)ColWorldHeader)[0x58 / 4];
    }
    return total;
}


static inline s32 InLevelCopy(char *desc) {
    struct level_data *p = level_data;
    if (p->name[0] == desc[0] && (p->name[1] == 0 || p->name[1] == desc[1]) &&
        (p->name[2] == 0 || p->name[2] == desc[2]) && (p->name[3] == 0 || p->name[3] == desc[3])) {
        return 1;
    }
    return 0;
}

void world_update(void) {
    f32 avgpos[4];
    s32 i;
    f32 t;
    s32 gate = 1;

    if (start_of_stage != 0 && level_data->earlyenemies == 0) {
        gate = 0;
    }
    start_enemyinfo = gate ? 1 : 0;
    if ((paused | help) != 0) {
        return;
    }
    DoWorldAnimation();
    SetupDynGrid();
    CreateDynobjGrid();
    if (BossType >= 0 && game_mode == 0x4010) {
        if (GoodWizard != 0) {
            DoGoodWizard();
        }
        ProcessSpewItems();
    }
    if (game_mode == 0x4010 || game_mode == 0x400C) {
        if (start_of_stage != 0) {
            t = Time - WorldStartTime;
            if (t < 0.1) {
                f32 a = 0.5 * t;
                f32 v = 255.0 * (1.0 - a);
                MBFogInit(fog_fadein_color, 0, v, v, 32.0f, 0.0f, 0.0f);
            } else {
                if (did_fog_init == 0) {
                    struct fog_data *f = &level_data->fog;
                    u32 color = 0;

                    if (f->max > 0.0f) {
                        color = (f->color[0] << 16) | (f->color[1] << 8) | f->color[2];
                    }
                    MBFogInit(color, f->type, f->min, f->max, 0.1 * f->nearw, 0.1 * f->farw, 0.01 * f->density);
                    did_fog_init = 1;
                }
                if (start_of_stage == 1) {
                    start_of_stage = 2;
                    if (CamGetPlayerAvgPos(avgpos, 2) != 0) {
                        StartEnterFX(avgpos);
                        AudioPlayerEnter(avgpos);
                    } else {
                        StartEnterFX(PlayerStartPos);
                        AudioPlayerEnter(PlayerStartPos);
                    }
                }
                if (t >= 3.0 && cam_wait > 1) {
                    cam_wait = 1;
                }
            }
        } else {
            if (did_fog_init == 0) {
                struct fog_data *f = &level_data->fog;
                u32 color = 0;

                if (f->max > 0.0f) {
                    color = (f->color[0] << 16) | (f->color[1] << 8) | f->color[2];
                }
                MBFogInit(color, f->type, f->min, f->max, 0.1 * f->nearw, 0.1 * f->farw, 0.01 * f->density);
                did_fog_init = 1;
            }
        }
    }
    if (InLevelCopy("C5") && game_mode == 0x4010 && BossCritInst != NULL &&
        BossCritInst->state != 0) {
        worldobj *node = FindWorldObject("C5XCNODE#0");

        if (node != NULL && node->nodeptr != NULL) {
            node->nodeptr->flags |= 2;
        } else {
            Errorf("Can't find WORLDOBJ: C5XCNODE#0");
        }
        node = FindWorldObject("C5XCNODE#1");
        if (node != NULL && node->nodeptr != NULL) {
            node->nodeptr->flags |= 2;
        } else {
            Errorf("Can't find WORLDOBJ: C5XCNODE#1");
        }
    }
    for (i = 0; i < lightning_num; i++) {
        worldobj *node = lightning_wobj[i];

        if (node != NULL && node->nodeptr != NULL) {
            if (node->nodeptr->flags & 2) {
                if (Time >= lightning_time[i]) {
                    SetAmbientSpecial(0.1f, 0.5f);
                    MBTreeClearFlags(node->nodeptr, 2, 0);
                    lightning_time[i] = 0.2 + Time;
                }
            } else {
                if (Time >= lightning_time[i]) {
                    MBTreeSetFlags(node->nodeptr, 2, 0);
                    lightning_time[i] = 5.0 + Time + Random(10.0f);
                }
            }
        }
    }
    if (game_mode == 0x4010 && end_of_stage != 0) {
        if (0.0 == WorldEndTime) {
            WorldEndTime = Time;
            if (BossType != 0x2C) {
                TransitionBlitShow(0);
            }
            if (TransitionBlit != NULL) {
                MBBlitSetAlpha(TransitionBlit, 0xFF);
            }
            MBFogInit(0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        } else {
            t = Time - WorldEndTime;
            if (t < 2.0) {
                if (TransitionBlit != NULL) {
                    MBBlitSetAlpha(TransitionBlit, (s32)(255.0 * (1.0 - 0.5 * t)));
                }
                GlobalInten = 1.0 - t;
            } else {
                if (TransitionBlit != NULL) {
                    MBBlitSetAlpha(TransitionBlit, 0);
                }
                GlobalInten = -1.0f;
                if (AudioQueUpdate() == 0) {
                    end_of_stage = 2;
                }
            }
        }
    }
    PrintWorldMemSizes();
    if (BossIsDead != 0) {
        QuestItemState = 0x63;
    }
    switch (QuestItemState) {
    case 2:
        if (0.0 == QuestItemTimer) {
            switch (BossType) {
            case 0x29:
            case 0x2A:
                QuestItemTimer = 1.0 + Time;
                break;
            case 0x23:
                QuestItemTimer = 1.0 + Time;
                break;
            default:
                QuestItemTimer = 3.0 + Time;
                break;
            }
        } else if (Time >= QuestItemTimer) {
            QuestItemState = 3;
            QuestItemTimer = 0.0f;
        }
        SetAmbientSpecial(0.1f, -0.8f);
        break;
    case 3:
        SetAmbientSpecial(0.1f, -0.8f);
        break;
    case 4:
        QuestItemState = 5;
        QuestItemTimer = Time;
        break;
    case 5: {
        s32 done = 0;
        f32 dtime = Time - QuestItemTimer;

        switch (BossType) {
        case 0x27:
        case 0x28:
            if ((f32)(29.0 - dtime) <= 0.0) {
                done = 1;
                BossCritInst->maxfballtime = 0.0f;
            }
            break;
        case 0x2A:
            if ((f32)(29.0 - dtime) <= 0.0) {
                done = 1;
                BossCritInst->maxfballtime = 0.0f;
            }
            break;
        case 0x24:
            if ((f32)(29.0 - dtime) <= 0.0) {
                done = 1;
            }
            break;
        case 0x26:
            if ((f32)(29.0 - dtime) <= 0.0) {
                s32 anim = MBOX_FindObject("PBOSSEYEBALL");

                if (BossCritInst->eyenode != NULL && BossCritInst->eyenode->child != NULL) {
                    MBSetObject(BossCritInst->eyenode->child, anim);
                }
                BossCritInst->blindtime = 0;
                QuestItemState = 6;
            }
            break;
        }
        if (done) {
            if (QuestWeaponSfx >= 0) {
                QuestWeaponSfx = DeleteEffect(QuestWeaponSfx, 1);
                AudioLegendItem(3, BossCritInst->attn_pos);
                AudioLegendItem(4, BossCritInst->attn_pos);
            }
            QuestItemState = 6;
        }
        if (QuestWallSfx >= 0) {
            Effect *shot = &Effects[QuestWallSfx];
            f32 left = shot->endtime - ATime;

            if (left < 3.0 && !(shot->flags & 0x4020)) {
                if (shot->node != NULL) {
                    s32 n = 255.0f * left;

                    while (n > 0xFF) {
                        n -= 0xFF;
                    }
                    MBTreeSetAlpha(shot->node->child->child, n, 2);
                }
            }
        }
        break;
    }
    }
}

/* Descriptive name: PS2 GauntWorldInit has this inline (it calls PlayerHasLegendItem itself). */
static inline void InitPlayerQuestState(s32 i) {
    Player *p = &players[i];

#ifdef PLATFORM_PC
    if (net_progress() != NULL) {   /* online: the same hero on every PC */
        p->quest_state = i == net_quest_hero();
        if (net_quest_hero() >= 0) {
            QuestItemState = 1;
            QuestItemTimer = 0.0f;
        }
        return;
    }
#endif
    if (p->state == 1 || p->state == 5 || p->state == 3) {
        if (QuestItemState != 0) {
            p->quest_state = 0;
        } else if (PlayerHasLegendItem(i, CurWorld) != 0) {
            p->quest_state = 1;
            QuestItemState = 1;
            QuestItemTimer = 0.0f;
        } else {
            p->quest_state = 0;
        }
    }
}



void GauntWorldInit(void) {
    s32 i;
    s32 start;

    WorldStartTime = Time;
    WorldEndTime = 0.0f;
    did_fog_init = 0;
    WldBtm = -100.0f;
    AutoUnlockReset = AutoUnlockTimer = 18000;
    PlayerStartPos[0] = 0.0f;
    PlayerStartPos[1] = 0.0f;
    PlayerStartPos[2] = 0.0f;
    PlayerStartYaw = 0.0f;
    BossIndex = -1;
    QuestItemState = 0;
    QuestItemTimer = 0.0f;
    QuestWeaponSfx = -1;
    QuestWallSfx = -1;
    WorldHasGates = 0;
    start_enemyinfo = 0;
    if (BossType >= 0 && BossType < 0x2B) {
        QuestItemState = 0;
        for (i = 0; i < MAX_PLAYERS; i++) {
            InitPlayerQuestState(i);
        }
    }
    NewWorld();
    WldBtm = WorldInfo.worldmin[1] - 4.5;
    GetEnemyTypes();
    if (Options.gen_active < 2 && BossType < 0 && CurWorld != 0xD && generator_model < 0) {
        generator_model = LoadModel("gen", 0, 0, -1);
    }
    for (i = 0; i < 8; i++) {
        s32 id = gLevelEnemyIds[i];
        switch (id) {
        case 0x1D:
        case 0x20:
        case 0x21:
        case 0x22:
        case 0x23:
        case 0x24:
        case 0x25:
        case 0x26:
        case 0x27:
        case 0x28:
        case 0x29:
        case 0x2A:
        case 0x2B:
        case 0x2C:
            break;
        default:
            if (id >= 0 && enemy_loaded[id] == 0) {
                LoadEnemy(id, gLevelEnemyVariant[i]);
            }
            break;
        }
    }
    start = BytesFree();
    if (!(game_mode & 0x8000)) {
        LoadWeapons();
    }
    LoadPowerups(powerup_desc);
    weap_mem_size += start - BytesFree();
    start = BytesFree();
    LoadItems();
    item_mem_size = start - BytesFree();
    if (WorldInfo.atreelist != NULL) {
        InitTexMods(WorldInfo.atreelist, WorldInfo.model);
    }
    SetupEnemyTexMods();
    SetupWeaponPowerupTexMods();
    SetupItemTexMods();
    for (i = 0; i < MAX_PLAYERS; i++) {
        SetupPlayerTexMods(i);
    }
    InitEffects();
    InitItemInfoData();
    CritterInitAllMoves();
    if (InLevelCopy("A5")) {
        lightning_num = 4;
        strcpy(lightning_desc, "A5XPXLNC_LNING");
    } else if (InLevelCopy("F2")) {
        lightning_num = 4;
        strcpy(lightning_desc, "F2XPNC_LNING");
    } else {
        lightning_num = 0;
    }
    for (i = 0; i < lightning_num; i++) {
        sprintf(tbuf, "%s%d", lightning_desc, i + 1);
        lightning_wobj[i] = FindWorldObject(tbuf);
        if (lightning_wobj[i] != NULL && lightning_wobj[i]->nodeptr != NULL) {
            MBTreeSetFlags(lightning_wobj[i]->nodeptr, 2, 0);
        } else {
            Errorf("Can't find WORLDOBJ: %s", tbuf);
        }
        lightning_time[i] = 5.0 + Time + Random(10.0f);
    }
    world_update();
    AddItemInstList();
    AddLocatorInstList();
    if (BossType >= 0) {
        InitDynGrid(10.0f, 15.0f);
    } else {
        InitDynGrid(3.0f, 15.0f);
    }
    SetupDynGrid();
    CreateDynobjGrid();
    DoEnemyPickupItems();
    GoodWizard = 0;
    gGoodWiz.node = NULL;
    GargoyleState = 0;
    if (CurWorld == 0xD) {
        SumnerInit();
    }
    if (game_mode == 0x4010 || game_mode == 0x400C) {
        MBFogInit(fog_fadein_color, 0, 255.0f, 255.0f, 32.0f, 0.0f, 0.0f);
    } else {
        MBFogInit(0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        GlobalInten = 1.0f;
    }
    if (!(game_mode & 0x8000)) {
        print_world_mem_sizes = 1;
    }
    mini_inventory_reset();
    AppendBigapePowerupsToScene();
}


void PrintWorldMemSizes(void) {
    /* enemy_mem_size and gLevelEnemyIds, addressed from tbuf; naming them directly
     * changes main.dol: the second loop then computes base + i*4 once per array
     * (one more add) instead of sharing it, and the frame is 8 bytes smaller
     * unless `counts` stays */
    typedef struct {
        char tbuf[0x40];               /* 0x00 */
        MBWAD world_data_wad;          /* 0x40 */
        worldobj *lightning_wobj[4];   /* 0x4C */
        f32 lightning_time[4];         /* 0x5C */
        char lightning_desc[0x20];     /* 0x6C */
        s32 memUsed[8];                /* 0x8C enemy_mem_size */
        char load_world_dir[0x40];     /* 0xAC */
        enemy_data *gLevelEnemyDesc[8]; /* 0xEC */
        s32 gLevelEnemyVariant[8];     /* 0x10C */
        s32 gEnemyTypeToId[8];         /* 0x12C */
        s32 id[8];                     /* 0x14C gLevelEnemyIds */
    } ScratchView;
#ifndef PLATFORM_PC
    ScratchView *p = (ScratchView *)tbuf;
#endif
    s32 i;
    s32 total;

    if (print_world_mem_sizes != 0) {
        total = 0;
        if (DoDebug == 0) {
            print_world_mem_sizes = 0;
        }
        LogfilePrintf("OTHER:         %8d\n", other_mem_size);
        LogfilePrintf("WORLD (COL):   %8d\n", world_mem_size);
        LogfilePrintf("WORLDNODES:    %8d\n", node_mem_size);
        LogfilePrintf("WORLDOBJECTS:  %8d\n", worldobj_mem_size);
        LogfilePrintf("WORLDANIM:     %8d\n", worldanim_mem_size);
        LogfilePrintf("ITEMS:         %8d\n", item_mem_size);
        LogfilePrintf("WEAPONS:       %8d\n", weap_mem_size);
#ifdef PLATFORM_PC /* the arrays aren't next to each other here */
        for (i = 0; i < 8; i++) {
            total += enemy_mem_size[i];
        }
        LogfilePrintf("ENEMIES:       %8d\n", total);
        for (i = 0; i < 8; i++) {
            if (gLevelEnemyIds[i] >= 0 && enemy_mem_size[i] >= 0) {
                LogfilePrintf("  %-8s %8d\n", enemy_names[gLevelEnemyIds[i]], enemy_mem_size[i]);
            }
        }
#else
        for (i = 0; i < 8; i++) {
            s32 *counts = p->memUsed;
            total += ((s32 *)counts)[i];
        }
        LogfilePrintf("ENEMIES:       %8d\n", total);
        for (i = 0; i < 8; i++) {
            if (p->id[i] >= 0 && p->memUsed[i] >= 0) {
                LogfilePrintf("  %-8s %8d\n", enemy_names[p->id[i]], p->memUsed[i]);
            }
        }
#endif
        LogfilePrintf("               --------\n");
        LogfilePrintf("TOTAL:         %8d\n", mem_count);
        print_world_mem_sizes = 0;
    }
}

void GetEnemyTypes(void) {
    s32 i;
    s32 havedeath = 0;
    enemy_data *ents = world_data->enemies;
    s32 id;
    s32 idx;
    s32 type;

    InitEnemyAudio();
    for (i = 0; i < 8; i++) {
        idx = (i < 6) ? level_data->enemytype[i] : -1;
        if (idx >= 0) {
            gLevelEnemyIds[i] = ents[idx].type;
            gLevelEnemyVariant[i] = ents[idx].subtype;
            if (ents[idx].subtype != 9 && ents[idx].subtype != 5) {
                SetEnemyAudio(i, (char *)ents[idx].audname);
            }
            gLevelEnemyDesc[i] = &ents[idx];
        } else if (level_data->bosstype < 0 && world_data->type != 0xD && havedeath == 0) {
            gLevelEnemyIds[i] = 0x1E;
            gLevelEnemyVariant[i] = 0;
            gLevelEnemyDesc[i] = 0;
        } else {
            gLevelEnemyIds[i] = -1;
            gLevelEnemyVariant[i] = 0;
            gLevelEnemyDesc[i] = 0;
        }
        id = gLevelEnemyIds[i];
        if (id == 0x1E) {
            havedeath = 1;
        }
        if (id >= 0) {
            if (gLevelEnemyVariant[i] == 0) {
                gLevelEnemyVariant[i] = GetEnemySubtype(id);
            }
            if (gLevelEnemyVariant[i] <= 0) {
                Errorf("Enemy type %d has bad subtype %d", gLevelEnemyIds[i], gLevelEnemyVariant[i]);
            }
        }
    }
    for (i = 0; i < 8; i++) {
        gEnemyTypeToId[i] = -1;
    }
    for (i = 0; i < 8; i++) {
        type = gLevelEnemyVariant[i];
        if (type < 6) {
            gEnemyTypeToId[type] = gLevelEnemyIds[i];
        }
    }
    if (Options.gen_active < 2) {
        for (i = 0; i < 8; i++) {
            if (gLevelEnemyVariant[i] == 2) {
                gLevelEnemyVariant[i] = 4;
            } else if (gLevelEnemyIds[i] >= 0 && gLevelEnemyIds[i] < 0x1C) {
                gLevelEnemyIds[i] = -1;
            } else {
                gLevelEnemyIds[i] = -1;
            }
        }
    }
}


s32 GetEnemySubtype(u32 type) {
    s32 r = 0;
    switch (type) {
    case 0: case 3: case 6: case 9: case 12: case 15: case 18: case 21: case 22:
        r = 1;
        break;
    case 1: case 4: case 7: case 10: case 13: case 19: case 23:
        r = 3;
        break;
    case 2: case 5: case 8: case 11: case 14: case 16: case 17: case 20: case 24: case 25: case 27:
        r = 4;
        break;
    case 29: case 33:
        r = 5;
        break;
    case 30:
        r = 6;
        break;
    case 31:
        r = 7;
        break;
    case 32:
        r = 8;
        break;
    case 34: case 35: case 36: case 37: case 38: case 39: case 40: case 41: case 42: case 43: case 44:
        r = 9;
        break;
    }
    return r;
}

s32 InLevel(char *desc) {
    struct level_data *p = level_data;
    if (p->name[0] == desc[0] && (p->name[1] == 0 || p->name[1] == desc[1]) &&
        (p->name[2] == 0 || p->name[2] == desc[2]) && (p->name[3] == 0 || p->name[3] == desc[3])) {
        return 1;
    }
    return 0;
}

char LevelLetter(s32 testok) {
    char c;

    if (world_data_idx < 0) {
        c = 'A';
    } else {
        c = worlddatas[world_data_idx].name[0xB];
    }
    if (c == 'T' && testok == 0) {
        c = 'G';
    }
    return c;
}

char *LevelItemDesc(void) {
    return level_data->name;
}

char *WorldItemDesc(void) {
    return world_data->wavename;
}

char *LevelEnemyDesc(s32 etype) {
    s32 i;

    for (i = 0; i < 8; i++) {
        if (etype == gLevelEnemyIds[i] && gLevelEnemyDesc[i] != NULL && ((char *)gLevelEnemyDesc[i])[0x10] != 0) {
            return (char *)gLevelEnemyDesc[i] + 0x10;
        }
    }
    return world_data->wavename;
}


s32 FindWave(s8 *desc) {
    s32 id = -1;
    s32 i;
    s8 c = toupper(desc[0]);

    for (i = 0; i < 14; i++) {
        if (c == worlddatas[i].name[0xB]) {
            id = worlddatas[i].type;
            break;
        }
    }
    if (id < 0) {
        return -1;
    }
    return (id << 8) | ((desc[1] - '1') & 0xFF);
}

s32 WorldNumLevels(s32 type) {
    s32 i;

    for (i = 0; i < 14; i++) {
        if (type == worlddatas[i].type) {
            break;
        }
    }
    return worlddatas[i].list.nlevels;
}

s32 NextAttractWave(s32 wave) {
    s32 bank = wave >> 8;
    s32 id;
    s32 i;
    s32 startj;
    s32 j;

    for (j = 0; (u32)j < 14; j++) {
        if (bank == worlddatas[j].type) {
            break;
        }
    }
    if ((u32)j == 14) {
        j = 0;
    }
again:
    startj = j;
    do {
        if ((u32)++j >= 14) {
            j = 0;
        }
    } while (worlddatas[j].exists == 0 && j != startj);
    i = worlddatas[j].list.attlevel;
    bank = worlddatas[j].type;
    if (i >= worlddatas[j].list.nlevels) {
        i = 0;
    }
    id = (bank << 8) | (u8)i;
    LoadWorldData(id);
    if (!(AuxLevels & 0x10)) {
        s32 n = worlddatas[j].list.nlevels;
        struct level_data *ents = world_data->levels;
        s32 start = i;

        while (!(ents[i].enabled & 2)) {
            if (++i >= n) {
                i = 0;
            }
            if (i == start) {
                break;
            }
        }
        if (!(ents[i].enabled & 2)) {
            goto again;
        }
    }
    id = (bank << 8) | (u8)i;
    LoadWorldData(id);
    if (++i >= worlddatas[j].list.nlevels) {
        i = 0;
    }
    worlddatas[j].list.attlevel = i;
    return id;
}



s32 PrevWorldLevel(s32 enabledonly) {
    s32 j = world_data_idx;
    s32 i;
    s32 v;

    if (world_data == NULL) {
        return Options.startwave;
    }
    if (enabledonly == -1) {
        i = -1;
    } else {
        i = world_data->curlevel - 1;
        if (enabledonly != 0) {
            while (i >= 0 && !(enabledonly & world_data->levels[i].enabled)) {
                i--;
            }
        }
    }
    if (i < 0) {
        i = 0;
        while (1) {
            if (--j < 0) {
                j = 13;
            }
            if (worlddatas[j].exists != 0 || j == world_data_idx) {
                break;
            }
        }
        v = worlddatas[j].list.nlevels;
        if (v >= 0) {
            i = v - 1;
        }
    }
    return (worlddatas[j].type << 8) | (i & 0xFF);
}

s32 NextWorldLevel(s32 enabledonly) {
    s32 j = world_data_idx;
    s32 i;

    if (world_data == NULL) {
        return Options.startwave;
    }
    if (enabledonly == -1) {
        i = 99;
    } else {
        i = world_data->curlevel + 1;
        if (enabledonly != 0) {
            while (i < world_data->numlevels && !(enabledonly & world_data->levels[i].enabled)) {
                i++;
            }
        }
    }
    if (i >= world_data->numlevels) {
        i = 0;
        while (1) {
            if ((u32)++j >= 14) {
                j = 0;
            }
            if (worlddatas[j].exists != 0 || j == world_data_idx) {
                break;
            }
        }
    }
    return (worlddatas[j].type << 8) | (i & 0xFF);
}

s32 LoadValidWave(s32 wave, s32 enabledonly) {
    s32 result;
    u32 i;
    s32 id;
    while (1) {
        result = wave & 0xFF;
        if (world_data_type != (id = wave >> 8)) {
            for (i = 0; i < 14; i++) {
                if (id == worlddatas[i].type && worlddatas[i].exists != 0) break;
            }
            if (i == 14) {
                for (i = 0; i < 14; i++) {
                    if (worlddatas[i].exists != 0) { id = worlddatas[i].type; break; }
                }
            }
            if (i == 14) {
                FatalErrorC("No valid worlds", 0x800000);
            }
        } else if (world_data != 0) {
            if (result >= world_data->numlevels) result = 0;
        } else {
            result = 0;
        }
        result = (id << 8) | (u8)result;
        LoadWorldData(result);
        if (enabledonly != 0 && !(level_data->enabled & enabledonly)) {
            wave = NextWorldLevel(enabledonly);
            continue;
        }
        return result;
    }
}

#define TAG(s) (((s)[0] << 24) | ((s)[1] << 16) | ((s)[2] << 8) | (s)[3])

static inline u32 SwapU32(u32 src) {
#ifdef PLATFORM_PC /* the files are little-endian (PS2 tools), as the PC is: nothing to swap */
    return src;
#endif
    u32 val;
    u8 *s = (u8 *)&src;
    u8 *d = (u8 *)&val;

    d[0] = s[3];
    d[1] = s[2];
    d[2] = s[1];
    d[3] = s[0];
    return val;
}

static inline u16 SwapU16(u16 src) {
    u8 *s = (u8 *)&src;
    return s[0] | (s[1] << 8);
}

static inline f32 SwapF32(f32 f) {
    u32 r = SwapU32(*(u32 *)&f);
    return *(f32 *)&r;
}

void LoadWorldData(s32 wave) {
    s32 id;
    WorldType *level;
    s32 i;
    s32 sub;

    if (wave >= 0) {
        sub = wave & 0xFF;
        if (world_data_type != (id = wave >> 8)) {
            for (i = 0; i < 14u; i++) {
                level = &worlddatas[i];
                if (id == level->type) {
                    if (level->exists != 0) {
                        void *table = world_data_wad;
                        u8 ok = MBSetupWad(table, sWorldDataBufs[i]);

                        world_data = MBGetFromWad(table, TAG("WRLD"), &world_data_num);
#ifdef PC_PTR8
                        world_data = pc_native_get(world_data, 1, sizeof(struct world_data), 0x38, "28 p7");
#endif
                        if (ok) {
                            world_data->type = SwapU32(world_data->type);
                            world_data->bosskey = SwapU16(world_data->bosskey);
                            world_data->curlevel = SwapU16(world_data->curlevel);
                            world_data->numlevels = SwapU16(world_data->numlevels);
                            world_data->numsounds = SwapU16(world_data->numsounds);
                        }
                        if (world_data_num == 0) {
                            FatalErrorf("Worlddata with no worlds: %d", i);
                        }
                        world_data->levels = MBGetFromWad(table, TAG("LEVL"), NULL);
                        world_data->enemies = MBGetFromWad(table, TAG("ENMY"), NULL);
                        world_data->cameras = MBGetFromWad(table, TAG("CAMS"), NULL);
                        world_data->audio = MBGetFromWad(table, TAG("AUDS"), NULL);
                        world_data->sounds = MBGetFromWad(table, TAG("SNDS"), NULL);
                        world_data->maps = MBGetFromWad(table, TAG("MAPS"), NULL);
                        world_data->bosscams = MBGetFromWad(table, TAG("BCAM"), NULL);
#ifdef PC_PTR8
                        world_data->levels = pc_native_get(world_data->levels, world_data->numlevels, sizeof(struct level_data), 0x10C, "96 p4 156");
#endif
                        world_data_type = id;
                        world_data_idx = i;
#ifdef PC_PTR8
                        if (0) { /* nothing to swap, and the parts' addresses no longer give their sizes */
#else
                        if (ok) {
#endif
                            s32 n;
                            s32 j;
                            s32 k;
                            s32 count;

                            for (n = 0; n < world_data->numlevels; n++) {
                                struct level_data *a = &world_data->levels[n];

                                a->camera = (struct camera_data *)SwapU32((uptr)a->camera);
                                a->audio = (struct audio_data *)SwapU32((uptr)a->audio);
                                a->mapdata = (struct map_data *)SwapU32((uptr)a->mapdata);
                                a->bosscam = (struct bosscam_data *)SwapU32((uptr)a->bosscam);
                                a->flags = SwapU32(a->flags);
                                a->enabled = SwapU16(a->enabled);
                                a->setup = SwapU16(a->setup);
                                a->wavetime = SwapU16(a->wavetime);
                                a->dummy = SwapU16(a->dummy);
                                a->bosstype = SwapU32(a->bosstype);
                                a->earlyenemies = SwapU32(a->earlyenemies);
                                a->camidx = SwapU16(a->camidx);
                                a->audidx = SwapU16(a->audidx);
                                a->bosscamidx = SwapU16(a->bosscamidx);
                                a->maxenemies = SwapU16(a->maxenemies);
                                a->rune = SwapU16(a->rune);
                                a->legend = SwapU16(a->legend);
                                a->musicvol = SwapF32(a->musicvol);
                                a->soundvol = SwapF32(a->soundvol);
                                a->plevel = SwapF32(a->plevel);
                                a->xpmul = SwapF32(a->xpmul);
                                a->damagemul = SwapF32(a->damagemul);
                                a->difficulty = SwapF32(a->difficulty);
                                a->ene_health = SwapF32(a->ene_health);
                                a->ene_speed = SwapF32(a->ene_speed);
                                a->ene_visrad = SwapF32(a->ene_visrad);
                                a->ene_attack = SwapF32(a->ene_attack);
                                a->ene_damage = SwapF32(a->ene_damage);
                                a->ene_mrate = SwapF32(a->ene_mrate);
                                a->ene_mspeed = SwapF32(a->ene_mspeed);
                                a->ene_macc = SwapF32(a->ene_macc);
                                a->gen_health = SwapF32(a->gen_health);
                                a->gen_rate = SwapF32(a->gen_rate);
                                a->gen_max = SwapF32(a->gen_max);
                                a->trap_rate = SwapF32(a->trap_rate);
                                a->trap_damage = SwapF32(a->trap_damage);
                                a->shop_maxgold = SwapU32(a->shop_maxgold);
                                a->shop_maxkills = SwapU32(a->shop_maxkills);
                                a->shop_maxexp = SwapU32(a->shop_maxexp);
                                a->ambient = SwapF32(a->ambient);
                                a->lightinten = SwapF32(a->lightinten);
                                a->mapidx = SwapU16(a->mapidx);
                                for (j = 0; j < 3; j++) {
                                    a->lightcolor_fp[j] = SwapF32(a->lightcolor_fp[j]);
                                    a->lightdir[j] = SwapF32(a->lightdir[j]);
                                }
                                for (j = 0; j < 6; j++) {
                                    a->enemytype[j] = SwapU16(a->enemytype[j]);
                                }
                                a->fog.intensity = SwapF32(a->fog.intensity);
                                a->fog.density = SwapF32(a->fog.density);
                                a->fog.min = SwapF32(a->fog.min);
                                a->fog.max = SwapF32(a->fog.max);
                                a->fog.nearw = SwapF32(a->fog.nearw);
                                a->fog.farw = SwapF32(a->fog.farw);
                            }
                            for (n = 0; n < world_data->numsounds; n++) {
                                sound_data *p = &world_data->sounds[n];

                                p->idx = SwapU32(p->idx);
                                p->vol = SwapU16(p->vol);
                                p->pri = SwapU16(p->pri);
                            }
                            count = ((uptr)world_data->bosscams - (uptr)world_data->enemies) / sizeof(enemy_data);
                            for (n = 0; n < count; n++) {
                                enemy_data *q = &world_data->enemies[n];

                                q->type = SwapU32(q->type);
                                q->subtype = SwapU32(q->subtype);
                            }
                            count = ((uptr)world_data->sounds - (uptr)world_data->cameras) / sizeof(struct camera_data);
                            for (n = 0; n < count; n++) {
                                struct camera_data *r = &world_data->cameras[n];

                                r->dir = SwapU16(r->dir);
                                r->pitch_dir = SwapU16(r->pitch_dir);
                                r->dp = SwapF32(r->dp);
                                r->minpitch = SwapF32(r->minpitch);
                                r->attcam = SwapU16(r->attcam);
                                r->att_data = SwapF32(r->att_data);
                                r->minrad = SwapF32(r->minrad);
                                r->maxrad = SwapF32(r->maxrad);
                                r->enemax = SwapU16(r->enemax);
                                r->special_radius = SwapU16(r->special_radius);
                                r->maxpitch = SwapF32(r->maxpitch);
                                r->pitchsub = SwapF32(r->pitchsub);
                                r->pitchmul = SwapF32(r->pitchmul);
                                r->pitchadd = SwapF32(r->pitchadd);
                                r->distmuladd = SwapF32(r->distmuladd);
                                r->distmulfac = SwapF32(r->distmulfac);
                                r->distmulmin = SwapF32(r->distmulmin);
                                r->distmulmax = SwapF32(r->distmulmax);
                                r->smooth = SwapF32(r->smooth);
                                r->minyaw = SwapF32(r->minyaw);
                                r->maxyaw = SwapF32(r->maxyaw);
                                r->bossminrad = SwapF32(r->bossminrad);
                                r->bossmaxrad = SwapF32(r->bossmaxrad);
                                for (j = 0; j < 3; j++) {
                                    r->min[j] = SwapF32(r->min[j]);
                                    r->max[j] = SwapF32(r->max[j]);
                                }
                            }
                            count = ((uptr)world_data->maps - (uptr)world_data->audio) / sizeof(struct audio_data);
                            for (n = 0; n < count; n++) {
                                struct audio_data *s = &world_data->audio[n];

                                s->entersnd = SwapU16(s->entersnd);
                                s->hitsnd = SwapU16(s->hitsnd);
                                s->namesnd = SwapU32(s->namesnd);
                                s->nareas = SwapU16(s->nareas);
                                s->stereo = SwapU16(s->stereo);
                                for (j = 0; j < 8; j++) {
                                    s->nparts[j] = SwapU16(s->nparts[j]);
                                }
                            }
                            count = ((uptr)world_data->levels - (uptr)world_data->maps) / sizeof(struct map_data);
                            for (n = 0; n < count; n++) {
                                struct map_data *t = &world_data->maps[n];

                                for (j = 0; j < 2; j++) {
                                    t->offset[j] = SwapF32(t->offset[j]);
                                }
                                for (j = 0; j < 8; j++) {
                                    for (k = 0; k < 2; k++) {
                                        t->dash[j][k] = SwapF32(t->dash[j][k]);
                                    }
                                }
                            }
                            count = ((uptr)world_data->cameras - (uptr)world_data->bosscams) / sizeof(struct bosscam_data);
                            for (n = 0; n < count; n++) {
                                struct bosscam_data *u = &world_data->bosscams[n];

                                u->flags = SwapU32(u->flags);
                                u->maxyaw = SwapF32(u->maxyaw);
                                u->cosmaxyaw = SwapF32(u->cosmaxyaw);
                                u->mindist = SwapF32(u->mindist);
                                u->minpdist = SwapF32(u->minpdist);
                                u->maxdist = SwapF32(u->maxdist);
                                u->maxpdist = SwapF32(u->maxpdist);
                                u->minpitch = SwapF32(u->minpitch);
                                u->maxpitch = SwapF32(u->maxpitch);
                                for (j = 0; j < 3; j++) {
                                    u->minattn[j] = SwapF32(u->minattn[j]);
                                    u->maxattn[j] = SwapF32(u->maxattn[j]);
                                    u->keyattn[j] = SwapF32(u->keyattn[j]);
                                    u->wizattn[j] = SwapF32(u->wizattn[j]);
                                }
                            }
                        }
                        if (worlddatas[i].list.nlevels < 0) {
                            worlddatas[i].list.nlevels = world_data->numlevels;
                        }
                        ResolveWorldData();
                        powerup_desc = level->list.powerups;
                        break;
                    }
                    FatalErrorf("No world data: %s", level->name);
                }
            }
            if (i == 14u) {
                FatalErrorf("No world data type %d", id);
            }
        }
        if (sub < 0 || sub >= world_data->numlevels) {
            sub = 0;
        }
        world_data->curlevel = (s16)sub;
        level_data = &world_data->levels[sub];
        CurLevel = sub;
        sub++;
        CurWorld = id;
        SecretWorld = id == 0xC;
        game_wave = wave;
        BossType = level_data->bosstype;
        while (sub < world_data->numlevels && !((s16)world_data->levels[sub].enabled & 1)) {
            sub++;
        }
        if (sub < world_data->numlevels) {
            next_level_data = &world_data->levels[sub];
        }
        MaxPotionsPerPlayer = MaxKeysPerPlayer = 9;
    }
}

void ResolveWorldData(void) {
    struct level_data *e;
    sound_data *e2;
    s32 i;
    f32 def;
    f32 scale;
    char tbuf[0x10];

    if (world_data->cameras == NULL) {
        FatalErrorf("World Data %s has no cameras", tbuf);
    }
    if (world_data->audio == NULL) {
        FatalErrorf("World Data %s has no audio", tbuf);
    }
    FirstLevel = -1;
    for (i = 0; i < world_data->numlevels; i++) {
        e = &world_data->levels[i];
        if (e->camidx < 0) {
            e->camidx = 0;
        }
        e->camera = &world_data->cameras[e->camidx];
        if (e->bosscamidx < 0) {
            e->bosscam = NULL;
        } else {
            e->bosscam = &world_data->bosscams[e->bosscamidx];
        }
        if (e->audidx < 0) {
            e->audidx = 0;
        }
        e->audio = &world_data->audio[e->audidx];
        if (e->mapidx < 0) {
            e->mapdata = NULL;
        } else {
            e->mapdata = &world_data->maps[e->mapidx];
        }
        if (e->enabled != 0 && FirstLevel < 0) {
            FirstLevel = i;
        }
        if (e->enabled != 0 && CurWorld != 12) {
            sprintf(tbuf, "S_%sNAME", e->name);
            e->audio->namesnd = AudioFindSound(tbuf, 0, 1);
        } else {
            e->audio->namesnd = -1;
        }
        e->flags &= ~1;
        if (e->setup == 0) {
            e->setup = 1;
            if (0.0 == e->difficulty) {
                e->difficulty = 1.0f;
            }
            def = e->difficulty;
            if (0.0 == e->ene_health) {
                e->ene_health = def;
            }
            if (0.0 == e->ene_speed) {
                e->ene_speed = def;
            }
            if (0.0 == e->ene_visrad) {
                e->ene_visrad = def;
            }
            if (0.0 == e->ene_attack) {
                e->ene_attack = def;
            }
            if (0.0 == e->ene_damage) {
                e->ene_damage = def;
            }
            if (0.0 == e->ene_mrate) {
                e->ene_mrate = def;
            }
            if (0.0 == e->ene_mspeed) {
                e->ene_mspeed = 1.0f;
            }
            if (0.0 == e->ene_macc) {
                e->ene_macc = def;
            }
            if (0.0 == e->gen_health) {
                e->gen_health = def;
            }
            if (0.0 == e->gen_rate) {
                e->gen_rate = def;
            }
            if (0.0 == e->gen_max) {
                e->gen_max = def;
            }
            if (0.0 == e->trap_rate) {
                e->trap_rate = def;
            }
            if (0.0 == e->trap_damage) {
                e->trap_damage = def;
            }
            scale = diff_mul_tab[GamePrefs.difficulty];
            e->difficulty *= scale;
            e->ene_speed *= scale;
            e->ene_visrad *= scale;
            e->ene_attack *= scale;
            e->ene_mrate *= scale;
            e->ene_macc *= scale;
            e->gen_rate *= scale;
            e->gen_max *= scale;
            e->trap_rate *= scale;
            e->trap_damage *= scale;
            e->ene_attack = 1.0f / e->ene_attack;
            e->ene_macc = 1.0f / e->ene_macc;
            e->ene_mrate = 1.0f / e->ene_mrate;
            e->trap_rate = 1.0f / e->trap_rate;
        }
    }
    for (i = 0; i < world_data->numsounds; i++) {
        e2 = &world_data->sounds[i];
        e2->idx = AudioFindSound((char *)e2, 0, 1);
    }
}

void GauntInitWorldData(void) {
    u32 i;
    WorldType *e;
    s32 size;

    for (i = 0; i < 14; i++) {
        e = &worlddatas[i];
        sprintf(tbuf, "%s.wad", e->name);
        if (FileExists("wdata", tbuf) != 0) {
            size = FileSize("wdata", tbuf);
            e->exists = 1;
            if (first_wave < 0) {
                first_wave = e->type << 8;
            }
            if (sWorldDataBufs[i] == NULL) {
                sWorldDataBufs[i] = AllocMem(size);
            }
            MLMReadFile("wdata", tbuf, size, sWorldDataBufs[i]);
        } else {
            Errorf("No world data file: %s", tbuf);
            sWorldDataBufs[i] = NULL;
        }
    }
    world_data_type = -1;
    world_data_idx = -1;
    CurWorld = -1;
    CurLevel = -1;
    FirstLevel = -1;
    world_data = 0;
    level_data = 0;
    Options.startwave = LoadValidWave(Options.startwave, 1);
    TowerWave = 0xD00;
}

/* this file's .sbss (0x80344838..0x803448E0), defined after the code and in
 * reverse address order (MWCC allocates .sbss in reverse order of definition) */
s32 CurWorld;
s32 CurLevel;
s32 PrevWorld;
s32 PrevLevel;
s32 LastWorldPlayed;
s32 LastLevelPlayed;
s32 FirstLevel;
s32 WorldHasGates;
s32 SecretWorld;
s32 PrevGameWorld;
s32 PrevGameLevel;
s32 LastFinishedWorld;
s32 LastFinishedLevel;
s32 MaxKeysPerPlayer;
s32 MaxPotionsPerPlayer;
s32 QuestItemState;
f32 QuestItemTimer;
s32 QuestWeaponSfx;
s32 QuestWallSfx;
s32 start_enemyinfo;
void * powerup_desc;
s32 GargoyleState;
f32 WldBtm;
s32 world_data_num;
MLFILE * load_model_read;
s32 load_model_time;
s32 enemy_typeidx;
s32 fog_fadein_color;
s32 did_fog_init;
f32 WorldEndTime;
f32 WorldStartTime;
s32 item_mem_size;
s32 weap_mem_size;
s32 other_mem_size;
s32 print_world_mem_sizes;
s32 lightning_num;
s32 TowerWave;
s32 world_data_idx;
struct level_data * next_level_data;
struct level_data * level_data;
struct world_data * world_data;
