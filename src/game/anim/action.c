/* game/anim/action.c: 0x800ab8e0-0x800ade30, merged from 5 single-function units. */
#include "common.h"
#pragma exceptions on
#pragma readonly_strings on
#include "game/ml_text.h"
/*
 * action.c - enemy/player action state machines (ACTION.OBJ).
 *
 * .text 0x800AB8E0-0x800ADE30 (the former "WORLD TU2" map gap between
 * world.c and g3dMath3D.cpp).  Identified as ACTION.OBJ via the Xbox PDB:
 * the GC emission is the exact reverse of the Xbox source order
 * (RequestEnemyAction, InitActions, PlayerAttackType, DoPlayerAction,
 * DoEnemyAction), sizes align (DoPlayerAction 0x1B94 vs Xbox 0x1A44,
 * DoEnemyAction 0x788 vs 0x64D), callers confirm (enemy.c -> DoEnemyAction/
 * RequestEnemyAction, do_players/PlayerMotion -> DoPlayerAction, gamemain ->
 * InitActions), and e_actpri (the PDB-named priority table) sits at
 * 0x80126F48 directly before the TU's seven jumptables.
 *
 * extab/extabindex gaps between world.c and g3dMath3D = exactly the TU's
 * three LR-saving fns (DoEnemyAction/DoPlayerAction/InitActions).  Own
 * .sdata2 pool 0x803489A0-0x80348A40 (0.0f first, shared by DoEnemyAction/
 * DoPlayerAction/RequestEnemyAction - single-TU proof).  The anim-debug
 * overlay strings ("ACTION:%s NEXT:%s D:%s INT:%d RPT:%d DIDT:%d",
 * "  SEQ:%s  frame:%.1f/%d", "Stop Watch #N" @0x80115810+) live in
 * DoPlayerAction's GC-only dbgTextPrintfCol debug block; the action-name
 * pointer table p_actnames it prints from is defined below.
 *
 * Status: NonMatching. Four functions are native-exact, including the enemy
 * dispatcher. The player dispatcher retains native instruction differences;
 * the configured build still links the extracted fallback object for this TU.
 */
/* types.h: already included above */
#include "types.h"
#include "game/enemy.h"
#include "game/player.h"
#include "game/leveldata.h"

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* Sequence records are shared with atree.c: InitActions reads signed
 * numframes at +0x20 with a 0x30 stride. The other fields follow that
 * existing GC-verified definition, not a synthetic byte-index view. */
typedef struct atreeseq {
    char name[0x20];
    s16 numframes;
    s16 framerate;
    s16 repeat;
    s16 fixpos;
    s16 ntexmods;
    s16 flags;
    struct TEXMOD* texmods;
} atreeseq;

s32 AtreeFindSeq(atree* tree, char* name);
void SfxSetParent(void* sfx, void* parent);
void SfxDeleteParented(void* parent, s32 a, s32 b);
s32 AnimateATree(atree* node, s32 seq, s32 mode);
u32 DoAnimateTree(f32 t, void* node, s32 seq, u32 frame, s32 mode, s32 e);
s32 StartEnemyAtkFX(void* a, s32 b);
void MBTreeSetFlags(void* obj, u32 flags, s32 recurse);
void MBTreeClearFlags(void* obj, u32 flags, s32 recurse);

extern u32 sFlags;      /* 0x803445CC anim debug flags */
extern u64 gControllerButtons; /* 0x803445C8 config-word pair */
extern level_data* gCurLevel;   /* game/leveldata.h; 0x8034483C */

enemy_action_type DoEnemyAction(Enemy* enemy);
void DoPlayerAction(Player* pl);
s32 PlayerAttackType(s32 seq);
void InitActions(atree* tree, ACTIONANIM* defs, char** names);
void RequestEnemyAction(Enemy* e, s32 action);
/* 0x80126C68 / 0x80126EC0  action-name tables (player, enemy), indexed by
 * action number and passed to InitActions. They open this file's .data; their
 * literals open its .rodata (0x801152C0) and .sdata2 (0x803487C0, names of up
 * to seven characters), ahead of the strings and constants used by code. */
char* p_actnames[150] = {
    "READY", "IDLE1", "IDLE2", "IDLE2_LOOP", "DEFENDLEFT", "DEFENDRIGHT", "DEFENDBACK",
    "DEFENDBACK", "SHOVE", "STRAFE_WLKF1", "STRAFE_WLKF2", "STRAFE_WLKB1", "STRAFE_WLKB2",
    "STRAFE_WLKL1", "STRAFE_WLKL2", "STRAFE_WLKR1", "STRAFE_WLKR2", "WALK1", "WALK2", "RUN1",
    "RUN2", "SHIELD_READY", "SHIELD_RUN", "PIVOTL", "PIVOTR", "PUSH", "PUSHED", "HITREACT", "PICK",
    "DEATHGRABS", "DEATHGRAB", "DEATHGRABR", "ATTSTART", "ATTSLOW1", "ATTSLOW1R", "ATTPWRACLOSE",
    "ATTPWRACLOSER", "ATTPWRAMED", "ATTPWRAMEDR", "ATTQUICK1", "ATTQUICK2", "ATTQUICK3",
    "ATTQUICK2R", "ATTQUICK3R", "ATTQ3RIGHT", "ATTQ2RIGHT", "ATTQ3RIGHTR", "ATTQ2RIGHTR",
    "ATTQ3LEFT", "ATTQ2LEFT", "ATTQ3LEFTR", "ATTQ2LEFTR", "ATTQ2180", "ATTQ3180", "ATTQ2180R",
    "ATTQ3180R", "ATTQ2180L", "ATTQ3180L", "ATTQ2180LR", "ATTQ3180LR", "ATT360", "ATT360R",
    "ATTSTEP1", "ATTSTEP2", "ATTSTEP3", "ATTSTEP2R", "ATTSTEP3R", "ATTQ3TOSTEP1", "ATTQ3TOSTEP1R",
    "ATTWALK2", "ATTWALK2R", "STRAFE_ATKF1", "STRAFE_ATKF2", "STRAFE_ATKB1", "STRAFE_ATKB2",
    "STRAFE_ATKL1", "STRAFE_ATKL2", "STRAFE_ATKR1", "STRAFE_ATKR2", "ATTLOW1", "ATTLOW2", "ATTLOWR",
    "ATTLOWK", "ATTLOWKR", "ATTPWRALOW", "ATTPWRALOWR", "ATTPWRB", "ATTPWRC", "COMBOACT1",
    "COMBOACT2", "COMBOACT3", "THROW1S", "THROW1S", "THROW2S", "THROW2S", "THROW1", "THROW2",
    "THROW1R", "THROW2R", "ATTPWRATHROW", "ATTPWRATHROWR", "STRAFE_ATKF1", "STRAFE_ATKF2",
    "ATTFIREL", "ATTFIRELR", "ATTFIRER", "ATTFIRERR", "SSHOT1", "SSHOT2", "SSHOTR", "ATTBREATHE",
    "ATTBREATHER", "ATTCHOP", "ATTCHOPR", "ATTACK1", "MAGICS", "MAGICR", "THROWPOTIONS",
    "THROWPOTIONR", "DEFEND1", "DEFEND2", "DEFENDR", "STUN2", "VICTORY", "START", "INIT", "DEATH",
    "STUN1", "WEBREACT", "HITREACT", "HITREACT", "FALLDOWN", "GETUP", "FALLFRNT", "GETUP2", "FLYUP",
    "COMBOWAR1", "COMBOWAR2", "COMBOWAR3", "COMBOVAL", "COMBOWIZ", "COMBOARC", "COMBODWF1",
    "COMBODWF2", "COMBODWF3", "COMBOKNI", "COMBOSOR", "COMBOJES", "GRABBED", NULL,
};
char* e_actnames[34] = {
    "READY", "START", "TAUNT", "WALK", "RUN", "FLY", "HOVER", "LANDING", "WALKTOREADY",
    "READYTOWALK", "WALKTOREADY", "READYTOWALK", "ATTACK1", "ATTACK1R", "ATTACK2", "ATTACK2R",
    "ATTACK3", "ATTACK3R", "ATTACK4", "ATTACK4R", "ATTACK5", "ATTACK5R", "RUNATTACK1", "RUNATTACK2",
    "THROW1", "THROW2", "THROWF", "ATTTOREADY", "HIT1", "HIT2", "HIT3", "GETUP", "DEATH", NULL,
};

/* 0x80126F48  action priority table (Xbox PDB: e_actpri).  A new action is
 * accepted only when its priority exceeds the current action's. */
s32 e_actpri[33] = {
    100, 900, 900, 200, 200, 200, 200, 200, 200, 200, 200,
    200, 300, 300, 300, 300, 300, 300, 300, 300, 300, 300,
    300, 300, 300, 300, 300, 150, 400, 450, 460, 900, 999,
};

enemy_action_type DoEnemyAction(Enemy *obj) {
    s32 mode = 2;
    s32 flag = 1;
    atree *model = &obj->atree;
    animinfo *info = &model->animinfo;
    ACTIONANIM *anims = obj->actionlist;
    s32 sel;
    int next = obj->daction;
    s32 anim = next;
    s32 state = obj->action;
    s32 res;
    s32 file;
    f32 whole;
    f32 time;

    if (anim >= 0x1C) {
        sel = 0;
    } else {
        sel = state;
    }

    switch (sel) {
    case 1:
        mode = 0;
        flag = 0;
        if (obj->type == 1 || obj->type == 4 || obj->type == 10 || obj->type == 7) {
            if (anims[3].animidx >= 0) {
                anim = 3;
            } else {
                anim = 4;
            }
        }
        break;
    case 0:
        if (obj->type == 0x1D) {
            if (next >= 0x1C) {
                mode = 2;
            } else {
                mode = 0;
            }
            flag = 0;
        }
        if (obj->type == 0x1B) {
            mode = 2;
        } else if (next == 3 && anims[9].animidx >= 0) {
            anim = 9;
            mode = 0;
        } else if (next == 4 && anims[11].animidx >= 0) {
            anim = 11;
            mode = 0;
        } else if (next == 12 || next == 14 || next == 16) {
            mode = 0;
        }
        break;
    case 11:
        if (next >= 0x1C) {
            mode = 2;
        } else {
            mode = 0;
            flag = 0;
            if (anims[4].animidx >= 0) {
                anim = 4;
            } else {
                anim = 3;
            }
        }
        break;
    case 9:
        if (next >= 0x1C) {
            mode = 2;
        } else {
            mode = 0;
            flag = 0;
            if (anims[3].animidx >= 0) {
                anim = 3;
            } else {
                anim = 4;
            }
        }
        break;
    case 8:
    case 10:
        if (next >= 0x1C) {
            mode = 2;
        } else {
            mode = 0;
            flag = 0;
            anim = 0;
        }
        break;
    case 3:
    case 5:
    case 6:
    case 7:
        if (obj->type == 0x1D && next == 0) {
            mode = 0;
            flag = 0;
            anim = 0;
        }
        if (next == 0) {
            if (anims[8].animidx >= 0) {
                anim = 8;
            }
            mode = 0;
        }
        break;
    case 4:
        if (next == 0 && anims[10].animidx >= 0) {
            anim = 10;
            mode = 0;
        }
        break;
    case 28:
        mode = 0;
        flag = 0;
        break;
    case 29:
        mode = 0;
        flag = 0;
        if (anims[31].animidx >= 0) {
            anim = 31;
        }
        break;
    case 30:
        mode = 0;
        flag = 0;
        break;
    case 32:
        mode = 0;
        flag = 0;
        break;
    case 31:
        mode = 0;
        flag = 0;
        break;
    case 2:
        mode = 0;
        flag = 0;
        break;
    case 33:
        break;
    case 12:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else {
            anim = 13;
        }
        break;
    case 13:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else if (anims[14].animidx >= 0) {
            anim = 14;
        } else if (next == 12) {
            anim = 12;
        }
        break;
    case 14:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else {
            anim = 15;
        }
        break;
    case 15:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else if (next == 12) {
            anim = 12;
        }
        break;
    case 16:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else {
            anim = 17;
        }
        break;
    case 17:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        }
        break;
    case 18:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else {
            anim = 19;
        }
        break;
    case 19:
        if (next == 0 && obj->coll_pnum >= 0) {
            anim = 12;
        }
        break;
    case 20:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else {
            anim = 21;
        }
        break;
    case 21:
        if (next == 0 && obj->coll_pnum >= 0) {
            anim = 12;
        }
        break;
    case 22:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else if (next == 22) {
            anim = 23;
        }
        break;
    case 23:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else if (next == 22) {
            anim = 22;
        }
        break;
    case 24:
        if (anims[24].animidx < 0) {
            anim = 25;
            state = 25;
        }
    case 25:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else {
            anim = 26;
        }
        break;
    case 26:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else if (next == 24) {
            anim = 25;
        } else if (next == 0) {
            anim = 27;
        }
        break;
    case 27:
        mode = 0;
        flag = 0;
        anim = 0;
        if (next >= 0x1C) {
            mode = 2;
        }
        break;
    }

    switch (anim) {
    case 14:
    case 16:
    case 18:
    case 20:
        if (anims[anim].animidx < 0) {
            anim = 12;
        }
        break;
    case 3:
    case 11:
        if (anims[anim].animidx < 0) {
            anim = 4;
        }
        break;
    case 4:
    case 9:
        if (anims[anim].animidx < 0) {
            anim = 3;
        }
        break;
    case 8:
    case 10:
    case 27:
        if (anims[anim].animidx < 0) {
            anim = 0;
        }
        break;
    case 25:
        if (anims[anim].animidx < 0) {
            anim = 24;
        }
        break;
    }

    file = anims[anim].animidx;
    if (file < 0 && anim == 32) {
        file = anims[29].animidx;
    }
    if (file < 0) {
        if (anims[0].animidx >= 0) {
            file = anims[0].animidx;
        } else {
            file = 0;
        }
        flag = 1;
        if (mode != 0) {
            mode = 2;
        }
    }
    info->repeat = flag;
    res = AnimateATree(model, file, mode);
    if (res != 0) {
        switch (state) {
        case 0:
            break;
        case 12:
        case 14:
        case 18:
        case 20:
            if (anim == 13 || anim == 15 || anim == 19 || anim == 21) {
                obj->attack_flag |= 1;
            }
            break;
        case 16:
            if (anim == 17) {
                obj->attack_flag |= 2;
            }
            break;
        case 24:
        case 25:
            if (anim == 26) {
                obj->attack_flag |= 0x10;
            }
            break;
        case 22:
            if (anim == 23) {
                obj->attack_flag |= 0x10;
            }
            break;
        }
        switch (anim) {
        case 12:
        case 14:
            if (obj->type == 0x1B) {
                SfxSetParent((void *)StartEnemyAtkFX(0, 0), obj->objgrp.node);
            }
            break;
        case 16:
            if (obj->type == 0x1B) {
                SfxSetParent((void *)StartEnemyAtkFX(0, 1), obj->objgrp.node);
            }
            break;
        case 13:
        case 15:
        case 17:
        case 29:
        case 32:
            break;
        default:
            if (obj->type == 0x1B) {
                SfxDeleteParented(obj->objgrp.node, 0, -1);
            }
            break;
        }
    }
    if (res != 0) {
        whole = time = 0.0f;
        if (anim >= 24 && anim <= 26) {
            time = obj->idle_time * gCurLevel->ene_mrate + obj->idle_frac;
        }
        if (time > 0.0) {
            while (time > 1.0) {
                whole += 1.0;
                time -= 1.0;
            }
            obj->idle_frac = time;
            obj->idle_secs = whole;
            if (obj->idle_secs >= 1.0) {
                obj->idle_secs += 0.0333333333 * info->numframes;
            }
        }
        return anim;
    }
    return state;
}

/* 0x800AC068  player action sequencer: advances the player action state
 * (p+0x208 current, p+0x20C requested, PlayerAttackType of both), drives the
 * atree animation (DoAnimateTree), pokes display-tree state (MBTreeClearFlags /
 * MBTreeSetFlags), and draws the GC-only anim debug overlay. */
void DoPlayerAction(Player* pl)
{
    int frame;
    s32 atkD;
    /* cast view kept: Player has no typed atree embed at 0x7C (platform@0x7C, pad@0x80). */
    animinfo* atree = (animinfo*)((u8*)pl + 0x80);
    char** action_names = p_actnames;
    s32 next;
    s32 seq;
    s32 didt;
    void* node = (u8*)pl + 0x7C;
    f32 speed;
    s32 mode;
    s32 combo;
    s32 adv;
    f32* pf = (f32*)pl;
    s32* p = (s32*)pl;
    s32 atkNext;
    s32 dance;
    s32 atkCur;
    /* InitActions fills these same 8-byte records for both player and enemy maps. */
    ACTIONANIM* defs = (ACTIONANIM*)((u8*)pl + 0x210);
    int act;
    s32 d;
    s32 rpt = 0;
    s32 flags;
    s32 cur;

    next = pl->daction;
    cur = pl->action;
    act = next;
    *((u8*)atree + 0x13) |= 2;
    atkNext = PlayerAttackType(act);
    atkCur = PlayerAttackType(cur);
    speed = 0.0f;
    d = cur;
    mode = 0;
    didt = 0;
    frame = 0;
    if (act >= P_USE_MAGIC && atkCur != 0 && atkCur < 0xB) {
        d = P_READY;
    }
    if (act >= P_DEATHGRAB && act < P_ATTACK_SLOW) {
        mode = 2;
    }
    if (act >= P_FALL_DOWN && act <= P_GRABBED) {
        mode = 2;
        rpt = (act == P_GRABBED) ? 2 : 1;
    }
    atkD = PlayerAttackType(d);
    if (atkD != 0 && atkD < 0xB && atkNext >= 11) {
        d = P_READY;
        mode = 2;
    }
    if ((atkD < 2 || atkD > 6) && atkD != 8) {
        pl->attack_count = 0;
    }
    pl->weap_trail_flag = 0;
    dance = 0;
    switch (d) {
    case P_ACTION_INIT:
        mode = 2;
        break;
    case P_READY:
        didt = 1;
        mode = 2;
        if (next == P_READY && pl->quest_state == 0) {
            s32 hi = (gControllerButtons & 0x10) ? 0xB4 : 0x708;
            s32 lo = (gControllerButtons & 0x10) ? 0x3C : 600;
            if (pl->timer_idle1 > hi) {
                act = P_IDLE1;
                mode = 1;
            } else if (pl->timer_idle2 > lo) {
                act = P_IDLE2;
                mode = 1;
            }
        }
        break;
    case P_IDLE1:
        didt = 0;
        mode = 2;
        if (next == P_READY) {
            act = P_READY;
            mode = 1;
        }
        break;
    case P_IDLE2:
        didt = 0;
        mode = 2;
        if (next == P_READY) {
            act = P_IDLE2_LOOP;
            mode = 1;
        }
        break;
    case P_IDLE2_LOOP:
        didt = 1;
        mode = 2;
        if (next == P_READY) {
            act = P_IDLE2_LOOP;
            mode = 0;
        }
        break;
    case P_SHIELD_READY:
        didt = 1;
        mode = 2;
        break;
    case P_DEFENDL:
    case P_DEFENDR:
    case P_DEFENDB:
    case P_DEFENDF:
    case P_DEFEND1:
    case P_DEFEND2:
        mode = 1;
        if (d == P_DEFEND1) {
            act = P_DEFEND2;
        } else {
            act = P_DEFEND3;
        }
        break;
    case P_STRAFE_WLKF:
    case P_STRAFE_WLKB:
        if (next >= P_ATTACK_SLOW || atkNext != 0) {
            mode = 2;
        }
        if (next == P_STRAFE_WLKF) {
            act = P_STRAFE_WLKF2;
        }
        if (next == P_STRAFE_WLKB) {
            act = P_STRAFE_WLKB2;
        }
        break;
    case P_STRAFE_WLKF2:
    case P_STRAFE_WLKB2:
        if (next >= P_ATTACK_SLOW || atkNext != 0) {
            mode = 2;
        }
        if (next == P_STRAFE_WLKF) {
            act = P_STRAFE_WLKF;
        }
        if (next == P_STRAFE_WLKB) {
            act = P_STRAFE_WLKB;
        }
        break;
    case P_STRAFE_WLKL:
    case P_STRAFE_WLKR:
        if (next >= P_ATTACK_SLOW || atkNext != 0) {
            mode = 2;
        }
        if (next == P_STRAFE_WLKL) {
            act = P_STRAFE_WLKL2;
        }
        if (next == P_STRAFE_WLKR) {
            act = P_STRAFE_WLKR2;
        }
        break;
    case P_STRAFE_WLKL2:
    case P_STRAFE_WLKR2:
        if (next >= P_ATTACK_SLOW || atkNext != 0) {
            mode = 2;
        }
        if (next == P_STRAFE_WLKL) {
            act = P_STRAFE_WLKL;
        }
        if (next == P_STRAFE_WLKR) {
            act = P_STRAFE_WLKR;
        }
        break;
    case P_STRAFE_ATKF:
    case P_STRAFE_ATKB:
        if (next == P_STRAFE_ATKF) {
            act = P_STRAFE_ATKF2;
        }
        if (next == P_STRAFE_ATKB) {
            act = P_STRAFE_ATKB2;
        }
        if (pl->weaphold_node != 0 && (pl->char_type & 3) != 2 && pl->char_type != 3) {
            if (atree->frame < 2.0f) {
                MBTreeSetFlags(pl->weaphold_node, 2, 0);
            } else {
                MBTreeClearFlags(pl->weaphold_node, 2, 0);
            }
        }
        break;
    case P_STRAFE_ATKF2:
    case P_STRAFE_ATKB2:
        if (next == P_STRAFE_ATKF) {
            act = P_STRAFE_ATKF;
        }
        if (next == P_STRAFE_ATKB) {
            act = P_STRAFE_ATKB;
        }
        if (pl->weaphold_node != 0 && (pl->char_type & 3) != 2 && pl->char_type != 3) {
            if (atree->frame < 2.0f) {
                MBTreeSetFlags(pl->weaphold_node, 2, 0);
            } else {
                MBTreeClearFlags(pl->weaphold_node, 2, 0);
            }
        }
        break;
    case P_STRAFE_ATKL:
    case P_STRAFE_ATKR:
        if (next == P_STRAFE_ATKL) {
            act = P_STRAFE_ATKL2;
        }
        if (next == P_STRAFE_ATKR) {
            act = P_STRAFE_ATKR2;
        }
        if (pl->weaphold_node != 0 && (pl->char_type & 3) != 2 && pl->char_type != 3) {
            if (atree->frame < 2.0f) {
                MBTreeSetFlags(pl->weaphold_node, 2, 0);
            } else {
                MBTreeClearFlags(pl->weaphold_node, 2, 0);
            }
        }
        break;
    case P_STRAFE_ATKL2:
    case P_STRAFE_ATKR2:
        if (next == P_STRAFE_ATKL) {
            act = P_STRAFE_ATKL;
        }
        if (next == P_STRAFE_ATKR) {
            act = P_STRAFE_ATKR;
        }
        if (pl->weaphold_node != 0 && (pl->char_type & 3) != 2 && pl->char_type != 3) {
            if (atree->frame < 2.0f) {
                MBTreeSetFlags(pl->weaphold_node, 2, 0);
            } else {
                MBTreeClearFlags(pl->weaphold_node, 2, 0);
            }
        }
        break;
    case P_PIVOTL:
    case P_PIVOTR:
        mode = 2;
        break;
    case P_WALK:
        if (next >= P_HIT_REACT || atkNext != 0) {
            mode = 2;
        }
        if (next == P_WALK) {
            act = P_WALK2;
        }
        break;
    case P_WALK2:
        if (next >= P_HIT_REACT || atkNext != 0) {
            mode = 2;
        }
        if (next == P_WALK) {
            act = P_WALK;
        }
        break;
    case P_RUN:
        if (next >= P_HIT_REACT || atkNext != 0) {
            mode = 2;
        }
        if (next == P_RUN) {
            act = P_RUN2;
        }
        break;
    case P_RUN2:
        if (next == P_HIT_REACT || atkNext != 0) {
            mode = 2;
        }
        if (next == P_RUN) {
            act = P_RUN;
        }
        break;
    case P_SHIELD_RUN:
        if (next >= P_ATTACK_SLOW || atkNext != 0) {
            mode = 2;
        }
        break;
    case P_SHOVE:
        didt = 1;
        if (next >= P_ATTACK_SLOW) {
            mode = 2;
        }
        break;
    case P_ATTACK_SLOW:
        if (atkNext >= 0xB || (u32)(atkNext - 9) <= 1) {
            mode = 2;
            frame = (s32)(0.5 + atree->frame);
        } else {
            act = P_ATTACK_SLOW1;
        }
        break;
    case P_ATTACK_SLOW1:
        pl->weap_trail_flag = 1;
        act = P_ATTACK_SLOW1_R;
        break;
    case P_ATTACK_SLOW1_R:
        if (atkNext == 1) {
            mode = 2;
        }
        break;
    case P_ATTACK_QUICK:
    case P_ATTACK_QUICK2:
    case P_ATTACK_QUICK3:
        flags = pl->attack_btn_hit;
        if ((flags & 0x400U) != 0 && (combo = pl->attack_count) != 0) {
            if (combo == 1) {
                act = P_ATTACK_PWRA_CLOSE;
            } else if (combo == 2) {
                act = P_ATTACK_PWRA_MED;
            } else {
                act = P_ATTACK_360;
            }
        } else if (flags != 0 || pl->attack_btn_held != 0) {
            if ((pl->coll_flags & 8U) != 0) {
                act = cur == P_ATTACK_QUICK2 ? P_ATTACK_QUICK2_R : P_ATTACK_QUICK3_R;
            } else if ((pl->coll_flags & 4U) != 0) {
                act = cur == P_ATTACK_QUICK2 ? P_ATTACK_STEP3 : P_ATTACK_STEP2;
            } else {
                act = cur == P_ATTACK_QUICK2 ? P_ATTACK_QUICK3 : P_ATTACK_QUICK2;
            }
        } else {
            act = cur == P_ATTACK_QUICK2 ? P_ATTACK_QUICK2_R : P_ATTACK_QUICK3_R;
        }
        break;
    case P_ATTACK_QUICK2_R:
    case P_ATTACK_QUICK3_R:
        flags = pl->attack_btn_hit;
        if ((flags & 0x400U) != 0 && (combo = pl->attack_count) != 0) {
            if (combo == 1) {
                act = P_ATTACK_PWRA_CLOSE;
            } else if (combo == 2) {
                act = P_ATTACK_PWRA_MED;
            } else {
                act = P_ATTACK_360;
            }
        } else if (flags != 0 && atree->frame <= 2.0 &&
                   (pl->coll_flags & 1U) != 0) {
            act = cur == P_ATTACK_QUICK2_R ? P_ATTACK_QUICK3 : P_ATTACK_QUICK2;
            mode = 2;
        }
        if (atkNext == 1) {
            mode = 2;
        }
        break;
    case P_ATTACK_STEP:
    case P_ATTACK_STEP2:
    case P_ATTACK_STEP3:
        flags = pl->attack_btn_hit;
        if ((flags & 0x400U) != 0 && (combo = pl->attack_count) != 0) {
            if (combo == 1) {
                act = P_ATTACK_PWRA_CLOSE;
            } else if (combo == 2) {
                act = P_ATTACK_PWRA_MED;
            } else {
                act = P_ATTACK_360;
            }
        } else if (flags != 0 || pl->attack_btn_held != 0) {
            if ((pl->coll_flags & 8U) != 0) {
                act = cur == P_ATTACK_STEP2 ? P_ATTACK_STEP2_R : P_ATTACK_STEP3_R;
            } else if ((pl->coll_flags & 4U) != 0) {
                act = cur == P_ATTACK_STEP2 ? P_ATTACK_STEP3 : P_ATTACK_STEP2;
            } else {
                act = cur == P_ATTACK_STEP2 ? P_ATTACK_QUICK3 : P_ATTACK_QUICK2;
            }
        } else {
            act = cur == P_ATTACK_STEP2 ? P_ATTACK_STEP2_R : P_ATTACK_STEP3_R;
        }
        break;
    case P_ATTACK_STEP2_R:
    case P_ATTACK_STEP3_R:
        if ((pl->attack_btn_hit & 0x400U) != 0 && (combo = pl->attack_count) != 0) {
            if (combo == 1) {
                act = P_ATTACK_PWRA_CLOSE;
            } else if (combo == 2) {
                act = P_ATTACK_PWRA_MED;
            } else {
                act = P_ATTACK_360;
            }
        } else if (atkNext == 1) {
            mode = 2;
        }
        break;
    case P_ATTACK_Q3TOSTEP1:
    case P_ATTACK_Q3TOSTEP1_R:
    case P_ATTACK_WALK2:
    case P_ATTACK_WALK2_R:
        if (atkNext == 1) {
            mode = 2;
        }
        break;
    case P_ATTACK_RIGHT:
        act = P_ATTACK_RIGHT_R;
        break;
    case P_ATTACK_RIGHT2:
        act = P_ATTACK_RIGHT2_R;
        break;
    case P_ATTACK_LEFT:
        act = P_ATTACK_LEFT_R;
        break;
    case P_ATTACK_LEFT2:
        act = P_ATTACK_LEFT2_R;
        break;
    case P_ATTACK_180:
        act = P_ATTACK_180_R;
        break;
    case P_ATTACK_1802:
        act = P_ATTACK_1802_R;
        break;
    case P_ATTACK_180L:
        act = P_ATTACK_180L_R;
        break;
    case P_ATTACK_180L2:
        act = P_ATTACK_180L2_R;
        break;
    case P_ATTACK_RIGHT_R:
    case P_ATTACK_RIGHT2_R:
    case P_ATTACK_LEFT_R:
    case P_ATTACK_LEFT2_R:
    case P_ATTACK_180_R:
    case P_ATTACK_1802_R:
    case P_ATTACK_180L_R:
    case P_ATTACK_180L2_R:
        if (atkNext == 1) {
            mode = 2;
        }
        break;
    case P_ATTACK_360:
        pl->weap_trail_flag = 1;
        if ((pl->attack_btn_hit & 0x400U) != 0 && pl->attack_count != 0) {
            act = P_ATTACK_PWRA_MED;
        } else {
            act = P_ATTACK_360_R;
        }
        break;
    case P_ATTACK_360_R:
        if (atkNext == 1) {
            mode = 2;
        }
        break;
    case P_ATTACK_PWRA_LOW:
        if (rpt < 2) {
            mode = 0;
        }
        act = P_ATTACK_PWRA_LOW_R;
        break;
    case P_ATTACK_PWRA_CLOSE:
        if (rpt < 2) {
            mode = 0;
        }
        act = P_ATTACK_PWRA_CLOSE_R;
        break;
    case P_ATTACK_PWRA_MED:
        pl->weap_trail_flag = 1;
        if (rpt < 2) {
            mode = 0;
        }
        act = P_ATTACK_PWRA_MED_R;
        break;
    case P_ATTACK_PWRA_THROW:
        if (rpt < 2) {
            mode = 0;
        }
        act = P_ATTACK_PWRA_THROW_R;
        break;
    case P_ATTACK_PWRB:
        if (rpt < 2) {
            mode = 0;
        }
        break;
    case P_ATTACK_PWRC:
        if (rpt < 2) {
            mode = 0;
        }
        break;
    case P_COMBO_ACTIVE1:
        mode = 1;
        if (defs[P_COMBO_ACTIVE2].animidx >= 0) {
            act = P_COMBO_ACTIVE2;
        } else if (defs[P_COMBO_ACTIVE3].animidx >= 0) {
            act = P_COMBO_ACTIVE3;
        } else if (rpt < 2) {
            mode = 0;
        }
        break;
    case P_COMBO_ACTIVE3:
    case P_COMBO_WAR1:
    case P_COMBO_WAR3:
    case P_COMBO_VAL:
    case P_COMBO_WIZ:
    case P_COMBO_ARC:
    case P_COMBO_DWF1:
    case P_COMBO_DWF3:
    case P_COMBO_KNI:
    case P_COMBO_SOR:
    case P_COMBO_JES:
        if (rpt < 2) {
            mode = 0;
        }
        break;
    case P_COMBO_ACTIVE2:
    case P_COMBO_WAR2:
    case P_COMBO_DWF2:
        didt = 1;
        if (next != d) {
            if (defs[d + P_IDLE1].animidx >= 0) {
                act = d + P_IDLE1;
            }
            mode = 2;
        } else {
            mode = 0;
        }
        break;
    case P_ATTACK_PWRA_CLOSE_R:
    case P_ATTACK_PWRA_MED_R:
    case P_ATTACK_PWRA_LOW_R:
    case P_ATTACK_PWRA_THROW_R:
        if (rpt == 0) {
            mode = 0;
        }
        break;
    case P_ATTACK_LOW:
    case P_ATTACK_LOW2:
        if (next == P_ATTACK_LOW) {
            act = cur == P_ATTACK_LOW ? P_ATTACK_LOW2 : P_ATTACK_LOW;
        } else {
            act = P_ATTACK_LOW_R;
        }
        break;
    case P_ATTACK_LOW_R:
        if (atkNext == 1) {
            mode = 2;
        } else if (next == P_ATTACK_LOW) {
            act = P_ATTACK_LOW2;
            if (defs[P_ATTACK_LOW2].animidx < 0) {
                act = P_ATTACK_LOW;
            }
        } else {
            mode = 1;
        }
        break;
    case P_ATTACK_KICK:
        if ((pl->attack_btn_hit & 0x400U) != 0 && pl->attack_count != 0) {
            act = P_ATTACK_PWRA_LOW;
        } else {
            act = P_ATTACK_KICK_R;
        }
        break;
    case P_ATTACK_KICK_R:
        if ((pl->attack_btn_hit & 0x400U) != 0 && pl->attack_count != 0) {
            act = P_ATTACK_PWRA_LOW;
        } else {
            if (atkNext == 1) {
                mode = 2;
            } else {
                mode = 1;
            }
        }
        break;
    case P_THROW2:
    case P_THROW2Q:
        dance = 1;
        /* fallthrough */
    case P_THROW:
    case P_THROWQ:
        if (atkNext > 1 && atkNext != 9 && atkNext != 10) {
            mode = 2;
            frame = (s32)(0.5 + atree->frame);
        } else if (atkNext == 7) {
            mode = 2;
            frame = (s32)(0.5 + atree->frame);
        } else if (next == P_USE_MAGIC || next == P_THROW_MAGIC) {
            mode = 2;
        } else if (next == P_THROW_STEP) {
            mode = 2;
            frame = (s32)(0.5 + atree->frame);
        } else {
            if (next != P_THROW && atree->frame >= 2.0f) {
                mode = 2;
                act = ((dance + P_IDLE1) == P_IDLE2) ? P_THROW2_RELEASE : P_THROW_RELEASE;
            } else {
                act = ((dance + P_IDLE1) == P_IDLE2) ? P_THROW2_RELEASE : P_THROW_RELEASE;
            }
        }
        break;
    case P_THROW_RELEASE:
    case P_THROW2_RELEASE: {
        act = cur == P_THROW_RELEASE ? P_THROW_RECOVER : P_THROW2_RECOVER;
        break;
    }
    case P_THROW_RECOVER:
    case P_THROW2_RECOVER:
        if (atkNext == 1) {
            mode = 2;
        }
        break;
    case P_THROW_STEP:
    case P_THROW_STEP2:
        if (atkNext > 1 && atkNext != 9 && atkNext != 10) {
            mode = 2;
            frame = (s32)(0.5 + atree->frame);
        } else if (atkNext == 7) {
            mode = 2;
            frame = (s32)(0.5 + atree->frame);
        } else if (next == P_USE_MAGIC || next == P_THROW_MAGIC) {
            mode = 2;
        } else if (next == P_THROW_STEP) {
            act = cur == P_THROW_STEP ? P_THROW_STEP2 : P_THROW_STEP;
        }
        break;
    case P_SSHOT:
    case P_SSHOT2:
        if (next == P_SSHOT) {
            act = P_SSHOT2;
            didt = 1;
        } else if (atkNext != 0) {
            mode = 1;
        } else {
            act = P_SSHOT_R;
        }
        break;
    case P_BREATHE:
        if (rpt == 0) {
            mode = 0;
        }
        act = P_BREATHE_R;
        break;
    case P_HAMMER:
        if (rpt == 0) {
            mode = 0;
        }
        act = P_HAMMER_R;
        break;
    case P_FIREL:
        if (rpt == 0) {
            mode = 0;
        }
        act = P_FIREL_R;
        break;
    case P_FIRER:
        if (rpt == 0) {
            mode = 0;
        }
        act = P_FIRER_R;
        break;
    case P_USE_MAGIC:
        if (next == P_THROW_MAGIC) {
            act = P_THROW_MAGIC;
            mode = 2;
        } else if ((pl->start_magic & 4) == 0) {
            act = P_THROW_MAGIC;
            mode = 0;
        } else {
            act = P_MAGIC_RELEASE;
        }
        break;
    case P_THROW_MAGIC:
        act = P_THROW_MAGIC_RELEASE;
        break;
    case P_DEATH_REACT:
        didt = 1;
        if (next == P_READY ||
            (atree->frame < 10.0f && atree->stage == 0)) {
            mode = 0;
        } else {
            mode = 2;
        }
        break;
    case P_VICTORY:
        if (rpt == 0) {
            mode = 0;
        }
        didt = 1;
        break;
    case P_PUSH:
    case P_PUSHED:
        if (next != P_READY) {
            mode = 2;
            didt = 1;
        }
        break;
    case P_ACTION_START:
        mode = 0;
        break;
    case P_ACTION_DEATH:
    case P_GET_UP:
    case P_GET_UP_FWD:
        mode = 0;
        if (act == cur) {
            act = P_READY;
        }
        break;
    case P_PICKUP:
        if (act == cur) {
            act = P_READY;
        }
        break;
    case P_DEATHGRAB:
    case P_DEATHGRAB2:
        if (next == P_DEATHGRAB) {
            act = P_DEATHGRAB2;
            didt = 1;
        } else {
            act = P_DEATHGRAB_R;
        }
        break;
    case P_HIT_REACT:
        if (act >= P_KNOCKBACK) {
            mode = 3;
        } else {
            mode = 2;
        }
        if (next == P_READY || next == P_WALK || next == P_RUN) {
            mode = 0;
        }
        break;
    case P_STUCK:
        didt = 1;
        if (next != P_READY) {
            mode = 2;
        }
        break;
    case P_STUN_REACT:
    case P_SPIKE_HIT:
    case P_KNOCKBACK:
        mode = 0;
        if (act >= P_FALL_DOWN) {
            mode = 3;
        }
        if (act == cur) {
            act = P_READY;
        }
        break;
    case P_FALL_DOWN:
        mode = 0;
        if (next != P_FALL_DOWN) {
            act = P_GET_UP;
            mode = 1;
        }
        break;
    case P_FALL_DOWN_FWD:
        mode = 0;
        if (next != P_FALL_DOWN_FWD) {
            act = P_GET_UP_FWD;
            mode = 1;
        }
        break;
    case P_WHIRLWIND:
        mode = 0;
        if (next != P_WHIRLWIND) {
            act = P_GET_UP;
            mode = 1;
        }
        break;
    case P_GRABBED:
        mode = 2;
        didt = 1;
        break;
    case P_NACTIONS:
        break;
    }

    /* direction / follow-up refinement of the chosen action */
    switch (act) {
    case P_READY:
        if ((pl->shield_flags & 0x620000U) != 0) {
            act = P_SHIELD_READY;
        }
        if (cur != P_READY && (cur < P_ATTACK_PWRB || cur > P_COMBO_JES) && cur != P_HIT_REACT &&
            (u32)(cur - P_SPIKE_HIT) > 1 && (pl->char_type != 3 || cur != P_ATTACK_QUICK2_R)) {
            speed = 0.066667f;
        }
        break;
    case P_WALK:
    case P_WALK2:
    case P_RUN:
    case P_RUN2:
        if ((pl->shield_flags & 0x620000U) != 0) {
            act = P_SHIELD_RUN;
            if (cur == P_SHIELD_RUN) {
                mode = 0;
            }
            didt = 1;
        }
        break;
    case P_ATTACK_QUICK:
    case P_ATTACK_QUICK3: {
        f32 ang = pl->melee_yaw;
        if (ang > 2.3561944905) {
            act = P_ATTACK_180;
        } else if (ang < -2.3561944905) {
            act = P_ATTACK_180L;
        } else if (ang > 1.0471975513333334) {
            act = P_ATTACK_RIGHT;
        } else if (ang < -1.0471975513333334) {
            act = P_ATTACK_LEFT;
        }
        break;
    }
    case P_ATTACK_QUICK2: {
        f32 ang = pl->melee_yaw;
        if (ang > 2.3561944905) {
            act = P_ATTACK_1802;
        } else if (ang < -2.3561944905) {
            act = P_ATTACK_180L2;
        } else if (ang > 1.0471975513333334) {
            act = P_ATTACK_RIGHT2;
        } else if (ang < -1.0471975513333334) {
            act = P_ATTACK_LEFT2;
        }
        break;
    }
    case P_THROW:
        if (cur == P_WALK || cur == P_RUN) {
            act = P_THROW2;
        }
        break;
    case P_THROWQ:
        if (cur == P_WALK || cur == P_RUN) {
            act = P_THROW2Q;
        }
        break;
    case P_THROW_STEP:
        if (cur == P_WALK || cur == P_RUN) {
            act = P_THROW_STEP2;
        }
        break;
    case P_ATTACK_STEP:
        if (cur == P_WALK2 || cur == P_RUN2) {
            act = P_ATTACK_WALK2;
        } else if (cur == P_ATTACK_QUICK || cur == P_ATTACK_QUICK3) {
            act = P_ATTACK_Q3TOSTEP1;
        }
        /* fallthrough */
    case P_ATTACK_STEP3: {
        f32 ang = pl->melee_yaw;
        if (ang > 2.3561944905) {
            act = P_ATTACK_180;
        } else if (ang < -2.3561944905) {
            act = P_ATTACK_180L;
        } else if (ang > 1.0471975513333334) {
            act = P_ATTACK_RIGHT;
        } else if (ang < -1.0471975513333334) {
            act = P_ATTACK_LEFT;
        }
        break;
    }
    case P_ATTACK_STEP2: {
        f32 ang = pl->melee_yaw;
        if (ang > 2.3561944905) {
            act = P_ATTACK_1802;
        } else if (ang < -2.3561944905) {
            act = P_ATTACK_180L2;
        } else if (ang > 1.0471975513333334) {
            act = P_ATTACK_RIGHT2;
        } else if (ang < -1.0471975513333334) {
            act = P_ATTACK_LEFT2;
        }
        break;
    }
    case P_ATTACK_PWRA_CLOSE:
        if ((pl->coll_flags & 2U) != 0) {
            act = P_ATTACK_PWRA_LOW;
        }
        break;
    }

    /* resolve the sequence, falling back on 0x23/0x24 for missing dances */
    d = act;
    switch (act) {
    case P_ATTACK_PWRA_LOW:
        if (defs[act].animidx < 0) {
            d = P_ATTACK_PWRA_CLOSE;
        }
        break;
    case P_ATTACK_PWRA_LOW_R:
        if (defs[act].animidx < 0) {
            d = P_ATTACK_PWRA_CLOSE_R;
        }
        break;
    }
    atree->repeat = (s16)didt;
    {
        s32 rawSeq = defs[d].animidx;
        seq = rawSeq;
        if (rawSeq < 0) {
            seq = 0;
        }
    }

    /* per-action animation speed */
    if ((pl->hud_flags & 0xD0) != 0 || atkNext >= 0xB ||
        atkNext == 1) {
        atree->animscale = 1.0f;
    } else if ((act >= P_COMBO_ACTIVE1 && act <= P_COMBO_ACTIVE3) ||
               (act >= P_COMBO_WAR1 && act <= P_COMBO_JES)) {
        atree->animscale = 1.0f;
    } else if ((pl->damagetype & 0x8000U) != 0 && act >= P_KNOCKBACK) {
        atree->animscale = 2.0f;
    } else if ((pl->atts_damagetype & 0x20000000U) != 0 &&
               (u32)(atkNext - 9) <= 1) {
        atree->animscale = 0.75f;
    } else if (act == P_DEFEND2) {
        atree->animscale = (f32)(0.2 * pl->stat_armor);
        if (atree->animscale < 0.25) {
            atree->animscale = 0.25f;
        }
    } else if ((pl->flags & 0x10000U) != 0) {
        atree->animscale = 0.75f;
    } else {
        atree->animscale = 1.0f;
    }

    adv = DoAnimateTree(speed, node, seq, frame, mode, 1);
    if (adv != 0) {
        seq = PlayerAttackType(act);
    } else {
        seq = PlayerAttackType(cur);
    }
    pl->attack_type = seq;

    if (adv != 0) {
        pl->combo_cd = -1.0f;
        switch (cur) {
        case P_IDLE1:
            pl->timer_idle1 = 0;
            pl->timer_idle2 = 1;
            break;
        case P_IDLE2_LOOP:
            if (act != P_IDLE2_LOOP) {
                pl->timer_idle1 = 0;
                pl->timer_idle2 = 0;
            }
            break;
        case P_ATTACK_QUICK:
        case P_ATTACK_QUICK2:
        case P_ATTACK_QUICK3:
        case P_ATTACK_RIGHT:
        case P_ATTACK_RIGHT2:
        case P_ATTACK_LEFT:
        case P_ATTACK_LEFT2:
        case P_ATTACK_180:
        case P_ATTACK_1802:
        case P_ATTACK_180L:
        case P_ATTACK_180L2:
        case P_ATTACK_360:
        case P_ATTACK_LOW:
        case P_ATTACK_LOW2:
            pl->act_bits |= 2;
            break;
        case P_ATTACK_SLOW1:
        case P_ATTACK_STEP:
        case P_ATTACK_STEP2:
        case P_ATTACK_STEP3:
        case P_ATTACK_Q3TOSTEP1:
        case P_ATTACK_WALK2:
            pl->act_bits |= 4;
            break;
        case P_ATTACK_KICK:
            pl->act_bits |= 8;
            break;
        case P_ATTACK_PWRA_LOW:
            pl->act_bits |= 0x10;
            break;
        case P_ATTACK_PWRA_CLOSE:
        case P_ATTACK_PWRA_MED:
            if (pl->char_type != 6) {
                pl->act_bits |= 0x10;
            }
            break;
        case P_ATTACK_PWRA_THROW:
            if (pl->char_type != 6 || pl->quest_state >= 2) {
                pl->act_bits |= 0x1000;
            }
            break;
        case P_STRAFE_ATKF:
        case P_STRAFE_ATKF2:
        case P_STRAFE_ATKB:
        case P_STRAFE_ATKB2:
        case P_STRAFE_ATKL:
        case P_STRAFE_ATKL2:
        case P_STRAFE_ATKR:
        case P_STRAFE_ATKR2:
        case P_THROW_RELEASE:
        case P_THROW2_RELEASE:
        case P_THROW_STEP:
        case P_THROW_STEP2:
            pl->act_bits |= 0x100;
            break;
        case P_THROW_RECOVER:
        case P_THROW2_RECOVER:
        case P_ATTACK_PWRA_THROW_R:
            if (pl->weaphold_node != 0 &&
                (pl->char_type & 3) != 2 && pl->char_type != 3) {
                MBTreeClearFlags(pl->weaphold_node, 2, 0);
            }
            break;
        case P_SSHOT:
        case P_SSHOT2:
            if ((u32)(act - P_SSHOT2) <= 1) {
                pl->act_bits |= 0x800;
            }
            break;
        case P_FIREL:
            if (act == P_FIREL_R) {
                pl->act_bits |= 0x2000;
            }
            break;
        case P_FIRER:
            if (act == P_FIRER_R) {
                pl->act_bits |= 0x4000;
            }
            break;
        case P_SSHOT_R:
        case P_BREATHE:
            break;
        case P_SHOVE:
        case P_WALK:
        case P_RUN:
        case P_SHIELD_RUN:
            pl->grab_flags |= 1;
            break;
        case P_WALK2:
        case P_RUN2:
            pl->grab_flags |= 2;
            break;
        }

        pl->hud_flags &= ~0xC702;
        switch (act) {
        case P_ATTACK_SLOW:
        case P_ATTACK_SLOW1:
        case P_ATTACK_QUICK:
        case P_ATTACK_QUICK2:
        case P_ATTACK_QUICK3:
        case P_ATTACK_RIGHT:
        case P_ATTACK_RIGHT2:
        case P_ATTACK_LEFT:
        case P_ATTACK_LEFT2:
        case P_ATTACK_180:
        case P_ATTACK_1802:
        case P_ATTACK_180L:
        case P_ATTACK_180L2:
        case P_ATTACK_360:
        case P_ATTACK_STEP:
        case P_ATTACK_STEP2:
        case P_ATTACK_STEP3:
        case P_ATTACK_Q3TOSTEP1:
        case P_ATTACK_WALK2:
        case P_ATTACK_LOW:
        case P_ATTACK_LOW2:
        case P_ATTACK_KICK:
            pl->act_bits |= 1;
            if (pl->attack_btn_hit != 0) {
                pl->attack_count = pl->attack_count + 1;
            } else {
                pl->attack_count = 0;
            }
            pl->attack_btn_hit = 0;
            break;
        case P_THROW:
        case P_THROWQ:
        case P_THROW2:
        case P_THROW2Q:
        case P_THROW_STEP:
        case P_THROW_STEP2:
            pl->act_bits |= 1;
            pl->attack_btn_hit = 0;
            break;
        case P_THROW_RECOVER:
        case P_THROW2_RECOVER:
            if (pl->weaphold_node != 0 &&
                (pl->char_type & 3) != 2 && pl->char_type != 3) {
                MBTreeSetFlags(pl->weaphold_node, 2, 0);
            }
            break;
        case P_SSHOT:
        case P_SSHOT2:
            pl->act_bits |= 1;
            pl->attack_btn_hit = 0;
            break;
        case P_ATTACK_PWRA_THROW_R:
            if (pl->weaphold_node != 0 &&
                (pl->char_type & 3) != 2 && pl->char_type != 3) {
                MBTreeSetFlags(pl->weaphold_node, 2, 0);
            }
            break;
        case P_USE_MAGIC:
            pl->act_bits |= 0x10000;
            pl->attack_btn_hit = 0;
            break;
        case P_MAGIC_RELEASE:
            pl->act_bits |= 0x20000;
            pl->attack_btn_hit = 0;
            break;
        case P_THROW_MAGIC:
            pl->act_bits |= 0x10000;
            pl->attack_btn_hit = 0;
            pl->throw_str = 0;
            break;
        case P_THROW_MAGIC_RELEASE:
            pl->act_bits |= 0x40000;
            pl->attack_btn_hit = 0;
            break;
        case P_BREATHE:
            pl->act_bits |= 0x1000000;
            pl->attack_btn_hit = 0;
            break;
        case P_HAMMER_R:
            pl->act_bits |= 0x2000000;
            pl->attack_btn_hit = 0;
            break;
        case P_VICTORY:
            pl->hud_flags |= 0x800;
            /* fallthrough */
        case P_ACTION_DEATH:
        case P_FALL_DOWN:
        case P_GET_UP:
        case P_FALL_DOWN_FWD:
        case P_GET_UP_FWD:
        case P_WHIRLWIND:
            pl->hud_flags |= 2;
            break;
        case P_DEFEND1:
            pl->hud_flags |= 0x100;
            break;
        case P_DEFENDL:
        case P_DEFENDR:
        case P_DEFENDB:
        case P_DEFENDF:
        case P_DEFEND2:
            pl->hud_flags |= 0x200;
            break;
        case P_STRAFE_WLKF:
        case P_STRAFE_WLKF2:
        case P_STRAFE_WLKB:
        case P_STRAFE_WLKB2:
        case P_STRAFE_WLKL:
        case P_STRAFE_WLKL2:
        case P_STRAFE_WLKR:
        case P_STRAFE_WLKR2:
            pl->hud_flags |= 0x4000;
            break;
        case P_STRAFE_ATKF:
        case P_STRAFE_ATKF2:
        case P_STRAFE_ATKB:
        case P_STRAFE_ATKB2:
        case P_STRAFE_ATKL:
        case P_STRAFE_ATKL2:
        case P_STRAFE_ATKR:
        case P_STRAFE_ATKR2:
            pl->hud_flags |= 0x8000;
            pl->act_bits |= 1;
            pl->attack_btn_hit = 0;
            break;
        case P_SHOVE:
            pl->hud_flags |= 0x400;
            pl->attack_btn_hit = 0;
            break;
        case P_ATTACK_SLOW1_R:
        case P_ATTACK_QUICK2_R:
        case P_ATTACK_QUICK3_R:
        case P_ATTACK_RIGHT_R:
        case P_ATTACK_RIGHT2_R:
        case P_ATTACK_LEFT_R:
        case P_ATTACK_LEFT2_R:
        case P_ATTACK_180_R:
        case P_ATTACK_1802_R:
        case P_ATTACK_180L_R:
        case P_ATTACK_180L2_R:
        case P_ATTACK_360_R:
        case P_ATTACK_STEP2_R:
        case P_ATTACK_STEP3_R:
        case P_ATTACK_Q3TOSTEP1_R:
        case P_ATTACK_WALK2_R:
        case P_ATTACK_LOW_R:
        case P_ATTACK_KICK_R:
            break;
        default:
            pl->attack_btn_hit = 0;
            break;
        }
    }

    /* per-action move / turn scales */
    pl->kb_mul = 1.0f;
    pl->joy_mul = 1.0f;
    if (cur >= P_ATTACK_SLOW && cur < P_LAST_ATTACK) {
        if (cur >= P_SSHOT) {
            pl->speed_mul = 0.0f;
            pl->turn_mul = 0.5f;
            pl->kb_mul = 0.0f;
        } else if (cur >= P_FIREL) {
            pl->speed_mul = 0.25f;
            pl->turn_mul = 1.0f;
        } else if (cur >= P_THROW_STEP) {
            pl->speed_mul = 1.0f;
            pl->turn_mul = 1.0f;
        } else if (cur >= P_ATTACK_PWRA_THROW) {
            pl->speed_mul = 0.25f;
            pl->turn_mul = 1.0f;
        } else if (cur >= P_THROW) {
            pl->speed_mul = 0.0f;
            pl->turn_mul = 0.5f;
        } else if (cur >= P_COMBO_ACTIVE1) {
            pl->speed_mul = 0.0f;
            pl->turn_mul = 0.0f;
            pl->kb_mul = 0.0f;
        } else if (cur >= P_ATTACK_PWRC) {
            if (pl->char_type == 6 && atree->frame > 11.0f) {
                pl->turn_mul = 0.0f;
                pl->speed_mul = 0.0f;
            } else {
                pl->turn_mul = 0.25f;
                pl->speed_mul = 0.0f;
            }
            pl->kb_mul = 0.0f;
        } else if (cur >= P_ATTACK_PWRB) {
            pl->speed_mul = 0.0f;
            pl->turn_mul = 1.0f;
            pl->kb_mul = 0.0f;
        } else if (cur >= P_ATTACK_PWRA_LOW) {
            pl->turn_mul = 1.0f;
            pl->speed_mul = 0.25f;
            pl->kb_mul = 0.0f;
        } else if (cur >= P_ATTACK_LOW) {
            pl->speed_mul = 1.0f;
            pl->turn_mul = 1.0f;
        } else if (cur >= P_STRAFE_ATKF) {
            pl->speed_mul = 0.667f;
            pl->turn_mul = 1.0f;
        } else if (cur >= P_ATTACK_STEP) {
            pl->speed_mul = 1.0f;
            pl->turn_mul = 0.25f;
        } else if (cur >= P_ATTACK_360) {
            pl->speed_mul = 0.5f;
            pl->turn_mul = 1.0f;
        } else if (cur >= P_ATTACK_180) {
            pl->speed_mul = 1.0f;
            pl->turn_mul = 1.0f;
        } else if (cur >= P_ATTACK_RIGHT) {
            pl->speed_mul = 1.0f;
            pl->turn_mul = 1.0f;
        } else if (cur >= P_ATTACK_QUICK) {
            pl->speed_mul = 0.25f;
            pl->turn_mul = 0.0f;
        } else if (cur == P_ATTACK_PWRA_MED) {
            if (pl->char_type == 7 || pl->char_type == 6) {
                pl->speed_mul = 0.0f;
                pl->turn_mul = 0.0f;
            } else if ((u32)(pl->char_type - 2) <= 1) {
                pl->speed_mul = 0.25f;
                pl->turn_mul = 1.0f;
            } else {
                pl->speed_mul = 0.5f;
                pl->turn_mul = 1.0f;
            }
            pl->kb_mul = 0.0f;
        } else if (cur >= P_ATTACK_PWRA_CLOSE) {
            if (pl->char_type == 5 || pl->char_type == 6) {
                pl->speed_mul = 0.0f;
                pl->turn_mul = 0.0f;
            } else if (pl->char_type == 2) {
                pl->speed_mul = 0.25f;
                pl->turn_mul = 1.0f;
            } else {
                pl->speed_mul = 0.5f;
                pl->turn_mul = 1.0f;
            }
            pl->kb_mul = 0.0f;
        } else {
            pl->speed_mul = 0.0f;
            pl->turn_mul = 1.0f;
        }
    } else {
        if (cur == P_STUCK) {
            pl->speed_mul = 0.4f;
            pl->turn_mul = 0.5f;
        } else if ((u32)(cur - P_RUN) <= 1 || cur == P_SHIELD_RUN) {
            pl->speed_mul = 1.3f;
            pl->turn_mul = 1.0f;
        } else if (cur == P_COMBO_DWF2) {
            pl->speed_mul = 1.5f;
            pl->turn_mul = 0.5f;
        } else if (cur == P_SHOVE) {
            pl->speed_mul = 1.5f;
            pl->turn_mul = 1.0f;
        } else if (cur >= P_DEFEND1 && cur <= P_DEFENDF) {
            pl->speed_mul = 0.0f;
            pl->turn_mul = 0.0f;
        } else if (cur >= P_STRAFE_WLKF && cur <= P_STRAFE_WLKR2) {
            pl->speed_mul = 0.667f;
            pl->turn_mul = 1.0f;
        } else if (cur == P_VICTORY) {
            pl->speed_mul = 1.0f;
            pl->turn_mul = 1.0f;
        } else if (cur > P_LAST_ATTACK) {
            pl->joy_mul = 0.0f;
            pl->speed_mul = 1.0f;
            pl->turn_mul = 1.0f;
        } else {
            pl->speed_mul = 1.0f;
            pl->turn_mul = 1.0f;
        }
    }

    if ((gControllerButtons & 1) != 0 &&
        (gControllerButtons & 8) != 0 && pl->index == 0) {
        dbgTextPrintfCol(1, 0x1C,
                         "ACTION:%s NEXT:%s D:%s INT:%d RPT:%d DIDT:%d",
                         action_names[cur], action_names[act],
                         action_names[next], mode, didt, adv);
        dbgTextPrintfCol(1, 0x1D, "  SEQ:%s  frame:%.1f/%d      ",
                         atree->seqheader[atree->animseq].name,
                         atree->frame, (s32)atree->numframes);
    }

    if (adv != 0) {
        pl->action = act;
    } else {
        pl->action = cur;
    }
}

s32 PlayerAttackType(s32 arg0) {
    if ((arg0 >= 0x20) && (arg0 < 0x72)) {
        if (arg0 < 0x27) {
            return 2;
        }
        if (arg0 < 0x2C) {
            return 3;
        }
        if (arg0 < 0x3C) {
            return 4;
        }
        if (arg0 < 0x3E) {
            return 5;
        }
        if (arg0 < 0x47) {
            return 6;
        }
        if (arg0 < 0x4F) {
            return 7;
        }
        if (arg0 < 0x56) {
            return 8;
        }
        if (arg0 < 0x58) {
            return 0xB;
        }
        if (arg0 < 0x5B) {
            return 0xC;
        }
        if (arg0 < 0x63) {
            return 9;
        }
        if (arg0 < 0x6B) {
            return 0xA;
        }
        return 0xB;
    }
    if ((arg0 >= 0x88) && (arg0 <= 0x93)) {
        return 0xC;
    }
    if ((arg0 >= 0x77) && (arg0 <= 0x79)) {
        return 1;
    }
    if ((arg0 >= 4) && (arg0 <= 7)) {
        return 1;
    }
    if (arg0 == 8) {
        return 1;
    }
    return 0;
}

#pragma optimize_for_size on
void InitActions(atree *arg0, ACTIONANIM *out, char **names) {
    s32 i;
    s32 idx;

    for (i = 0; names[i] != NULL; i++) {
        if (arg0 != NULL) {
            idx = AtreeFindSeq(arg0, names[i]);
        } else {
            idx = -1;
        }
        out[i].animidx = idx;
        if (idx >= 0) {
            out[i].nframes = arg0->animinfo.seqheader[idx].numframes;
        } else {
            out[i].nframes = 0;
        }
    }
}
#pragma optimize_for_size reset

void RequestEnemyAction(Enemy *arg0, s32 arg1) {
    if (arg1 >= 12 && arg1 <= 20 && arg0->idle_secs > 0.0f) {
        return;
    }
    if (arg1 >= 24 && arg1 <= 26 && arg0->idle_secs > 0.0f) {
        return;
    }
    if (e_actpri[arg0->daction] < e_actpri[arg1]) {
        arg0->daction = arg1;
    }
}
