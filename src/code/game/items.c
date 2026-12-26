/* code/game/items.c: 0x8005ACE0-0x80067904, Xbox ITEMS.OBJ (103 functions there,
 * 81 here).  World/lights.c (LIGHTS.OBJ) follows it. */
#include "types.h"
#include "code/game/items.h"
#include "code/game/gamedefs.h"
#include "code/game/enemy.h"
#include "game/gamemode.h"
#include "game/worldinfo.h"
#include "game/worldobj.h"
#include "code/game/worldcol.h"
#include "code/game/player.h"
#include "code/game/camera.h"
#include "game/leveldata.h"
#include "code/game/critter.h"
#include "code/game/sfx.h"
#include "game/mbnode.h"
#include "game/mbobject.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/ml_mem.h"
#include "code/game/recorder.h"
#include "code/game/main.h"
#include "code/mb/mb_util.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "code/mb/pb_utils.h"
#include "code/game/auxanim.h"
#include "code/game/atree.h"
#include "code/game/audio.h"
#include "code/game/sounds.h"
#include "code/game/btricol.h"
#include "code/game/glue.h"
#include "code/game/dyngrid.h"
#include "code/game/world.h"
#include "code/game/newcam.h"
#include "code/game/tower.h"
#include "code/game/gauntworld.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/combat.h"
#include "code/game/boss.h"
#include "code/game/bosscam.h"
#include "code/game/btext.h"
#include "code/game/tutorial.h"
#include "code/game/message.h"
#include "code/game/menu.h"
#include "code/game/gamemain.h"
#include "code/mb/vsprintf.h"
#include "game/libc.h"
#include "game/vec3f.h"

/* flying rocks and debris gain speed per GameCube frame */
#ifdef PLATFORM_PC
#define FALL30(v) (v) * pc_frames30
#else
#define FALL30(v) v
#endif
#ifdef PLATFORM_PC
#include "../../../port/host/coop.h"
#include "../../../port/host/party.h"
#include "../../../port/host/net_game.h"
#endif

void ProcessEnemyItem(Item *, f32 *, f32 *);
s32 generate_now(Item *, f32 *, s32, s32);
/* call-site casts: callers pass ints or other pointer types; without them the
 * file does not compile ("cannot convert"). */
#define AtreeInit(a,b,c,d) AtreeInit((void*)(a), (void*)(b), (const char*)(c), d)
#define MBOX_NewObject(a,b,c,d) MBOX_NewObject((const char*)(a), (void*)(b), (void*)(c), d)
#define AddItemWobj(a,b,c,d,e) AddItemWobj((void *)(a), b, c, d, e)
#define SetItem(a,b,c,d) SetItem((Item *)(a), (iteminst *)(b), (iteminfo *)(c), (f32 *)(d))
#define add_arrow(a,b,c,d,e,f) add_arrow(a, b, c, (f32 *)(d), (f32 *)(e), (f32 *)(f))


/* .bss (0x802577F0): statics first, in definition order; then the globals */
static f32 item_wobj_y[150];
static f32 item_wobj_inity[150];
static f32 item_wobj_starty[150];
static f32 item_wobj_endy[150];
static f32 item_wobj_snd[150];
static char tbuf[32];
static f32 PlayerInitStartYaw[14];
/* globals are laid out in reverse definition order (swapping two changes main.dol) */
f32 RockFlyCenter[3]; /* safe rocks fly away from this point; nothing writes it */
atree seethru_atree[MAX_PLAYERS];
struct mbnode* seethru_node[MAX_PLAYERS];
sptr seethru_parent[MAX_PLAYERS];
Item* seethru_chest[MAX_PLAYERS];
s32 seethru_contents[MAX_PLAYERS];
void* seethru_frame[MAX_PLAYERS];
worldobj* item_wobjs[150];
f32 RunePos[3];
MILESTONE Milestones[128];
TRANSMITTER Transmitters[256];
TRANSMITTER* StartTransmitterList[14];
TRANSMITTER* RuneCam[3];
TRANSMITTER* SumnerCam[3][14];
LOOKOUT Lookouts[20];
f32 PlayerInitStartPos[14][3];

static inline f32 wfabsf_(f32 x)
{
    *(u32*)&x &= 0x7FFFFFFF;
    return x;
}
/* this file's .sdata (0x80343C48..0x80343C58) */
s32 weapon_model = -1;
s32 powerup_model = -1;
f32 debugcam_item_dist_sq = 2500.0f;
static inline s32 FindInfoIndex(s32 type, s32 subtype, char* desc)
{
    iteminfo* def;
    s32 i;

    def = WorldInfo.iteminfo;

    for (i = 0; i < WorldInfo.niteminfos; i++, def++) {
        iteminfodata* body = &def->info;
        if (strcmp(desc, body->desc) != 0) {
            continue;
        }
        if (type != def->type) {
            continue;
        }
        if (subtype <= 0 || subtype == body->subtype) {
            return i;
        }
    }
    return -1;
}
#ifdef PLATFORM_PC /* this unit's own static copy, apart from controls.c's sqrtf (controls.h) */
#define sqrtf items_sqrtf
#endif
static inline f32 sqrtf(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}
static inline f32 wrapAngle(f64 a) {
    if (a > 3.141592654) {
        a -= 6.283185308;
    } else {
        a = a <= -3.141592654 ? 6.283185308 + a : a;
    }
    return a;
}

/* .rodata (sObjectsFile), then .data.  The three s32 tables have the size and
 * order of Xbox ITEMS.OBJ crystal_order[8], gen_maxenemies[3], gen_mininterval[3]. */
const char sObjectsFile[] = "objects.ngc";
char *arrow_coltab[4] = { "RED_ARROWL1", "BLU_ARROWL1", "YEL_ARROWL1", "GRE_ARROWL1" };
s32 crystal_order[8] = { 4, 2, 6, 5, 1, 7, 8, 3 }; /* SetItem case 15 remaps value */
s32 gen_maxenemies[3] = { 10, 5, 2 };  /* default gendata.maxenemies by strength */
s32 gen_mininterval[3] = { 5, 10, 15 }; /* default gendata.interval by strength */

void InitItems(void) {
    item_anim = 0;
    item_model = -1;
    item_anim2 = 0;
    item_model2 = -1;
}

void ResetItems(void) {
    ItemRootNode = MBNewNode(MBObjectParentNode, unitmat, 1);
    MBTreeSetFlags(ItemRootNode, 4, 0);
    Items = 0;
    NumItems = 0;
    MaxItems = 0;
    FirstEmptyItem = 0;
    num_item_wobjs = 0;
    trigger_special1 = 0;
    default_gen_count = 0;
    RunePos[0] = 0.0f;
    RunePos[1] = 0.0f;
    RunePos[2] = 0.0f;
    RuneItem = NULL;
    QuestItem = NULL;
    RandomItemNum = pbLoad;
    DoRockFly = 0;
    DidRockFly = 0;
}


void LoadItems(void) {
    if (item_model < 0 && BossType < 0) {
        sprintf(tbuf, "items/%s", WorldItemDesc());
        item_model = LoadModel(tbuf, &item_anim, 0, -1);
    }
    if (item_model2 < 0) {
        sprintf(tbuf, "items/level%s", LevelItemDesc());
        if (FileExists(tbuf, sObjectsFile) != 0) {
            item_model2 = LoadModel(tbuf, &item_anim2, 0, -1);
        }
    }
}

void SetupItemTexMods(void) {
    if (item_anim != NULL) {
        InitTexMods(item_anim, item_model);
    }
    if (item_anim2 != NULL) {
        InitTexMods(item_anim2, (s32)item_model2);
    }
}

void UnloadWeaponsPowerups(void) {
    weapon_model = -1;
    powerup_model = -1;
}


void LoadWeapons(void) {
    if (weapon_model < 0) {
        weapon_model = LoadModel("weapons", &weapon_anim, 0, -1);
    }
}

void LoadPowerups(char *desc) {
    if (desc == NULL) {
        desc = "powerups";
    }
    if (powerup_model < 0) {
        powerup_model = LoadModel(desc, &powerup_anim, 0, -1);
    }
}

void SetupWeaponPowerupTexMods(void) {
    s32 i;

    if (weapon_anim != NULL) {
        InitTexMods(weapon_anim, weapon_model);
    }
    if (powerup_anim != NULL) {
        InitTexMods(powerup_anim, powerup_model);
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        SetupPlayerTexMods(i);
    }
}

s32 RandItemIdx(s32 idx, s32 max, s32 use) {
    s32 r = max != 0 ? ((RandomItemNum >> 5) + idx) % max : 0;

    if (use != 0) {
        RandomItemNum += 0x1B7;
    }
    return r;
}


struct atreeheader * (AtreeMatchAnyHeader)(char *desc, s32 checkene) {
    struct atreeheader *res = NULL;
    s32 i;

    if (desc == NULL || *desc == 0) {
        return NULL;
    }
    if (item_anim != NULL) {
        res = AtreeMatch(item_anim, desc, 0);
    }
    if (res == NULL && powerup_anim != NULL) {
        res = AtreeMatch(powerup_anim, desc, 0);
    }
    if (res == NULL && item_anim2 != NULL) {
        res = AtreeMatch(item_anim2, desc, 0);
    }
    if (res == NULL && checkene != 0) {
        for (i = 0; i < 45; i++) {
            if (enemy_anim[i] != 0) {
                res = AtreeMatch((atreelist *)enemy_anim[i], desc, 0);
                if (res != NULL) {
                    break;
                }
            }
        }
    }
    return res;
}


void InitItemInfoData(void) {
    iteminfo *ents = WorldInfo.iteminfo;
    s32 i;
    s32 n = WorldInfo.niteminfos;
    s32 flag;

    chest_gold_info = NULL;
    rand_chest_gold_atree = NULL;
    death_icon_atree = NULL;
    keys_icon_atree = NULL;
    if (item_anim != NULL || item_anim2 != NULL || powerup_anim != NULL) {
        for (i = 0; i < n; i++) {
            flag = ents[i].type == 3 ? 1 : 0;
            ents[i].info.atreeheader = AtreeMatchAnyHeader(ents[i].info.desc, flag);
            if (ents[i].type == 2 && ents[i].info.subtype == 0x2F) {
                chest_gold_info = &ents[i];
            }
        }
        if (item_anim != NULL) {
            rand_chest_gold_atree = AtreeMatch(item_anim, "CHESTSG", 0);
            death_icon_atree = AtreeMatch(powerup_anim, "DEATH_ICON", 0);
            keys_icon_atree = AtreeMatch(powerup_anim, "KEYRING", 0);
        }
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        seethru_node[i] = MBNewNode(ItemRootNode, NULL, 4);
        seethru_parent[i] = 0;
        seethru_atree[i].root = NULL;
        seethru_frame[i] = MBOX_NewObject("SEETHRU", 0, ItemRootNode, 0x4200000);
        MBTreeSetFlags(seethru_frame[i], 1, 0);
        ((s16 *)seethru_frame[i])[0x34] = -800;
        seethru_chest[i] = NULL;
        seethru_contents[i] = 0;
    }
}


LOOKOUT* FindClosestWaypoint(f32 mindist, f32* pos, s32 any) {
    s32 i;
    LOOKOUT* p;
    LOOKOUT* best;
    f32 d;
    f32 v[5];

    p = Lookouts;
    best = NULL;
    for (i = 0; i < NumLookouts; i++, p++) {
        if (any == 0 && (p->next < 0 || p->next == i)) {
            continue;
        }
        v[0] = p->worldmat[3][0] - pos[0];
        v[1] = p->worldmat[3][1] - pos[1];
        v[2] = p->worldmat[3][2] - pos[2];
        d = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (d < mindist) {
            mindist = d;
            best = p;
        }
    }
    return best;
}

LOOKOUT* NextWaypoint(LOOKOUT* lp) {
    LOOKOUT* p;

    if (lp->next < 0) {
        p = NULL;
    } else {
        p = &Lookouts[lp->next];
    }
    if (p == lp) {
        p = NULL;
    }
    return p;
}


LOOKOUT* (FindLookoutParam)(s32 param) {
    LOOKOUT *p = Lookouts;
    s32 i;

    for (i = 0; i < NumLookouts; i++) {
        if (p->param == param) {
            return p;
        }
        p++;
    }
    Errorf("CAN'T FIND LOOKPUT PARAM:%d", param);
    return NULL;
}


void * (add_arrow)(int color, int on, int flip, f32 *pyr, f32 *pos, f32 *tmat) {
    f32 tpyr[3];
    char ttmat[0x40];
    void *r = 0;
    if (tmat == 0) {
        tmat = (f32 *)ttmat;
    }
    if (pyr != 0) {
        if (flip != 0) {
            tpyr[0] = pyr[0];
            tpyr[1] = pyr[1];
            tpyr[2] = pyr[2];
            tpyr[1] += 3.141592654;
            tpyr[1] = FixAngle(tpyr[1]);
            tpyr[0] = -tpyr[0];
            tpyr[0] = FixAngle(tpyr[0]);
            CreateYPRMatrix(tmat, tpyr);
            pyr = tpyr;
        }
        CreateYPRMatrix(tmat, pyr);
        tmat[12] = pos[0];
        tmat[13] = pos[1];
        tmat[14] = pos[2];
    }
    if (color == 0) {
        tmat[13] = 0.5 + FloorPos(&tmat[12], 0, tmat[13], 0.2f);
    }
    if (on != 0) {
        r = MBOX_NewObject(arrow_coltab[color], tmat, 0, 0);
        MBTreeSetAlpha(r, 0x64, 0);
        if (on == 2) {
            MBTreeSetFlags(r, 2, 0);
        }
    }
    return r;
}


s32 ShowCameras(s32 show) {
    s32 i;
    TRANSMITTER *p;
    s32 type;
    s32 flag;
    u8 tmat[0x40];
    s32 old = cam_arrows_on;

    if (show < 0) {
        return old;
    }
    cam_arrows_on = show;
    if (show != old) {
        for (i = 0; i < NumTransmitters; i++) {
            p = &Transmitters[i];
            flag = 0;
            type = 1;
            if (p->attract == 1) {
                flag = 1;
                type = 3;
            } else if (p->attract == 2) {
                type = 2;
            }
            if (cam_arrows_on != 0) {
                if (p->node == NULL) {
                    p->node = add_arrow(type, 1, flag, p->pyr, p->pos, tmat);
                }
                MBTreeClearFlags(p->node, 2, 0);
            } else if (p->node != NULL) {
                MBRemoveNode(p->node, 1);
                p->node = NULL;
            }
        }
        StdCamAddAvgArrow(cam_arrows_on);
    }
    return cam_arrows_on;
}


s32 ShowMilestones(s32 show) {
    s32 i;
    MILESTONE *p;
    s32 old = milestone_arrows_on;

    if (show < 0) {
        return old;
    }
    milestone_arrows_on = show;
    if (show != old) {
        for (i = 0; i < NumMilestones; i++) {
            p = &Milestones[i];
            if (milestone_arrows_on != 0) {
                if (p->objgrp.node == NULL) {
                    p->objgrp.node = add_arrow(1, 1, 1, NULL, NULL, p->objgrp.worldmat[0]);
                }
                MBTreeClearFlags(p->objgrp.node, 2, 0);
            } else if (p->objgrp.node != NULL) {
                MBRemoveNode(p->objgrp.node, 1);
                p->objgrp.node = NULL;
            }
        }
    }
    return milestone_arrows_on;
}


void LinkTriggerToCam(s32 tidx, s32 trigid) {
    s32 i;
    Item *p;

    if (CurWorld == 0xD) {
        if (trigid > 0xC8) {
            if (trigid == 0xC9) {
                RuneCam[0] = &Transmitters[tidx];
            }
            if (trigid == 0xCA) {
                WindowCam[0] = &Transmitters[tidx];
            }
            if (trigid == 0xCB) {
                RuneCam[1] = &Transmitters[tidx];
            }
            if (trigid == 0xCC) {
                WindowCam[1] = &Transmitters[tidx];
            }
            if (trigid == 0xCD) {
                RuneCam[2] = &Transmitters[tidx];
            }
            if (trigid >= 0xF0 && trigid < 0xFE) {
                SumnerCam[0][trigid - 0xF0] = &Transmitters[tidx];
            }
            if (trigid >= 0xDC && trigid < 0xEA) {
                SumnerCam[1][trigid - 0xDC] = &Transmitters[tidx];
            }
            return;
        }
        if (trigid == 0xC6) {
            CrystalCam = &Transmitters[tidx];
            return;
        }
        if (trigid >= 0xAA && trigid < 0xB8) {
            SumnerCam[2][trigid - 0xAA] = &Transmitters[tidx];
            return;
        }
    }
    p = Items;
    for (i = 0; i < NumItems; i++, p++) {
        if (p->active != -1 && p->info->type == 5 && p->data.trigger.id == trigid) {
            if (p->data.trigger.camid >= 0) {
                Errorf("Two cameras link to trigger %d: %d and %d", i, p->data.trigger.camid, tidx);
            }
            p->data.trigger.camid = tidx;
        }
    }
}

void RuneCamActivate(s32 arg) {
    TRANSMITTER *p = RuneCam[arg];
    s32 hold[3] = {300, 300, 300};

    while (p == NULL && arg > 0) {
        p = RuneCam[--arg];
    }
    if (p != NULL) {
        TriggerCameraActivate(0, p->pos, p->pyr, 0, 0, hold[arg]);
    }
}

void WindowCamActivate(s32 arg) {
    TRANSMITTER *p = WindowCam[arg];
    s32 hold[2] = {300, 300};
    TRANSMITTER *q;

    q = p;
    if (p == NULL) {
        q = WindowCam[0];
    }
    if (q != NULL) {
        TriggerCameraActivate(0, q->pos, q->pyr, 0, 0, hold[arg]);
    }
}

char *reason_tab[5] = { "ATTRACT MODE", "ENEMY SLOT FULL", "NO SPACE AROUND", "STOP TIME", "NOT LOADED" };
f32 rand_rot[8] = { -4.0f, -3.0f, -2.0f, -1.0f, 1.0f, 2.0f, 3.0f, 4.0f };
/* reason_tab .. item_subtype_desc are in Xbox ITEMS.OBJ's data address order. */
char *potiondesc[4] = { "POT_RED", "POT_BLU", "POT_YEL", "POT_GRE" };
s32 max_playtime[8] = { 36000, 28800, 25200, 21600, 18000, 16200, 14400, 12600 };
char *item_type_desc[14] = {
    "RANDOM", "POWERUP", "CONTAINER", "GENERATOR", "ENEMYINFO", "TRIGGER", "TRAP",
    "DOOR", "DAMAGE", "EXIT", "OBSTICLE", "TRANSPORT", "ROTATOR", "SOUND"
};
char *item_subtype_desc[17] = {
    "RANDOM", "GOLD", "KEY", "FOOD", "POTION", "WEAPON", "ARMOR", "SPEED", "MAGIC",
    "SPECIAL", "RUNESTONE", "BOSSKEY", "OBELISK", "QUEST", "SCROLL", "GEMSTONE", "FEATHER"
};

void SumnerCamActivate(s32 idx, s32 wld) {
    TRANSMITTER *p = SumnerCam[idx][wld];

    while (p == NULL && idx > 0) {
        p = SumnerCam[--idx][wld];
    }
    if (p != NULL) {
        TriggerCameraActivate(0, p->pos, p->pyr, -1, 0, 0);
    }
}

void CrystalCamActivate(void) {
    TriggerCameraActivate(0, CrystalCam->pos, CrystalCam->pyr, 0x32, 0, 0);
}


void SetPlayerStartPos(s32 id) {
    if (id > PlayerStartMaxId) {
        id = 0;
    }
    if (PlayerInitStartPos[id][1] <= -100000.0) {
        id = 0;
    }
    if (WorldOpen(WorldOrder[id]) == 0) {
        id = 0;
    }
    PlayerStartPos[0] = PlayerInitStartPos[id][0];
    PlayerStartPos[1] = PlayerInitStartPos[id][1];
    PlayerStartPos[2] = PlayerInitStartPos[id][2];
    PlayerStartYaw = PlayerInitStartYaw[id];
    if (StartTransmitterList[id] == NULL) {
        id = 0;
    }
    StartTransmitter = StartTransmitterList[id];
}


static inline f32 distSq3(f32 *a, f32 *b) {
    f32 dx = a[0] - b[0];
    f32 dy = a[1] - b[1];
    f32 dz = a[2] - b[2];
    return dx * dx + dy * dy + dz * dz;
}
s32 (ClosestStartPos)(f32 *pos) {
    f32 mindist;
    f32 d;
    s32 i;
    s32 found;

    mindist = -1.0f;
    found = 0;
    for (i = 0; i < 14; i++) {
        if (PlayerInitStartPos[i][1] <= -100000.0) {
            continue;
        }
        if (WorldOpen(WorldOrder[i]) == 0) {
            continue;
        }
        d = distSq3(PlayerInitStartPos[i], pos);
        if (mindist < 0.0 || d < mindist) {
            mindist = d;
            found = i;
        }
    }
    return found;
}


static inline TRANSMITTER *AddTransmitter(locator *loc) {
    TRANSMITTER *cam;

    if (++NumTransmitters > 0x100) {
        FatalErrorC("> MAX TRANSMITTERS", 0x800000);
    }
    cam = &Transmitters[NumTransmitters - 1];
    cam->pos[0] = loc->pos[0];
    cam->pos[1] = loc->pos[1];
    cam->pos[2] = loc->pos[2];
    cam->pyr[0] = loc->pyr[0];
    cam->pyr[1] = loc->pyr[1];
    cam->pyr[2] = loc->pyr[2];
    return cam;
}

void AddLocatorInstList(void) {
    TRANSMITTER *cam;
    locator *loc;
    s32 i;
    locator *locs = WorldInfo.locators;
    s32 count = WorldInfo.nlocators;
    s32 flag;

    NumMilestones = 0;
    NumTransmitters = 0;
    StartTransmitter = NULL;
    StartAttTransmitter = NULL;
    StartTransmitterMaxId = 0;
    found_transmitter = 0;
    NumLookouts = 0;
    for (i = 0; i < 20; i++) {
        Lookouts[i].next = -1;
        Lookouts[i].param = -1;
    }
    PlayerStartMaxId = 0;
    for (i = 0; i < 14; i++) {
        PlayerInitStartPos[i][1] = -100000.0f;
        StartTransmitterList[i] = NULL;
    }
    RuneCam[0] = NULL;
    RuneCam[1] = NULL;
    RuneCam[2] = NULL;
    WindowCam[0] = NULL;
    WindowCam[1] = NULL;
    cam_arrows_on = 0;
    milestone_arrows_on = 0;
    for (i = 0; i < count; i++) {
        loc = &locs[i];
        flag = 0;
        switch (loc->type) {
        case 1:
            flag = 1;
        case 2:
            cam = AddTransmitter(loc);
            cam->pyr[1] += 3.141592654;
            cam->pyr[1] = FixAngle(cam->pyr[1]);
            cam->active = 1;
            cam->attract = 0;
            cam->delay = loc->delay;
            found_transmitter++;
            if (flag) {
                if (CurWorld != 0xD) {
                    loc->next = 0;
                }
                if (loc->next > StartTransmitterMaxId) {
                    StartTransmitterMaxId = loc->next;
                }
                StartTransmitterList[loc->next] = cam;
                cam->attract = 3;
            }
            cam->node = add_arrow(1, 0, 0, loc->pyr, loc->pos, NULL);
            break;
        case 3:
            flag = 1;
        case 4:
            cam = AddTransmitter(loc);
            cam->pyr[0] = -cam->pyr[0];
            cam->active = 1;
            cam->attract = 1;
            cam->delay = loc->delay;
            if (flag) {
                StartAttTransmitter = cam;
            }
            cam->node = add_arrow(1, 0, 1, loc->pyr, loc->pos, NULL);
            break;
        case 9:
            cam = AddTransmitter(loc);
            cam->pyr[1] += 3.141592654;
            cam->pyr[1] = FixAngle(cam->pyr[1]);
            cam->active = 1;
            cam->attract = 2;
            cam->delay = loc->delay;
            LinkTriggerToCam(cam - Transmitters, loc->next);
            cam->node = add_arrow(2, 0, 0, loc->pyr, loc->pos, NULL);
            break;
        case 5: {
            MILESTONE *ms;

            if (++NumMilestones > 0x80) {
                FatalErrorC("> MAX MILESTONES", 0x800000);
            }
            ms = &Milestones[NumMilestones - 1];
            ms->objgrp.node = add_arrow(0, 0, 1, loc->pyr, loc->pos, ms);
            ms->objgrp.attn_pos[0] = ms->objgrp.worldmat[3][0];
            ms->objgrp.attn_pos[1] = ms->objgrp.worldmat[3][1];
            ms->objgrp.attn_pos[2] = ms->objgrp.worldmat[3][2];
            ms->objgrp.coll_pos[0] = ms->objgrp.worldmat[3][0];
            ms->objgrp.coll_pos[1] = ms->objgrp.worldmat[3][1];
            ms->objgrp.coll_pos[2] = ms->objgrp.worldmat[3][2];
            ms->objgrp.flags = 1;
            break;
        }
        case 6:
            if (game_mode != 0x400B) {
                f32 tmat[4][4];

                CreateYPRMatrix((f32 *)tmat, (f32 *)loc->pyr);
                tmat[3][0] = loc->pos[0];
                tmat[3][1] = loc->pos[1];
                tmat[3][2] = loc->pos[2];
                AddBoss(tmat);
            }
            break;
        case 7:
            if (CurWorld != 0xD) {
                loc->next = 0;
            }
            if (loc->next > PlayerStartMaxId) {
                PlayerStartMaxId = loc->next;
            }
            PlayerInitStartPos[loc->next][0] = loc->pos[0];
            PlayerInitStartPos[loc->next][1] = loc->pos[1];
            PlayerInitStartPos[loc->next][2] = loc->pos[2];
            PlayerInitStartYaw[loc->next] = loc->pyr[1];
            PlayerStartYaw = loc->pyr[1];
            break;
        case 8:
        case 10:
            if (NumLookouts >= 20) {
                Errorf("> %d LOOKOUTS", 20);
            } else {
                LOOKOUT *lp;

                NumLookouts++;
                lp = &Lookouts[NumLookouts - 1];
                lp->node = add_arrow(2, 0, 1, loc->pyr, loc->pos, lp);
                lp->attn_pos[0] = lp->worldmat[3][0];
                lp->attn_pos[1] = lp->worldmat[3][1];
                lp->attn_pos[2] = lp->worldmat[3][2];
                lp->coll_pos[0] = lp->worldmat[3][0];
                lp->coll_pos[1] = lp->worldmat[3][1];
                lp->coll_pos[2] = lp->worldmat[3][2];
                lp->flags = 1;
                lp->next = loc->next;
                lp->param = loc->delay;
            }
            break;
        default:
            Errorf("Bad Locator (%d)", loc->type);
            break;
        }
    }
    ShowCameras(Options.showcam);
    SetPlayerStartPos(0);
}


static inline MILESTONE *GetMilestone(MILESTONE *table, s32 idx) {
    return &table[idx];
}

void (update_player_milestone)(struct Player* pp) {
    f32 ppos[3];
    f32 dpos[3];
    f32 ady;
    s32 i;
    s32 j;
    s32 idx;

    GetPlayerPos(pp->index, ppos);
    for (i = 0; i < NumMilestones; i++) {
        dpos[0] = ppos[0] - Milestones[i].objgrp.worldmat[3][0];
        dpos[1] = ppos[1] - Milestones[i].objgrp.worldmat[3][1];
        dpos[2] = ppos[2] - Milestones[i].objgrp.worldmat[3][2];
        ady = dpos[1];
        *(u32 *)&ady &= 0x7FFFFFFF;
        if (ady < 3.5 && fqdist(dpos[0], dpos[2]) < 4.5) {
            if (pp->milestone[0] < 0 || (pp->milestone[0] >= 0 && pp->milestone[0] != i)) {
                if (ShowMilestones(-1) != 0 && pp->index == 0) {
                    for (j = 0; j < 5; j++) {
                        idx = pp->milestone[j];
                        if (idx >= 0) {
                            if (GetMilestone(Milestones, idx)->objgrp.node != NULL) {
                                MBTreeClearFlags(Milestones[idx].objgrp.node, 2, 0);
                            }
                        }
                    }
                }
                for (j = 4; j > 0; j--) {
                    pp->milestone[j] = pp->milestone[j - 1];
                }
                pp->milestone[0] = i;
            }
        }
    }
    if (ShowMilestones(-1) != 0 && pp->index == 0) {
        for (j = 0; j < 5; j++) {
            idx = pp->milestone[j];
            if (idx >= 0) {
                if (GetMilestone(Milestones, idx)->objgrp.node != NULL) {
                    if (frame_main & (1 << j)) {
                        MBTreeClearFlags(Milestones[idx].objgrp.node, 2, 0);
                    } else {
                        MBTreeSetFlags(Milestones[idx].objgrp.node, 2, 0);
                    }
                }
            }
        }
    }
}

void (GetMilestonePos)(s32 ms, f32* mpos) {
    mpos[0] = Milestones[ms].objgrp.worldmat[3][0];
    mpos[1] = Milestones[ms].objgrp.worldmat[3][1];
    mpos[2] = Milestones[ms].objgrp.worldmat[3][2];
}


s32 (AddItemWobj)(worldobj* wobj, s16 triggertypeflags, s32 starty, s32 endy, s32 snd) {
    s32 i;
    f32 fstarty = 0.1 * (f32)starty;
    f32 fendy = 0.1 * (f32)endy;
    s32 t = triggertypeflags & 0xFF;

    if (wobj->nodeptr == NULL) {
        Errorf("TARGET WOBJ %s HAS NO NODE", wobj);
        return -1;
    }
    for (i = 0; i < num_item_wobjs; i++) {
        if (item_wobjs[i] == wobj) {
            s32 cur = wobj->triggertype & 0xFF;
            if (cur != t) {
                if (cur >= 0x1B && cur <= 0x1D && t >= 0x1B && t <= 0x1D) {
                    wobj->triggertype &= ~0xFF;
                    wobj->triggertype |= 0x1B;
                } else {
                    Errorf("ITEM WOBJ %s TRIGGER TYPES DIFFER: 0x%x != 0x%x", wobj, cur, t);
                }
            }
            if (item_wobj_starty[i] == 0.0) {
                item_wobj_starty[i] = fstarty;
                item_wobj_y[i] = fstarty;
            }
            if (item_wobj_endy[i] == 0.0) {
                item_wobj_endy[i] = fendy;
            }
            if (item_wobj_snd[i] <= 0.0f) {
                item_wobj_snd[i] = snd;
            }
            return -1;
        }
    }
    if (++num_item_wobjs >= 150) {
        FatalErrorC("TOO MANY ITEM WOBJS", 0x800000);
    }
    item_wobjs[i] = wobj;
    item_wobj_inity[i] = wobj->nodeptr->mat[3][1];
    item_wobj_y[i] = fstarty;
    item_wobj_starty[i] = fstarty;
    item_wobj_endy[i] = fendy;
    item_wobj_snd[i] = snd;
    wobj->triggertype = triggertypeflags;
    return i;
}

s32 (show_item)(Item *item) {
    s32 cur;
    s32 level;
    s32 exact;
    s32 val;
    s32 result;

    exact = 0;
    val = item->minplayers;
    cur = NumVirtualPlayers;
    level = val;
    if (game_mode & 0x8000) {
        cur = 2;
    }
    if (val > 10) {
        exact = 1;
        level -= 10;
    }
    if (Options.items > 0) {
        cur = Options.items;
        exact = 1;
    }
    if (exact) {
        result = (cur == level) ? 1 : 0;
    } else {
        result = (cur >= level) ? 1 : 0;
    }
    return result;
}


static inline void InitSnd(Item *obj, s32 mode) {
    if (obj->objgrp.node == NULL) {
        obj->objgrp.node = MBNewNode(ItemRootNode, unitmat, mode);
    } else {
        obj->objgrp.node->type = 1;
    }
}

static inline int FindSound(char *name) {
    s32 handle;

    if ((handle = MBOX_FindObject_Sub(name, -1, -1, -1)) < 0) {
        strcat(name, "L1");
        handle = MBOX_FindObject_Sub(name, -1, -1, -1);
    }
    if (handle < 0) {
        strcat(name, "ROOT");
        handle = MBOX_FindObject_Sub(name, -1, -1, -1);
    }
    return handle;
}

static inline void LoadItemModel(Item *obj, void *model, char *name, u32 flags, s32 mode) {
    obj->action = 0;
    obj->atree.root = AtreeInit(model, &obj->atree, name, flags);
    obj->atree.animinfo.repeat = 1;
    InitSnd(obj, mode);
    MBNodeSetParent(obj->atree.root->node, obj->objgrp.node);
    if (obj->active & 1) {
        obj->daction = (obj->active & 4) ? 0 : 1;
    }
    AnimateATree(&obj->atree, obj->daction, 2);
}

void (SetItemGeo)(Item *item, void *header, char *name, u32 mbflags) {
    s32 mode = 1;
    u32 allFlags;

    if (name == NULL) {
        name = item->info->info.desc;
    }
    if (header == NULL) {
        header = item->info->info.atreeheader;
    }
    allFlags = mbflags | 0x800;
    allFlags |= item->info->info.mbflags;
    if (item->info->type != 2) {
        mode = 3;
    }
    if (header != NULL) {
        LoadItemModel(item, header, name, allFlags, mode);
    } else {
        s32 result = FindSound(name);
        s32 handle = result;

        if (result < 0) {
            Errorf("SetItem: %s failed", name);
            InitSnd(item, 1);
        } else if (item->objgrp.node == NULL) {
            item->objgrp.node = MBNewObject(handle, unitmat, 0, 0);
            MBTreeSetFlags(item->objgrp.node, allFlags, 0);
        } else {
            MBSetObject(item->objgrp.node, handle);
            item->objgrp.node->type = 2;
            MBTreeSetFlags(item->objgrp.node, allFlags, 0);
        }
        item->atree.root = NULL;
    }
}

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* max(a, b).  The third parameter is unused, but dropping it moves SetItem's
 * stack temporaries by 4 bytes. */
static inline f32 wfmax3_(f32 a, f32 b, f32 c)
{
    return b > a ? b : a;
}

/* Xbox/PS2 ITEMS.OBJ static GetActiveTime(int activetime, int deftime)
 * (PDB, 0x1F; PS2 body: deftime for 0, a random time for a negative value);
 * no GC symbol. */
static inline s32 GetActiveTime(s32 activetime, s32 deftime)
{
    if (activetime == 0) {
        return deftime;
    }
    if (activetime < 0) {
        activetime = -activetime;
        return (activetime >> 1) + (s32)RandInt((u32)activetime);
    }
    return activetime;
}

static inline u32 RandItemIdxCopy(u32 n, s32 mod, s32 advance) {
    u32 ret;

    if (mod != 0) {
        ret = ((RandomItemNum >> 5) + n) % mod;
    } else {
        ret = 0;
    }
    if (advance != 0) {
        RandomItemNum += 0x1B7;
    }
    return ret;
}

static inline s32 GeneratorLevel(s32 level)
{
    if (level < 0) {
        return 0;
    }
    if (level > 2) {
        level = 2;
    }
    return level;
}

/*
 * Construct one live item from a serialized placement and its static
 * descriptor.  The Item.data union is interpreted by info->type below.
 */
void (SetItem)(Item* item, iteminst* inst, iteminfo* info, f32* mat)
{
    char name[36];
    char child_name[32];
    void* atree_header;
    s32 attach_geometry = 1;
    s32 type;
    s32 subtype;
    s32 i;
    s32 found;
    s32 vis;

    /* Random descriptors contain a count and an array of s16 info indices. */
    while (info->type == -1) {
        s32 choice = RandItemIdxCopy(item - Items, info->info.subtype, 1);
        info = &WorldInfo.iteminfo[
            (&info->info.coltype)[choice]];
    }

    type = info->type;
    subtype = info->info.subtype;

    if (info->type == 1) {
        switch (subtype) {
        case 2:
            if (inst != NULL && *(s16*)&inst->params[0] > 1) {
                info = &WorldInfo.iteminfo[
                    FindInfoIndex(type, subtype, "KEYRING")];
                type = info->type;
                subtype = info->info.subtype;
            }
            break;
        case 12:
            Errorf("Obelisk at %.2f %.2f %.2f", mat[12], mat[13], mat[14]);
            item->active = -1;
            return;
        case 15:
            if (CurWorld == 13 &&
                (DemoMode != 0 ||
                 AnyPlayerHasAllCrystals(1) != 0)) {
                item->active = -1;
                return;
            }
            break;
        }
    }

    item->info = info;
    item->coll_offset[0] = info->info.coloffset[0];
    item->coll_offset[1] = info->info.coloffset[1];
    item->coll_offset[2] = info->info.coloffset[2];
    item->coll_offset[1] += 1.0;
    item->visrad =
        (f32)(2.0 * wfmax3_(info->info.height, info->info.radius, mat[0]));
    item->objgrp.flags = 0;
    if (wfabsf_(item->coll_offset[0]) + wfabsf_(item->coll_offset[2]) < 0.01) {
        item->objgrp.flags = 2;
    }
    item->ctriidx = inst != NULL ? inst->ctriidx : -1;
    item->nctris = inst != NULL ? inst->nctris : 0;
    item->active = info->info.activetype;
    item->activetime = 0;
    item->action = 0;
    item->paction = 0;
    item->daction = 0;
    item->minplayers = inst != NULL ? inst->minplayers : 0;
    if (inst != NULL && (inst->flags & 1)) {
        item->active |= 0x40;
    }
    item->playermask = 0;
    item->opener = -1;
    item->minoff = show_item((Item*)&item->info) ? 0 : 1;

    atree_header = info->info.atreeheader;
    if (inst != NULL && inst->desc[0] != '\0') {
        strncpy(name, inst->desc, sizeof(inst->desc));
    } else {
        strcpy(name, info->info.desc);
    }
    item->armor = (s8)info->info.armor;
    item->health = info->info.hitpoints;

#define DATA_S16(off) (*(s16*)&item->data.raw[(off)])
#define DATA_U16(off) (*(u16*)&item->data.raw[(off)])
#define DATA_S32(off) (*(s32*)&item->data.raw[(off)])
#define DATA_U32(off) (*(u32*)&item->data.raw[(off)])
#define DATA_PTR(off) (*(sptr*)&item->data.raw[(off)])
#define DATA_F32(off) (*(f32*)&item->data.raw[(off)])
#define DATA_S8(off)  (*(s8*)&item->data.raw[(off)])
#define DATA_U8(off)  (*(u8*)&item->data.raw[(off)])
#define PARAM_S16(off, fallback) \
    (inst != NULL ? *(s16*)&inst->params[(off)] : (fallback))
#define PARAM_S32(off, fallback) \
    (inst != NULL ? *(s32*)&inst->params[(off)] : (fallback))

    switch (type) {
    case 4:
    {
        void* loaded = NULL;
        DATA_S8(2) = (s8)PARAM_S16(0, 1);
        DATA_S8(3) = (s8)PARAM_S16(2, -1);
        DATA_S16(0) = (s16)EnemyDescType(info->info.desc);
        {
            f32 z = mat[10];
            DATA_F32(4) = atan2(mat[8], z);
        }
        DATA_S32(8) = 0;
        DATA_F32(12) =
            inst != NULL ? *(f32*)&inst->params[4] : 0.0;
        DATA_S16(16) = PARAM_S16(8, 0);
        if (Options.testai != 0 || DATA_S8(3) < 0) {
            DATA_S8(3) = (s8)enemy_logic_num[DATA_S16(0)];
        }
        attach_geometry = 0;
        DATA_S16(0) =
            (s16)GetEnemyType(DATA_S16(0), DATA_S8(2));

        if (DATA_S16(0) == 32) {
            if (CritterTypeLoaded(7, 0) != NULL) {
                void* header;
                item->active &= ~1;
                attach_geometry = 1;
                loaded = CritterTypeLoaded(7, 0);
                header = ((CritterPackedType*)loaded)->desc;
                atree_header = (void*)AtreeMatch(
                    (atreelist *)((CritterDescriptor*)header)->atreelist,
                    "GAR_STATUE", 1);
            }
            DATA_U8(2) = 1;
        } else if (DATA_S16(0) == 29) {
            void** hdr = (void **)&enemy_anim[29];
            if (*hdr != NULL) {
                item->active &= ~1;
                attach_geometry = 1;
                atree_header =
                    (void*)AtreeMatch((atreelist *)(*hdr), "GOL_STATUE", 1);
            } else if (CritterTypeLoaded(3, 0) != NULL) {
                void* header;

                item->active &= ~1;
                attach_geometry = 1;
                loaded = CritterTypeLoaded(3, 0);
                header = ((CritterPackedType*)loaded)->desc;
                atree_header = (void*)AtreeMatch(
                    (atreelist *)((CritterDescriptor*)header)->atreelist,
                    "GOL_STATUE", 1);
            }
            DATA_U8(2) = 1;
        } else if (DATA_S16(0) == 30) {
            void** hdr = (void **)&enemy_anim[30];
            if (*hdr != NULL) {
                item->active &= ~1;
                attach_geometry = 1;
                switch (DATA_S8(2)) {
                case 1:
                    DATA_U32(8) |= 1;
                    /* fallthrough */
                case 0:
                    atree_header = (void*)AtreeMatch(
                        (atreelist *)(*hdr), "DEATHSTATUE1", 1);
                    DATA_U8(2) = 1;
                    break;
                case 3:
                    DATA_U32(8) |= 1;
                    /* fallthrough */
                case 2:
                    atree_header = (void*)AtreeMatch(
                        (atreelist *)(*hdr), "DEATHSTATUE2", 1);
                    DATA_U8(2) = 2;
                    break;
                }
            }
        }
        break;
    }

    case 2:
        DATA_S16(0) = (s16)PARAM_S32(0, -1);
        DATA_S16(2) = 0;
        DATA_PTR(offsetof(itemdata, container.attatch)) = 0;
        DATA_PTR(offsetof(itemdata, container.contents)) = 0;
        {
            f32 z = mat[10];
            DATA_F32(4) = atan2(mat[8], z);
        }
        DATA_S16(offsetof(itemdata, container.value)) = PARAM_S16(4, 0);
        break;

    case 5:
    {
        s32 trigger_flags;
        u8* wobj = NULL;
        s16 wobj_index;

        if (inst != NULL) {
            switch (subtype) {
            case 22: trigger_flags = 0x12; break;
            case 20: trigger_flags = 0x10; break;
            case 23: trigger_flags = 10; break;
            case 21: trigger_flags = 8; break;
            case 25: trigger_flags = 0x804; break;
            case 26: trigger_flags = 2; break;
            case 27: trigger_flags = 0x80C; break;
            case 28: trigger_flags = 9; break;
            case 29: trigger_flags = 10; break;
            case 24:
            case 30:
            case 31:
            default:
                trigger_flags = *(s16*)&inst->params[2];
                trigger_flags |= 8;
                break;
            }
            subtype |= (trigger_flags << 8) & 0xFF00;
            wobj_index = *(s16*)&inst->params[0];
            if (wobj_index >= 0) {
                if (wobj_index >= WorldInfo.nwobjs) {
                    Errorf("Item has wobjidx > max: %d",
                                WorldInfo.nwobjs, wobj_index);
                } else {
                    u8* w = (u8*)WorldInfo.wobjs + wobj_index * sizeof(worldobj);
                    wobj = w;
                    if (((worldobj*)w)->nodeptr == NULL) {
                        Errorf("ITEM TARGET WOBJ %s: OBJECT NOT FOUND", wobj);
                        wobj = NULL;
                    }
                }
            }
            DATA_PTR(offsetof(itemdata, trigger.target)) = (sptr)wobj;
            if (wobj != NULL) {
                if (((worldobj*)wobj)->flags & 0x800) {
                    /* wobj is a worldobj, but the typed `->flags |=` form adds an addi for the
                     * field address */
                    *(u32*)(wobj + offsetof(worldobj, flags)) |= 0x10000000;
                }
                AddItemWobj(
                    wobj, (s16)subtype,
                    *(s16*)&inst->params[8], *(s16*)&inst->params[10],
                    *(s8*)&inst->params[5]);
                wobj[0x17] = 0;
                wobj[0x16] = 0;
                *(u32*)(wobj + 0x10) |= 0x100000;
            }
            trigger_flags |= *(s16*)&inst->params[2] & ~0xFF;
            DATA_S16(offsetof(itemdata, trigger.flags)) = (s16)trigger_flags;
            if (inst->params[4] == 0xFF) {
                DATA_F32(offsetof(itemdata, trigger.rad)) = 0.01f;
            } else {
                DATA_F32(offsetof(itemdata, trigger.rad)) = (f32)(0.5 * (f64)inst->params[4]);
            }
            DATA_U8(offsetof(itemdata, trigger.id)) = inst->params[6];
            DATA_U8(offsetof(itemdata, trigger.nextid)) = inst->params[7];
        } else {
            DATA_PTR(offsetof(itemdata, trigger.target)) = 0;
            DATA_U16(offsetof(itemdata, trigger.flags)) = 0;
            DATA_F32(offsetof(itemdata, trigger.rad)) = 0.0f;
            DATA_U8(offsetof(itemdata, trigger.id)) = 0;
            DATA_U8(offsetof(itemdata, trigger.nextid)) = 0;
        }
        DATA_PTR(offsetof(itemdata, trigger.next)) = 0;
        DATA_S16(offsetof(itemdata, trigger.idletime)) = 0;
        DATA_S16(offsetof(itemdata, trigger.camid)) = -1;

        if (wobj != NULL && CurWorld == 13) {
            s32 player;
            u32 flags = 0;
            u32 player_flags = 0;
            s32 activate = 0;

            switch (DATA_U8(offsetof(itemdata, trigger.id))) {
            case 104:
            case 199:
                for (player = 0; player < MAX_PLAYERS; player++) {
                    u8* q = (u8*)players + player * sizeof(Player);
                    if (((Player*)q)->state != 0) {
                        u8* p = q;
                        s32 player_index;
                        flags |= PlayerWaves((Player *)p, 8);
                        player_index = ((Player*)p)->character;
                        player_flags |=
                            ((Player*)p)->save_backup.stuff[player_index].runes;
                    }
                }
#ifdef PLATFORM_PC
                if (net_progress() != NULL) {
                    flags = net_progress()->waves[8];
                }
#endif
                if (flags & 1) {
                    activate = 1;
                }
                break;
            }

            if (activate != 0) {
                s16* anim = (s16 *)FindWobjWanim((sptr)wobj);
                wobj[0x17] = '/';
                wobj[0x16] = '/';
                ((worldobj*)wobj)->flags |= 0xA00000;
                if (anim != NULL) {
                    *((f32*)anim + 2) = (f32)(anim[1] - 1);
                }
            }
        }
        break;
    }

    case 12:
        if (inst != NULL && *(s32*)&inst->params[0] >= 0) {
            DATA_PTR(offsetof(itemdata, rot.target)) =
                (sptr)((u8*)WorldInfo.wobjs +
                      *(s32*)&inst->params[0] * (s32)sizeof(worldobj));
            DATA_F32(offsetof(itemdata, rot.speed)) = *(f32*)&inst->params[4];
        } else {
            DATA_PTR(offsetof(itemdata, rot.target)) = 0;
            DATA_F32(offsetof(itemdata, rot.speed)) = 0.0f;
        }
        DATA_F32(offsetof(itemdata, rot.delta)) =
            inst != NULL ? *(f32*)&inst->params[8] : 0.0;
        DATA_F32(offsetof(itemdata, rot.curang)) = 0.0f;
        if (item->info->info.subtype != 2) {
            attach_geometry = 0;
        }
        break;

    case 3:
    {
        s32 enemy_type;
        s32 count_index;

        item->visrad *= 4.0;
        DATA_U8(2) = 0;
        DATA_S8(3) = (s8)PARAM_S16(4, 0);
        DATA_U8(11) = (u8)PARAM_S16(6, 0);
        DATA_U8(4) = 0;
        DATA_S8(7) = (s8)PARAM_S16(2, 0);
        enemy_type = EnemyDescType(info->info.desc);
        DATA_S16(0) = (s16)enemy_type;

        if (DATA_S16(0) == 3) {
            found = FindInfoIndex(type, subtype, "LOW");
            if (found >= 0) {
                item->info = &WorldInfo.iteminfo[found];
            }
        }
        if (Options.testai != 0 || DATA_S8(7) < 0) {
            DATA_S8(7) = (s8)enemy_logic_num[DATA_S16(0)];
        }
        DATA_S8(6) = (s8)PARAM_S16(0, 1);
        {
            s8 n = DATA_S8(6);
            if (n < 1) {
                char* fmt = "Generator at %.1f %.1f %.1f has strength %d";
                Errorf(fmt, n,
                            mat[12], mat[13], mat[14]);
                DATA_S8(6) = 1;
            }
        }
        DATA_S8(5) = -1;
        DATA_F32(12) = 0.0f;
        DATA_S16(8) = 0;
        DATA_U8(10) = 0;
        {
            f32 z = mat[10];
            DATA_F32(16) = atan2(mat[8], z);
        }
        item->activetime = 40;
        item->health *= DATA_S8(6);

        count_index = GeneratorLevel(DATA_S8(6) - 1);
        if (DATA_S8(3) == 0) {
            DATA_S8(3) = (s8)gen_maxenemies[count_index];
        }
        if (DATA_U8(11) == 0) {
            DATA_U8(11) = (u8)gen_mininterval[count_index];
        }
        DATA_S8(3) = (s8)(DATA_S8(3) *
                           level_data->gen_max);
        DATA_U8(11) = (u8)(DATA_U8(11) *
                            level_data->gen_rate);
        item->health = (s16)(item->health *
                              level_data->gen_health);
        if (CurWorld == 5) {
            strcpy(item->info->info.desc, "CAT");
            DATA_S16(0) = -2;
            DATA_S8(6) = 2;
        } else if (CurWorld == 6) {
            strcpy(item->info->info.desc, "HEL");
            DATA_S16(0) = -3;
            DATA_S8(6) = 3;
        }
        DATA_S16(0) =
            (s16)GetEnemyType(DATA_S16(0), DATA_S8(2));
        if (stricmp(name, "BOSSGEN") != 0) {
            if (DATA_S16(0) < -1) {
                sprintf(name, "GEN_SPECIAL%d", DATA_S8(6));
            } else {
                sprintf(name, "GEN_%s%d",
                        EnemyTypePrefix(DATA_S16(0)), DATA_S8(6));
            }
        }
        atree_header = AtreeMatchAnyHeader(name, 1);
        break;
    }

    case 8:
    {
        s32 scaled;
        DATA_F32(0) = inst != NULL ?
                      (f32)*(s16*)&inst->params[0] : 0.0f;
        if (!DATA_F32(0)) {
            DATA_F32(0) = (f32)item->info->info.value;
        }
        DATA_S16(4) = PARAM_S16(2, 0);
        scaled = DATA_S16(4);
        if ((s16)scaled != 0) {
            scaled = -scaled;
            item->info->info.activeoff = (s16)(scaled * 3);
        }
        DATA_F32(0) *= level_data->trap_damage;
        item->health = (s16)(item->health *
                              level_data->gen_health);
        scaled = GetActiveTime(info->info.activeoff * 2, 0);
        item->activetime =
            (s16)(level_data->trap_rate * scaled);
        break;
    }

    case 9:
        if (*(s32*)&inst->params[0] != 0) {
            DATA_S16(0) = -1;
        } else {
            DATA_S16(0) = (s16)FindWave((const s8*)&inst->params[4]);
        }
        DATA_S32(4) = 0;
        item->active &= ~1;
        item->active |= 0x40;
        break;

    case 11:
        DATA_S32(0) = PARAM_S32(0, 0);
        DATA_S32(4) = PARAM_S32(4, 0);
        DATA_PTR(offsetof(itemdata, trans.dest)) = 0;
        break;

    case 13:
        DATA_F32(0) =
            inst != NULL ? *(f32*)&inst->params[0] : 0.0f;
        DATA_S16(offsetof(itemdata, sound.musicarea)) = (s16)PARAM_S32(4, 0);
        if (inst != NULL && DATA_S16(offsetof(itemdata, sound.musicarea)) == 0) {
            for (i = 0; i < strlen(inst->desc); i++) {
                inst->desc[i] = (char)toupper(inst->desc[i]);
            }
            DATA_S32(4) =
                AudioFindSound(inst->desc,
                               sizeof(inst->desc), 1);
        } else {
            DATA_S32(4) = -1;
        }
        DATA_S16(offsetof(itemdata, sound.active)) = 0;
        DATA_S16(offsetof(itemdata, sound.fade)) = PARAM_S16(8, 0);
        DATA_S16(offsetof(itemdata, sound.flags)) = PARAM_S16(10, 0);
        strncpy(item->info->info.desc, inst->desc, 16);
        DATA_PTR(offsetof(itemdata, sound.parent)) = (sptr)FindWorldAnimNode(&mat[12], 10.0f);
        attach_geometry = 0;
        item->active |= 0x40;
        break;

    case 10:
        DATA_S16(0) = PARAM_S16(0, 0);
        DATA_S16(2) = PARAM_S16(2, 1);
        if (DATA_S16(0) <= 0) {
            DATA_S16(0) = (s16)item->info->info.subtype;
        }
        switch (DATA_S16(0)) {
        case 40:
        case 49:
        case 51:
        case 52:
        case 53:
            item->active |= 0x40;
            break;
        }
        if (DATA_S16(0) == 41) {
            item->health *= DATA_S16(2);
            sprintf(name, "%s%d",
                    item->info->info.desc, DATA_S16(2));
        }
        DATA_S16(4) = 0;
        DATA_S16(6) = 0;
        DATA_F32(8) = 0.0f;
        DATA_F32(12) = 0.0f;
        DATA_F32(16) = 0.0f;
        break;

    case 1:
        DATA_S32(0) = (s32)item->info->info.properties;
        DATA_S32(4) = item->info->info.value;
        DATA_F32(8) = (f32)item->info->info.activeon;
        DATA_PTR(offsetof(itemdata, powerup.container)) = 0;
        DATA_S16(offsetof(itemdata, powerup.nograb)) = 0;
        {
        s32 st = item->info->info.subtype;
        subtype = st;
        switch (st) {
        case 10:
            RunePos[0] = mat[12];
            RunePos[1] = mat[13];
            RunePos[2] = mat[14];
            RuneItem = item;
            break;
        case 14:
            if (inst != NULL) {
                DATA_S32(4) = *(s16*)&inst->params[0];
            }
            break;
        case 2:
            if (inst != NULL) {
                DATA_S32(4) = *(s16*)&inst->params[0];
            }
            if (DATA_S32(4) < 1) {
                DATA_S32(4) = 1;
            }
            break;
        case 15:
            DATA_S32(4) = crystal_order[DATA_S32(4)];
            break;
        case 13:
            QuestItem = item;
            break;
        }
        }
        break;

    case 7:
        WorldHasGates++;
        break;
    }

    if (item->atree.root != NULL) {
        AtreeDelete(&item->atree);
        item->atree.root = NULL;
    }

    if (attach_geometry &&
        (inst == NULL || (inst->flags & 2) == 0)) {
        u32 flags = 0;
        if (inst != NULL && (inst->flags & 4)) {
            flags |= 0x80000;
        }
        SetItemGeo(item, atree_header, name, flags);
    } else if (item->objgrp.node == NULL) {
        item->objgrp.node =
            MBNewNode(ItemRootNode, unitmat, 1);
    } else {
        *((u8*)item->objgrp.node + 0x52) = 1;
    }

    CopyMat4(mat, (f32*)item->objgrp.node);
    CopyMat4(mat, &item->objgrp.worldmat[0][0]);
    if (item->minoff) {
        MBTreeSetFlags(item->objgrp.node, 2, 0);
    }
    UpdateObjWorldMat(&item->objgrp);
    UpdateObjOffsets(&item->objgrp,
                item->coll_offset, item->coll_offset);
    MBTreeSetZsortAdd(item->objgrp.node, 20.0f, 1);

    switch (type) {
    case 2:
        if (item->atree.root != NULL) {
            s32 mbidx;
            sprintf(child_name, "%sNULL1", name);
            if ((mbidx = MBOX_FindObject_Sub(child_name, item_model,
                                               item_model, -1)) >= 0) {
                void* node = AtreeFindMbidxNode(item->atree.root, mbidx);
                if (node != NULL) {
                    DATA_PTR(offsetof(itemdata, container.attatch)) = *(sptr*)node;
                    MBTreeSetFlags(*(void**)node, 1, 0);
                }
            }
        }
        break;
    case 8:
        *((u8*)item + offsetof(Item, atree.animinfo.flags)) |= 4;
        break;
    case 1:
        switch (subtype) {
        case 15:
            if (CurWorld == 13 && TowerNewPlayer != 0) {
                item->active |= 0x800;
                MBTreeSetAlpha(item->objgrp.node, 255, 1);
            }
            break;
        }
        break;
    }

#undef strings
#undef DATA_S16
#undef DATA_U16
#undef DATA_S32
#undef DATA_PTR
#undef DATA_U32
#undef DATA_F32
#undef DATA_S8
#undef DATA_U8
#undef PARAM_S16
#undef PARAM_S32
}


void MatchTransporters(void) {
    s32 i;
    s32 j;
    Item *p;
    Item *q;

    for (i = 0, p = Items; i < NumItems; i++, p++) {
        if (p->active != -1 && p->info->type == 0xB) {
            for (j = 0, q = Items; j < NumItems; j++, q++) {
                if (j != i && q->active != -1 && q->info->type == 0xB && p->data.trans.destid == q->data.trans.id) {
                    p->data.trans.dest = q;
                    break;
                }
            }
            if (j >= NumItems) {
                Errorf("Transporter id %d: no dest %d", p->data.trans.id, p->data.trans.destid);
            }
        }
    }
}


void LinkTriggers(void) {
    s32 j;
    s32 n;
    Item *q;
    s32 i;
    Item *p;
    s32 found;
    Item *r;

    for (i = 0, p = Items; i < NumItems; i++, p++) {
        if (p->active != -1 && p->info->type == 5) {
            n = 0;
            for (j = 0, q = Items; j < NumItems; j++, q++) {
                if (j != i && q->active != -1 && q->info->type == 5 &&
                    (q->data.trigger.flags & 0x40) == (p->data.trigger.flags & 0x40) && p->data.trigger.id > 0) {
                    if (q->data.trigger.id == p->data.trigger.id) {
                        q->data.trigger.id = 0;
                        n++;
                    }
                    if (q->data.trigger.nextid == p->data.trigger.id) {
                        /* the self-assignment emits no store, but without this if the compare goes
                         * and main.dol changes */
                        q->data.trigger.nextid = q->data.trigger.nextid;
                    }
                }
            }
            if (n > 0) {
                if (p->data.trigger.flags & 0x40) {
                    Errorf("%d special triggers with id = %d", n + 1, p->data.trigger.id);
                } else {
                    Errorf("%d triggers with id = %d", n + 1, p->data.trigger.id);
                }
            }
        }
    }

    for (i = 0, p = Items; i < NumItems; i++, p++) {
        if (p->active != -1 && p->info->type == 5 && p->data.trigger.nextid != 0) {
            for (j = 0, q = Items; j < NumItems; j++, q++) {
                if (j != i && q->active != -1 && q->info->type == 5 && !(q->data.trigger.flags & 0x40) &&
                    p->data.trigger.nextid == q->data.trigger.id) {
                    found = 0;
                    for (r = q; r != NULL; r = r->data.trigger.next) {
                        if (r->data.trigger.next == p) {
                            Errorf("Linked Triggers loop, id=%d->id=%d", p->data.trigger.nextid, q->data.trigger.nextid);
                            found = 1;
                            break;
                        }
                    }
                    if (!found) {
                        p->data.trigger.next = q;
                        q->data.trigger.flags |= 0x200;
                    }
                    break;
                }
            }
            if (j >= NumItems) {
                Errorf("Trigger id %d: no next %d", p->data.trigger.id, p->data.trigger.nextid);
            }
        }
    }
}

Item* (NewItemPtr)(void) {
    s32 i;
    s16 save;
    Item *p;

    for (i = FirstEmptyItem; i < NumItems; i++) {
        if (Items[i].active == -1) {
            break;
        }
    }
    if (i >= MaxItems) {
        FatalErrorC("> MAX ITEMS", 0x800000);
    }
    if (i == NumItems) {
        NumItems++;
    }
    FirstEmptyItem = i + 1;
    p = &Items[i];
    save = p->gridnext;
    memset(p, 0, sizeof(Item));
    p->ctriidx = -1;
    p->gridnext = save;
#ifdef PLATFORM_PC
    net_item_slot(i);
#endif
    return p;
}

static inline s32 ItemInfoType(Item *obj) {
    s32 type = obj->info->type;
    return type;
}

void (PlaceItem)(Item *item) {
    f32 pos[3];
    worldobj **hitp;
    worldobj *t;
    worldobj *hit;
    struct mbnode *m;

    if (item != NULL && item->objgrp.node != NULL && !(item->info->info.colflags & 1)) {
        pos[0] = item->objgrp.worldmat[3][0];
        pos[1] = item->objgrp.worldmat[3][1];
        pos[2] = item->objgrp.worldmat[3][2];
        item->objgrp.worldmat[3][1] = 0.1 + FloorPos(pos, 0, pos[1], 1.0f);
        hitp = &floor_col.wobj;
        if (*hitp == NULL && (AuxLevels & 0x10)) {
            Errorf("Bad Item floor pos: '%s'  POS: %.0f %.0f %.0f", item->info->info.desc, pos[0], pos[1], pos[2]);
        }
        if (*hitp != NULL && (m = (*hitp)->nodeptr) != NULL && ((*hitp)->flags & 0x1000)) {
            MBNodeSetParent(item->objgrp.node, m);
        }
        UpdateObjWorldMat(&item->objgrp);
        switch (ItemInfoType(item)) {
        case 5:
            if (item->data.trigger.flags & 0x400) {
                t = item->data.trigger.target;
                if (t != NULL) {
                    hit = *hitp;
                    if (hit != NULL && (t == hit || t == hit->parent)) {
                        item->data.trigger.flags |= 0x100;
                    }
                }
            }
            break;
        }
    }
}

#ifdef PLATFORM_PC
/* what somebody let fall: PlaceItem looks 10 down for a floor and leaves the item in the air without one, so that
   the loot of a high flying enemy hung in the sky (always for a gargoyle, online for whoever came to the level later).
   And loot its enemy carried off the lift it began on still hung on that lift, and went up with it */
void pc_place_dropped(Item *item) {
    f32* pos;
    worldcol below;
    if (item == NULL || item->objgrp.node == NULL) return;
    if (item->objgrp.node->parent != ItemRootNode) MBNodeSetParent(item->objgrp.node, ItemRootNode);   /* PlaceItem ties it to what it lies on now */
    pos = item->objgrp.worldmat[3];
    FloorPos(pos, 0, pos[1], 1.0f);
    if (floor_col.wobj == NULL && pos[1] > WldBtm) {
        memset(&below, 0, sizeof below);
        if (FloorCollide(pos, &below, 1, 0, 1.0f, 4.0f, WldBtm - pos[1]) != NULL) pos[1] = below.mat[3][1];
    }
    PlaceItem(item);
}
#endif

static inline iteminst *GetItemInst(iteminst *ents, s32 i) {
    return &ents[i];
}

static inline void FetchItemInst(iteminst *ents, s32 i, iteminst **out) {
    *out = GetItemInst(ents, i);
}

static inline Item *NewItem(iteminst *ents, s32 i) {
    Item *obj;
    iteminst *e;
    f32 tmat[4][4];
    f32 angle;

    obj = NewItemPtr();
    FetchItemInst(ents, i, &e);
    if (e->index < 0) {
        FatalErrorC("NewItem: bad index", 0x800000);
    }
    CopyMat3(unitmat, tmat[0]);
    /* angle loaded before the matrix address, as the original evaluates it */
    angle = e->pyr[0];
    WPitchMat3(tmat[0], angle);
    angle = e->pyr[1];
    WYawMat3(tmat[0], angle);
    angle = e->pyr[2];
    WRollMat3(tmat[0], angle);
    tmat[3][0] = e->pos[0];
    tmat[3][1] = e->pos[1];
    tmat[3][2] = e->pos[2];
    SetItem(obj, e, &WorldInfo.iteminfo[e->index], tmat);
    return obj;
}

void AddItemInstList(void) {
    iteminst *ents;
    s32 i;
    s32 n;
    s32 count;
    Item *obj;
    s32 j;
    s32 off; /* unused; the original frame keeps a slot for it */

    count = 0;
    ents = WorldInfo.iteminst;
    n = WorldInfo.niteminsts;
    RandomItemNum = pbLoad;
#ifdef PLATFORM_PC
    RandomItemNum = net_item_seed(RandomItemNum);
#endif
    SetPlayerVars();
    MaxItems = n + 500;
    Items = AllocMem(MaxItems * sizeof(Item));
    for (i = 0; i < n; i++) {
        obj = NewItem(ents, i);
        if (obj != NULL && obj->info != NULL && obj->info->type == 1 && obj->info->info.subtype == 1 &&
            show_item(obj) != 0) {
            count++;
        }
    }
    MaxLevelCoins = count;
    ProcessItemWobjs();
    for (j = 0; j < NumItems; j++) {
        PlaceItem(&Items[j]);
    }
    MatchTransporters();
    LinkTriggers();
#ifdef PLATFORM_PC
    net_items_loaded();
#endif
}

s32 SafeRockSetup(s32 *itemidx, s32 max, s32 hide) {
    s32 i;
    s32 n = 0;
    Item *p;

    for (i = 0; i < NumItems; i++) {
        p = &Items[i];
        if (p->info->type == 10 && p->data.obsticle.subtype == 0x29) {
            itemidx[n] = i;
            if (hide) {
                MBTreeSetFlags(p->objgrp.node, 1, 1);
                p->data.obsticle.strength = -1;
            }
            n++;
            if (n >= max) {
                break;
            }
        }
    }
    return n;
}


static inline s32 ItemDamageLevel(Item *item) {
    s32 cur = item->health;
    s32 max = item->info->info.hitpoints;

    if (cur == 0) {
        return 0;
    } else if (cur <= max) {
        return 1;
    } else if (cur <= max * 2) {
        return 2;
    }
    return 3;
}

static inline s32 ItemFindMBObjectL1Copy(char *buf) {
    s32 id;

    id = MBOX_FindObject_Sub(buf, -1, -1, -1);
    if (id < 0) {
        strcat(buf, "L1");
        id = MBOX_FindObject_Sub(buf, -1, -1, -1);
    }
    if (id < 0) {
        strcat(buf, "ROOT");
        id = MBOX_FindObject_Sub(buf, -1, -1, -1);
    }
    return id;
}

void (SetSafeRock)(Item *item) {
    char tname[0x20];
    s32 level;
    int id;

    level = ItemDamageLevel(item);
    if (level != item->data.obsticle.strength) {
        item->data.obsticle.strength = level;
        sprintf(tname, "%s%d", item->info->info.desc, item->data.obsticle.strength);
        id = ItemFindMBObjectL1Copy(tname);
        if (id < 0) {
            MBTreeSetFlags(item->objgrp.node, 1, 1);
            item->data.obsticle.strength = -1;
        } else {
            MBSetObject(item->objgrp.node, id);
            if (level == 0) {
                item->active &= ~1;
                item->armor = -1;
            }
        }
        if (level == 0) {
            StartFXNoLoop(0x1E, item->objgrp.worldmat[3]);
        }
    }
}

void SafeRockActivate(s32 idx) {
    Item *p = &Items[idx];

    MBTreeClearFlags(p->objgrp.node, 1, 1);
    p->health = p->info->info.hitpoints * 3;
    p->data.obsticle.strength = 0;
    p->armor = p->info->info.armor;
    SetSafeRock(p);
}

BOOL SafeRockActive(s32 idx) {
    Item *p = &Items[idx];

    if (p->health > 0 && p->data.obsticle.strength > 0) {
        return TRUE;
    }
    return FALSE;
}


void DoWorldEffects(void) {
    worldobj *obj;

    switch (BossType) {
    case 42:
        DoRockFly++;
        break;
    case 41:
        obj = (worldobj *)FindWorldObject("G5BIGDIRT");
        if (obj != NULL && obj->nodeptr != NULL) {
            MBTreeSetFlags(obj->nodeptr, 1, 0);
        }
        break;
    case 44:
        obj = (worldobj *)FindWorldObject("H4NSFFXL_PURPLE");
        if (obj != NULL && obj->nodeptr != NULL) {
            MBTreeSetFlags(obj->nodeptr, 1, 0);
        }
        break;
    case 43:
        break;
    }
}

struct mbnode* (ItemGetNode)(s32 idx) {
    return Items[idx].objgrp.node;
}

static inline void RemoveItemGeo(Item *item) {
    s32 idx;

    if (item->atree.root != NULL) {
        AtreeDelete(&item->atree);
        item->atree.root = NULL;
    }
    if (item->objgrp.node != NULL) {
        MBRemoveNode(item->objgrp.node, 0);
        item->objgrp.node = NULL;
    }
    item->active = -1;
    idx = item - Items;
    if (idx < FirstEmptyItem) {
        FirstEmptyItem = idx;
    }
}

void (DeleteItem)(Item *item, s32 delchest) {
    if (delchest != 0) {
        if (item->info->type == 1 && item->data.powerup.container != NULL) {
            RemoveItemGeo(item->data.powerup.container);
        }
        if (item->info->type == 2 && item->data.container.contents != NULL) {
            RemoveItemGeo(item->data.container.contents);
        }
    }
    RemoveItemGeo(item);
}

Item* (AddItemSub)(void* info, void *mat) {
    void *ret;

    ret = NewItemPtr();
    if (mat != NULL) {
        SetItem(ret, 0, info, mat);
        PlaceItem(ret);
    } else {
        SetItem(ret, 0, info, unitmat);
    }
    return (Item*)(ret);
}

static inline s32 FindInfoIndexCopy(s32 type, s32 id, char *name) {
    iteminfo *e;
    s32 i;

    e = WorldInfo.iteminfo;
    for (i = 0; i < WorldInfo.niteminfos; i++, e++) {
        iteminfodata *sub = &e->info;
        if (strcmp(name, sub->desc) == 0 && type == e->type) {
            if (id <= 0 || id == sub->subtype) {
                return i;
            }
        }
    }
    return -1;
}

static inline Item *AddItemSubCopy(iteminfo *info, f32 *mat) {
    Item *ret;

    ret = NewItemPtr();
    if (mat != NULL) {
        SetItem(ret, 0, info, mat);
        PlaceItem(ret);
    } else {
        SetItem(ret, 0, info, unitmat);
    }
    return ret;
}

/* Look up an item definition by name, type and (if > 0) level, and spawn it. */
Item* (AddItem)(s32 type, s32 subtype, char *desc, void *mat) {
    s32 i;
    Item *ret;

#ifdef PLATFORM_PC
    if (net_follows() || net_replays()) {
        return NULL;   /* online the host adds it, and tells */
    }
#endif
    i = FindInfoIndexCopy(type, subtype, desc);
    if (i < 0) {
        Errorf("Unable to AddItem '%s'", desc);
        return NULL;
    }
    ret = AddItemSubCopy(&WorldInfo.iteminfo[i], mat);
#ifdef PLATFORM_PC
    net_item_made(ret);
#endif
    return ret;
}

s32 (OnWobj)(void *wobj, s32 check_enemies) {
    Player *p;
    Enemy *q;
    s32 i;

    p = players;
    q = enemies;
    for (i = 0; i < MAX_PLAYERS; i++, p++) {
        if (p->state == 1 || p->state == 8 || PlayerSelecting(i)) {
            if ((void *)p->floor_wobj == wobj) {
                return 2;
            }
        }
    }
    if (check_enemies) {
        for (i = 0; i < NumEnemies; i++, q++) {
            if (q->state == 1 && (void *)q->floor_wobj == wobj) {
                return 1;
            }
        }
    }
    return 0;
}

f32 (DistanceToClosestPlayer)(f32 *pos) {
    Player *p;
    s32 i;
    f32 min_dist;
    f32 v[9];
    f32 dx, dy, dz;

    min_dist = 1000.0f;
    if (game_mode == 0x8008) {
        v[0] = pos[0];
        v[1] = pos[1];
        v[2] = pos[2];
        v[3] = 0.0f;
        dx = Cam[0].mat[3][0] - v[0];
        dy = Cam[0].mat[3][1] - v[1];
        dz = Cam[0].mat[3][2] - v[2];
        if (sqrtf(dx * dx + dy * dy + dz * dz) < 100.0 && MBWorldSphereVisible(v, 2.0f) != 0) {
            min_dist = 10.0f;
        }
    } else {
        for (i = 0, p = players; i < MAX_PLAYERS; i++, p++) {
            if (p->state == 1) {
                dx = p->pos[0] - pos[0];
                dy = p->pos[1] - pos[1];
                dz = p->pos[2] - pos[2];
                dx = sqrtf(dx * dx + dy * dy + dz * dz);
                if (dx < min_dist) {
                    min_dist = dx;
                }
            }
        }
    }
    return min_dist;
}

s32 (generate_now)(Item *item, f32 *ipos, s32 max, s32 onscreen) {
    gendata *p = &item->data.gen;

    if ((paused | cam_wait) != 0) {
        return 0;
    }
    if (p->counter > 0) {
        p->counter -= vb_elapsed;
        return 0;
    }
    if (max <= 0) {
        return 0;
    }
    if (no_enemy_slot != 0 && onscreen == 0) {
        return 0;
    }
    if (game_mode == 0x400C) {
        return 0;
    }
    if (DistanceToClosestPlayer(ipos) > 1000.0) {
        return 0;
    }
    return 1;
}

void (generate_single)(Item *item, s32 algorithm, s32 must) {
    gendata *sub = &item->data.gen;
    Vec3f pos;
    Vec3f vel;
    s32 idx;
    Enemy *q;
    f64 a;
    f32 scale;

    if (item->data.gen.numenemies != 0) {
        return;
    }
    scale = item->info->info.radius;
    pos.x = item->objgrp.coll_pos[0];
    pos.y = item->objgrp.coll_pos[1];
    pos.z = item->objgrp.coll_pos[2];
    vel.x = item->objgrp.worldmat[2][0];
    vel.y = item->objgrp.worldmat[2][1];
    vel.z = item->objgrp.worldmat[2][2];
    idx = generate_enemy((f32 *)&pos, sub->etype, sub->strength, (f32 *)&vel, sub->ai, item, must, scale);
    if (idx < 0) {
        return;
    }
    q = &enemies[idx];
    q->birth_style = (algorithm == 0xF) ? 2 : 0;
    q->algorithm = algorithm;
    if (algorithm == 0xB) {
        q->state = 7;
    }
    q->ang = sub->ang + q->genang_offset;
    a = q->ang;
    if (a > 3.141592654) {
        a -= 6.283185308;
    } else if (a <= -3.141592654) {
        a = 6.283185308 + a;
    }
    q->ang = a;
    q->angbak = q->ang;
    q->pyr[0] = 0.0f;
    q->pyr[1] = q->ang;
    q->pyr[2] = 0.0f;
    q->birth_pos[0] = q->objgrp.worldmat[3][0];
    q->birth_pos[1] = q->objgrp.worldmat[3][1];
    q->birth_pos[2] = q->objgrp.worldmat[3][2];
    sub->numenemies++;
}


void (place_logic12)(gendata *gen, s32 e) {
    Enemy *ep;
    f32 xform[4][4];
    f32 pos[3];
    f32 out[3];
    f32 rot[3];
    f32 svec[3];
    f32 unused;
    f64 a;

    ep = &enemies[e];
    ep->flag1 = 0;
    switch (gen->num_generated) {
    case 0: {
        {
            a = 1.570796327;
            a += gen->ang;
            pos[0] = ep->objgrp.worldmat[3][0];
            pos[1] = ep->objgrp.worldmat[3][1];
            pos[2] = ep->objgrp.worldmat[3][2];
            if (a > 3.141592654) {
                a -= 6.283185308;
            } else if (a <= -3.141592654) {
                a = 6.283185308 + a;
            }
            rot[0] = 0.0f;
            rot[1] = a;
            rot[2] = 0.0f;
            CreateYPRMatrix((f32 *)&xform[0][0], rot);
            svec[0] = 0.0f;
            svec[1] = 0.0f;
            svec[2] = 3.5f;
            WorldVector(svec, out, (f32 *)xform);
            ep->dest[0] = pos[0] + out[0];
            ep->dest[1] = pos[1] + out[1];
            ep->dest[2] = pos[2] + out[2];
        }
        if (trans_enemy(e, ep->dest) != 0) {
            ep->flag1 = 1;
        }
        break;
    }
    case 1: {
        {
            a = gen->ang;
            a -= 1.570796327;
            pos[0] = ep->objgrp.worldmat[3][0];
            pos[1] = ep->objgrp.worldmat[3][1];
            pos[2] = ep->objgrp.worldmat[3][2];
            if (a > 3.141592654) {
                a -= 6.283185308;
            } else if (a <= -3.141592654) {
                a = 6.283185308 + a;
            }
            rot[0] = 0.0f;
            rot[1] = a;
            rot[2] = 0.0f;
            CreateYPRMatrix((f32 *)&xform[0][0], rot);
            svec[0] = 0.0f;
            svec[1] = 0.0f;
            svec[2] = 3.5f;
            WorldVector(svec, out, (f32 *)xform);
            ep->dest[0] = pos[0] + out[0];
            ep->dest[1] = pos[1] + out[1];
            ep->dest[2] = pos[2] + out[2];
        }
        if (trans_enemy(e, ep->dest) != 0) {
            ep->flag1 = 2;
        }
        break;
    }
    default:
        ep->dest[0] = ep->objgrp.worldmat[3][0];
        ep->dest[1] = ep->objgrp.worldmat[3][1];
        ep->dest[2] = ep->objgrp.worldmat[3][2];
        ep->flag1 = 4;
        break;
    }
    if (ep->flag1 != 0) {
        gen->numenemies++;
        gen->num_generated++;
        ep->birth_pos[0] = ep->objgrp.worldmat[3][0];
        ep->birth_pos[1] = ep->objgrp.worldmat[3][1];
        ep->birth_pos[2] = ep->objgrp.worldmat[3][2];
#ifdef PLATFORM_PC
        if (gen->numenemies >= coop_enemy_cap(gen->maxenemies)) {
#else
        if (gen->numenemies >= gen->maxenemies) {
#endif
            gen->flags = 7;
            gen->num_generated = 3;
        }
    }
}


static inline s32 SkipItem(Item *item) {
    s32 skip = 0;

    switch (item->info->type) {
    case 13:
        skip = 1;
        break;
    case 1:
        if (item->data.powerup.container != NULL) {
            skip = 1;
        }
        break;
    case 8:
        if ((item->action != 2 && item->action != 4) || !(item->active & 1)) {
            skip = 1;
        }
        break;
    }
    return skip;
}

static inline void GetItemPos(Item *item, f32 *pos) {
    pos[0] = item->objgrp.coll_pos[0];
    pos[1] = item->objgrp.coll_pos[1];
    pos[2] = item->objgrp.coll_pos[2];
}

static inline void GetItemDir(Item *item, f32 *dir) {
    dir[0] = item->objgrp.worldmat[2][0];
    dir[1] = item->objgrp.worldmat[2][1];
    dir[2] = item->objgrp.worldmat[2][2];
}

Item *(find_closest_item)(f32 *pos, f32 rad, s32 type, f32 *mindist, f32 *mindist2) {
    f32 ipos[3];
    f32 tpos[3];
    f32 mind;
    f32 mind2;
    f32 d;
    Item *p;
    Item *best;
    s32 i;
    s32 kind;

    mind2 = mind = 100000.0f;
    best = NULL;
    StartItemGrid(pos, rad);
    while ((i = NextGridItem()) >= 0) {
        p = &Items[i];
        if (p->active == -1 || (p->active & 0x8100)) {
            continue;
        }
        if (p->info->info.coltype == 0) {
            continue;
        }
        if (type != 0) {
            if (p->info->type != type) {
                continue;
            }
            if (type == 4 && (p->data.enemy.flags & 1)) {
                continue;
            }
        }
        kind = p->info->type;
        if (kind == -1 || p->minoff != 0) {
            continue;
        }
        if (SkipItem(p)) {
            continue;
        }
        GetItemPos(p, ipos);
        tpos[0] = ipos[0] - pos[0];
        tpos[1] = ipos[1] - pos[1];
        tpos[2] = ipos[2] - pos[2];
        d = fqdist(tpos[0], tpos[2]) - p->info->info.radius;
        if (d < mind2) {
            mind2 = d;
        }
        if (((p->active & 0x40) || (p->active & 0x4000)) && d < mind) {
            mind = d;
            best = p;
        }
    }
    if (mindist != NULL) {
        *mindist = mind;
    }
    if (mindist2 != NULL) {
        *mindist2 = mind2;
    }
    return best;
}


#ifdef PLATFORM_PC
/* triggerstate has room for four players beside its two state bits: players 5 to 8 share the bits of 1 to 4 there, and
   `checked` (which nothing uses) keeps the full list */
static s32 pc_trig_mask(worldobj *t, s32 mask) {
    t->checked = (s8)mask;
    return (mask | mask >> 4) & 0xF;
}
#define TRIG_MASK(t, mask) pc_trig_mask(t, mask)
#else
#define TRIG_MASK(t, mask) (mask)
#endif
void ProcessItemWobjs(void) {
    s32 n;
    s32 i;
    s32 mode;
    s32 played;
    s32 moved;
    worldobj *act;
    s32 state;
    s32 prev;
    s32 open;
    s32 alpha;
    f32 t;
    f32 d;
    f32 step;
    s32 type;
    u32 flags;
    s32 info;
    f32 pos[3];
    f32 unused;

    played = 0;
    for (i = 0; i < num_item_wobjs; i++) {
        act = item_wobjs[i];
        state = act->triggerstate;
        prev = act->ptriggerstate;
        n = OnWobj(act, 1);
        pos[0] = act->nodeptr->mat[3][0];
        pos[1] = act->nodeptr->mat[3][1];
        pos[2] = act->nodeptr->mat[3][2];
        t = item_wobj_snd[i];
        info = act->triggertype;
        type = info & 0xFF;
        mode = (info >> 8) & 0xFF;
        if (t >= 0.0f && menu_on == 0 && start_of_stage == 0) {
            if (type == 0x14 || type == 0x16) {
                if ((state ^ prev) & 0x20) {
                    if (state & 0x20) {
                        AudioBridgeOpen(pos);
                    } else {
                        AudioBridgeClose(pos);
                    }
                }
            } else if (t >= 10.0f) {
                if (11.0f == t) {
                    if ((state & 0x20) && !(prev & 0x20) && (act->flags & 0xC00000)) {
                        AudioTrapSwitch(pos, t - 10.0f);
                    }
                } else if ((state ^ prev) & 0x10) {
                    AudioTrapSwitch(pos, t - 10.0f);
                }
            } else if (state & 0x10) {
                if (played == 0) {
                    played = AudioElevator(0, pos, t);
                }
            } else if (prev & 0x10) {
                AudioElevator(2, pos, t);
            }
        }
        act->ptriggerstate = state;
        moved = 0;
        act->nocol = moved;
        flags = act->flags;
        if (flags & 0x800) {
            moved = 0;
            if (state & 0x20) {
                WorldPsysActivate(act);
            } else {
                WorldPsysDeActivate(act);
            }
        } else if (mode & 0x10) {
            if (mode & 0x20) {
                open = (state & 0x2F) ? TRUE : FALSE;
            } else {
                open = (state & 0xF) ? FALSE : TRUE;
            }
            act->nocol = open ? 0xFF : 0;
            moved = 0;
            if (act->nodeptr != NULL) {
                if (act->nodeptr->flags & 0x200) {
                    alpha = 0xFF - act->nodeptr->alpha;
                } else {
                    alpha = 0;
                }
                if (open) {
                    if (alpha < 0xFF) {
                        if (start_of_stage != 0) {
                            alpha = 0xFF;
                        } else {
                            alpha += vb_elapsed * 8;
                        }
                        if (alpha >= 0xF8) {
                            MBTreeSetFlags(act->nodeptr, 2, 0);
                            MBTreeSetAlpha(act->nodeptr, 0xFF, 1);
                        } else {
                            MBTreeClearFlags(act->nodeptr, 2, 0);
                            MBTreeSetAlpha(act->nodeptr, alpha, 1);
                            moved = 1;
                        }
                    }
                } else {
                    MBTreeClearFlags(act->nodeptr, 2, 0);
                    if (alpha != 0) {
                        if (start_of_stage != 0) {
                            alpha = 0;
                        } else {
                            alpha -= vb_elapsed * 8;
                        }
                        moved = 1;
                        if (alpha < 0) {
                            alpha = 0;
                        } else {
                            moved = 1;
                        }
                        MBTreeSetAlpha(act->nodeptr, alpha, 1);
                    }
                }
            }
        } else if (flags & 0x02000000) {
            if (!(mode & 8) && n >= 2) {
                act->flags = flags | 0x300000;
                act->triggerstate &= ~0x10;
                continue;
            }
            moved = 1;
            if (mode & 0x20) {
                if (state & 0xF) {
                    state |= 0x30;
                    act->flags &= ~0x300000;
                } else if (flags & 0x800000) {
                    state &= ~0x30;
                    moved = 0;
                    act->flags |= 0x300000;
                }
            } else {
                if (state & 0x20) {
                    act->flags |= 0x200000;
                    act->flags &= ~0x100000;
                } else {
                    act->flags |= 0x100000;
                    act->flags &= ~0x200000;
                }
                if (((act->flags & 0x100000) && (act->flags & 0x400000)) ||
                    ((act->flags & 0x200000) && (act->flags & 0x800000))) {
                    moved = 0;
                }
            }
        } else {
            if (!(mode & 8) && n >= 2) {
                act->nodeptr->mat[3][1] = item_wobj_inity[i] + item_wobj_y[i];
                continue;
            }
            if (state & 0x20) {
                d = item_wobj_endy[i] - item_wobj_y[i];
            } else {
                d = item_wobj_starty[i] - item_wobj_y[i];
            }
            moved = 1;
            step = 4.0 * SPF;
            if (d > 0.001) {
                if (d > step) {
                    d = step;
                }
            } else if (d < -0.001) {
                step = -step;
                if (d < step) {
                    d = step;
                }
            } else if (mode & 0x20) {
                state ^= 0x20;
            } else {
                moved = 0;
            }
            if (moved) {
                item_wobj_y[i] += d;
                act->flags |= 0x08000000;
            } else {
                act->flags &= ~0x08000000;
            }
            act->nodeptr->mat[3][1] = item_wobj_inity[i] + item_wobj_y[i];
        }
        if (moved) {
            if (!(mode & 8)) {
                act->nocol = 1;
            }
            if (!(state & 0x10)) {
                state |= 0x10;
            }
            act->flags |= 0x20000000;
        } else {
            state &= ~0x10;
            act->flags &= ~0x20000000;
        }
        if (!(mode & 0x47)) {
            if (mode & 0x10) {
                if (!n) {
                    state = 0;
                }
            } else {
                state = 0;
            }
        }
        act->triggerstate = state;
    }
    if (played == 0) {
        AudioElevator(-1, NULL, 0);
    }
}

BOOL IsGoldActive(void) {
    s32 i;
    BOOL result = FALSE;
    Item *p = Items;

    for (i = 0; i < NumItems; i++, p++) {
        if (p->active != -1 && p->info->type == 1 && p->info->info.subtype == 1) {
            result = TRUE;
        }
    }
    return result;
}


/* type 1, subtype 2: Xbox enum item_type ITEM_POWERUP, item_subtype ITEM_KEY. */
static inline s32 ItemIsKey(Item *o, s32 type) {
    s32 r = FALSE;

    if (type == 1 && o->info->info.subtype == 2) {
        r = TRUE;
    }
    return r;
}

static inline s32 ItemForceShown(Item *o, s32 type) {
    if (ItemIsKey(o, type)) {
        return TRUE;
    }
    return FALSE;
}

static inline s32 ItemToggleTime(Item *o, s8 state) {
    s32 t;

    if (state != 0) {
        t = o->info->info.activeon << 1;
    } else {
        t = o->info->info.activeoff << 1;
        if (o->info->type == 8) {
            t = t * level_data->trap_rate;
        }
    }
    return t;
}

static inline void ActivateNearestEnemy(Item *pos) {
    f32 d;
    Item *p = find_closest_item(pos->objgrp.worldmat[3], 10.0f, 4, &d, 0);

    if (p != NULL && d < 10.0) {
        p->data.enemy.flags |= 1;
    }
}

/* PS2/Xbox items.c static did_generate(item, max) (the PS2 ProcessItems
 * calls it after generate_enemy). */
static inline void did_generate(Item *item, s32 max) {
    gendata *g = &item->data.gen;

    g->counter = (s16)(s32)(6.0f * g->interval * (1.0f + g->genratio));
#ifdef PLATFORM_PC
    g->counter = (s16)coop_spawn_wait(g->counter);
#endif
    g->genratio += 1.0f / (2.0f * max);
    if (g->genratio > 1.0f) {
        g->genratio = 0.0f;
    }
}

static inline void wrapP(f32 *a) {
    *a = wrapAngle(*a);
}

static inline void place_logic13(gendata *gen, s32 e) {
    Enemy *ep = &enemies[e];

    if (gen->tail < 0) {
        ep->prev_enemy = -1;
    } else {
        enemies[gen->tail].next_enemy = e;
        ep->prev_enemy = gen->tail;
    }
    ep->next_enemy = -1;
    gen->tail = e;
    gen->numenemies++;
    gen->num_generated++;
}

static inline void place_logic14(gendata *gen, s32 e) {
    Enemy *ep = &enemies[e];

    if (gen->num_generated & 1) {
        ep->ang -= 0.7853981635;
        ep->flag1 = -1;
    } else {
        ep->ang += 0.7853981635;
        ep->flag1 = 1;
    }
    ep->ang = wrapAngle(ep->ang);
    ep->angbak = ep->ang;
    gen->numenemies++;
    gen->num_generated++;
}

static inline void setmin_(f32 *a, f32 b) {
    if (b < *a) {
        *a = b;
    }
}

static inline f32 distance_to_closest_player(f32 *pos) {
    Player *p;
    s32 k;
    f32 d, dz, dy, dx;
    f32 best;

    best = 100000.0f;
    for (k = 0, p = players; k < MAX_PLAYERS; k++, p++) {
        if (p->state == 1) {
            dx = pos[0] - p->pos[0];
            dy = pos[1] - p->pos[1];
            dz = pos[2] - p->pos[2];
            d = sqrtf(dx * dx + dy * dy + dz * dz);
            setmin_(&best, d);
        }
    }
    return best;
}

void ProcessItems(void) {
    Item *o;
    s32 i;
    s32 mode;
    s32 bestTime;
    s32 bestId;
    s32 n;
    s32 tt;
    f32 fw;
    f32 dpos[3];
    f32 ipos[4];
    f32 idir[4];
    f32 camdelta[4];
    s32 unused8C[5];

    if (game_mode == 0x8008) {
        mode = 0;
    } else if (game_mode == 0x4010) {
        mode = start_of_stage;
    } else {
        mode = 1;
    }
    no_enemy_slot = 0;
    RandomItemNum++;
    find_enemy_slot(0, -1);
    bestTime = -1;
    bestId = 0;
    if (end_of_stage == 0) {
        ExitState = 0;
    }
    if (NumInGamePlayers == 0) {
        SetPlayerVars();
    }

    for (i = 0, o = Items; i < NumItems; i++, o++) {
        s32 type;
        s32 vis;
        s32 force;

        if (o->active == -1) {
            continue;
        }
        type = o->info->type;
        if (type == -1) {
            continue;
        }
        vis = MBWorldSphereVisible(o->objgrp.attn_pos, o->visrad);
        if (vis != 0 && StdCam != NULL && (u32)(newcam_mode - 1) <= 1) {
            camdelta[0] = StdCam->attn.x - o->objgrp.attn_pos[0];
            camdelta[1] = StdCam->attn.y - o->objgrp.attn_pos[1];
            camdelta[2] = StdCam->attn.z - o->objgrp.attn_pos[2];
            if (camdelta[0] * camdelta[0] + camdelta[1] * camdelta[1] + camdelta[2] * camdelta[2] > debugcam_item_dist_sq) {
                vis = 0;
            }
        }
#ifdef PLATFORM_PC
        if (vis == 0) {
            vis = party_near(o->objgrp.attn_pos, o->visrad); /* a hero away from the main view sees it */
        }
        if (vis == 0 && net_on() && ((o->active & 0x100) || (type == 10 && (o->active & 1)))) {
            vis = 1; /* another PC's hero took or broke it: it goes away here too */
        }
#endif
        if (mode == 0 || o->info->type == 10) {
            if (vis != 0) {
                o->active |= 0x4000;
            } else {
                o->active &= ~0x4000;
            }
        }
        force = ItemForceShown(o, type);

        if (o->minoff == 1 || (o->minoff == 2 && (force || Options.items || Options.players))) {
            if (!vis || force || Options.items || Options.players) {
                if (!show_item(o)) {
                    continue;
                }
                o->minoff = 0;
                MBTreeClearFlags(o->objgrp.node, 2, 0);
            } else {
                if (mode == 0) {
                    o->minoff = 2;
                }
                continue;
            }
        } else if (o->minoff == 0) {
            if (!show_item(o) && (!vis || Options.items || Options.players)) {
                o->minoff = 1;
                MBTreeSetFlags(o->objgrp.node, 2, 0);
                continue;
            }
        } else {
            continue;
        }

        if (!(o->active & 0x40) && !vis && !((o->active & 4) && o->action > 0) &&
            !(o->info->type == 2 && o->action > 0)) {
            continue;
        }
        if (o->activetime > 0) {
            o->activetime -= vb_elapsed;
        }
        if ((o->active & 0x100) && o->activetime <= 0) {
            RemoveItemGeo(o);
        } else if (!(o->active & 1)) {
            if (o->atree.root != NULL) {
                s32 mode;
                s32 act;
                s32 dact;

                mode = o->action == o->daction ? 0 : 2;
                act = o->action;
                dact = o->daction;
                if (o->info->type == 5) {
                    if (act == 0 && dact == 2) {
                        dact = 1;
                    } else if (act == 2 && dact == 0) {
                        dact = 3;
                    }
                    mode = 1;
                }
                if (AnimateATree(&o->atree, dact, mode) & 3) {
                    o->action = o->daction;
                }
            }
        } else if (o->atree.root != NULL) {
            animinfo *a = &o->atree.animinfo;
            s32 m = 2;

            if (o->activetime <= 0) {
                if (o->active & 4) {
                    if (++o->daction >= a->numseqs) {
                        if (o->active & 2) {
                            o->daction--;
                        } else {
                            o->daction = 0;
                        }
                    }
                }
                if (o->active & 0x80) {
                    o->active &= ~1;
                }
            }
            if (o->action == o->daction) {
                m = 0;
            }
            if (AnimateATree(&o->atree, o->daction, m) & 3) {
                if (!(o->active & 0x400)) {
                    s32 t;
                    s32 d;
                    s32 r;

                    if (o->daction != 0) {
                        t = o->info->info.activeon << 1;
                    } else {
                        t = o->info->info.activeoff << 1;
                        if (o->info->type == 8) {
                            t = t * level_data->trap_rate;
                        }
                    }
                    d = (s32)(0.5 + a->numframes * a->seqscale) << 1;

                    if (o->info->type == 8 && a->numseqs > 4 && t < 0) {
                        t = 0;
                        d = 0;
                    }
                    r = t;
                    if (t == 0) {
                        r = d;
                    } else if (r < 0) {
                        r = (-r >> 1) + RandInt(-r);
                    }
                    o->activetime = r;
                }
                o->action = o->daction;
            }
        } else if (o->activetime <= 0) {
            if ((o->active & 4) && (o->action == 0 || !(o->active & 2))) {
                o->action = (s8)(o->action ? 0 : 1);
                tt = ItemToggleTime(o, o->action);
                if (tt < 0) {
                    n = -tt;
                    tt = (n >> 1) + RandInt(n);
                }
                o->activetime = tt;
            }
            if (o->active & 0x80) {
                o->active &= ~1;
            }
        }
    }

    OnRotator = -1;
    for (i = 0, o = Items; i < NumItems; i++, o++) {
        s32 type;

        n = 1;
        if (o->active == -1) {
            continue;
        }
        if (o->active & 0x8100) {
            continue;
        }
        GetObjWorldMat(&o->objgrp, o->coll_offset, o->coll_offset);
        type = o->info->type;
        if (type == -n) {
            continue;
        }
        if (o->minoff != 0) {
            continue;
        }
        if (!(type == 3 && o->data.gen.ai == 15) && !(type == 12 && o->info->info.subtype == 2) &&
            !(o->active & 0x40) && !(o->active & 0x4000)) {
            continue;
        }

        switch (type) {
        case 1:
            if (o->data.powerup.nograb > 0) {
                o->data.powerup.nograb -= vb_elapsed;
            }
            switch (o->info->info.subtype) {
            case 4:
                break;
            case 15:
                if (o->active & 0x800) {
                    s32 n;

                    if (CrystalActiveTime == 0.0) {
                        break;
                    }
                    if (CrystalActiveTime > 0.0) {
                        if (FindLookoutParam(0) != NULL) {
                            f32 h = 1.75 + (Time - CrystalActiveTime);

                            if (fqdist(o->objgrp.worldmat[3][0] - zerovector[0], o->objgrp.worldmat[3][2] - zerovector[2]) > 15.0 * h) {
                                break;
                            }
                        }
                    }
                    n = MBTreeGetAlpha(o->objgrp.node) - 8;
                    if (n <= 0) {
                        o->active &= ~0x800;
                        n = 0;
                    }
                    MBTreeSetAlpha(o->objgrp.node, n, 1);
                }
                break;
            }
            break;

        case 3: {
            gendata *s = &o->data.gen;
            f32 ic;
            s32 imp;
            s32 f = o->active & 0x4000;
            s32 cnt;
            s32 idx;
            Enemy *e;

            if (Options.gen_active <= 1 || Options.gen_active == 2) {
                break;
            }
            if (s->strength <= 0 || s->etype == -1) {
                break;
            }
            cnt = s->maxenemies;
#ifdef PLATFORM_PC
            cnt = coop_enemy_cap(cnt);
#endif
            if (s->ai == 15) {
                generate_single(o, 15, 0);
                break;
            }
            if (s->numenemies >= cnt) {
                break;
            }
            GetItemPos(o, ipos);
            if (!generate_now(o, ipos, cnt, f)) {
                break;
            }
            ic = o->info->info.radius;
            GetItemDir(o, idir);
            if (s->ai == 12 && s->num_generated >= 3) {
                s->num_generated -= 3;
                s->flags = 0;
            }
            imp = f ? 0 : -1;
            idx = generate_enemy(ipos, s->etype, s->strength, idir, s->ai, o, imp, ic);
            if (idx < 0) {
                break;
            }
            e = &enemies[idx];
            did_generate(o, cnt);
            e->birth_style = 0;
            e->ang = s->ang + e->genang_offset;
            e->ang = wrapAngle(e->ang);
            e->angbak = e->ang;
            e->birth_pos[0] = e->objgrp.worldmat[3][0];
            e->birth_pos[1] = e->objgrp.worldmat[3][1];
            e->birth_pos[2] = e->objgrp.worldmat[3][2];
            e->pyr[0] = 0.0f;
            e->pyr[1] = e->ang;
            e->pyr[2] = 0.0f;
            if (s->ai == 12) {
                place_logic12(s, idx);
            } else if (s->ai == 13) {
                place_logic13(s, idx);
            } else if (s->ai == 14) {
                place_logic14(s, idx);
            } else {
                s->numenemies++;
                s->num_generated++;
            }
            break;
        }

        case 8:
            if (StopTime != 0) {
                o->action = 0;
                o->daction = 0;
                o->atree.animinfo.animseq = 0;
                o->activetime = 30;
            } else if (o->paction == 0 && o->action == 1 && o->info->info.subtype == 4) {
                dpos[0] = Cam[0].attn[0] - o->objgrp.worldmat[3][0];
                dpos[1] = Cam[0].attn[1] - o->objgrp.worldmat[3][1];
                dpos[2] = Cam[0].attn[2] - o->objgrp.worldmat[3][2];
                if (sqrtf(dpos[0] * dpos[0] + dpos[1] * dpos[1] + dpos[2] * dpos[2]) < 40.0) {
                    AudioTentacle(o->objgrp.worldmat[3]);
                }
            }
            o->paction = o->action;
            break;

        case 2: {
            Item *c;

            if (o->action == 0 && o->data.container.timer > 0) {
                Vec3f rot;
                s32 unusedR[1];

                rot.x = 0.0f;
                rot.y = o->data.container.yaw;
                rot.z = 0.0f;
                if ((o->data.container.timer -= vb_elapsed) <= 0) {
                    o->data.container.timer = 0;
                } else {
                    rot.x += ((o->data.container.timer + 4) & 8 ? -3.141592654 / 60 : 3.141592654 / 60);
                    wrapP(&rot.x);
                    rot.y += (o->data.container.timer & 8 ? 3.141592654 / 45 : -3.141592654 / 45);
                    wrapP(&rot.y);
                }
                CreateYPRMatrix(o->objgrp.worldmat[0], (f32 *)&rot);
                UpdateObjWorldMat(&o->objgrp);
            }
            c = o->data.container.contents;
            if (c != NULL && o->atree.root != NULL && o->info->info.subtype != 0x2C) {
                struct mbnode *m = c->objgrp.node;

                if (o->action < 2) {
                    animinfo *a = &o->atree.animinfo;
                    f32 sc;

                    if (o->action == 0) {
                        sc = 0.2f;
                    } else if (a->numframes > 1) {
                        sc = 0.8 * ((1.0 + a->frame) / a->numframes) + 0.2;
                    } else {
                        sc = 1.0f;
                    }
                    MBTreeSetFlags(m, 8, 0);
                    m->scale[0] = sc;
                    m->scale[1] = sc;
                    m->scale[2] = sc;
                } else {
                    MBTreeClearFlags(m, 8, 0);
                }
            }
            if (o->action == 2) {
                s32 k;
                s32 sub = o->info->info.subtype;

                if (sub == 0x2C) {
                    f32 amt = 50.0 * level_data->trap_damage;

                    GetItemPos(o, ipos);
                    StartExplosion((u8 *)o->objgrp.worldmat, 0x1D, amt);
                    AudioBarrelExplode(ipos);
                    RemoveItemGeo(o);
                    NewHelp(0x89, -1, 0);
                } else if (o->data.container.contents == NULL && sub != 0x2B && sub != 0x2F) {
                    RemoveItemGeo(o);
                }
                for (k = 0; k < ENEMY_SLOTS; k++) {
                    Enemy *e = &enemies[k];
                    s32 *p = &e->guard_closest;

                    if (k == *p) {
                        e->guard_mode = 0;
                        *p = -1;
                        e->guard_dist = 100000.0f;
                    }
                }
            }
            break;
        }

        case 4:
            ProcessEnemyItem(o, ipos, idir);
            break;

        case 5: {
            s32 mask = 0;
            s32 next = o->daction;
            s32 sub = o->info->info.subtype;
            worldobj *t;
            s32 fl;
#ifdef PLATFORM_PC
            s32 pc_state, pc_flags;
#endif

            if (o->active & 0x400) {
                break;
            }
            if (o->data.trigger.idletime > 0) {
                o->data.trigger.idletime -= vb_elapsed;
            }
            t = o->data.trigger.target;
#ifdef PLATFORM_PC
            if (net_follows()) {   /* online the host works the switches */
                if ((o->data.trigger.flags & 0x40) && o->playermask != 0) {   /* what is missing: each PC tells its own heroes */
                    s32 v = o->data.trigger.id;
                    if (v < 100) {
                        if (AnyPlayerHasAllCrystals(v) == 0) {
                            TowerNeedCrystalsMsg(o->playermask, v);
                        }
                    } else if (v - 101 < 3 && AnyPlayerHasAllGargItems(v - 101) == 0) {
                        TowerNeedGargItemsMsg(o->playermask, v - 101);
                    }
                }
                o->playermask = 0;
                o->atree.animinfo.repeat = 0;
                break;
            }
            pc_state = t != NULL ? t->triggerstate : 0;
            pc_flags = t != NULL ? t->flags : 0;
#endif
            if (o->data.trigger.flags & 0x40) {
                s32 v = o->data.trigger.id;
                Item *p;

                if (o->data.trigger.id < 100) {
                    if (o->playermask != 0 && AnyPlayerHasAllCrystals(o->data.trigger.id) == 0) {
                        TowerNeedCrystalsMsg(o->playermask, o->data.trigger.id);
                        o->playermask = 0;
                    }
                } else {
                    s32 w = v - 101;

                    if (o->playermask != 0 && AnyPlayerHasAllGargItems(w) == 0) {
                        if (w < 3) {
                            TowerNeedGargItemsMsg(o->playermask, w);
                        }
                        o->playermask = 0;
                    }
                }
                for (p = o; p != NULL; p = p->data.trigger.next) {
                    p->playermask = o->playermask;
                }
            }
            if (o->playermask != 0) {
                if (o->data.trigger.flags & 0x100) {
                    s32 bits = -(1 << MAX_PLAYERS);
                    s32 k;

                    for (k = 0; k < MAX_PLAYERS; k++) {
                        if (players[k].state == 1 &&
                            (players[k].floor_wobj == (worldobj *)t ||
                             (players[k].floor_wobj != NULL && players[k].floor_wobj->parent == t))) {
                            bits |= 1 << k;
                        }
                    }
                    o->playermask &= bits;
                }
                mask = o->playermask;
            }
            fl = o->data.trigger.flags;
            if (fl & 0x400) {
                if (mask != ActivePlayerMask) {
                    o->playermask = 0;
                    mask = 0;
                    if (t != NULL) {
                        t->flags &= ~0x04000000;
                    }
                } else if (t != NULL) {
                    t->flags |= 0x04000000;
                }
            }
            if (t != NULL) {
                if (fl & 1) {
                    if (mask != 0) {
                        if (((s8)t->triggerstate & ~0xF) == 0x20) {
                            t->triggerstate &= 0xF;
                        }
                        o->daction = 2;
                    } else {
                        o->daction = (s8)((t->triggerstate & 0x20) ? 0 : 2);
                    }
                } else if (fl & 2) {
                    if (mask != 0) {
                        if (!((s8)t->triggerstate & ~0xF)) {
                            t->triggerstate &= 0xF;
                            t->triggerstate |= 0x20;
                        }
                        o->daction = 2;
                    } else {
                        o->daction = (s8)((t->triggerstate & 0x20) ? 2 : 0);
                    }
                    if (sub == 0x17 && !(game_mode & 0x8000)) {
                        NewHelp(5, -1, o->objgrp.attn_pos);
                    }
                } else if (fl & 4) {
                    if (mask != 0) {
                        s32 b = (s8)t->triggerstate;
                        s32 ok = TRUE;
#ifdef PLATFORM_PC
                        s32 lo = (b & 0xF) ? (u8)t->checked : 0; /* who stands on it (pc_trig_mask) */
#else
                        s32 lo = b & 0xF;
#endif

                        if (!(b & 0x10)) {
                            if (lo < (lo | mask)) {
                                t->triggerstate &= ~0xF;
                                t->triggerstate |= TRIG_MASK(t, mask);
                            }
                            if (o->data.trigger.idletime <= 0) {
                                t->triggerstate ^= 0x20;
                                t->triggerstate &= ~0xF;
                                t->triggerstate |= TRIG_MASK(t, mask);
                            } else {
                                ok = FALSE;
                            }
                            if (ok) {
                                o->data.trigger.idletime = 120;
                            }
                        } else {
                            o->data.trigger.idletime = 120;
                        }
                        o->daction = 2;
                    } else {
                        o->daction = 0;
                        if (fl & 0x800) {
                            o->data.trigger.idletime = (NumInGamePlayers - 1) * 60;
                        }
                    }
                } else {
                    if (mask != 0) {
                        t->triggerstate = (s8)TRIG_MASK(t, mask);
                        t->triggerstate |= 0x20;
                        o->daction = 2;
                    } else {
                        o->daction = (s8)((t->triggerstate & 0x20) ? 2 : 0);
                    }
                }
            } else {
                if (fl & 4) {
                    o->daction = (s8)(mask ? 2 : 0);
                } else if (mask != 0) {
                    o->daction = 2;
                }
            }
            if (o->daction != 0 && next == 0) {
                if (fl & 0x1000) {
                    ShakeCamera(0, 0, 0xB4, 0x64, 0.1f);
                }
                if (fl & 0x2000) {
                    ActivateNearestEnemy(o);
                }
                if (o->data.trigger.camid >= 0 && mask != 0) {
                    TRANSMITTER *p = &Transmitters[o->data.trigger.camid];

                    s32 pc = p->delay;

                    TriggerCameraActivate((u8 *)t, p->pos, p->pyr, pc, 30, 0);
                }
            }
#ifdef PLATFORM_PC
            net_trigger(o, next, pc_state, pc_flags, o->daction != 0 && next == 0 ? (mask != 0 ? 2 : 1) : 0);
#endif
            o->atree.animinfo.repeat = 0;
            if (trig_cam_active != 0) {
                break;
            }
            if (o->data.trigger.flags & 0xC0) {
                break;
            }
#ifdef PLATFORM_PC
            if (o->playermask == 0) {
                o->active &= ~0x2000; /* everybody left: Sumner's hints can come up again */
            }
            o->playermask = 0;
#else
            if (o->playermask & 0xF) {
                o->playermask &= ~0xF;
            } else {
                o->playermask = 0;
            }
#endif
            break;
        }

        case 12: {
            worldobj *t = o->data.rot.target;

            if (o->info->info.subtype == 0) {
                if (t != NULL) {
                    if (LockCamReq != 0 && (t->flags & 4)) {
                        break;
                    }
                    fw = o->data.rot.speed * VB_SMOOTH((u32)vb_elapsed);
                    o->daction = 2;
                    if (t->nodeptr != NULL) {
                        t->flags &= ~1;
                        YawMat3((f32 *)t->nodeptr, fw);
                    }
                }
            } else if (o->info->info.subtype == 2) {
                if (t != NULL && (o->active & 1) && !(o->active & 0x1000)) {
                    if ((o->data.rot.speed >= 0.0f && o->data.rot.curang >= o->data.rot.delta) ||
                        (o->data.rot.speed < 0.0f && o->data.rot.curang <= -o->data.rot.delta)) {
                        AudioRotator(2, t->nodeptr->mat[3]);
                        o->active |= 0x1000;
                        o->daction = 2;
                    } else {
                        AudioRotator(0, t->nodeptr->mat[3]);
                        fw = o->data.rot.speed * VB_SMOOTH((u32)vb_elapsed);
                        o->data.rot.curang += fw;
                        o->daction = 2;
                        if (t->nodeptr != NULL) {
                            t->flags &= ~1;
                            YawMat3((f32 *)t->nodeptr, fw);
                        }
                    }
                }
            } else if (o->info->info.subtype == 1) {
                if (t != NULL) {
                    if (NumInGamePlayers > 1 && OnWobj(t, 0)) {
                        add_target(o->objgrp.worldmat[0]);
                        OnRotator = i;
                    } else {
                        del_target(o->objgrp.worldmat[0]);
                    }
                }
            }
            break;
        }

        case 9: {
            s32 bits = 0;
            s32 n = 0;
            s32 k;

            if (o->info->info.subtype == 0x32) {
                s32 v = o->data.exit.onexit;

#ifdef PLATFORM_PC
                if (net_follows()) {
                    v = 0;   /* online the host's PC decides, and everybody goes along */
                }
#endif
                if (v != 0 && skip_wave < 3 && !(o->active & 1)) {
                    s32 w;

                    for (k = 0; k < MAX_PLAYERS; k++) {
                        if (v & (1 << k)) {
                            break;
                        }
                    }
                    o->active |= 1;
                    w = (u8)o->data.exit.wave;
                    skip_wave = w + 3;
                    SaveStage(i, k, players[k].pos, w);
                    init_got_it();
#ifdef PLATFORM_PC
                    net_item_gone(o);
#endif
                }
            } else {
                for (k = 0; k < MAX_PLAYERS; k++) {
                    s32 st = players[k].state;

                    if (st == 1 || (u32)(players[k].state - 4) <= 1) {
                        bits |= 1 << k;
                    }
                }
                o->active |= 1;
                o->active &= ~0x400;
                for (k = 0; k < MAX_PLAYERS; k++) {
                    if (players[k].state == 5) {
                        n++;
                    }
                }
                if (n != 0) {
                    ExitState = 15;
                } else if (bits != 0 && o->data.exit.onexit == bits) {
                    if (o->daction == 0) {
                        o->activetime = 0;
                    }
                    if (o->activetime <= 0 && o->daction < 4) {
                        o->daction++;
                    }
                    if (o->action < 4) {
                        o->data.exit.onexit = 0;
                    }
                    if (o->action == 4 && o->activetime <= 0) {
                        for (k = 0; k < MAX_PLAYERS; k++) {
                            if (players[k].state == 4) {
                                break;
                            }
                        }
                        if (k >= MAX_PLAYERS) {
                            ExitState = 15;
                        } else {
                            ExitState = 14;
                        }
                    } else {
                        ExitState = o->action + 10;
                    }
                } else if (o->data.exit.onexit != 0) {
                    if (o->activetime <= 0) {
                        if (o->daction < 3) {
                            o->daction++;
                        } else if (o->daction > 3) {
                            o->daction = 0;
                        }
                    }
                    o->data.exit.onexit = 0;
                    if (o->action > ExitState) {
                        ExitState = o->action;
                    }
                    o->paction = 2;
                } else {
                    if (o->action > 0) {
                        if (o->activetime <= 0) {
                            if (o->daction < 4) {
                                o->daction++;
                            } else {
                                o->daction = 0;
                            }
                        } else if (o->action == 3) {
                            o->activetime = 0;
                            o->daction = 4;
                            o->action = 4;
                        }
                    }
                    o->data.exit.onexit = 0;
                    if (o->action > ExitState) {
                        ExitState = o->action;
                    }
                    o->paction = 0;
                }
                if (o->action == 3) {
                    if (o->paction == 2) {
                        o->activetime = 45;
                    }
                    o->active |= 0x400;
                }
                if (o->daction == 3 || o->daction <= 1) {
                    o->atree.animinfo.repeat = 1;
                } else {
                    o->atree.animinfo.repeat = 0;
                }
                o->paction = o->action;
            }
            break;
        }

        case 13: {
            f32 range = o->data.sound.radius;
            f32 d;

            if (o->data.sound.parent != NULL) {
                GetWorldMat(o->data.sound.parent, o->objgrp.worldmat[0], 0);
            }
#ifdef PLATFORM_PC
            d = net_listen_distance(o->objgrp.worldmat[3]);   /* online: from this PC's own heroes */
#else
            d = DistanceToClosestPlayer(o->objgrp.worldmat[3]);
#endif
            if (o->data.sound.musicarea > 0) {
                if (d < range && o->data.sound.musicarea - 1 > bestTime) {
                    bestId = o->data.sound.fade;
                    bestTime = o->data.sound.musicarea - 1;
                }
            } else {
                f32 v;

                if (d < range || range <= 2.0) {
                    v = 1.0f;
                } else {
                    v = 2.0 * (1.5 * range - d) / range;
                }
                if (v > 0.0f || o->data.sound.active < 0) {
                    s32 off = 0;
                    s32 on = 0;
                    s32 ea = o->data.sound.active;

                    if (ea < 0) {
                        off = -ea;
                    } else if (ea != 0) {
                        on = ea;
                    }
                    DoItemSound(o->data.sound.sound, o->objgrp.worldmat[3], o->data.sound.fade, &off, &on, v);
                    if (on != 0) {
                        o->data.sound.active = on;
                    } else if (off != 0) {
                        o->data.sound.active = -off;
                    } else {
                        o->data.sound.active = 0;
                    }
                } else if (o->data.sound.active > 0) {
                    KillItemSound(o->data.sound.active);
                    o->data.sound.active = 0;
                }
            }
            break;
        }

        case 10:
            if (o->data.obsticle.flash > 1) {
                if (o->data.obsticle.timer < 30) {
                    MBTreeSetAltTex(o->objgrp.node, -2, WorldInfo.whitetex, 0);
                    MBTreeSetFlags(o->objgrp.node, 0x4000, 1);
                } else {
                    MBTreeSetAltTex(o->objgrp.node, -1, 0, 0);
                    MBTreeClearFlags(o->objgrp.node, 0x4000, 1);
                }
                o->data.obsticle.timer += vb_elapsed;
                if (o->data.obsticle.timer > 60) {
                    o->data.obsticle.timer = 0;
                    o->data.obsticle.flash--;
                    if (o->data.obsticle.flash == 1) {
                        o->data.obsticle.flash = 0;
                    }
                }
            } else if (o->data.obsticle.flash == 1) {
                MBTreeSetAltTex(o->objgrp.node, -2, WorldInfo.whitetex, 0);
                MBTreeSetFlags(o->objgrp.node, 0x4000, 1);
#ifdef PLATFORM_PC
                o->data.obsticle.timer += (s32)(64.0f * pc_frames30 + 0.5f);
                if (o->data.obsticle.timer >= 62)   /* white for one GameCube frame */
#endif
                {
                    o->data.obsticle.flash = 0;
                    o->data.obsticle.timer = 0;
                }
            } else {
                MBTreeSetAltTex(o->objgrp.node, -1, 0, 0);
                MBTreeClearFlags(o->objgrp.node, 0x4000, 1);
            }
            switch (o->info->info.subtype) {
            case 0x2C:
            case 0x2D:
                if (o->action == 1) {
                    if (o->activetime < 0x68) {
                        s32 a = 0x100 - (s32)(2.83 * (o->activetime - 16));

                        if (a > 255) {
                            a = 255;
                        }
                        MBTreeSetAlpha(o->objgrp.node, a, 1);
                    }
                } else if (o->action == 2) {
                    f32 best = distance_to_closest_player(o->objgrp.coll_pos);

                    if (best <= 9.0) {
                        NewHelp(o->info->info.subtype == 0x2C ? 0x2C : 0x2D, -1, o->objgrp.attn_pos);
                    }
                    RemoveItemGeo(o);
                }
                break;
            case 0x33:
                if (DoRockFly != DidRockFly) {
                    switch (DoRockFly) {
                    case 1:
                        o->data.obsticle.vel[1] = 20.0 + Random(10.0f);
                        break;
                    case 2:
                        o->data.obsticle.vel[1] = 30.0 + Random(15.0f);
                        break;
                    case 3: {
                        Vec3f v;

                        v.x = o->objgrp.worldmat[3][0] - RockFlyCenter[0];
                        v.y = o->objgrp.worldmat[3][1] - RockFlyCenter[1];
                        v.z = o->objgrp.worldmat[3][2] - RockFlyCenter[2];
                        NormalVector2D((f32 *)&v);
                        o->data.obsticle.vel[0] = 10.0 * v.x;
                        o->data.obsticle.vel[1] = 10.0 * v.y;
                        o->data.obsticle.vel[2] = 10.0 * v.z;
                        o->data.obsticle.vel[1] = 50.0 + Random(100.0f);
                        break;
                    }
                    }
                    o->active |= 1;
                }
            case 0x28:
            case 0x31:
            case 0x34:
            case 0x35: {
                f32 sx = rand_rot[i & 7];
                f32 sz = rand_rot[~i & 7];

                if (o->active & 1) {
                    Vec3f v;
                    s32 unused44[6];

                    ExtractYPR(o->objgrp.worldmat[0], (f32 *)&v);
                    if (o->info->info.subtype == 0x31) {
                        o->data.obsticle.vel[1] -= FALL30(1.0);
                        /* 10 and 20 degrees in radians; the stored doubles are one ulp above
                         * 3.141592654 / 18 and / 9, so those expressions do not match */
                        v.x += 0.17453292522222225 * sx * SPF;
                        v.z += 0.17453292522222225 * sz * SPF;
                    } else if (o->info->info.subtype == 0x35) {
                        o->data.obsticle.vel[1] -= FALL30(2.0);
                        v.x += 3.141592654 / 180 * sx * SPF;
                        v.z += 3.141592654 / 180 * sz * SPF;
                    } else {
                        o->data.obsticle.vel[1] -= FALL30(2.0);
                        v.x += 0.3490658504444445 * sx * SPF;
                        v.z += 0.3490658504444445 * sz * SPF;
                    }
                    CreateYPRMatrix(o->objgrp.worldmat[0], (f32 *)&v);
                    o->objgrp.worldmat[3][0] += o->data.obsticle.vel[0] * SPF;
                    o->objgrp.worldmat[3][1] += o->data.obsticle.vel[1] * SPF;
                    o->objgrp.worldmat[3][2] += o->data.obsticle.vel[2] * SPF;
                    UpdateObjWorldMat(&o->objgrp);
                    if (o->objgrp.worldmat[3][1] < WldBtm - 200.0) {
                        RemoveItemGeo(o);
                    }
                }
                break;
            }
            }
            break;
        }
    }

    if (bestTime >= 0 && bestTime != attn_area) {
        attn_area = bestTime;
        attn_change_now = bestId;
    }
    ProcessItemWobjs();
    DidRockFly = DoRockFly;
}


static inline void initEnt(s32 idx, f32 *dir, enemydata *sub, f32 (*m)[4]) {
    Enemy *ent = &enemies[idx];
    f32 x, z;

    ent->endurance = ent->birth_style = 1;
    z = dir[8];
    x = dir[0];
    ent->ang = atan2(x, z);
    ent->ang = wrapAngle(ent->ang);
    ent->pyr[1] = ent->angbak = ent->ang;
    CreateYPRMatrix(&m[0][0], ent->pyr);
    CopyMat3(&m[0][0], ent->objgrp.worldmat[0]);
    UpdateObjWorldMat(&ent->objgrp);
    ent->birth_pos[0] = ent->objgrp.worldmat[3][0];
    ent->birth_pos[1] = ent->objgrp.worldmat[3][1];
    ent->birth_pos[2] = ent->objgrp.worldmat[3][2];
    if (ent->type != 0x1F && ent->type != 0x1E && sub->strength == 0) {
        ent->state = 6;
    } else if (sub->strength < 4) {
        ent->stun_timer = 0x1E;
    }
    if (ent->type == 0x1E) {
        ent->sight = 1000.0f;
    } else if (sub->rad > 0.0) {
        ent->sight = sub->rad * level_data->ene_visrad;
    }
    if (sub->interval > 0) {
        if (sub->interval == 1) {
            ent->idle_time = 0.0f;
        } else {
            ent->idle_time = 0.1 * sub->interval;
        }
    }
    if (sub->pickup >= 0) {
        ent->gotitem = &Items[sub->pickup];
    }
}

static inline void freeItem(Item *p) {
    s32 idx;
    if (p->atree.root != NULL) {
        AtreeDelete(&p->atree);
        p->atree.root = NULL;
    }
    if (p->objgrp.node != NULL) {
        MBRemoveNode(p->objgrp.node, 0);
        p->objgrp.node = NULL;
    }
    p->active = -1;
    idx = p - Items;
    if (idx < FirstEmptyItem) {
        FirstEmptyItem = idx;
    }
}

void (ProcessEnemyItem)(Item *item, f32 *ipos, f32 *idir) {
    enemydata *sub = &item->data.enemy;
    s32 type;
    f32 delta[4];
    f32 mat1[4][4];
    Critter *obj;
    s32 idx;

    type = idx = sub->etype;
    if (idx < 0) {
        return;
    }
#ifdef PLATFORM_PC
    if (net_follows()) {
        return;   /* online the host wakes the enemies */
    }
#endif
    if ((game_mode & 0x8000) && game_mode != 0x8006 && game_mode != 0x8003) {
        return;
    }
    if (start_enemyinfo == 0) {
        return;
    }
    if (Options.gen_active == 0) {
        return;
    }
#ifdef PLATFORM_PC
    if (MBWorldSphereVisible(item->objgrp.worldmat[3], 4.0f * item->visrad) == 0 &&
        party_near(item->objgrp.worldmat[3], 4.0f * item->visrad) == 0) {
#else
    if (MBWorldSphereVisible(item->objgrp.worldmat[3], 4.0f * item->visrad) == 0) {
#endif
        return;
    }
    if (item->data.enemy.etype == 0x1F && NumVirtualPlayers <= 1) {
        return;
    }
#ifdef PLATFORM_PC
    {
        const f32 *focus = party_focus(item->objgrp.worldmat[3], Cam[0].attn);
        delta[0] = focus[0] - item->objgrp.worldmat[3][0];
        delta[1] = focus[1] - item->objgrp.worldmat[3][1];
        delta[2] = focus[2] - item->objgrp.worldmat[3][2];
    }
#else
    delta[0] = Cam[0].attn[0] - item->objgrp.worldmat[3][0];
    delta[1] = Cam[0].attn[1] - item->objgrp.worldmat[3][1];
    delta[2] = Cam[0].attn[2] - item->objgrp.worldmat[3][2];
#endif
    if (sqrtf(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]) > 50.0) {
        return;
    }
    if (type == 0x1D || type == 0x1E || type == 0x20) {
        if (1.0 != EnemyShrink && item->objgrp.node != NULL) {
            MBTreeSetScale(item->objgrp.node, EnemyShrink, EnemyShrink, EnemyShrink);
        }
        if (!(item->data.enemy.flags & 1)) {
            return;
        }
        if (!(item->active & 1)) {
            item->active |= 1;
            item->daction = 1;
#ifdef PLATFORM_PC
            net_item_woke(item);
#endif
            return;
        }
        if (item->activetime > 0) {
            return;
        }
    }
    obj = NULL;
    GetItemPos(item, ipos);
    GetItemDir(item, idir);
    switch (type) {
    case 0x1D:
        obj = CritterNewInst(3, 0, item->objgrp.worldmat);
        break;
    case 0x21:
        obj = CritterNewInst(8, 0, item->objgrp.worldmat);
        break;
    case 0x20:
        obj = CritterNewInst(7, 0, item->objgrp.worldmat);
        break;
    }
    if (obj != NULL) {
#ifdef PLATFORM_PC
        net_item_gone(item);
#endif
        freeItem(item);
        if (sub->rad > 0.0) {
            obj->visrad = sub->rad * level_data->ene_visrad;
        }
        if (sub->pickup >= 0) {
            obj->gotitem = &Items[sub->pickup];
        }
        return;
    }
    idx = generate_enemy(ipos, type, sub->strength, idir, sub->ai, NULL, 1, 1.0f);
    if (idx >= 0) {
        initEnt(idx, idir, sub, mat1);
    } else if (idx > -0x63) {
        if (sub->strength >= 4 || Options.gen_active > 1) {
            if (idx == -5) {
                Errorf("Bad EnemyInfo: type %s subtype %d not loaded", enemy_names[type], sub->strength);
            } else {
                Errorf("EnemyInfo didn't generate %s(ai=%d, reason=%s)", enemy_names[type], sub->ai, reason_tab[-(idx + 1)]);
            }
        }
    }
#ifdef PLATFORM_PC
    net_item_gone(item);
#endif
    freeItem(item);
}


/* Fire every trigger item whose (u8) id is id, and the triggers linked to it;
 * now != 0 jumps their targets to the end state. */
void ActivateSpecialTrigger(s32 id, s32 now) {
    s32 i;
    Item *item;
    Item *q;
    worldobj *act;
    struct worldanim *sub;
    s32 n;
    s32 j;
    s32 unused;

    for (i = 0, item = Items; i < NumItems; i++, item++) {
        if (item->active == -1 || (item->active & 0x8100) || item->info->type != 5 || (u8)item->data.trigger.id != id) {
            continue;
        }
        for (q = item; q != NULL; q = q->data.trigger.next) {
            q->active |= 0x400;
            q->action = 2;
            q->daction = 2;
            act = q->data.trigger.target;
            if (act != NULL) {
                act->triggerstate = 0x2F;
                if (act->flags & 0x02000000) {
                    sub = FindWobjWanim((sptr)act);
                    act->ptriggerstate = 0x2F;
                    act->triggerstate = 0x2F;
                    act->flags |= 0x200000;
                    if (now != 0) {
                        act->flags |= 0x800000;
                        if (sub != NULL) {
                            sub->frame = sub->nframes - 1;
                        }
                    }
                } else if (now != 0) {
                    n = num_item_wobjs;
                    for (j = 0; j < n; j++) {
                        if (item_wobjs[j] == act) {
                            break;
                        }
                    }
                    if (j < n) {
                        act->nodeptr->mat[3][1] = item_wobj_y[j] = item_wobj_endy[j];
                    }
                }
            } else {
                Errorf("Special trigger has no target");
            }
        }
    }
}


static inline void NewColStamp(s32 *mark, s32 flags) {
    (*mark)++;
    if (*mark > 0xFF) {
        *mark = 1;
    }
    CheckNum = *mark;
    CheckFlags = flags;
}

static inline void SetColNormalYRange(f32 min, f32 max) {
    ColMinNormY = min;
    ColMaxNormY = max;
}

f32 (ItemObjectCol)(Item *item, f32 *startp, f32 *endp, f32 *colpos, f32 *coldir, f32 rad) {
    f32 tpos[5];
    coltri *tri;
    f32 miny;
    f32 maxy;
    f32 res;
    f32 *m;
    s16 ylo;
    s16 yhi;

    m = item->objgrp.node->mat[0];
    if (item->ctriidx < 0) {
        FatalErrorC("COL_OBJECT Item: idx < 0", 0x800000);
    }
    if (startp[1] < endp[1]) {
        miny = startp[1] - rad;
        maxy = endp[1] + rad;
    } else {
        miny = endp[1] - rad;
        maxy = startp[1] + rad;
    }
    NewColStamp(&WorldInfo.checknum, 0);
    MulBodyVecMat4(startp, TColFirstP, m);
    MulBodyVecMat4(endp, TColLastP, m);
    ylo = 64.0 * (m[5] * (miny - m[13]));
    yhi = 64.0 * (m[5] * (maxy - m[13]));
    SetColNormalYRange(-0.5f, 2.0f);
    res = CTriListCollide(rad, item->ctriidx, item->nctris, &tri, 0, tpos, ylo, yhi, 0);
    if (res >= 0.0) {
        if (coldir != NULL) {
            WorldVector(tri->norm, coldir, m);
        }
        if (colpos != NULL) {
            MulVecMat4(tpos, colpos, m);
        }
    }
    return res;
}


static inline void flatDelta(f32 *v, f32 *to, f32 *from) {
    v[0] = to[0] - from[0];
    v[1] = 0.0f;
    v[2] = to[2] - from[2];
}

static inline f32 flatLength(f32 *v) {
    return fqdist(v[0], v[2]);
}

static inline s32 ItemLineHits(Item *p, f32 *pos, f32 *end, f32 *out, f32 radius) {
    if (p->info->info.coltype == 4) {
        if ((s32)ItemObjectCol(p, pos, end, 0, 0, radius) >= 0.0) {
            return 1;
        } else {
            return 0;
        }
    }
    return LineCylinderCollide(p->objgrp.coll_pos, p->info->info.radius + radius, p->info->info.height + radius, pos, end, out, 0);
}

s32 ItemLineCollide(f32 *startpos, f32 *endpos, f32 *tgtpos, s32 any, f32 rad) {
    f32 tpos[3];
    Item *p;
    s32 i;
    s32 result = -1;
    f32 maxDist;
    s32 sub;
    f32 d;

    if (tgtpos != NULL) {
        flatDelta(tpos, tgtpos, startpos);
        maxDist = flatLength(tpos);
    } else {
        maxDist = 1000000000000000000000.0f;
    }
    for (i = 0; i < NumItems; i++) {
        p = &Items[i];
        if (p->active == -1) {
            continue;
        }
        sub = p->info->info.subtype;
        switch (p->info->type) {
        case 2:
            switch (sub) {
            case 0x2B:
                switch (p->action) {
                case 2:
                    continue;
                }
                break;
            default:
                continue;
            }
            break;
        case 10:
            switch (sub) {
            case 0x28:
            case 0x31:
            case 0x33:
            case 0x34:
            case 0x35:
                continue;
            case 0x29:
                if (p->health <= 0 || p->data.obsticle.strength <= 0) {
                    continue;
                }
                break;
            }
            break;
        default:
            continue;
        }
        if (ItemLineHits(p, startpos, endpos, tpos, rad)) {
            flatDelta(tpos, p->objgrp.coll_pos, startpos);
            d = flatLength(tpos);
            if (result >= 0 && d >= 0.0f) {
                continue;
            }
            if (maxDist < d) {
                continue;
            }
            result = i;
        }
        if (result >= 0 && any != 0) {
            break;
        }
    }
    return result;
}

/* dot product in the XZ plane. */
static inline f32 dotXZ_(f32* a, f32* b)
{
    return a[0] * b[0] + a[2] * b[2];
}

/* Collision/visibility probe of one item against the segment from -> pos.
 * Returns the XZ distance to the item, or -1 for no hit; when `out` is not NULL
 * it receives the pushed-out target position. */
f32 (ItemCollSub)(Item* item, f32* startp, f32* endp, f32* colp, f32 rad, f32 hht)
{
    iteminfo* info;
    iteminfodata* data;
    s32* sub;
    s32 keep;
    s32 coltype;
    s32 kind;
    s32 type;
    f32 R;
    f32 Rsum;
    f32 dist;
    f32 c[4];
    f32 nv[3];
    f32 mv[3];
    f32 norm[3];
    f32 hitpt[3];
    f32 f1, f2, f3, f4;
    f32 unused[4];


    if (item->active == -1) {
        return -1.0f;
    }
    if ((item->active & 0x8100) != 0) {
        return -1.0f;
    }
    info = item->info;
    type = info->type;
    if (type == -1) {
        return -1.0f;
    }
    if (item->minoff != 0) {
        return -1.0f;
    }
    data = &info->info;
    sub = &data->subtype;
    kind = data->coltype;
    R = data->radius;
    coltype = kind;
    if (kind == 0) {
        return -1.0f;
    }
    if ((item->active & 0x40) == 0 && (item->active & 0x4000) == 0) {
        return -1.0f;
    }

    keep = 1;
    switch (type) {
    case 7:
        if (item->action >= 2 ||
            (item->action == 1 && item->activetime > 0x1E)) {
            keep = 0;
        }
        break;
    case 9:
        if (*sub != 0x32) {
            R = (f32)(R + ((f64)NumInGamePlayers - 1.0));
        }
        break;
    case 2:
        switch (*sub) {
        case 0x2B:
            if (item->action == 2) {
                keep = 0;
            }
            break;
        }
        break;
    case 3:
        if (item->armor < 0 && info->info.height <= 3.0) {
            keep = 0;
        }
        break;
    case 4:
        if (item->data.enemy.rad >= 0.0) {
            R = item->data.enemy.rad;
            coltype = 1;
        } else {
            R = 3.0f;
            coltype = 1;
        }
        break;
    case 10:
        switch (*sub) {
        case 0x2B:
        case 0x2C:
        case 0x2D:
            if (item->action > 0) {
                keep = 0;
            }
            break;
        }
        break;
    case 13:
        keep = 0;
        break;
    case 5:
        if ((item->active & 0x400) != 0) {
            keep = 0;
            break;
        }
        if (item->data.trigger.rad > 0.0) {
            coltype = 1;
            R = item->data.trigger.rad;
        } else if (*sub == 0x1B) {
            coltype = 1;
            R *= 2.0;
        }
        if ((item->data.trigger.flags & 0x200) != 0) {
            keep = 0;
        } else if ((item->data.trigger.flags & 0x40) != 0 &&
                   item->data.trigger.id < 100 &&
                   AnyPlayerHasAllCrystals(item->data.trigger.id) != 0) {
            R *= 2.0;
        }
        break;
    }
    if (keep == 0) {
        return -1.0f;
    }

    Rsum = (f32)(rad + R);
    c[0] = item->objgrp.coll_pos[0];
    c[2] = item->objgrp.coll_pos[2];
    f1 = (f32)(c[0] - endp[0]);
    f2 = (f32)(c[2] - endp[2]);
    if (f1 * f1 + f2 * f2 > Rsum * Rsum) {
        return -1.0f;
    }

    c[1] = item->objgrp.coll_pos[1];
    nv[0] = (f32)(endp[0] - c[0]);
    nv[1] = endp[1] - c[1];
    nv[2] = (f32)(endp[2] - c[2]);
    if (coltype != 2) {
        if (wfabsf_(nv[1]) > (f32)(data->height + hht)) {
            return -1.0f;
        }
    }
    dist = fqdist(nv[0], nv[2]);
    if (dist > Rsum) {
        return -1.0f;
    }

    switch (coltype) {
    case 1:
        break;
    case 2:
        if (fqdist(dist, nv[1]) > Rsum) {
            keep = 0;
        }
        break;
    case 3:
        /* oriented box footprint */
        if (wfabsf_(nv[0] * item->objgrp.worldmat[0][0] +
                    nv[2] * item->objgrp.worldmat[0][2]) >
            (f32)(data->xdim + rad)) {
            keep = 0;
        } else if (wfabsf_(nv[0] * item->objgrp.worldmat[2][0] +
                           nv[2] * item->objgrp.worldmat[2][2]) >
                   (f32)(data->zdim + rad)) {
            keep = 0;
        }
        break;
    case 4:
        /* the item's own collision triangles (ItemObjectCol) */
        if (ItemObjectCol(item, startp, endp, hitpt, norm, rad) < 0.0) {
            keep = 0;
        }
        break;
    default:
        keep = 0;
        break;
    }
    if (keep == 0) {
        return -1.0f;
    }

    dist -= R;
    if (dist < 0.0) {
        dist = 0.0f;
    }

    /* types 5, 8, 9 and 11 (trigger, damage tile, exit, transporter) hit at pos */
    type = item->info->type;
    switch (type) {
    case 5:
    case 8:
    case 9:
    case 11:
        if (colp != 0) {
            colp[0] = endp[0];
            colp[1] = endp[1];
            colp[2] = endp[2];
        }
        return dist;
    case 10: /* listed: it shapes MWCC's compare tree */
        break;
    }

    /* if `from` is already inside the footprint, no hit when from -> pos moves
     * away from the item centre */
    keep = 0;
    nv[0] = (f32)(startp[0] - c[0]);
    nv[1] = 0.0f;
    nv[2] = (f32)(startp[2] - c[2]);
    switch (coltype) {
    case 3:
        f1 = nv[0] * item->objgrp.worldmat[0][0] +
             nv[2] * item->objgrp.worldmat[0][2];
        if (wfabsf_(f1) > (f32)(data->xdim + rad)) {
            break;
        }
        f2 = nv[0] * item->objgrp.worldmat[2][0] +
             nv[2] * item->objgrp.worldmat[2][2];
        if (wfabsf_(f2) > (f32)(data->zdim + rad)) {
            break;
        }
        nv[0] = (f32)(endp[0] - c[0]);
        nv[1] = 0.0f;
        nv[2] = (f32)(endp[2] - c[2]);
        f3 = nv[0] * item->objgrp.worldmat[0][0] +
             nv[2] * item->objgrp.worldmat[0][2];
        if (f1 < 0.0f && f3 > f1) {
            break;
        }
        if (f1 > 0.0f && f3 < f1) {
            break;
        }
        f4 = nv[0] * item->objgrp.worldmat[2][0] +
             nv[2] * item->objgrp.worldmat[2][2];
        if (f2 < 0.0f && f4 > f2) {
            break;
        }
        if (f2 > 0.0f && f4 < f2) {
            break;
        }
        keep = 1;
        break;
    case 1:
        keep = 1;
        break;
    case 4:
        break;
    default:
        if (fqdist(nv[0], nv[2]) > Rsum) {
            break;
        }
        keep = 1;
        break;
    }

    if (keep != 0) {
        nv[0] = endp[0] - startp[0];
        nv[1] = 0.0f;
        nv[2] = endp[2] - startp[2];
        mv[0] = (f32)(c[0] - startp[0]);
        mv[1] = 0.0f;
        mv[2] = (f32)(c[2] - startp[2]);
#ifndef PLATFORM_PC /* the unit vector made the slide below up to 1 unit long each frame, whatever the walking speed:
                       a jump around barrels, the bigger the higher the frame rate. The PC keeps the real step. */
        NormalVector2D(nv);
#endif
        NormalVector2D(mv);
        if (dotXZ_(nv, mv) < 0.0f) {
            return -1.0f;
        }
    }

    if (colp != 0) {
        switch (coltype) {
        case 3: {
            f32 px, pz;
            nv[0] = (f32)(endp[0] - c[0]);
            nv[1] = 0.0f;
            nv[2] = (f32)(endp[2] - c[2]);
            f3 = nv[0] * item->objgrp.worldmat[0][0] +
                 nv[2] * item->objgrp.worldmat[0][2];
            f4 = nv[0] * item->objgrp.worldmat[2][0] +
                 nv[2] * item->objgrp.worldmat[2][2];
            px = (f32)(data->xdim + rad) - wfabsf_(f3);
            pz = (f32)(data->zdim + rad) - wfabsf_(f4);
            if (px > 0.0f || pz > 0.0f) {
                if (px < pz && px > 0.0f) {
                    if (f3 > 0.0f) {
                        colp[0] = item->objgrp.worldmat[0][0] * px + endp[0];
                        colp[1] = item->objgrp.worldmat[0][1] * px + endp[1];
                        colp[2] = item->objgrp.worldmat[0][2] * px + endp[2];
                    } else {
                        px = -px;
                        colp[0] = item->objgrp.worldmat[0][0] * px + endp[0];
                        colp[1] = item->objgrp.worldmat[0][1] * px + endp[1];
                        colp[2] = item->objgrp.worldmat[0][2] * px + endp[2];
                    }
                } else if (pz < px && pz > 0.0f) {
                    if (f4 > 0.0f) {
                        colp[0] = item->objgrp.worldmat[2][0] * pz + endp[0];
                        colp[1] = item->objgrp.worldmat[2][1] * pz + endp[1];
                        colp[2] = item->objgrp.worldmat[2][2] * pz + endp[2];
                    } else {
                        pz = -pz;
                        colp[0] = item->objgrp.worldmat[2][0] * pz + endp[0];
                        colp[1] = item->objgrp.worldmat[2][1] * pz + endp[1];
                        colp[2] = item->objgrp.worldmat[2][2] * pz + endp[2];
                    }
                } else {
                    colp[0] = startp[0];
                    colp[1] = startp[1];
                    colp[2] = startp[2];
                }
            } else {
                colp[0] = startp[0];
                colp[1] = startp[1];
                colp[2] = startp[2];
            }
            break;
        }
        case 4: {
            /* push the target out along the tri-list hit normal */
            nv[0] = hitpt[0] - endp[0];
            nv[1] = hitpt[1] - endp[1];
            nv[2] = hitpt[2] - endp[2];
            f1 = dotXZ_(nv, norm);
            f1 += rad;
            colp[0] = endp[0];
            colp[1] = endp[1];
            colp[2] = endp[2];
            if (f1 > 0.0f) {
                colp[0] = norm[0] * f1 + colp[0];
                colp[2] = norm[2] * f1 + colp[2];
            }
            break;
        }
        case 1:
        default: {
            if (keep == 0) {
                nv[0] = endp[0] - startp[0];
                nv[1] = 0.0f;
                nv[2] = endp[2] - startp[2];
                mv[0] = (f32)(c[0] - startp[0]);
                mv[1] = 0.0f;
                mv[2] = (f32)(c[2] - startp[2]);
            }
            if (nv[2] * mv[0] - nv[0] * mv[2] > 0.0f) {
                f1 = mv[0];
                mv[0] = -mv[2];
                mv[2] = f1;
            } else {
                f1 = mv[0];
                mv[0] = mv[2];
                mv[2] = -f1;
            }
            NormalVector2D(mv);
            f1 = dotXZ_(nv, mv);
            colp[0] = mv[0] * f1 + startp[0];
            colp[1] = mv[1] * f1 + startp[1];
            colp[2] = mv[2] * f1 + startp[2];
            break;
        }
        }
    }
    return dist;
}

Item *ItemCollide(f32 *startp, f32 *endp, f32 *colp, s32 all, f32 rad) {
    f32 mindist;
    f32 hht;
    Item *p;
    Item *colitem;
    s32 i;
    f32 d;

    mindist = 100000.0f;
    hht = 1.5 * rad;
    colitem = NULL;
    StartItemGrid(endp, rad);
    while ((i = NextGridItem()) >= 0) {
        p = &Items[i];
        if (!SkipItem(p)) {
            d = ItemCollSub(p, startp, endp, colp, rad, hht);
            if (d >= 0.0 && d < mindist) {
                mindist = d;
                colitem = p;
                if (!all) {
                    break;
                }
            }
        }
    }
    return colitem;
}

/* Xbox ITEMS.OBJ static FlatGenerator(struct item *) int; PS2 WeaponCheckItemCollision calls it here */
static inline int FlatGenerator(Item *item) {
    return item->data.gen.strength ? 0 : 1;
}

int (WeaponCheckItemCollision)(Item *item, int pidx) {
    iteminfo *info = item->info;
    iteminfodata *data = &info->info;
    int ret = 0;

    switch (info->type) {
    case -1:
        break;
    case 1:
        if (item->activetime > 0) {
            ret = 0;
        } else if (item->data.powerup.container != NULL) {
            ret = 0;
        } else {
            switch (data->subtype) {
            case 4:
                ret = 1;
                break;
            }
        }
        break;
    case 2:
    case 7:
        ret = 1;
        break;
    case 3:
        if (FlatGenerator(item) == 0) {
            ret = 1;
        }
        break;
    case 4:
        ret = 1;
        break;
    case 10:
        switch (data->subtype) {
        case 0x1e:
            break;
        case 0x29:
            if (item->data.obsticle.strength > 0) {
                ret = 1;
            }
            break;
        case 0x34:
            if (pidx >= 0 && !(item->active & 1)) {
                AudioRockFall(item->objgrp.worldmat[3]);
                item->active |= 1;
            }
            ret = 0;
            break;
        case 0x28:
        case 0x31:
        case 0x33:
        case 0x35:
            ret = 0;
            break;
        default:
            ret = 1;
            break;
        }
        break;
    case 8:
        if (data->subtype == 5) {
            if (item->action == 1 || item->action == 2) {
                item->daction = 3;
                ret = 1;
            }
        }
        break;
    case 5:
        if (data->subtype == 0x1f) {
            ret = 1;
        }
        break;
    }
    return ret;
}


Item *WeaponItemCollide(f32 rad, f32 *startp, f32 *endp, f32 *colp, s32 all, s32 pidx) {
    f32 mindist;
    Item *p;
    Item *result;
    s32 i;
    f32 d;

    mindist = 100000.0f;
    result = NULL;
    StartItemGrid(endp, rad);
    while ((i = NextGridItem()) >= 0) {
        p = &Items[i];
        if (WeaponCheckItemCollision(p, pidx)) {
            d = ItemCollSub(p, startp, endp, colp, rad, rad);
            if (d >= 0.0 && d < mindist) {
                mindist = d;
                result = p;
                if (!all) {
                    break;
                }
            }
        }
    }
    return result;
}

static inline s32 ItemIndexOf(Item *obj, Item *base) {
    return obj - base;
}

/* Open a chest: resolve its contents (rolling random group entries), then
 * spawn the item, under container.attatch when that is set.  A group entry
 * (type -1) keeps its member count in subtype and s16 member indices from +8. */
void (OpenChest)(Item *item, s32 *pp) {
    iteminfo *info;
    iteminfo *entry;
    Item *child;
    u32 flags;

    info = item->info;
#ifdef PLATFORM_PC
    item->data.container.index = (s16)net_chest_index(item->data.container.index);
#endif
    if (item->data.container.index >= 0) {
        entry = &WorldInfo.iteminfo[item->data.container.index];
    } else {
        return;
    }
    while (entry->type == -1) {
        item->data.container.index = (&entry->info.coltype)[RandItemIdxCopy(ItemIndexOf(item, Items), entry->info.subtype, 1)];
        entry = &WorldInfo.iteminfo[item->data.container.index];
    }
    if (info->info.subtype == 0x30 && entry->type == 1 && entry->info.subtype == 1) {
        flags = 0;
        if (rand_chest_gold_atree != NULL) {
            if (item->atree.root != NULL) {
                AtreeDelete(&item->atree);
            }
            flags |= 0x800;
            flags |= info->info.mbflags;
            item->atree.root = AtreeInit(rand_chest_gold_atree, &item->atree, NULL, flags);
            MBNodeSetParent(item->atree.root->node, item->objgrp.node);
        }
        item->info = chest_gold_info;
        item->data.powerup.value = entry->info.value;
        return;
    }
    if (info->info.subtype == 0x2F) {
        item->data.powerup.value = entry->info.value;
        return;
    }
    if (info->info.subtype == 0x2C) {
        item->active |= 0x40;
        AudioTimeBomb();
        return;
    }
    if (entry->type == 1) {
        switch (entry->info.subtype) {
        case 2:
            if (item->data.container.value > 1) {
                entry = &WorldInfo.iteminfo[FindInfoIndexCopy(1, 2, "KEYRING")];
            }
            break;
        }
    }
    if (entry->type == 1 && item->data.container.attatch != NULL) {
        child = AddItemSubCopy(entry, NULL);
        MBNodeSetParent(child->objgrp.node, item->data.container.attatch);
        item->data.container.contents = child;
        child->data.powerup.container = item;
        child->opener = pp != NULL ? *pp : -1;
        MBTreeSetFlags(child->objgrp.node, 8, 0);
        child->objgrp.node->scale[0] = 0.2f;
        child->objgrp.node->scale[1] = 0.2f;
        child->objgrp.node->scale[2] = 0.2f;
    } else {
        child = AddItemSubCopy(entry, item->objgrp.worldmat[0]);
        if (info->info.subtype == 0x2B) {
            child->opener = pp != NULL ? *pp : -2;
        } else {
            if (entry->type == 1) {
                child->data.powerup.container = item;
            }
            child->opener = pp != NULL ? *pp : -1;
        }
    }
#ifdef PLATFORM_PC
    net_chest_child(item, child);
#endif
    switch (entry->type) {
    case 1:
        switch (entry->info.subtype) {
        case 14:
            child->data.powerup.value = item->data.container.value;
            break;
        case 2:
            child->data.powerup.value = item->data.container.value;
            if (child->data.powerup.value < 1) {
                child->data.powerup.value = 1;
            }
            break;
        }
        child->data.powerup.nograb = 0x1E;
        break;
    case 4:
        child->data.enemy.flags |= 1;
        if (child->data.enemy.etype == 0x1E && enemy_anim[0x1E] != 0) {
            MBTreeSetFlags(child->atree.root->node, 2, 0);
            if (item->data.container.value != 0) {
                child->data.enemy.strength = 2;
                child->data.enemy.ai = enemy_logic_num[0x1E];
            }
        }
        child->data.enemy.pickup = -1;
        break;
    }
}


/* Xbox/PS2 ITEMS.OBJ ExpireItem(item, time); PS2 GrabPowerup and
 * PlayerItemCollision call it. */
static inline void ExpireItem(Item *item, s32 time)
{
    if (time < 0)
        item->activetime = 16;
    else
        item->activetime = time;
    item->active |= 0x100;
}

#ifdef PLATFORM_PC
/* online: a hero of another PC took a coin of the secret level */
void pc_secret_coin(void) {
    if (CurWorld == 12 && PlayersGiveSecretCoin() != 0) {
        ScrollMessageBox(-1, FindScrollMessage(0, "AllCoins"), 0, AudioSecretChar());
        WaveComplete = 1;
        WaveTimer = 1.0f;
    }
}
#endif

/* Pick up the item PlayerItemCollision queued in pp->speech_req (called from
 * do_players, player.c).  Dispatches on info->info.subtype, then reparents a
 * chest's item under ItemRootNode. */
void GrabPowerup(Player* pp, Item* item)
{
    iteminfo* ev;
    iteminfodata* it;
    s32 ret;
    s32 flag;
    u8 unused[4];
    ret = 0;
    if (item == 0)
        return;
    ev = item->info;
    if (ev == 0)
        return;
    /* needed as written (`bne`, then `b done`): `if (pp == 0) return;`,
     * wrapping the switch in `if (pp != 0)` or dropping the middle test all
     * give one instruction less */
    if (pp != 0)
        goto process_item;
    if (pp == 0)
        goto done;
    goto done;
process_item:
    switch ((it = &ev->info)->subtype) {
    case 1: {
        s32 amount = item->data.powerup.value;
#ifdef PLATFORM_PC
        amount = coop_split_gold(pp->index, amount);
#endif
        PlayerGiveGold(pp->index, amount);
        {
#ifdef PC_PTR8
            pp->save.stats[pp->character].gold_found += amount;
#else
            s32* row = (s32*)pp;
            row += pp->character * 7;
            row[777] += amount;
#endif
        }
        AudioPickupGold(pp->index, item->data.powerup.value);
#ifdef PLATFORM_PC
        add_got_it(pp->index, it->subtype, amount);
#else
        add_got_it(pp->index, it->subtype, item->data.powerup.value);
#endif
        pp->speak_kind = 1;
        if (CurWorld == 12) {
#ifdef PLATFORM_PC
            net_coin_found();
#endif
            if (PlayersGiveSecretCoin() != 0) {
                s32 h = AudioSecretChar();
                ScrollMessageBox(-1,
                    FindScrollMessage(0, "AllCoins"), 0, h);
                WaveComplete = 1;
                WaveTimer = 1.0f;
            }
        } else if (item->data.powerup.value >= 25) {
            s8 op;
            NewHelp(17, pp->index, (char*)pp->col_pos);
            op = item->opener;
            if (op >= 0 && op != pp->index)
#ifdef PLATFORM_PC
            if (!coop_shares_loot()) /* it was split: nothing was stolen */
#endif
                AudioPlayerStolen(op, pp->index);
        }
        ret = 1;
        break;
    }
    case 2: {
        if (pp->keys + item->data.powerup.value <= MaxKeysPerPlayer) {
            s8 op;
            if (WorldHasGates != 0)
                NewHelp(8, pp->index, (char*)pp->col_pos);
            else
                NewHelp(2, pp->index, (char*)pp->col_pos);
            pp->keys += item->data.powerup.value;
            op = item->opener;
            if (op >= 0 && op != pp->index)
                AudioPlayerStolen(op, pp->index);
            AudioKey(pp->index);
            add_got_it(pp->index, it->subtype, item->data.powerup.value);
            pp->speak_kind = 1;
            ret = 1;
        } else if (pp->keys < MaxKeysPerPlayer) {
            s32 room = MaxKeysPerPlayer - pp->keys;
            if (WorldHasGates != 0)
                NewHelp(8, pp->index, (char*)pp->col_pos);
            else
                NewHelp(2, pp->index, (char*)pp->col_pos);
            pp->keys += room;
            item->data.powerup.value -= room;
            AudioKey(pp->index);
            add_got_it(pp->index, it->subtype, item->data.powerup.value);
            pp->speak_kind = 1;
        } else {
            NewHelp(4, pp->index, (char*)pp->col_pos);
        }
        break;
    }
    case 4: {
        s32 j;
        s32 r;
        s8 op;
        if (pp->numpotions < MaxPotionsPerPlayer) {
            s32 prop = it->properties;
            for (j = 0; j < item->data.powerup.value; j++) {
                if (pp->numpotions >= MaxPotionsPerPlayer)
                    break;
                pp->potion_type[pp->numpotions] = prop;
                pp->numpotions++;
            }
            r = NewHelp(7, pp->index, (char*)pp->col_pos);
            if (r < 0)
                r = NewHelp(94, pp->index, (char*)pp->col_pos);
            if (r < 0)
                NewHelp(95, pp->index, (char*)pp->col_pos);
            op = item->opener;
            if (op >= 0 && op != pp->index)
                AudioPlayerStolen(op, pp->index);
            AudioPickup(pp->index);
            add_got_it(pp->index, it->subtype, 0);
            pp->speak_kind = 1;
            ret = 1;
        } else {
            NewHelp(3, pp->index, (char*)pp->col_pos);
        }
        break;
    }
    case 3: {
        s8 op;
        f32 amt = (f32)item->data.powerup.value;
        if ((pp->flags & 0x400) && strcmp(it->desc, "CHICKEN") == 0)
            amt = -100.0f;
        if (amt >= 0.0f) {
            if (heal_player(pp, amt) == 0) {
                NewHelp(133, pp->index, (char*)pp->col_pos);
                break;
            }
        } else {
            damage_player(pp->index, -amt, 0, 2048, 0);
        }
        if (item->data.powerup.value >= 100)
            NewHelp(15, pp->index, (char*)pp->col_pos);
        else if (item->data.powerup.value >= 50)
            NewHelp(16, pp->index, (char*)pp->col_pos);
        else if (item->data.powerup.value < 0)
            NewHelp(28, pp->index, (char*)pp->col_pos);
        op = item->opener;
        if (op >= 0 && op != pp->index)
            AudioPlayerStolen(op, pp->index);
        add_got_it(pp->index, it->subtype, (s32)amt);
        if (amt < 0.0) {
            pp->speak_kind = 3;
            AudioPlayerPoison(pp->index);
        } else {
            s32 kind = 0;
            pp->speak_kind = 1;
            if (strcmp(it->desc, "PINEAPPLE") == 0)
                kind = 3;
            else if (strcmp(it->desc, "APPLE") == 0)
                kind = 1;
            else if (strcmp(it->desc, "BANANA") == 0)
                kind = 2;
            AudioPlayerEatSFX(pp->index, kind);
        }
        ret = 1;
        break;
    }
    case 5:
    case 6:
    case 7:
    case 8:
    case 9: {
        powerupdata* data;
        s32 snd;
        s32 flags220;
        s32 subtype;
        data = &item->data.powerup;
        flags220 = data->properties;
        snd = -1;
        subtype = it->subtype;
        if (subtype == 9 && (flags220 & 0xF000) && (pp->flags & 0xF000))
            break;
        PlayerAddPowerup(pp, subtype, flags220,
                         (f32)data->value, data->duration);
        switch (it->subtype) {
        case 5: {
            s32 lownib = flags220 & 0xF;
            if (flags220 & 0x80000)
                snd = 37;
            else if (flags220 & 0x400000)
                snd = 47;
            else if (flags220 & 0x200000)
                snd = 38;
            else if (flags220 & 0x100000)
                snd = 48;
            else if (flags220 & 0x10000000)
                snd = 86;
            else if (flags220 & 0x20000000)
                snd = 87;
            else if (lownib == 1)
                snd = 40;
            else if (lownib == 2)
                snd = 41;
            else if (lownib == 3)
                snd = 42;
            else if (lownib == 4)
                snd = 43;
            break;
        }
        case 6:
            if (flags220 & 0x100000)
                snd = 54;
            else if (flags220 & 0x10000)
                snd = 35;
            else if (flags220 & 0x80000)
                snd = 49;
            else if (flags220 & 0x20000)
                snd = 52;
            else if (flags220 & 0x200000)
                snd = 91;
            else if (flags220 & 0x400000)
                snd = 92;
            else if (flags220 & 0x2000)
                snd = 132;
            break;
        case 7:
            snd = 32;
            break;
        case 8:
            snd = 33;
            break;
        case 9:
            if (flags220 & 0x4)
                snd = 36;
            else if (flags220 & 0x2)
                snd = 39;
            else if (flags220 & 0x8)
                snd = 51;
            else if (flags220 & 0x1)
                snd = 53;
            else if (flags220 & 0x10)
                snd = 81;
            else if (flags220 & 0x20)
                snd = 82;
            else if (flags220 & 0x40)
                snd = 83;
            else if (flags220 & 0x80)
                snd = 84;
            else if (flags220 & 0x100)
                snd = 88;
            else if (flags220 & 0x200)
                snd = 89;
            else if (flags220 & 0x400)
                snd = 93;
            else if (flags220 & 0x2000)
                snd = 98;
            else if (flags220 & 0x1000)
                snd = 99;
            else if (flags220 & 0x8000)
                snd = 100;
            else if (flags220 & 0x4000)
                snd = 100;
            else if (flags220 & 0x80000)
                snd = 113;
            else if (flags220 & 0x100000)
                snd = 148;
            else if (flags220 & 0x200000)
                snd = 149;
            else if (flags220 & 0x400000)
                snd = 150;
            break;
        }
        if (snd >= 0)
            NewHelp(snd, pp->index, (char*)pp->col_pos);
        AudioPickupSpecial(pp->index, it->subtype, flags220);
        add_got_it(pp->index, it->subtype, 0);
        pp->speak_kind = 1;
        ret = 1;
        break;
    }
    case 10: {
        s32 i;
        s32 mask;
        s32 count;
        if (PlayerHasRune(pp->index, ev->info.value) != 0) {
            NewHelp(90, pp->index, (char*)pp->col_pos);
            ret = 0;
            break;
        }
        for (i = 0; i < MAX_PLAYERS; i++)
            PlayerGiveRune(i, item->info->info.value);
        AudioPickupRune(pp->index);
        add_got_it(pp->index, it->subtype, item->data.powerup.value);
        RuneDispTimer = 300;
        StartGemFX(item->objgrp.worldmat[3], 1024);
        RuneItem = 0;
        count = 0;
        mask = 0;
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (players[i].state != 0)
                mask |= players[i].runes;
        }
        for (i = 0; i < 13; i++) {
            if (mask & (1 << i))
                count++;
        }
        AudioNumRunesFound(count);
        ret = 1;
        break;
    }
    case 13:
        NewHelp(item->data.powerup.value + 113, pp->index, (char*)pp->col_pos);
        PlayerGiveLegendItem(pp->index, item->data.powerup.value);
        AudioPickup(pp->index);
        add_got_it(pp->index, it->subtype, item->data.powerup.value);
        ret = 1;
        break;
    case 14:
        ScrollMessageBox(1 << pp->index, -1, item->data.powerup.value - 1, -1);
        ret = 1;
        break;
    case 15: {
        s32 amount = item->data.powerup.value;
        ret = 1;
        StartGemFX(item->objgrp.worldmat[3], amount);
        PlayerGiveCrystal(-1, amount);
        AudioPickup(pp->index);
        add_got_it(pp->index, it->subtype, amount);
        break;
    }
    case 16:
        PlayerGiveGargItem(-1, item->data.powerup.value);
        AudioPickup(pp->index);
        add_got_it(pp->index, it->subtype, item->data.powerup.value);
        ret = 1;
        StartGemFX(item->objgrp.worldmat[3], 256);
        break;
    }
    flag = (item->opener == -1) ? 8 : 15;
    if (ret != 0) {
        ExpireItem(item, flag);
        if (item->data.powerup.container != 0) {
            if (item->objgrp.node->parent != ItemRootNode) {
                MBNodeSetParent(item->objgrp.node, ItemRootNode);
                UpdateObjWorldMat(&item->objgrp);
            }
            {
                ExpireItem(item->data.powerup.container, flag);
            }
        }
    }
done:
    ;
}


static inline s32 use_key(Player *pp) {
    if (pp->keys > 0) {
        pp->keys--;
        return -1;
    }
    if (Options.unlimited & 1) {
        return -1;
    }
    return 0;
}

/* No Xbox or PS2 function: PS2 PlayerItemCollision has `!FlatGenerator(item)`.
 * Through this inline the value parameter takes the frame slot the original
 * has; `!`, `== 0` or `? 0 : 1` leave the frame 8 bytes short. */
static inline s32 logicalNot(s32 v) {
    return v ? 0 : 1;
}

/* Resolve a player's contact with a live item, by info->type: queue a pickup
 * in Player.speech_req (GrabPowerup takes it), open a chest with a key,
 * activate an enemy-info item, hurt the player on a damage tile, mark the
 * player on an exit, or set the player's bit in a trigger's playermask. */
s32 PlayerItemCollision(Player *pp, Item *item) {
    s32 result = 0;
    iteminfo *cmd = item->info;
    iteminfodata *info = &cmd->info;
    f32 center[3];
    f32 pos[3];
    /* dpos and dir are Xbox PDB float[3] locals; PS2 builds them as qword
     * vectors (case 4 and 7) and also stores their y elements, which, written
     * here, grow the frame. As [4] they hold the frame space the original has. */
    f32 dpos[4];
    f32 dir[4];
    f32 d[3];

    GetPlayerPos(pp->index, center);
    pos[0] = item->objgrp.coll_pos[0];
    pos[1] = item->objgrp.coll_pos[1];
    pos[2] = item->objgrp.coll_pos[2];

#ifdef PLATFORM_PC
    if (net_remote(pp->index)) {   /* online: what another PC's hero takes and opens is told by that PC */
        switch (cmd->type) {
        case 1:
        case 8:
            return 0;
        case 2:
            return !(item->action == 2 && item->data.container.contents != NULL);
        case 7:
            return 1;
        }
    }
#endif
    switch (cmd->type) {
    case 1:
        if (item->data.powerup.nograb <= 0 && pp->speech_req == NULL) {
            pp->speech_req = (s32 *)item;
        }
        break;
    case 2: {
        s32 state = (u8)item->action;
        result = 1;
        if (state == 2) {
            if (cmd->info.subtype == 0x2F) {
                int n = item->data.powerup.value;

                if (n >= 0x19) {
                    NewHelp(0x11, pp->index, pp->col_pos);
                }
#ifdef PLATFORM_PC
                n = coop_split_gold(pp->index, n);
#endif
                PlayerGiveGold(pp->index, n);
                AudioPickup(pp->index);
                add_got_it(pp->index, 1, n);
                ExpireItem(item, 8);
#ifdef PLATFORM_PC
                net_gold_taken(item, pp->index);
#endif
                pp->save.stats[pp->character].gold_found += n;
            } else if (item->data.container.contents != NULL) {
                result = 0;
                if (pp->speech_req == NULL) {
                    pp->speech_req = (s32 *)item->data.container.contents;
                }
            }
        } else if ((item->active & 0x10) && item->action == 0 && !(item->active & 1)) {
            if (use_key(pp)) {
                AudioOpenChest(pos);
                item->active |= 1;
                item->opener = pp->index;
                if (item->data.container.index >= 0) {
                    OpenChest(item, &pp->index);
                }
#ifdef PLATFORM_PC
                net_chest_opened(item, pp->index);
#endif
            } else if (NewHelp(2, pp->index, pp->col_pos) == 0 && info->subtype == 0x30) {
                NewHelp(0x17, pp->index, pp->col_pos);
            }
        }
        break;
    }
    case 3:
        result = logicalNot(FlatGenerator(item));
        break;
    case 4:
        if (item->data.enemy.rad >= 0.0) {
            item->data.enemy.flags |= 1;
        }
        dpos[0] = pos[0] - center[0];
        dpos[2] = pos[2] - center[2];
        if (fqdist(dpos[0], dpos[2]) <= info->radius) {
            result = 1;
        } else {
            result = 0;
        }
        break;
    case 7:
        if (item->action == 0 && !(item->active & 1)) {
            dpos[0] = center[0] - pp->prev_pos[0];
            dpos[2] = center[2] - pp->prev_pos[2];
            dir[0] = pos[0] - center[0];
            dir[2] = pos[2] - center[2];
            if (dpos[0] * dir[0] + dpos[2] * dir[2] < 0.0f) {
                result = 1;
            } else if (use_key(pp)) {
                item->active |= 1;
                AudioDoor(pos, info->subtype);
#ifdef PLATFORM_PC
                net_door_opened(item, pp->index);
#endif
            } else {
                NewHelp(1, pp->index, item->objgrp.worldmat[3]);
                result = 1;
            }
        } else {
            result = 1;
        }
        break;
    case 8:
        if (!(pp->flags & 1) && Time >= pp->fxhittime) {
            int type = info->subtype;
            s32 mode = 2;
            s32 flags = cmd->info.properties | 0x80;
            f32 damage = item->data.trap.damage;

            if (type == 0 || type == 3 || type == 4) {
                mode = 3;
            }
            if (flags & 0x30) {
                d[0] = -1.0 * item->objgrp.worldmat[2][0];
                d[1] = -1.0 * item->objgrp.worldmat[2][1];
                d[2] = -1.0 * item->objgrp.worldmat[2][2];
                damage_player(pp->index, damage, mode, flags, d);
            } else {
                damage_player(pp->index, damage, mode, flags, NULL);
            }
            if (CurWorld == 3 && type == 1 && strcmp(cmd->info.desc, "FLAMEH") == 0) {
                type = 6;
            }
            AudioDamageTile(center, type);
            pp->fxhittime = 0.0333333333 * (item->activetime + 1) + Time;
            NewHelp(0x15, pp->index, pp->col_pos);
        }
        break;
    case 9:
        result = 2;
        item->data.exit.onexit |= 1 << pp->index;
        break;
    case 10:
        switch (info->subtype) {
        case 0x31:
            if (!(item->active & 1)) {
                AudioLeafFall(item->objgrp.worldmat[3]);
                item->active |= 1;
            }
            break;
        case 0x28:
        case 0x35:
            if (!(item->active & 1)) {
                AudioRockFall(item->objgrp.worldmat[3]);
                item->active |= 1;
            }
            break;
        case 0x29:
            if (item->data.obsticle.strength > 0) {
                result = 1;
            }
            break;
        case 0x33:
        case 0x34:
            break;
        default:
            result = 1;
            break;
        }
        break;
    case 12:
        if (item->info->info.subtype == 2 && !(item->active & 1)) {
            item->active |= 1;
        }
        break;
    case 11:
        result = 2;
        break;
    case 5: {
        Item *p;

        if (item->data.trigger.flags & 0x100) {
            if (item->data.trigger.target != NULL && pp->floor_wobj != item->data.trigger.target) {
                s32 found = 0;
                s32 i = item->data.trigger.target->childidx;
                while (i >= 0) {
                    worldobj *n = &WorldInfo.wobjs[i];
                    if (n == pp->floor_wobj) {
                        found = 1;
                        break;
                    }
                    i = n->nextidx;
                }
                if (!found) {
                    result = 0;
                    break;
                }
            }
            if (item->playermask == 0 && NumActivePlayers > 1 && (item->data.trigger.flags & 0x400)) {
                NewHelp(0x7E, pp->index, pp->col_pos);
            }
        } else {
            if (item->playermask == 0 && NumActivePlayers > 1 && (item->data.trigger.flags & 0x400)) {
                NewHelp(0x7F, pp->index, pp->col_pos);
            }
        }
        if (item->data.trigger.flags & 0x40) {
            item->playermask |= 1 << pp->index;
        } else {
            for (p = item; p != NULL; p = p->data.trigger.next) {
                p->playermask |= 1 << pp->index;
            }
        }
        if (CurWorld == 0xD) {
            int kind = (u8)item->data.trigger.id;

            if (kind == 0xF0) {
#ifdef PLATFORM_PC
                if (item->playermask != 0) {
                    if (!(item->active & 0x2000) && SumnerHintsActivate(pp->index)) {
                        item->active |= 0x2000; /* 0x10 of playermask is player 5 here */
                    }
                } else {
#else
                if (item->playermask & 0xF) {
                    if (!(item->playermask & 0x10) && SumnerHintsActivate(pp->index)) {
                        item->playermask |= 0x10;
                    }
                } else {
#endif
                    item->playermask = 0;
                }
            }
        }
        break;
    }
    }
    return result;
}

s32 CritterColItem(Critter *critter, Item *item) {
    iteminfo *msg;
    s32 ret;
    iteminfodata *data;
    s16 type;

    msg = item->info;
    ret = 1;
    data = &msg->info;
    type = critter->hdr->desc->etype;
    switch (msg->type) {
    case 1:
        ret = 0;
        break;
    case 10:
        switch (data->subtype) {
        case 40:
        case 49:
        case 51:
        case 52:
        case 53:
            ret = 0;
            break;
        case 41:
            if (item->data.obsticle.strength > 0) {
                ret = 1;
            }
            break;
        case 43:
        case 44:
        case 45:
            if (type == 3 || type == 7) {
                ret = 3;
            } else {
                ret = 1;
            }
            break;
        default:
            ret = 1;
            break;
        }
        break;
    case 2:
        ret = 1;
        if (data->subtype == 0x2B) {
            if (type == 3 || type == 7) {
                ret = 3;
            }
        } else {
            if (type == 3 || type == 7) {
                ret = 2;
            }
        }
        break;
    case 3:
        ret = ((item->data.gen.strength ? 0 : 1) ? 0 : 1);
        if (msg->info.height <= 3.0) {
            if (type == 3 || type == 7) {
                ret = 3;
            } else {
                ret = 0;
            }
        }
        break;
    case 8:
        ret = 0;
        break;
    case 5:
    case 9:
    case 11:
    case 12:
        ret = 0;
        break;
    }
    return ret;
}


s32 EnemyItemCollision(s32 num, Item *item) {
    iteminfo *msg;
    s32 ret;
    iteminfodata *data;
    Enemy *q;

    msg = item->info;
    data = &msg->info;
    if (num >= 0) {
        q = &enemies[num];
    } else {
        q = NULL;
    }
    ret = 1;
    switch (msg->type) {
    case 1:
        ret = 0;
        break;
    case 10:
        switch (data->subtype) {
        case 40:
        case 49:
        case 51:
        case 52:
        case 53:
            ret = 0;
            break;
        case 41:
            if (item->data.obsticle.strength > 0) {
                ret = 1;
            }
            break;
        default:
            ret = 1;
            break;
        }
        break;
    case 2:
        if (q != NULL) {
            if (q->type == 0x1D || q->type == 0x20) {
                ret = 0;
            }
        }
        break;
    case 3:
        if (q != NULL) {
            ret = ((item->data.gen.strength ? 0 : 1) ? 0 : 1);
            if (item->data.gen.etype == 0x11) {
                ret = 0;
            }
            if (q->type == 0x1D || q->type == 0x20) {
                if (msg->info.height <= 3.0) {
                    ret = 0;
                }
            }
        }
        break;
    case 8:
        if (q != NULL) {
            if (q->type == 0x1E || q->type == 0x1D || q->type == 0x20) {
                ret = 0;
            } else if (q->type == 3 || q->type == 0) {
                if (item->action == 2 || item->action == 4) {
                    damage_enemy(q, item->data.trap.damage, -1, 0, q->objgrp.attn_pos, NULL, 2);
                }
                ret = 0;
            }
        }
        break;
    case 5:
    case 9:
    case 11:
    case 12:
        ret = 0;
        break;
    }
    return ret;
}

s32 DoEnemyItemCollide(s32 num, f32 *startp, f32 *endp, s32 didmove) {
    Enemy *p = &enemies[num];
    Item *target = NULL;
    s32 result = 0;
    f32 rad = 0.5 * p->rad;
    f32 mindist;

    if (didmove == 0 && p->coll_ip != NULL) {
        target = ItemCollSub(p->coll_ip, startp, endp, 0, rad, 1.5 * rad) >= 0.0 ? p->coll_ip : NULL;
    } else {
        if (didmove != 0) {
            p->skip_itemcol -= vb_elapsed;
        }
        if (p->skip_itemcol <= 0) {
            target = find_closest_item(endp, rad, 0, NULL, &mindist);
            mindist -= rad;
            if (mindist > 0.0f) {
                f64 t = mindist * (0.5 * p->atts.invspeed);
                s32 n = t;
                p->skip_itemcol = (s32)t < 30 ? n : 30;
            }
            if (target != NULL) {
                target = ItemCollSub(target, startp, endp, 0, rad, 1.5 * rad) >= 0.0 ? target : NULL;
            }
        }
    }
    if (target != NULL) {
        result = EnemyItemCollision(num, target);
    }
    if (result != 0) {
        p->coll_ip = target;
    } else {
        p->coll_ip = NULL;
    }
    return result;
}


static inline f32 fabsf_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

s32 (EnemyPickupItem)(s32 etype, f32 *pos) {
    f32 lim;
    f32 dy;
    f32 mind = 2.0f;
    s32 result = -1;
    s32 i;
    Item *p;
    f32 tpos[3];
    f32 d;
    f32 ady;

    if (etype != 0x21 && etype != 0x20 && etype != 0x1D) {
        return -1;
    }
    StartItemGrid(pos, -1.0f);
    lim = 3.0f;
    while ((i = NextGridItem()) >= 0) {
        p = &Items[i];
        if (p->active != -1 && !(p->active & 0x8100) &&
            p->minoff == 0 && p->info->type == 1) {
            tpos[0] = p->objgrp.worldmat[3][0] - pos[0];
            tpos[2] = p->objgrp.worldmat[3][2] - pos[2];
            dy = p->objgrp.worldmat[3][1] - pos[1];
            d = fqdist(tpos[0], tpos[2]);
            if (d < mind) {
                ady = fabsf_inline(dy);
                if (ady < lim) {
                    mind = d;
                    result = i;
                }
            }
        }
    }
    if (result >= 0) {
        Items[result].minoff = 10;
        MBTreeSetFlags(Items[result].objgrp.node, 2, 0);
    }
    return result;
}


void DoEnemyPickupItems(void) {
    s32 i;
    Item *p;

    for (i = 0; i < NumItems; i++) {
        p = &Items[i];
        if (p->info != NULL && p->info->type == 4) {
            p->data.enemy.pickup = (s16)EnemyPickupItem(p->data.enemy.etype, p->objgrp.worldmat[3]);
        }
    }
}


/* PS2/Xbox items.c statics ReplaceItemAtreeHeader(item, header) and
 * ReplaceItemAtree(item, list, desc) (Xbox PDB signatures; the PS2
 * DamageItem calls both). */
static inline void ReplaceItemAtreeHeader(Item *item, sptr header) {
    if (item->atree.root != NULL) {
        AtreeDelete(&item->atree);
    }
    item->atree.root = AtreeInit((atreeheader *)header, &item->atree, 0, 0x800);
    MBNodeSetParent(item->atree.root->node, item->objgrp.node);
}

static inline void ReplaceItemAtree(Item *item, void *list, char *desc) {
    sptr header = (sptr)AtreeMatch(list, desc, 1);

    ReplaceItemAtreeHeader(item, header);
}

/* DeleteItem as the PS2 build writes it (DeleteItem(item, delchest) deletes a
 * powerup's container or a container's contents through DeleteItem(x, 0),
 * then calls RemoveItemGeo), inlined into DamageItem; RemoveItemGeo is
 * written out here because an inline nested one level deeper stays a call. */
static inline void DeleteItemCopy(Item *item, s32 delchest) {
    if (delchest != 0) {
        if (item->info->type == 1 && item->data.powerup.container != NULL) {
            DeleteItem(item->data.powerup.container, 0);
        }
        if (item->info->type == 2 && item->data.container.contents != NULL) {
            DeleteItem(item->data.container.contents, 0);
        }
    }
    if (item->atree.root != NULL) {
        AtreeDelete(&item->atree);
        item->atree.root = NULL;
    }
    if (item->objgrp.node != NULL) {
        MBRemoveNode(item->objgrp.node, 0);
        item->objgrp.node = NULL;
    }
    item->active = -1;
    {
        s32 idx = item - Items;

        if (idx < FirstEmptyItem) {
            FirstEmptyItem = idx;
        }
    }
}

static inline iteminfo *GetDefChecked(s16 idx) {
    iteminfo *def = NULL;

    if (idx >= 0) {
        def = &WorldInfo.iteminfo[idx];
    }
    return def;
}

static inline s32 DamageItemHealth(Item *o, f32 d) {
    o->health -= Round(d);
    if (o->health < 0) {
        o->health = 0;
    }
    return o->health == 0 ? 1 : 0;
}

/* ItemFindMBObjectL1's body (PS2 DamageItem calls ItemFindMBObjectL1) with
 * the object id stored through out: with ItemFindMBObjectL1Copy, which returns
 * it, DamageItem's frame is 8 bytes larger. */
static inline s32 ItemFindMBObjectL1Out(char *buf, s32 *out) {
    s32 n = MBOX_FindObject_Sub(buf, -1, -1, -1);

    if (n < 0) {
        strcat(buf, "L1");
        n = MBOX_FindObject_Sub(buf, -1, -1, -1);
    }
    if (n < 0) {
        strcat(buf, "ROOT");
        n = MBOX_FindObject_Sub(buf, -1, -1, -1);
    }
    *out = n;
    return n < 0;
}

/* Apply a hit of `d` to one world item.  Returns the item's remaining health,
 * -1 (no damage: flags & 0x800 with d <= 2, or armor -1) or -2 (flags & 0x800
 * with d > 2, or an exploding barrel). */
f32 (DamageItem)(Item *item, f32 damage, u32 dmgtype, s32 player) {
    s32 nodmg;
    s32 broke = 0;
    s32 hp;
    iteminfodata *data = &item->info->info;
    char tname[0x24];
    f32 ipos[3];
    s32 show;

#ifdef PLATFORM_PC
    {   /* online: the PC of the hero who hits does this, and tells the others */
        f32 done;
        if (net_damage_item(item, damage, dmgtype, player, &done)) {
            return done;
        }
    }
#endif
    if (item->info->type == 3 && player >= 0) {
        f32 t = level_data->plevel;

        if (t > 0.0f) {
            f32 k = 1.0f;
            s32 level = players[player].level;
            f32 lv = level;

            if (level < t) {
                k = 1.0 - 0.01 * (t - lv);
            } else if (lv > t) {
                k = 1.0 + 0.1 * (lv - t);
            }
            damage *= k;
            if (damage < 1.0) {
                damage = 1.0f;
            }
        }
    }

    nodmg = dmgtype & 0x800;
    if (nodmg) {
        if (damage <= 2.0f) {
            hp = -1;
        } else {
            hp = -2;
        }
        damage = 0.0f;
        show = 0;
    } else {
        if (item->armor >= 0) {
            damage -= item->armor;
            if (damage <= 0.0f) {
                damage = 1.0f;
            }
            broke = DamageItemHealth(item, damage);
        }
        if (item->armor == -1) {
            hp = -1;
            show = 0;
        } else {
            show = 1;
            hp = (f32)item->health;
        }
    }

    ipos[0] = item->objgrp.coll_pos[0];
    ipos[1] = item->objgrp.coll_pos[1];
    ipos[2] = item->objgrp.coll_pos[2];
    ipos[1] += 2.0;

    switch (item->info->type) {
    case 1:
        switch (data->subtype) {
        case 4:
            if (hp == 0) {
                start_magic(0.8f, -1, item->objgrp.attn_pos, item->info->info.properties, 0);
                DeleteItemCopy(item, 1);
            }
            break;
        case 3:
            if (hp == -2) {
                if (item->health == 2) {
                    ReplaceItemAtree(item, powerup_anim, "BADMEAT");
                    item->data.powerup.value = -100;
                } else {
                    ReplaceItemAtree(item, powerup_anim, "GAPPLE");
                    item->data.powerup.value = -50;
                }
                broke = 1;
                NewHelp(0x88, -1, 0);
            }
        default:
            if ((dmgtype & 0x400) && damage >= 5.0f) {
                StartFXMat(0x20, (u8 *)item->objgrp.worldmat);
                StartFXMat(0x21, (u8 *)item->objgrp.worldmat);
                MBOX_NewObject("ITEMEXP0", item->objgrp.node, item->objgrp.node->parent, 0x80800);
                DeleteItemCopy(item, 1);
                NewHelp(0x87, -1, 0);
            }
            break;
        case 1:
            if ((dmgtype & 0x400) && damage >= 5.0f) {
                StartFXMat(0x20, (u8 *)item->objgrp.worldmat);
                StartFXMat(0x21, (u8 *)item->objgrp.worldmat);
                ReplaceItemAtree(item, powerup_anim, "TREAS_JUNK");
                item->data.powerup.value = 10;
            }
            break;
        case 2:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
        case 16:
            break;
        }
        break;
    case 2: {
        iteminfo *def = GetDefChecked(item->data.container.index);

        if (def != NULL && (dmgtype & 0x200) && EnemyDescType(def->info.desc) == 0x1E && data->subtype != 0x2B) {
            data->subtype = 1;
            item->data.container.index = (s16)FindInfoIndex(1, 3, "APPLE");
            AudioDeathDies(ipos);
            show = 1;
            item->data.container.timer = (s32)(3.0f * damage);
        } else if (broke && (item->active & 0x200)) {
            if (!(item->active & 1)) {
                item->active |= 1;
                OpenChest(item, NULL);
                if (data->subtype == 0x2B) {
                    AudioWoodBarrel(ipos);
                    NewHelp(0x1B, -1, ipos);
                }
            }
        } else if ((dmgtype & 0x400) && damage >= 5.0f) {
            if (data->subtype == 0x2C) {
                item->action = item->daction = 2;
                item->active |= 1;
                OpenChest(item, NULL);
            } else {
                if (def != NULL && EnemyDescType(def->info.desc) == 0x1E) {
                    OpenChest(item, NULL);
                }
                StartFXMat(0x1F, (u8 *)item->objgrp.worldmat);
                StartFXMat(0x21, (u8 *)item->objgrp.worldmat);
                if (data->subtype == 0x30) {
                    MBOX_NewObject("CHESTSEXP0", item->objgrp.node, item->objgrp.node->parent, 0x80800);
                } else {
                    MBOX_NewObject("CHESTGEXP0", item->objgrp.node, item->objgrp.node->parent, 0x80800);
                }
                DeleteItemCopy(item, 1);
            }
        }
        break;
    }
    case 3: {
        s32 level;
        s32 max = item->info->info.hitpoints * level_data->gen_health;
        s16 *pdc = &item->data.gen.etype;

        if (hp >= 0) {
            if (broke) {
                level = 0;
            } else if (item->health <= max) {
                level = 1;
            } else if (item->health <= max * 2) {
                level = 2;
            } else {
                level = 3;
            }
            if (level != item->data.gen.strength) {
                sptr anim;

                item->data.gen.strength = level;
                if (level == 0) {
                    item->armor = -1;
                } else {
                    item->data.gen.maxenemies *= 2;
                }
                if (item->data.gen.ai == 0x1C || item->data.gen.ai == 0x1D) {
                    item->data.gen.ai = 0;
                }
                if ((item->data.gen.ai & 0xFF) == 0x1E) {
                    item->data.gen.ai = 0;
                }
                if (stricmp(tname, "BOSSGEN") != 0) {
                    if (item->data.gen.etype < -1) {
                        sprintf(tname, "GEN_SPECIAL%d", item->data.gen.strength);
                    } else {
                        sprintf(tname, "GEN_%s%d", EnemyTypePrefix(item->data.gen.etype), item->data.gen.strength);
                    }
                }
                anim = (sptr)AtreeMatchAnyHeader(tname, 1);
                if (anim != 0) {
                    ReplaceItemAtreeHeader(item, anim);
                } else {
                    s32 n;

                    if (ItemFindMBObjectL1Out(tname, &n)) {
                        RemoveItemGeo(item);
                    } else {
                        MBSetObject(item->objgrp.node, n);
                    }
                }
                if (level == 0) {
                    item->active &= ~1;
                    item->armor = -1;
                }
                if (level == 0) {
                    StartGenHitFx((u8 *)item->objgrp.worldmat, *pdc, 1);
                } else {
                    StartGenHitFx((u8 *)item->objgrp.worldmat, *pdc, 0);
                }
            }
            if (level == 0) {
                s32 i;

                AudioGeneratorDies(ipos, *pdc);
                for (i = 0; i < NumEnemies; i++) {
                    if (item == enemies[i].generator) {
                        enemies[i].generator = NULL;
                    }
                }
            } else {
                AudioGeneratorDamaged(ipos, *pdc);
            }
        }
        break;
    }
    case 10:
        if (hp >= 0) {
            if (show && !broke && item->info->info.subtype != 0x29) {
                item->data.obsticle.flash = 1;
            }
            switch (item->info->info.subtype) {
            case 0x2B:
            default:
                if (broke) {
                    item->active |= 1;
                    AudioWoodBarrel(ipos);
                    broke = 0;
                } else {
                    AudioWeaponHitBarrel(ipos);
                }
                break;
            case 0x2C:
                if (broke) {
                    f32 time = 30.0 * level_data->trap_damage;

                    item->active |= 1;
                    StartExplosion((u8 *)item->objgrp.worldmat, 0x18, time);
                    AudioBarrelExplode(ipos);
                    MBOX_NewObject("BAREXP0", item->objgrp.node, item->objgrp.node->parent, 0x80800);
                    show = 0;
                    hp = -2;
                    broke = 0;
                } else {
                    AudioWeaponHitBarrel(ipos);
                }
                break;
            case 0x2D:
                if (broke) {
                    f32 time = 10.0 * level_data->trap_damage;

                    item->active |= 1;
                    StartExplosion((u8 *)item->objgrp.worldmat, 0x19, time);
                    AudioPoisonBarrel(ipos);
                    MBOX_NewObject("BARPOI0", item->objgrp.node, item->objgrp.node->parent, 0x80800);
                    show = 0;
                    hp = -2;
                    broke = 0;
                } else {
                    AudioWeaponHitBarrel(ipos);
                }
                break;
            case 0x2A:
                AudioExplodeWall(ipos, item->health);
                break;
            case 0x29:
                if (item->data.obsticle.strength >= 0) {
                    SetSafeRock(item);
                    broke = 0;
                }
                break;
            }
            if (broke) {
                RemoveItemGeo(item);
            }
        }
        break;
    case 4:
        item->data.enemy.flags |= 1;
        break;
    case 5:
        if (!nodmg) {
            if (item->info->info.subtype == 0x1F) {
                Item *p;

                hp = 1;
                for (p = item; p != NULL; p = p->data.trigger.next) {
                    p->playermask |= (1 << MAX_PLAYERS) - 1;
                }
            }
        }
        break;
    }

    if (show) {
        s32 n = AddItemHitCol(ipos, dmgtype, broke);

        if (n >= 0) {
            MBTreeSetZMod(Effects[n].node, -64.0f * data->radius, 1);
        }
    }
    return hp;
}


static inline void RestoreObj(Item *o, sptr anim) {
    ReplaceItemAtreeHeader(o, anim);
    o->action = 0;
    o->daction = 0;
    o->active = 0;
}

static inline iteminfodata *GetInfoData(iteminfo *info) {
    return &info->info;
}

static inline s32 GetPhase(Player *c) {
    return c->char_type & 3;
}

static inline iteminfo *GetInfo(Item *o) {
    return o->info;
}

static inline iteminfo *GetDef(s32 idx) {
    return &WorldInfo.iteminfo[idx];
}

/* `unused` is never read, but the parameter is real: the only caller,
 * sfx.c ProcessEffects, passes its damage scale, and without that argument
 * its frame shrinks 752 -> 744 (tested); HealItem's code is the same either way. */
void HealItem(Item *item, Player *pp, f32 frac) {
    s32 a = -1;
    s32 b = -1;
    iteminfo *info = GetInfo(item);
    s32 type = info->type;
    iteminfodata *s = GetInfoData(info);
    s32 cnt = pp->level;
    s32 m = GetPhase(pp);

    switch (type) {
    case 1:
        switch (s->subtype) {
        case 3:
            if (m == 2) {
                if (item->data.powerup.value <= -100) {
                    if (cnt >= 50) {
                        ReplaceItemAtree(item, powerup_anim, "CHICKEN");
                        item->data.powerup.value = 100;
                        a = 0x2F;
                        b = 0x90;
                    }
                } else if (item->data.powerup.value < 0) {
                    if (cnt >= 25) {
                        ReplaceItemAtree(item, powerup_anim, "APPLE");
                        item->data.powerup.value = 50;
                        a = 0x2F;
                        b = 0x8F;
                    }
                }
            }
            break;
        case 1:
            if (m == 0) {
                if (item->data.powerup.value <= 10) {
                    if (cnt >= 50) {
                        ReplaceItemAtree(item, powerup_anim, "TREAS_GOLD");
                        item->data.powerup.value = 200;
                        a = 0x30;
                        b = 0x8C;
                    } else if (cnt >= 25) {
                        ReplaceItemAtree(item, powerup_anim, "TREAS_SILVER");
                        item->data.powerup.value = 100;
                        a = 0x30;
                        b = 0x8B;
                    }
                }
            }
            break;
        case 2:
            break;
        }
        break;
    case 2:
        if (item->data.container.index >= 0) {
            iteminfo *e = GetDef(item->data.container.index);

            switch (e->type) {
            case 1:
                switch (e->info.subtype) {
                case 3:
                    if (item->action <= 0 && m == 2) {
                        if (e->info.value <= -100) {
                            if (cnt >= 50) {
                                item->data.container.index = (s16)FindInfoIndex(1, 3, "CHICKEN");
                                a = 0x2F;
                                b = 0x90;
                            }
                        } else if (e->info.value < 0) {
                            if (cnt >= 25) {
                                item->data.container.index = (s16)FindInfoIndex(1, 3, "APPLE");
                                a = 0x2F;
                                b = 0x8F;
                            }
                        }
                    }
                    break;
                case 1:
                    if (m == 0) {
                        if (e->info.value <= 10) {
                            if (cnt >= 50) {
                                if (s->subtype != 0x2B) {
                                    ReplaceItemAtree(item, item_anim, "CHESTG3");
                                }
                                item->data.container.value = 200;
                                if (item->action == 0) {
                                    item->data.container.value = 200;
                                    item->data.container.index = (s16)FindInfoIndex(1, 1, "TREAS_GOLD");
                                } else {
                                    item->data.powerup.value = 200;
                                }
                                a = 0x30;
                                b = 0x8C;
                            } else if (cnt >= 25) {
                                if (s->subtype != 0x2B) {
                                    ReplaceItemAtree(item, item_anim, "CHESTG1");
                                }
                                if (item->action == 0) {
                                    item->data.container.value = 100;
                                    item->data.container.index = (s16)FindInfoIndex(1, 1, "TREAS_SILVER");
                                } else {
                                    item->data.powerup.value = 100;
                                }
                                a = 0x30;
                                b = 0x8B;
                            }
                        }
                    }
                    break;
                case 2:
                    break;
                }
                break;
            }
        }
        break;
    case 10:
        switch (s->subtype) {
        case 0x29:
        case 0x2B:
            break;
        case 0x2A:
        default:
            if (m == 3) {
                if (cnt >= 50) {
                    DamageItem(item, 9999.0f, 0, pp->index);
                    b = 0x92;
                } else {
                    item->data.obsticle.flash = 4;
                    b = 0x91;
                }
            }
            break;
        }
        break;
    case 8:
        if (m == 1) {
            if (cnt >= 50) {
                if (item->active != 0) {
                    sptr r;

                    sprintf(tbuf, "%s_D", info->info.desc);
                    r = (sptr)AtreeMatchAnyHeader(tbuf, 0);
                    if (r != 0) {
                        RestoreObj(item, r);
                    } else {
                        RemoveItemGeo(item);
                    }
                    b = 0x8E;
                    a = 0x31;
                }
            } else {
                if (item->activetime < 0x21C) {
                    a = 0x31;
                }
                item->action = 0;
                item->daction = 0;
                item->activetime = 0x258;
                AnimateATree(&item->atree, item->daction, 3);
                b = 0x8D;
            }
        }
        break;
    }
    if (a >= 0) {
        StartHealFx((u8 *)&item->objgrp, a);
    }
    if (b >= 0) {
        NewHelp(b, pp->index, pp->pos);
    }
}


void do_items(void) {
    s32 i;

    if ((paused | help) == 0) {
        ProcessItems();
        if (item_anim != NULL) {
            DoTexMods(item_anim);
        }
        if (item_anim2 != NULL) {
            DoTexMods(item_anim2);
        }
        if (weapon_anim != NULL) {
            DoTexMods(weapon_anim);
        }
        if (powerup_anim != NULL) {
            DoTexMods(powerup_anim);
        }
        for (i = 0; i < MAX_PLAYERS; i++) {
            DoPlayerTexMods(i);
        }
        DoSpecialTexmods();
    }
}


s32 player_collis_exit(Player *p_ptr) {
    s32 ret;
    Item *obj;
    iteminfo *info;

    ret = 0;
    if (skip_wave != 0) {
        ret = -1;
    }
    obj = p_ptr->special_collision_item;
    if (obj != NULL) {
        info = obj->info;
        if (info->type == 9 && info->info.subtype != 0x32) {
            ret = obj->data.exit.wave;
        }
    }
    if ((game_mode & 0x8000) && ret != 0) {
        NewHelp(0x61, p_ptr->index, p_ptr->col_pos);
    }
    return ret;
}

Item *player_collis_trans(Player *p_ptr) {
    Item *t = p_ptr->special_collision_item;
    Item *dest = NULL;

    if (t != NULL && t->info->type == 0xB) {
        dest = t->data.trans.dest;
        if (dest->active == -1 || dest->minoff != 0 || !(dest->active & 0x4000)) {
            return NULL;
        }
    }
    return dest;
}


#ifdef PLATFORM_PC
/* online the exits HideExits shuts are only put away, for pc_tower_follow (tower.c): a guest may bring the levels */
static struct { Item *item; mbnode *node; atree tree; s32 active; } pc_shut_exits[64];
static s32 pc_num_shut;
void pc_show_exits(void) {
    char name[32];
    worldobj *w;
    while (pc_num_shut > 0) {
        Item *p = pc_shut_exits[--pc_num_shut].item;
        if (p->objgrp.node != NULL) {
            MBRemoveNode(p->objgrp.node, 0);
        }
        p->objgrp.node = pc_shut_exits[pc_num_shut].node;
        p->atree = pc_shut_exits[pc_num_shut].tree;
        p->active = pc_shut_exits[pc_num_shut].active;
        MBTreeClearFlags(p->objgrp.node, 2, 0);
        sprintf(name, "L1NSNC%c%d_ACTIVE", (p->data.exit.wave >> 8) + 0x40, (p->data.exit.wave & 0xFF) + 1);
        if ((w = FindWorldObject(name)) != NULL) {
            MBTreeClearFlags(w->nodeptr, 2, 0);
        }
    }
}
#endif

void HideExits(void) {
    s32 waves[14];
    char tbuf[32];
    u8 tmat[64];
    s32 i;
    s32 j;
    Player *p;
    Item *obj;
    s32 lo;
    s32 k;
    s32 hi;
    s32 doit;
    sptr val;
    worldobj *res;

    for (i = 0; i < 14; i++) {
        waves[i] = 0;
    }
    for (j = 0; j < MAX_PLAYERS; j++) {
        p = &players[j];
        if (p->state != 0) {
            for (i = 0; i < 14; i++) {
                waves[i] |= PlayerWaves(p, i);
            }
        }
    }
#ifdef PLATFORM_PC
    pc_num_shut = 0;
    if (net_progress() != NULL) {   /* online: the whole party's */
        for (i = 0; i < 14; i++) {
            waves[i] = net_progress()->waves[i];
        }
    }
#endif
    for (k = 0; k < NumItems; k++) {
        doit = 0;
        obj = &Items[k];
        if (obj->active == -1 || obj->info->type != 9) {
            continue;
        }
        hi = obj->data.exit.wave >> 8;
        lo = obj->data.exit.wave & 0xFF;
        if (DemoMode != 0) {
            doit = 1;
            switch (hi) {
            case 7:
                if (lo == 0) {
                    doit = 0;
                }
                break;
            case 11:
                if (lo == 3) {
                    doit = 0;
                }
                break;
            case 10:
                if (lo == 5) {
                    doit = 0;
                }
                break;
            }
        } else {
            switch (hi) {
            case 7:
            default:
                if (lo - 1 >= 0 && !((1 << (lo - 1)) & waves[hi])) {
                    doit = 1;
                }
                break;
            case 5:
            case 6:
                if (WorldOpen(hi) == 0) {
                    doit = 1;
                }
                break;
            case 8:
                if (WorldOpen(hi) == 0) {
                    doit = 1;
                } else if (lo == 3) {
                    if (PlayerHasRune(-1, 0x1FFF) == 0) {
                        doit = 1;
                    }
                } else if (lo - 1 >= 0 && !((1 << (lo - 1)) & waves[hi])) {
                    doit = 1;
                }
                break;
            }
        }
        if (doit) {
            val = (sptr)obj->objgrp.node->parent;
            CopyMat4((f32 *)obj->objgrp.node, (f32 *)tmat);
#ifdef PLATFORM_PC
            if (net_on() && pc_num_shut < 64) {   /* (also a guest's who is here before the host: net_game.c take_tower) */
                pc_shut_exits[pc_num_shut].item = obj;
                pc_shut_exits[pc_num_shut].node = obj->objgrp.node;
                pc_shut_exits[pc_num_shut].tree = obj->atree;
                pc_shut_exits[pc_num_shut++].active = obj->active;
                MBTreeSetFlags(obj->objgrp.node, 2, 0);
                obj->atree.root = NULL;
                obj->objgrp.node = NULL;
            }
#endif
            if (obj->atree.root != NULL) {
                AtreeDelete(&obj->atree);
                obj->atree.root = NULL;
            }
            if (obj->objgrp.node != NULL) {
                MBRemoveNode(obj->objgrp.node, 0);
                obj->objgrp.node = NULL;
            }
            obj->objgrp.node = MBOX_NewObject("EXIT_OFF", tmat, (void *)val, 0);
            obj->active = -0x8000;
            sprintf(tbuf, "L1NSNC%c%d_ACTIVE", hi + 0x40, lo + 1);
            if ((res = FindWorldObject(tbuf)) != NULL) {
                MBTreeSetFlags(res->nodeptr, 2, 0);
            } else {
                Errorf("No Exit Obj: %s", tbuf);
            }
        }
    }
}

Item *FindExit(s32 wave) {
    s32 i;
    Item *p;

    for (i = 0; i < NumItems; i++) {
        p = &Items[i];
        if (p->active != -1 && p->info->type == 9 && wave == p->data.exit.wave) {
            return p;
        }
    }
    return NULL;
}

static inline f32 fabs_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

f32 closest_generator(f32 *pos, f32 *lookdir, f32 *dir, Item **colitem, f32 maxdp, f32 maxdist) {
    f32 dpos[3];
    Item *obj;
    iteminfodata *data;
    s32 i;
    s32 closest;
    f32 b[3];
    f32 dist;
    f32 mindist;
    f32 k;
    f32 h;
    s32 type;
    s16 flags;

    mindist = maxdist;
    closest = -1;
    k = (1.0 - maxdp) / maxdist;
    StartItemGrid(pos, maxdist);
    while ((i = NextGridItem()) >= 0) {
        obj = &Items[i];
        flags = obj->active;
        if (flags == -1) continue;
        if (flags & 0x8100) continue;
        if (obj->armor == -1) continue;
        type = obj->info->type;
        if (type == -1) continue;
        if (obj->minoff != 0) continue;
        data = &obj->info->info;
        if (!(flags & 0x4000)) continue;
        switch (type) {
        case 2:
        case 10:
            if (type == 2 && data->subtype != 0x2B && data->subtype != 0x2C && data->subtype != 0x2D) continue;
            if (type == 10 && data->subtype == 0x29) continue;
            if ((data->subtype == 0x2B || data->subtype == 0x2C || data->subtype == 0x2D) && obj->action > 0) continue;
        case 5:
            if (type == 5 && data->subtype != 0x1F) continue;
        case 3:
            break;
        default:
            continue;
        }
        dpos[0] = obj->objgrp.coll_pos[0] - pos[0];
        dpos[1] = obj->objgrp.coll_pos[1] - pos[1];
        dpos[2] = obj->objgrp.coll_pos[2] - pos[2];
        if (fabs_inline(dpos[1]) > 2.0 * data->height) continue;
        dist = NormalVector(dpos);
        if (obj->info->type != 3) {
            if (data->subtype == 0x2C) {
                dist *= 0.9;
            } else if (data->subtype == 0x2D) {
                dist *= 0.9;
            } else {
                dist *= 1.2;
            }
        }
        dist -= data->radius < 5.0 ? data->radius : 5.0;
        if (dist > maxdist) continue;
        h = fqdist(dpos[0], dpos[2]);
        if (dpos[0] * lookdir[0] + dpos[2] * lookdir[2] < h * (dist * k + maxdp)) continue;
        if (dist < mindist) {
            mindist = dist;
            b[0] = dpos[0];
            b[1] = dpos[1];
            closest = i;
            b[2] = dpos[2];
        }
    }
    if (closest >= 0) {
        dir[0] = b[0];
        dir[1] = b[1];
        dir[2] = b[2];
        if (colitem != NULL) {
            *colitem = &Items[closest];
        }
    } else if (colitem != NULL) {
        *colitem = NULL;
    }
    return mindist;
}


f32 (print_closest_item)(f32 maxdist, f32 *pos, Item **colitem) {
    f32 mindist;
    Item *p;
    Item *result;
    s32 i;
    f32 d;
    f32 dpos[3];

    mindist = -1.0f;
    result = NULL;
    StartItemGrid(pos, maxdist);
    while ((i = NextGridItem()) >= 0) {
        p = &Items[i];
        if (p->active != -1 && p->minoff == 0) {
            dpos[0] = p->objgrp.coll_pos[0] - pos[0];
            dpos[1] = p->objgrp.coll_pos[1] - pos[1];
            dpos[2] = p->objgrp.coll_pos[2] - pos[2];
            d = NormalVector(dpos);
            if (mindist < 0.0f || d < mindist) {
                result = p;
                mindist = d;
            }
        }
    }
    *colitem = result;
    return mindist;
}


static inline f64 fabs(f64 x) {
    return __fabs(x);
}

static inline s32 iabs(s32 x) {
    return fabs(x);
}

static inline void leafInfo(iteminfo *node, s32 *a, s32 *b, s32 *c, s32 *d, char **e) {
    *a = node->type;
    *b = node->info.subtype;
    *c = node->info.value;
    if (node->type != 1 || node->info.subtype != 3) {
        *c = iabs(*c);
    }
    *d = node->info.properties;
    *e = node->info.desc;
}

/* a group node (type -1) keeps its child count in subtype and the child indices from +8 on */
static inline iteminfo *getNodes(void) {
    return WorldInfo.iteminfo;
}

static inline iteminfo *childNode(iteminfo *node, s32 i) {
    return getNodes() + (&node->info.coltype)[i];
}

void (get_info_type)(iteminfo *info, s32 *typep, s32 *subtypep, s32 *valuep, s32 *propertyp, char **desc) {
    s32 unused[2]; /* never accessed; removing it shrinks the frame by 8 */
    s32 a0, b0, c0, d0;
    s32 a1, b1, c1, d1;
    char *name0;
    char *name1;
    s32 n;
    s32 i;

    if (info->type == -1) {
        n = info->info.subtype;
        get_info_type(childNode(info, 0), &a0, &b0, &c0, &d0, &name0);
        for (i = 1; i < n; i++) {
            get_info_type(childNode(info, i), &a1, &b1, &c1, &d1, &name1);
            if (a1 != a0) {
                a0 = 0;
            }
            if (b1 != b0) {
                b0 = 0;
            }
            if (c1 != c0) {
                c0 = 0;
            }
            if (d1 != d0) {
                d0 = 0;
            }
            if (name0 != NULL && name1 != NULL) {
                if (strcmp(name0, name1) != 0) {
                    name0 = NULL;
                }
            } else {
                name0 = name1 = NULL;
            }
        }
        *typep = a0;
        *subtypep = b0;
        *valuep = c0;
        *propertyp = d0;
        *desc = name0;
        return;
    }
    leafInfo(info, typep, subtypep, valuep, propertyp, desc);
}


void print_item_info(f32 *pos) {
    Item *item;
    s32 type;
    s32 subtype;
    s32 id;
    s32 property;
    s32 x;
    s32 y;
    char *desc;
    s16 idx;
    s32 sx;
    s32 sy;
    s32 kind;

    print_closest_item(20.0f, pos, &item);
    if (item == NULL) {
        return;
    }
    get_info_type(item->info, &type, &subtype, &id, &property, &desc);
    get_screen_text_pos(0, &x, &y, item->objgrp.worldmat[3]);
    if (type == 2 && (idx = item->data.container.index) >= 0) {
        get_info_type(&WorldInfo.iteminfo[idx], &type, &subtype, &id, &property, &desc);
    }
    if ((sx = x) <= 32 || sx >= 480 || (sy = y) < 0 || sy >= 384) {
        return;
    }
    kind = type;
    switch (kind) {
    case 1:
        if ((u32)subtype < 17) {
            DrawText(-sx, sy, 0, 0xFFFFFF, "%s:%s:%d(%d)", item_type_desc[kind], item_subtype_desc[subtype], id, item->minplayers);
        }
        break;
    case 5:
    case 12:
        if (item->data.trigger.target != NULL) {
            if (kind == 12) {
                sprintf(tbuf, "ROT:");
            } else if (subtype == 20 || subtype == 22) {
                sprintf(tbuf, "BRID:");
            } else if (subtype == 21 || subtype == 23) {
                sprintf(tbuf, "DOOR:");
            } else if (subtype == 25 || subtype == 26) {
                sprintf(tbuf, "ELEV:");
            } else if (subtype >= 27 && subtype <= 29) {
                sprintf(tbuf, "LIFT:");
            } else {
                sprintf(tbuf, "TRIG:");
            }
            DrawText(-x, y, 0, 0xFFFFFF, "%s:%s(%d)", tbuf, item->data.trigger.target, item->minplayers);
        }
        break;
    default:
        DrawText(-sx, sy, 0, 0xFFFFFF, "%s(%d)", item_type_desc[kind], item->minplayers);
        break;
    }
}

/* this file's .sbss (0x803448E0..0x80344980), defined after the code and in
 * reverse address order (MWCC allocates .sbss in reverse order of definition) */
void* ItemRootNode;
void* item_anim;
void* item_anim2;
void* weapon_anim;
void* powerup_anim;
s32 item_model;
s32 item_model2;
s32 OnRotator;
s32 no_enemy_slot;
s32 DoRockFly;
s32 DidRockFly;
Item * Items; /* the item array, MaxItems entries */
s32 NumItems;
s32 MaxItems;
s32 FirstEmptyItem;
u32 RandomItemNum;
void * rand_chest_gold_atree;
void* death_icon_atree;
void* keys_icon_atree;
iteminfo* chest_gold_info;
s32 num_item_wobjs;
s32 trigger_special1;
Item *RuneItem;
Item *QuestItem;
s32 NumMilestones;
s32 NumTransmitters;
TRANSMITTER* StartTransmitter;
TRANSMITTER* StartAttTransmitter;
TRANSMITTER* WindowCam[2];
s32 StartTransmitterMaxId;
s32 NumLookouts;
s32 PlayerStartMaxId;
s32 cam_arrows_on;
s32 milestone_arrows_on;
s32 MaxLevelCoins;
s32 attn_area;
s32 attn_change_now;
TRANSMITTER* CrystalCam;
s32 default_gen_count;
