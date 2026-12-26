/* code/game/action.c: 0x800AB8E0-0x800ADE30 (Xbox ACTION.OBJ). */
#include "common.h"
#include "code/game/action.h"
#include "code/mb/ml_text.h"
/*
 * Enemy and player action state machines.
 *
 * The GC function order is the exact reverse of the Xbox ACTION.OBJ order
 * (RequestEnemyAction, InitActions, PlayerAttackType, DoPlayerAction,
 * DoEnemyAction). Sizes: DoPlayerAction 0x1B94 (Xbox 0x1A44), DoEnemyAction
 * 0x788 (Xbox 0x64D). e_actpri (Xbox ACTION.OBJ data) at 0x80126F48 is followed
 * by the TU's seven jump tables. extabindex holds three entries (DoEnemyAction,
 * DoPlayerAction, InitActions). .sdata2 0x803487C0..0x80348A40: the short action
 * names first, the code constants from 0x803489A0. DoPlayerAction's debug
 * overlay strings ("ACTION:%s NEXT:%s ...", "  SEQ:%s  frame:%.1f/%d") are at
 * 0x80115810 in .rodata.
 */
#include "code/game/enemy.h"
#include "code/game/player.h"
#include "game/leveldata.h"
#include "code/mb/mb_tree.h"
#include "code/game/atree.h"
#include "code/game/gauntworld.h"
#include "code/game/sfx.h"
#include "code/game/controls.h"
#ifdef PLATFORM_PC
#include "../../../port/host/net_game.h"
#endif

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif



enemy_action_type DoEnemyAction(Enemy *ep);
void DoPlayerAction(Player* pp);
s32 PlayerAttackType(s32 action);
void InitActions(struct atree* atree, ACTIONANIM *actions, char** actiondesc);
void RequestEnemyAction(Enemy* ep, s32 act);
/* 0x80126C68 / 0x80126EC0  action-name tables (player, enemy), indexed by
 * action number and passed to InitActions. They open this file's .data; their
 * literals open its .rodata (0x801152C0) and .sdata2 (0x803487C0, names of up
 * to seven characters), ahead of the strings and constants used by code. */
char* PActionDesc[150] = {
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
char* EActionDesc[34] = {
    "READY", "START", "TAUNT", "WALK", "RUN", "FLY", "HOVER", "LANDING", "WALKTOREADY",
    "READYTOWALK", "WALKTOREADY", "READYTOWALK", "ATTACK1", "ATTACK1R", "ATTACK2", "ATTACK2R",
    "ATTACK3", "ATTACK3R", "ATTACK4", "ATTACK4R", "ATTACK5", "ATTACK5R", "RUNATTACK1", "RUNATTACK2",
    "THROW1", "THROW2", "THROWF", "ATTTOREADY", "HIT1", "HIT2", "HIT3", "GETUP", "DEATH", NULL,
};

/* 0x80126F48  enemy action priorities (Xbox: e_actpri). RequestEnemyAction
 * replaces the pending action (Enemy.daction) only with a higher-priority one. */
s32 e_actpri[33] = {
    100, 900, 900, 200, 200, 200, 200, 200, 200, 200, 200,
    200, 300, 300, 300, 300, 300, 300, 300, 300, 300, 300,
    300, 300, 300, 300, 300, 150, 400, 450, 460, 900, 999,
};

enemy_action_type DoEnemyAction(Enemy *ep) {
    s32 mode = 2;
    s32 flag = 1;
    atree *model = &ep->atree;
    animinfo *info = &model->animinfo;
    ACTIONANIM *anims = ep->actionlist;
    s32 sel;
    int next = ep->daction;
    s32 action = next;
    s32 state = ep->action;
    s32 res;
    s32 file;
    f32 secs;
    f32 time;

    if (action >= 0x1C) {
        sel = 0;
    } else {
        sel = state;
    }

    switch (sel) {
    case 1:
        mode = 0;
        flag = 0;
        if (ep->type == 1 || ep->type == 4 || ep->type == 10 || ep->type == 7) {
            if (anims[3].animidx >= 0) {
                action = 3;
            } else {
                action = 4;
            }
        }
        break;
    case 0:
        if (ep->type == 0x1D) {
            if (next >= 0x1C) {
                mode = 2;
            } else {
                mode = 0;
            }
            flag = 0;
        }
        if (ep->type == 0x1B) {
            mode = 2;
        } else if (next == 3 && anims[9].animidx >= 0) {
            action = 9;
            mode = 0;
        } else if (next == 4 && anims[11].animidx >= 0) {
            action = 11;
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
                action = 4;
            } else {
                action = 3;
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
                action = 3;
            } else {
                action = 4;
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
            action = 0;
        }
        break;
    case 3:
    case 5:
    case 6:
    case 7:
        if (ep->type == 0x1D && next == 0) {
            mode = 0;
            flag = 0;
            action = 0;
        }
        if (next == 0) {
            if (anims[8].animidx >= 0) {
                action = 8;
            }
            mode = 0;
        }
        break;
    case 4:
        if (next == 0 && anims[10].animidx >= 0) {
            action = 10;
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
            action = 31;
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
            action = 13;
        }
        break;
    case 13:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else if (anims[14].animidx >= 0) {
            action = 14;
        } else if (next == 12) {
            action = 12;
        }
        break;
    case 14:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else {
            action = 15;
        }
        break;
    case 15:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else if (next == 12) {
            action = 12;
        }
        break;
    case 16:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else {
            action = 17;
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
            action = 19;
        }
        break;
    case 19:
        if (next == 0 && ep->coll_pnum >= 0) {
            action = 12;
        }
        break;
    case 20:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else {
            action = 21;
        }
        break;
    case 21:
        if (next == 0 && ep->coll_pnum >= 0) {
            action = 12;
        }
        break;
    case 22:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else if (next == 22) {
            action = 23;
        }
        break;
    case 23:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else if (next == 22) {
            action = 22;
        }
        break;
    case 24:
        if (anims[24].animidx < 0) {
            action = 25;
            state = 25;
        }
    case 25:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else {
            action = 26;
        }
        break;
    case 26:
        mode = 0;
        flag = 0;
        if (next >= 0x1C) {
            mode = 2;
        } else if (next == 24) {
            action = 25;
        } else if (next == 0) {
            action = 27;
        }
        break;
    case 27:
        mode = 0;
        flag = 0;
        action = 0;
        if (next >= 0x1C) {
            mode = 2;
        }
        break;
    }

    switch (action) {
    case 14:
    case 16:
    case 18:
    case 20:
        if (anims[action].animidx < 0) {
            action = 12;
        }
        break;
    case 3:
    case 11:
        if (anims[action].animidx < 0) {
            action = 4;
        }
        break;
    case 4:
    case 9:
        if (anims[action].animidx < 0) {
            action = 3;
        }
        break;
    case 8:
    case 10:
    case 27:
        if (anims[action].animidx < 0) {
            action = 0;
        }
        break;
    case 25:
        if (anims[action].animidx < 0) {
            action = 24;
        }
        break;
    }

    file = anims[action].animidx;
    if (file < 0 && action == 32) {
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
            if (action == 13 || action == 15 || action == 19 || action == 21) {
                ep->attack_flag |= 1;
            }
            break;
        case 16:
            if (action == 17) {
                ep->attack_flag |= 2;
            }
            break;
        case 24:
        case 25:
            if (action == 26) {
                ep->attack_flag |= 0x10;
            }
            break;
        case 22:
            if (action == 23) {
                ep->attack_flag |= 0x10;
            }
            break;
        }
        switch (action) {
        case 12:
        case 14:
            if (ep->type == 0x1B) {
                SfxSetParent(StartEnemyAtkFX(NULL, 0), ep->objgrp.node);
            }
            break;
        case 16:
            if (ep->type == 0x1B) {
                SfxSetParent(StartEnemyAtkFX(NULL, 1), ep->objgrp.node);
            }
            break;
        case 13:
        case 15:
        case 17:
        case 29:
        case 32:
            break;
        default:
            if (ep->type == 0x1B) {
                SfxDeleteParented(ep->objgrp.node, 0, -1);
            }
            break;
        }
    }
    if (res != 0) {
        secs = time = 0.0f;
        if (action >= 24 && action <= 26) {
            time = ep->idle_time * level_data->ene_mrate + ep->idle_frac;
        }
        if (time > 0.0) {
            while (time > 1.0) {
                secs += 1.0;
                time -= 1.0;
            }
            ep->idle_frac = time;
            ep->idle_secs = secs;
            if (ep->idle_secs >= 1.0) {
                ep->idle_secs += 0.0333333333 * info->numframes;
            }
        }
        return action;
    }
    return state;
}

/* Player action sequencer: moves Player.action towards Player.daction (with
 * PlayerAttackType of both), drives the atree animation (DoAnimateTree), sets
 * display-tree flags (MBTreeClearFlags / MBTreeSetFlags), and draws the anim
 * debug overlay. */
#ifdef PLATFORM_PC
f32 pc_anim_seen_frame(animinfo* info);   /* anim.c */
#define SEEN_FRAME(a) pc_anim_seen_frame(a)
#else
#define SEEN_FRAME(a) (a)->frame
#endif

void DoPlayerAction(Player* pp)
{
    int frame;
    s32 atkD;
    /* &pp->atree.animinfo; written with the field, the registers change */
    #ifdef PC_PTR8
    animinfo* atree = &pp->atree.animinfo;
#else
    animinfo* atree = (animinfo*)((u8*)pp + 0x80);
#endif
    char** action_names = PActionDesc;
    s32 daction;
    s32 seq;
    s32 didtrans;
    void* node = &pp->atree;
    f32 speed;
    s32 interrupt;
    s32 combo;
    s32 adv;
    f32* pf = (f32*)pp;
    s32* p = (s32*)pp;
    s32 atkNext;
    s32 dance;
    s32 atkCur;
    /* InitActions fills these same 8-byte records for both player and enemy maps. */
    ACTIONANIM* defs = (ACTIONANIM*)pp->actionlist;
    int nextaction;
    s32 action;
    s32 repeat = 0;
    s32 flags;
    s32 cur;

    daction = pp->daction;
    cur = pp->action;
    nextaction = daction;
    atree->flags |= 2;
    atkNext = PlayerAttackType(nextaction);
    atkCur = PlayerAttackType(cur);
    speed = 0.0f;
    action = cur;
    interrupt = 0;
    didtrans = 0;
    frame = 0;
    if (nextaction >= P_USE_MAGIC && atkCur != 0 && atkCur < 0xB) {
        action = P_READY;
    }
    if (nextaction >= P_DEATHGRAB && nextaction < P_ATTACK_SLOW) {
        interrupt = 2;
    }
    if (nextaction >= P_FALL_DOWN && nextaction <= P_GRABBED) {
        interrupt = 2;
        repeat = (nextaction == P_GRABBED) ? 2 : 1;
    }
    atkD = PlayerAttackType(action);
    if (atkD != 0 && atkD < 0xB && atkNext >= 11) {
        action = P_READY;
        interrupt = 2;
    }
    if ((atkD < 2 || atkD > 6) && atkD != 8) {
        pp->attack_count = 0;
    }
    pp->weap_trail_flag = 0;
    dance = 0;
    switch (action) {
    case P_ACTION_INIT:
        interrupt = 2;
        break;
    case P_READY:
        didtrans = 1;
        interrupt = 2;
        if (daction == P_READY && pp->quest_state == 0) {
            s32 hi = (AuxLevels & 0x10) ? 0xB4 : 0x708;
            s32 lo = (AuxLevels & 0x10) ? 0x3C : 600;
            if (pp->timer_idle1 > hi) {
                nextaction = P_IDLE1;
                interrupt = 1;
            } else if (pp->timer_idle2 > lo) {
                nextaction = P_IDLE2;
                interrupt = 1;
            }
        }
        break;
    case P_IDLE1:
        didtrans = 0;
        interrupt = 2;
        if (daction == P_READY) {
            nextaction = P_READY;
            interrupt = 1;
        }
        break;
    case P_IDLE2:
        didtrans = 0;
        interrupt = 2;
        if (daction == P_READY) {
            nextaction = P_IDLE2_LOOP;
            interrupt = 1;
        }
        break;
    case P_IDLE2_LOOP:
        didtrans = 1;
        interrupt = 2;
        if (daction == P_READY) {
            nextaction = P_IDLE2_LOOP;
            interrupt = 0;
        }
        break;
    case P_SHIELD_READY:
        didtrans = 1;
        interrupt = 2;
        break;
    case P_DEFENDL:
    case P_DEFENDR:
    case P_DEFENDB:
    case P_DEFENDF:
    case P_DEFEND1:
    case P_DEFEND2:
        interrupt = 1;
        if (action == P_DEFEND1) {
            nextaction = P_DEFEND2;
        } else {
            nextaction = P_DEFEND3;
        }
        break;
    case P_STRAFE_WLKF:
    case P_STRAFE_WLKB:
        if (daction >= P_ATTACK_SLOW || atkNext != 0) {
            interrupt = 2;
        }
        if (daction == P_STRAFE_WLKF) {
            nextaction = P_STRAFE_WLKF2;
        }
        if (daction == P_STRAFE_WLKB) {
            nextaction = P_STRAFE_WLKB2;
        }
        break;
    case P_STRAFE_WLKF2:
    case P_STRAFE_WLKB2:
        if (daction >= P_ATTACK_SLOW || atkNext != 0) {
            interrupt = 2;
        }
        if (daction == P_STRAFE_WLKF) {
            nextaction = P_STRAFE_WLKF;
        }
        if (daction == P_STRAFE_WLKB) {
            nextaction = P_STRAFE_WLKB;
        }
        break;
    case P_STRAFE_WLKL:
    case P_STRAFE_WLKR:
        if (daction >= P_ATTACK_SLOW || atkNext != 0) {
            interrupt = 2;
        }
        if (daction == P_STRAFE_WLKL) {
            nextaction = P_STRAFE_WLKL2;
        }
        if (daction == P_STRAFE_WLKR) {
            nextaction = P_STRAFE_WLKR2;
        }
        break;
    case P_STRAFE_WLKL2:
    case P_STRAFE_WLKR2:
        if (daction >= P_ATTACK_SLOW || atkNext != 0) {
            interrupt = 2;
        }
        if (daction == P_STRAFE_WLKL) {
            nextaction = P_STRAFE_WLKL;
        }
        if (daction == P_STRAFE_WLKR) {
            nextaction = P_STRAFE_WLKR;
        }
        break;
    case P_STRAFE_ATKF:
    case P_STRAFE_ATKB:
        if (daction == P_STRAFE_ATKF) {
            nextaction = P_STRAFE_ATKF2;
        }
        if (daction == P_STRAFE_ATKB) {
            nextaction = P_STRAFE_ATKB2;
        }
        if (pp->weaphold_node != 0 && (pp->char_type & 3) != 2 && pp->char_type != 3) {
            if (atree->frame < 2.0f) {
                MBTreeSetFlags(pp->weaphold_node, 2, 0);
            } else {
                MBTreeClearFlags(pp->weaphold_node, 2, 0);
            }
        }
#ifdef PLATFORM_PC
        /* stopping while attacking: the weapon just left the hand, so the throw recovers first, as between two
           standing throws; going straight into a new one shot twice within 0.15 s */
        if (daction == P_THROW || daction == P_THROWQ) {
            nextaction = P_THROW_RECOVER;
        }
#endif
        break;
    case P_STRAFE_ATKF2:
    case P_STRAFE_ATKB2:
        if (daction == P_STRAFE_ATKF) {
            nextaction = P_STRAFE_ATKF;
        }
        if (daction == P_STRAFE_ATKB) {
            nextaction = P_STRAFE_ATKB;
        }
        if (pp->weaphold_node != 0 && (pp->char_type & 3) != 2 && pp->char_type != 3) {
            if (atree->frame < 2.0f) {
                MBTreeSetFlags(pp->weaphold_node, 2, 0);
            } else {
                MBTreeClearFlags(pp->weaphold_node, 2, 0);
            }
        }
#ifdef PLATFORM_PC
        /* stopping while attacking: the weapon just left the hand, so the throw recovers first, as between two
           standing throws; going straight into a new one shot twice within 0.15 s */
        if (daction == P_THROW || daction == P_THROWQ) {
            nextaction = P_THROW_RECOVER;
        }
#endif
        break;
    case P_STRAFE_ATKL:
    case P_STRAFE_ATKR:
        if (daction == P_STRAFE_ATKL) {
            nextaction = P_STRAFE_ATKL2;
        }
        if (daction == P_STRAFE_ATKR) {
            nextaction = P_STRAFE_ATKR2;
        }
        if (pp->weaphold_node != 0 && (pp->char_type & 3) != 2 && pp->char_type != 3) {
            if (atree->frame < 2.0f) {
                MBTreeSetFlags(pp->weaphold_node, 2, 0);
            } else {
                MBTreeClearFlags(pp->weaphold_node, 2, 0);
            }
        }
#ifdef PLATFORM_PC
        /* stopping while attacking: the weapon just left the hand, so the throw recovers first, as between two
           standing throws; going straight into a new one shot twice within 0.15 s */
        if (daction == P_THROW || daction == P_THROWQ) {
            nextaction = P_THROW_RECOVER;
        }
#endif
        break;
    case P_STRAFE_ATKL2:
    case P_STRAFE_ATKR2:
        if (daction == P_STRAFE_ATKL) {
            nextaction = P_STRAFE_ATKL;
        }
        if (daction == P_STRAFE_ATKR) {
            nextaction = P_STRAFE_ATKR;
        }
        if (pp->weaphold_node != 0 && (pp->char_type & 3) != 2 && pp->char_type != 3) {
            if (atree->frame < 2.0f) {
                MBTreeSetFlags(pp->weaphold_node, 2, 0);
            } else {
                MBTreeClearFlags(pp->weaphold_node, 2, 0);
            }
        }
#ifdef PLATFORM_PC
        /* stopping while attacking: the weapon just left the hand, so the throw recovers first, as between two
           standing throws; going straight into a new one shot twice within 0.15 s */
        if (daction == P_THROW || daction == P_THROWQ) {
            nextaction = P_THROW_RECOVER;
        }
#endif
        break;
    case P_PIVOTL:
    case P_PIVOTR:
        interrupt = 2;
        break;
    case P_WALK:
        if (daction >= P_HIT_REACT || atkNext != 0) {
            interrupt = 2;
        }
        if (daction == P_WALK) {
            nextaction = P_WALK2;
        }
        break;
    case P_WALK2:
        if (daction >= P_HIT_REACT || atkNext != 0) {
            interrupt = 2;
        }
        if (daction == P_WALK) {
            nextaction = P_WALK;
        }
        break;
    case P_RUN:
        if (daction >= P_HIT_REACT || atkNext != 0) {
            interrupt = 2;
        }
        if (daction == P_RUN) {
            nextaction = P_RUN2;
        }
        break;
    case P_RUN2:
        if (daction == P_HIT_REACT || atkNext != 0) {
            interrupt = 2;
        }
        if (daction == P_RUN) {
            nextaction = P_RUN;
        }
        break;
    case P_SHIELD_RUN:
        if (daction >= P_ATTACK_SLOW || atkNext != 0) {
            interrupt = 2;
        }
        break;
    case P_SHOVE:
        didtrans = 1;
        if (daction >= P_ATTACK_SLOW) {
            interrupt = 2;
        }
        break;
    case P_ATTACK_SLOW:
        if (atkNext >= 0xB || (u32)(atkNext - 9) <= 1) {
            interrupt = 2;
            frame = (s32)(0.5 + atree->frame);
        } else {
            nextaction = P_ATTACK_SLOW1;
        }
        break;
    case P_ATTACK_SLOW1:
        pp->weap_trail_flag = 1;
        nextaction = P_ATTACK_SLOW1_R;
        break;
    case P_ATTACK_SLOW1_R:
        if (atkNext == 1) {
            interrupt = 2;
        }
        break;
    case P_ATTACK_QUICK:
    case P_ATTACK_QUICK2:
    case P_ATTACK_QUICK3:
        flags = pp->attack_btn_hit;
        if ((flags & 0x400U) != 0 && (combo = pp->attack_count) != 0) {
            if (combo == 1) {
                nextaction = P_ATTACK_PWRA_CLOSE;
            } else if (combo == 2) {
                nextaction = P_ATTACK_PWRA_MED;
            } else {
                nextaction = P_ATTACK_360;
            }
        } else if (flags != 0 || pp->attack_btn_held != 0) {
            if ((pp->coll_flags & 8U) != 0) {
                nextaction = cur == P_ATTACK_QUICK2 ? P_ATTACK_QUICK2_R : P_ATTACK_QUICK3_R;
            } else if ((pp->coll_flags & 4U) != 0) {
                nextaction = cur == P_ATTACK_QUICK2 ? P_ATTACK_STEP3 : P_ATTACK_STEP2;
            } else {
                nextaction = cur == P_ATTACK_QUICK2 ? P_ATTACK_QUICK3 : P_ATTACK_QUICK2;
            }
        } else {
            nextaction = cur == P_ATTACK_QUICK2 ? P_ATTACK_QUICK2_R : P_ATTACK_QUICK3_R;
        }
        break;
    case P_ATTACK_QUICK2_R:
    case P_ATTACK_QUICK3_R:
        flags = pp->attack_btn_hit;
        if ((flags & 0x400U) != 0 && (combo = pp->attack_count) != 0) {
            if (combo == 1) {
                nextaction = P_ATTACK_PWRA_CLOSE;
            } else if (combo == 2) {
                nextaction = P_ATTACK_PWRA_MED;
            } else {
                nextaction = P_ATTACK_360;
            }
        } else if (flags != 0 && SEEN_FRAME(atree) <= 2.0 &&
                   (pp->coll_flags & 1U) != 0) {
            nextaction = cur == P_ATTACK_QUICK2_R ? P_ATTACK_QUICK3 : P_ATTACK_QUICK2;
            interrupt = 2;
        }
        if (atkNext == 1) {
            interrupt = 2;
        }
        break;
    case P_ATTACK_STEP:
    case P_ATTACK_STEP2:
    case P_ATTACK_STEP3:
        flags = pp->attack_btn_hit;
        if ((flags & 0x400U) != 0 && (combo = pp->attack_count) != 0) {
            if (combo == 1) {
                nextaction = P_ATTACK_PWRA_CLOSE;
            } else if (combo == 2) {
                nextaction = P_ATTACK_PWRA_MED;
            } else {
                nextaction = P_ATTACK_360;
            }
        } else if (flags != 0 || pp->attack_btn_held != 0) {
            if ((pp->coll_flags & 8U) != 0) {
                nextaction = cur == P_ATTACK_STEP2 ? P_ATTACK_STEP2_R : P_ATTACK_STEP3_R;
            } else if ((pp->coll_flags & 4U) != 0) {
                nextaction = cur == P_ATTACK_STEP2 ? P_ATTACK_STEP3 : P_ATTACK_STEP2;
            } else {
                nextaction = cur == P_ATTACK_STEP2 ? P_ATTACK_QUICK3 : P_ATTACK_QUICK2;
            }
        } else {
            nextaction = cur == P_ATTACK_STEP2 ? P_ATTACK_STEP2_R : P_ATTACK_STEP3_R;
        }
        break;
    case P_ATTACK_STEP2_R:
    case P_ATTACK_STEP3_R:
        if ((pp->attack_btn_hit & 0x400U) != 0 && (combo = pp->attack_count) != 0) {
            if (combo == 1) {
                nextaction = P_ATTACK_PWRA_CLOSE;
            } else if (combo == 2) {
                nextaction = P_ATTACK_PWRA_MED;
            } else {
                nextaction = P_ATTACK_360;
            }
        } else if (atkNext == 1) {
            interrupt = 2;
        }
        break;
    case P_ATTACK_Q3TOSTEP1:
    case P_ATTACK_Q3TOSTEP1_R:
    case P_ATTACK_WALK2:
    case P_ATTACK_WALK2_R:
        if (atkNext == 1) {
            interrupt = 2;
        }
        break;
    case P_ATTACK_RIGHT:
        nextaction = P_ATTACK_RIGHT_R;
        break;
    case P_ATTACK_RIGHT2:
        nextaction = P_ATTACK_RIGHT2_R;
        break;
    case P_ATTACK_LEFT:
        nextaction = P_ATTACK_LEFT_R;
        break;
    case P_ATTACK_LEFT2:
        nextaction = P_ATTACK_LEFT2_R;
        break;
    case P_ATTACK_180:
        nextaction = P_ATTACK_180_R;
        break;
    case P_ATTACK_1802:
        nextaction = P_ATTACK_1802_R;
        break;
    case P_ATTACK_180L:
        nextaction = P_ATTACK_180L_R;
        break;
    case P_ATTACK_180L2:
        nextaction = P_ATTACK_180L2_R;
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
            interrupt = 2;
        }
        break;
    case P_ATTACK_360:
        pp->weap_trail_flag = 1;
        if ((pp->attack_btn_hit & 0x400U) != 0 && pp->attack_count != 0) {
            nextaction = P_ATTACK_PWRA_MED;
        } else {
            nextaction = P_ATTACK_360_R;
        }
        break;
    case P_ATTACK_360_R:
        if (atkNext == 1) {
            interrupt = 2;
        }
        break;
    case P_ATTACK_PWRA_LOW:
        if (repeat < 2) {
            interrupt = 0;
        }
        nextaction = P_ATTACK_PWRA_LOW_R;
        break;
    case P_ATTACK_PWRA_CLOSE:
        if (repeat < 2) {
            interrupt = 0;
        }
        nextaction = P_ATTACK_PWRA_CLOSE_R;
        break;
    case P_ATTACK_PWRA_MED:
        pp->weap_trail_flag = 1;
        if (repeat < 2) {
            interrupt = 0;
        }
        nextaction = P_ATTACK_PWRA_MED_R;
        break;
    case P_ATTACK_PWRA_THROW:
        if (repeat < 2) {
            interrupt = 0;
        }
        nextaction = P_ATTACK_PWRA_THROW_R;
        break;
    case P_ATTACK_PWRB:
        if (repeat < 2) {
            interrupt = 0;
        }
        break;
    case P_ATTACK_PWRC:
        if (repeat < 2) {
            interrupt = 0;
        }
        break;
    case P_COMBO_ACTIVE1:
        interrupt = 1;
        if (defs[P_COMBO_ACTIVE2].animidx >= 0) {
            nextaction = P_COMBO_ACTIVE2;
        } else if (defs[P_COMBO_ACTIVE3].animidx >= 0) {
            nextaction = P_COMBO_ACTIVE3;
        } else if (repeat < 2) {
            interrupt = 0;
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
        if (repeat < 2) {
            interrupt = 0;
        }
        break;
    case P_COMBO_ACTIVE2:
    case P_COMBO_WAR2:
    case P_COMBO_DWF2:
        didtrans = 1;
        if (daction != action) {
            if (defs[action + P_IDLE1].animidx >= 0) {
                nextaction = action + P_IDLE1;
            }
            interrupt = 2;
        } else {
            interrupt = 0;
        }
        break;
    case P_ATTACK_PWRA_CLOSE_R:
    case P_ATTACK_PWRA_MED_R:
    case P_ATTACK_PWRA_LOW_R:
    case P_ATTACK_PWRA_THROW_R:
        if (repeat == 0) {
            interrupt = 0;
        }
        break;
    case P_ATTACK_LOW:
    case P_ATTACK_LOW2:
        if (daction == P_ATTACK_LOW) {
            nextaction = cur == P_ATTACK_LOW ? P_ATTACK_LOW2 : P_ATTACK_LOW;
        } else {
            nextaction = P_ATTACK_LOW_R;
        }
        break;
    case P_ATTACK_LOW_R:
        if (atkNext == 1) {
            interrupt = 2;
        } else if (daction == P_ATTACK_LOW) {
            nextaction = P_ATTACK_LOW2;
            if (defs[P_ATTACK_LOW2].animidx < 0) {
                nextaction = P_ATTACK_LOW;
            }
        } else {
            interrupt = 1;
        }
        break;
    case P_ATTACK_KICK:
        if ((pp->attack_btn_hit & 0x400U) != 0 && pp->attack_count != 0) {
            nextaction = P_ATTACK_PWRA_LOW;
        } else {
            nextaction = P_ATTACK_KICK_R;
        }
        break;
    case P_ATTACK_KICK_R:
        if ((pp->attack_btn_hit & 0x400U) != 0 && pp->attack_count != 0) {
            nextaction = P_ATTACK_PWRA_LOW;
        } else {
            if (atkNext == 1) {
                interrupt = 2;
            } else {
                interrupt = 1;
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
            interrupt = 2;
            frame = (s32)(0.5 + atree->frame);
        } else if (atkNext == 7) {
            interrupt = 2;
            frame = (s32)(0.5 + atree->frame);
        } else if (daction == P_USE_MAGIC || daction == P_THROW_MAGIC) {
            interrupt = 2;
        } else if (daction == P_THROW_STEP) {
            interrupt = 2;
            frame = (s32)(0.5 + atree->frame);
        } else {
            if (daction != P_THROW && SEEN_FRAME(atree) >= 2.0f) {
                interrupt = 2;
                nextaction = ((dance + P_IDLE1) == P_IDLE2) ? P_THROW2_RELEASE : P_THROW_RELEASE;
            } else {
                nextaction = ((dance + P_IDLE1) == P_IDLE2) ? P_THROW2_RELEASE : P_THROW_RELEASE;
            }
        }
        break;
    case P_THROW_RELEASE:
    case P_THROW2_RELEASE: {
        nextaction = cur == P_THROW_RELEASE ? P_THROW_RECOVER : P_THROW2_RECOVER;
        break;
    }
    case P_THROW_RECOVER:
    case P_THROW2_RECOVER:
        if (atkNext == 1) {
            interrupt = 2;
        }
        break;
    case P_THROW_STEP:
    case P_THROW_STEP2:
        if (atkNext > 1 && atkNext != 9 && atkNext != 10) {
            interrupt = 2;
            frame = (s32)(0.5 + atree->frame);
        } else if (atkNext == 7) {
            interrupt = 2;
            frame = (s32)(0.5 + atree->frame);
        } else if (daction == P_USE_MAGIC || daction == P_THROW_MAGIC) {
            interrupt = 2;
        } else if (daction == P_THROW_STEP) {
            nextaction = cur == P_THROW_STEP ? P_THROW_STEP2 : P_THROW_STEP;
        }
        break;
    case P_SSHOT:
    case P_SSHOT2:
        if (daction == P_SSHOT) {
            nextaction = P_SSHOT2;
            didtrans = 1;
        } else if (atkNext != 0) {
            interrupt = 1;
        } else {
            nextaction = P_SSHOT_R;
        }
        break;
    case P_BREATHE:
        if (repeat == 0) {
            interrupt = 0;
        }
        nextaction = P_BREATHE_R;
        break;
    case P_HAMMER:
        if (repeat == 0) {
            interrupt = 0;
        }
        nextaction = P_HAMMER_R;
        break;
    case P_FIREL:
        if (repeat == 0) {
            interrupt = 0;
        }
        nextaction = P_FIREL_R;
        break;
    case P_FIRER:
        if (repeat == 0) {
            interrupt = 0;
        }
        nextaction = P_FIRER_R;
        break;
    case P_USE_MAGIC:
        if (daction == P_THROW_MAGIC) {
            nextaction = P_THROW_MAGIC;
            interrupt = 2;
        } else if ((pp->start_magic & 4) == 0) {
            nextaction = P_THROW_MAGIC;
            interrupt = 0;
        } else {
            nextaction = P_MAGIC_RELEASE;
        }
        break;
    case P_THROW_MAGIC:
        nextaction = P_THROW_MAGIC_RELEASE;
        break;
    case P_DEATH_REACT:
        didtrans = 1;
        if (daction == P_READY ||
            (atree->frame < 10.0f && atree->stage == 0)) {
            interrupt = 0;
        } else {
            interrupt = 2;
        }
        break;
    case P_VICTORY:
        if (repeat == 0) {
            interrupt = 0;
        }
        didtrans = 1;
        break;
    case P_PUSH:
    case P_PUSHED:
        if (daction != P_READY) {
            interrupt = 2;
            didtrans = 1;
        }
        break;
    case P_ACTION_START:
        interrupt = 0;
        break;
    case P_ACTION_DEATH:
    case P_GET_UP:
    case P_GET_UP_FWD:
        interrupt = 0;
        if (nextaction == cur) {
            nextaction = P_READY;
        }
        break;
    case P_PICKUP:
        if (nextaction == cur) {
            nextaction = P_READY;
        }
        break;
    case P_DEATHGRAB:
    case P_DEATHGRAB2:
        if (daction == P_DEATHGRAB) {
            nextaction = P_DEATHGRAB2;
            didtrans = 1;
        } else {
            nextaction = P_DEATHGRAB_R;
        }
        break;
    case P_HIT_REACT:
        if (nextaction >= P_KNOCKBACK) {
            interrupt = 3;
        } else {
            interrupt = 2;
        }
        if (daction == P_READY || daction == P_WALK || daction == P_RUN) {
            interrupt = 0;
        }
        break;
    case P_STUCK:
        didtrans = 1;
        if (daction != P_READY) {
            interrupt = 2;
        }
        break;
    case P_STUN_REACT:
    case P_SPIKE_HIT:
    case P_KNOCKBACK:
        interrupt = 0;
        if (nextaction >= P_FALL_DOWN) {
            interrupt = 3;
        }
        if (nextaction == cur) {
            nextaction = P_READY;
        }
        break;
    case P_FALL_DOWN:
        interrupt = 0;
        if (daction != P_FALL_DOWN) {
            nextaction = P_GET_UP;
            interrupt = 1;
        }
        break;
    case P_FALL_DOWN_FWD:
        interrupt = 0;
        if (daction != P_FALL_DOWN_FWD) {
            nextaction = P_GET_UP_FWD;
            interrupt = 1;
        }
        break;
    case P_WHIRLWIND:
        interrupt = 0;
        if (daction != P_WHIRLWIND) {
            nextaction = P_GET_UP;
            interrupt = 1;
        }
        break;
    case P_GRABBED:
        interrupt = 2;
        didtrans = 1;
        break;
    case P_NACTIONS:
        break;
    }

    /* direction / follow-up refinement of the chosen action */
    switch (nextaction) {
    case P_READY:
        if ((pp->shield_flags & 0x620000U) != 0) {
            nextaction = P_SHIELD_READY;
        }
        if (cur != P_READY && (cur < P_ATTACK_PWRB || cur > P_COMBO_JES) && cur != P_HIT_REACT &&
            (u32)(cur - P_SPIKE_HIT) > 1 && (pp->char_type != 3 || cur != P_ATTACK_QUICK2_R)) {
            speed = 0.066667f;
        }
        break;
    case P_WALK:
    case P_WALK2:
    case P_RUN:
    case P_RUN2:
        if ((pp->shield_flags & 0x620000U) != 0) {
            nextaction = P_SHIELD_RUN;
            if (cur == P_SHIELD_RUN) {
                interrupt = 0;
            }
            didtrans = 1;
        }
        break;
    case P_ATTACK_QUICK:
    case P_ATTACK_QUICK3: {
        f32 dang = pp->melee_yaw;
        if (dang > 2.3561944905) {
            nextaction = P_ATTACK_180;
        } else if (dang < -2.3561944905) {
            nextaction = P_ATTACK_180L;
        } else if (dang > 1.0471975513333334) {
            nextaction = P_ATTACK_RIGHT;
        } else if (dang < -1.0471975513333334) {
            nextaction = P_ATTACK_LEFT;
        }
        break;
    }
    case P_ATTACK_QUICK2: {
        f32 dang = pp->melee_yaw;
        if (dang > 2.3561944905) {
            nextaction = P_ATTACK_1802;
        } else if (dang < -2.3561944905) {
            nextaction = P_ATTACK_180L2;
        } else if (dang > 1.0471975513333334) {
            nextaction = P_ATTACK_RIGHT2;
        } else if (dang < -1.0471975513333334) {
            nextaction = P_ATTACK_LEFT2;
        }
        break;
    }
    case P_THROW:
        if (cur == P_WALK || cur == P_RUN) {
            nextaction = P_THROW2;
        }
        break;
    case P_THROWQ:
        if (cur == P_WALK || cur == P_RUN) {
            nextaction = P_THROW2Q;
        }
        break;
    case P_THROW_STEP:
        if (cur == P_WALK || cur == P_RUN) {
            nextaction = P_THROW_STEP2;
        }
        break;
    case P_ATTACK_STEP:
        if (cur == P_WALK2 || cur == P_RUN2) {
            nextaction = P_ATTACK_WALK2;
        } else if (cur == P_ATTACK_QUICK || cur == P_ATTACK_QUICK3) {
            nextaction = P_ATTACK_Q3TOSTEP1;
        }
        /* fallthrough */
    case P_ATTACK_STEP3: {
        f32 dang = pp->melee_yaw;
        if (dang > 2.3561944905) {
            nextaction = P_ATTACK_180;
        } else if (dang < -2.3561944905) {
            nextaction = P_ATTACK_180L;
        } else if (dang > 1.0471975513333334) {
            nextaction = P_ATTACK_RIGHT;
        } else if (dang < -1.0471975513333334) {
            nextaction = P_ATTACK_LEFT;
        }
        break;
    }
    case P_ATTACK_STEP2: {
        f32 dang = pp->melee_yaw;
        if (dang > 2.3561944905) {
            nextaction = P_ATTACK_1802;
        } else if (dang < -2.3561944905) {
            nextaction = P_ATTACK_180L2;
        } else if (dang > 1.0471975513333334) {
            nextaction = P_ATTACK_RIGHT2;
        } else if (dang < -1.0471975513333334) {
            nextaction = P_ATTACK_LEFT2;
        }
        break;
    }
    case P_ATTACK_PWRA_CLOSE:
        if ((pp->coll_flags & 2U) != 0) {
            nextaction = P_ATTACK_PWRA_LOW;
        }
        break;
    }

#ifdef PLATFORM_PC
    if (net_puppet_action(pp->index, cur, &nextaction)) {   /* online: another PC's hero does what it does there */
        interrupt = 2;
    }
#endif
    /* resolve the sequence: the low power attacks fall back to P_ATTACK_PWRA_CLOSE(_R)
     * (0x23/0x24) when the model has no animation for them */
    action = nextaction;
    switch (nextaction) {
    case P_ATTACK_PWRA_LOW:
        if (defs[nextaction].animidx < 0) {
            action = P_ATTACK_PWRA_CLOSE;
        }
        break;
    case P_ATTACK_PWRA_LOW_R:
        if (defs[nextaction].animidx < 0) {
            action = P_ATTACK_PWRA_CLOSE_R;
        }
        break;
    }
    atree->repeat = (s16)didtrans;
    {
        s32 rawSeq = defs[action].animidx;
        seq = rawSeq;
        if (rawSeq < 0) {
            seq = 0;
        }
    }

    /* per-action animation speed */
    if ((pp->hud_flags & 0xD0) != 0 || atkNext >= 0xB ||
        atkNext == 1) {
        atree->animscale = 1.0f;
    } else if ((nextaction >= P_COMBO_ACTIVE1 && nextaction <= P_COMBO_ACTIVE3) ||
               (nextaction >= P_COMBO_WAR1 && nextaction <= P_COMBO_JES)) {
        atree->animscale = 1.0f;
    } else if ((pp->damagetype & 0x8000U) != 0 && nextaction >= P_KNOCKBACK) {
        atree->animscale = 2.0f;
    } else if ((pp->atts_damagetype & 0x20000000U) != 0 &&
               (u32)(atkNext - 9) <= 1) {
        atree->animscale = 0.75f;
    } else if (nextaction == P_DEFEND2) {
        atree->animscale = (f32)(0.2 * pp->stat_armor);
        if (atree->animscale < 0.25) {
            atree->animscale = 0.25f;
        }
    } else if ((pp->flags & 0x10000U) != 0) {
        atree->animscale = 0.75f;
    } else {
        atree->animscale = 1.0f;
    }

    adv = DoAnimateTree(node, seq, frame, interrupt, 1, speed);
#ifdef PLATFORM_PC
    if (adv == 4 && nextaction == cur && atree->repeat == 0 && net_remote(pp->index)) {
        adv = 0;   /* online: the move is over here and still goes on at the hero's own PC. It stands at its last frame; as a
                      new move, all its effects started again every frame and used up the effect slots of everybody's */
    }
#endif
    if (adv != 0) {
        seq = PlayerAttackType(nextaction);
    } else {
        seq = PlayerAttackType(cur);
    }
    pp->attack_type = seq;

    if (adv != 0) {
        pp->combo_cd = -1.0f;
        switch (cur) {
        case P_IDLE1:
            pp->timer_idle1 = 0;
            pp->timer_idle2 = 1;
            break;
        case P_IDLE2_LOOP:
            if (nextaction != P_IDLE2_LOOP) {
                pp->timer_idle1 = 0;
                pp->timer_idle2 = 0;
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
            pp->act_bits |= 2;
            break;
        case P_ATTACK_SLOW1:
        case P_ATTACK_STEP:
        case P_ATTACK_STEP2:
        case P_ATTACK_STEP3:
        case P_ATTACK_Q3TOSTEP1:
        case P_ATTACK_WALK2:
            pp->act_bits |= 4;
            break;
        case P_ATTACK_KICK:
            pp->act_bits |= 8;
            break;
        case P_ATTACK_PWRA_LOW:
            pp->act_bits |= 0x10;
            break;
        case P_ATTACK_PWRA_CLOSE:
        case P_ATTACK_PWRA_MED:
            if (pp->char_type != 6) {
                pp->act_bits |= 0x10;
            }
            break;
        case P_ATTACK_PWRA_THROW:
            if (pp->char_type != 6 || pp->quest_state >= 2) {
                pp->act_bits |= 0x1000;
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
            pp->act_bits |= 0x100;
            break;
        case P_THROW_RECOVER:
        case P_THROW2_RECOVER:
        case P_ATTACK_PWRA_THROW_R:
            if (pp->weaphold_node != 0 &&
                (pp->char_type & 3) != 2 && pp->char_type != 3) {
                MBTreeClearFlags(pp->weaphold_node, 2, 0);
            }
            break;
        case P_SSHOT:
        case P_SSHOT2:
            if ((u32)(nextaction - P_SSHOT2) <= 1) {
                pp->act_bits |= 0x800;
            }
            break;
        case P_FIREL:
            if (nextaction == P_FIREL_R) {
                pp->act_bits |= 0x2000;
            }
            break;
        case P_FIRER:
            if (nextaction == P_FIRER_R) {
                pp->act_bits |= 0x4000;
            }
            break;
        case P_SSHOT_R:
        case P_BREATHE:
            break;
        case P_SHOVE:
        case P_WALK:
        case P_RUN:
        case P_SHIELD_RUN:
            pp->grab_flags |= 1;
            break;
        case P_WALK2:
        case P_RUN2:
            pp->grab_flags |= 2;
            break;
        }

        pp->hud_flags &= ~0xC702;
        switch (nextaction) {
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
            pp->act_bits |= 1;
            if (pp->attack_btn_hit != 0) {
                pp->attack_count = pp->attack_count + 1;
            } else {
                pp->attack_count = 0;
            }
            pp->attack_btn_hit = 0;
            break;
        case P_THROW:
        case P_THROWQ:
        case P_THROW2:
        case P_THROW2Q:
        case P_THROW_STEP:
        case P_THROW_STEP2:
            pp->act_bits |= 1;
            pp->attack_btn_hit = 0;
            break;
        case P_THROW_RECOVER:
        case P_THROW2_RECOVER:
            if (pp->weaphold_node != 0 &&
                (pp->char_type & 3) != 2 && pp->char_type != 3) {
                MBTreeSetFlags(pp->weaphold_node, 2, 0);
            }
            break;
        case P_SSHOT:
        case P_SSHOT2:
            pp->act_bits |= 1;
            pp->attack_btn_hit = 0;
            break;
        case P_ATTACK_PWRA_THROW_R:
            if (pp->weaphold_node != 0 &&
                (pp->char_type & 3) != 2 && pp->char_type != 3) {
                MBTreeSetFlags(pp->weaphold_node, 2, 0);
            }
            break;
        case P_USE_MAGIC:
            pp->act_bits |= 0x10000;
            pp->attack_btn_hit = 0;
            break;
        case P_MAGIC_RELEASE:
            pp->act_bits |= 0x20000;
            pp->attack_btn_hit = 0;
            break;
        case P_THROW_MAGIC:
            pp->act_bits |= 0x10000;
            pp->attack_btn_hit = 0;
            pp->throw_str = 0;
            break;
        case P_THROW_MAGIC_RELEASE:
            pp->act_bits |= 0x40000;
            pp->attack_btn_hit = 0;
            break;
        case P_BREATHE:
            pp->act_bits |= 0x1000000;
            pp->attack_btn_hit = 0;
            break;
        case P_HAMMER_R:
            pp->act_bits |= 0x2000000;
            pp->attack_btn_hit = 0;
            break;
        case P_VICTORY:
            pp->hud_flags |= 0x800;
            /* fallthrough */
        case P_ACTION_DEATH:
        case P_FALL_DOWN:
        case P_GET_UP:
        case P_FALL_DOWN_FWD:
        case P_GET_UP_FWD:
        case P_WHIRLWIND:
            pp->hud_flags |= 2;
            break;
        case P_DEFEND1:
            pp->hud_flags |= 0x100;
            break;
        case P_DEFENDL:
        case P_DEFENDR:
        case P_DEFENDB:
        case P_DEFENDF:
        case P_DEFEND2:
            pp->hud_flags |= 0x200;
            break;
        case P_STRAFE_WLKF:
        case P_STRAFE_WLKF2:
        case P_STRAFE_WLKB:
        case P_STRAFE_WLKB2:
        case P_STRAFE_WLKL:
        case P_STRAFE_WLKL2:
        case P_STRAFE_WLKR:
        case P_STRAFE_WLKR2:
            pp->hud_flags |= 0x4000;
            break;
        case P_STRAFE_ATKF:
        case P_STRAFE_ATKF2:
        case P_STRAFE_ATKB:
        case P_STRAFE_ATKB2:
        case P_STRAFE_ATKL:
        case P_STRAFE_ATKL2:
        case P_STRAFE_ATKR:
        case P_STRAFE_ATKR2:
            pp->hud_flags |= 0x8000;
            pp->act_bits |= 1;
            pp->attack_btn_hit = 0;
            break;
        case P_SHOVE:
            pp->hud_flags |= 0x400;
            pp->attack_btn_hit = 0;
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
            pp->attack_btn_hit = 0;
            break;
        }
    }

    /* per-action move / turn scales */
    pp->kb_mul = 1.0f;
    pp->joy_mul = 1.0f;
    if (cur >= P_ATTACK_SLOW && cur < P_LAST_ATTACK) {
        if (cur >= P_SSHOT) {
            pp->speed_mul = 0.0f;
            pp->turn_mul = 0.5f;
            pp->kb_mul = 0.0f;
        } else if (cur >= P_FIREL) {
            pp->speed_mul = 0.25f;
            pp->turn_mul = 1.0f;
        } else if (cur >= P_THROW_STEP) {
            pp->speed_mul = 1.0f;
            pp->turn_mul = 1.0f;
        } else if (cur >= P_ATTACK_PWRA_THROW) {
            pp->speed_mul = 0.25f;
            pp->turn_mul = 1.0f;
        } else if (cur >= P_THROW) {
            pp->speed_mul = 0.0f;
            pp->turn_mul = 0.5f;
        } else if (cur >= P_COMBO_ACTIVE1) {
            pp->speed_mul = 0.0f;
            pp->turn_mul = 0.0f;
            pp->kb_mul = 0.0f;
        } else if (cur >= P_ATTACK_PWRC) {
            if (pp->char_type == 6 && atree->frame > 11.0f) {
                pp->turn_mul = 0.0f;
                pp->speed_mul = 0.0f;
            } else {
                pp->turn_mul = 0.25f;
                pp->speed_mul = 0.0f;
            }
            pp->kb_mul = 0.0f;
        } else if (cur >= P_ATTACK_PWRB) {
            pp->speed_mul = 0.0f;
            pp->turn_mul = 1.0f;
            pp->kb_mul = 0.0f;
        } else if (cur >= P_ATTACK_PWRA_LOW) {
            pp->turn_mul = 1.0f;
            pp->speed_mul = 0.25f;
            pp->kb_mul = 0.0f;
        } else if (cur >= P_ATTACK_LOW) {
            pp->speed_mul = 1.0f;
            pp->turn_mul = 1.0f;
        } else if (cur >= P_STRAFE_ATKF) {
            pp->speed_mul = 0.667f;
            pp->turn_mul = 1.0f;
        } else if (cur >= P_ATTACK_STEP) {
            pp->speed_mul = 1.0f;
            pp->turn_mul = 0.25f;
        } else if (cur >= P_ATTACK_360) {
            pp->speed_mul = 0.5f;
            pp->turn_mul = 1.0f;
        } else if (cur >= P_ATTACK_180) {
            pp->speed_mul = 1.0f;
            pp->turn_mul = 1.0f;
        } else if (cur >= P_ATTACK_RIGHT) {
            pp->speed_mul = 1.0f;
            pp->turn_mul = 1.0f;
        } else if (cur >= P_ATTACK_QUICK) {
            pp->speed_mul = 0.25f;
            pp->turn_mul = 0.0f;
        } else if (cur == P_ATTACK_PWRA_MED) {
            if (pp->char_type == 7 || pp->char_type == 6) {
                pp->speed_mul = 0.0f;
                pp->turn_mul = 0.0f;
            } else if ((u32)(pp->char_type - 2) <= 1) {
                pp->speed_mul = 0.25f;
                pp->turn_mul = 1.0f;
            } else {
                pp->speed_mul = 0.5f;
                pp->turn_mul = 1.0f;
            }
            pp->kb_mul = 0.0f;
        } else if (cur >= P_ATTACK_PWRA_CLOSE) {
            if (pp->char_type == 5 || pp->char_type == 6) {
                pp->speed_mul = 0.0f;
                pp->turn_mul = 0.0f;
            } else if (pp->char_type == 2) {
                pp->speed_mul = 0.25f;
                pp->turn_mul = 1.0f;
            } else {
                pp->speed_mul = 0.5f;
                pp->turn_mul = 1.0f;
            }
            pp->kb_mul = 0.0f;
        } else {
            pp->speed_mul = 0.0f;
            pp->turn_mul = 1.0f;
        }
    } else {
        if (cur == P_STUCK) {
            pp->speed_mul = 0.4f;
            pp->turn_mul = 0.5f;
        } else if ((u32)(cur - P_RUN) <= 1 || cur == P_SHIELD_RUN) {
            pp->speed_mul = 1.3f;
            pp->turn_mul = 1.0f;
        } else if (cur == P_COMBO_DWF2) {
            pp->speed_mul = 1.5f;
            pp->turn_mul = 0.5f;
        } else if (cur == P_SHOVE) {
            pp->speed_mul = 1.5f;
            pp->turn_mul = 1.0f;
        } else if (cur >= P_DEFEND1 && cur <= P_DEFENDF) {
            pp->speed_mul = 0.0f;
            pp->turn_mul = 0.0f;
        } else if (cur >= P_STRAFE_WLKF && cur <= P_STRAFE_WLKR2) {
            pp->speed_mul = 0.667f;
            pp->turn_mul = 1.0f;
        } else if (cur == P_VICTORY) {
            pp->speed_mul = 1.0f;
            pp->turn_mul = 1.0f;
        } else if (cur > P_LAST_ATTACK) {
            pp->joy_mul = 0.0f;
            pp->speed_mul = 1.0f;
            pp->turn_mul = 1.0f;
        } else {
            pp->speed_mul = 1.0f;
            pp->turn_mul = 1.0f;
        }
    }

    if ((AuxLevels & 1) != 0 &&
        (AuxLevels & 8) != 0 && pp->index == 0) {
        xyprintf(1, 0x1C,
                         "ACTION:%s NEXT:%s D:%s INT:%d RPT:%d DIDT:%d",
                         action_names[cur], action_names[nextaction],
                         action_names[daction], interrupt, didtrans, adv);
        xyprintf(1, 0x1D, "  SEQ:%s  frame:%.1f/%d      ",
                         atree->seqheader[atree->animseq].name,
                         atree->frame, (s32)atree->numframes);
    }

    if (adv != 0) {
        pp->action = nextaction;
    } else {
        pp->action = cur;
    }
}

s32 PlayerAttackType(s32 action) {
    if ((action >= 0x20) && (action < 0x72)) {
        if (action < 0x27) {
            return 2;
        }
        if (action < 0x2C) {
            return 3;
        }
        if (action < 0x3C) {
            return 4;
        }
        if (action < 0x3E) {
            return 5;
        }
        if (action < 0x47) {
            return 6;
        }
        if (action < 0x4F) {
            return 7;
        }
        if (action < 0x56) {
            return 8;
        }
        if (action < 0x58) {
            return 0xB;
        }
        if (action < 0x5B) {
            return 0xC;
        }
        if (action < 0x63) {
            return 9;
        }
        if (action < 0x6B) {
            return 0xA;
        }
        return 0xB;
    }
    if ((action >= 0x88) && (action <= 0x93)) {
        return 0xC;
    }
    if ((action >= 0x77) && (action <= 0x79)) {
        return 1;
    }
    if ((action >= 4) && (action <= 7)) {
        return 1;
    }
    if (action == 8) {
        return 1;
    }
    return 0;
}

void InitActions(struct atree *atree, ACTIONANIM *actions, char **actiondesc) {
    s32 i;
    s32 idx;

    for (i = 0; actiondesc[i] != NULL; i++) {
        if (atree != NULL) {
            idx = AtreeFindSeq(atree, actiondesc[i]);
        } else {
            idx = -1;
        }
        actions[i].animidx = idx;
        if (idx >= 0) {
            actions[i].nframes = atree->animinfo.seqheader[idx].numframes;
        } else {
            actions[i].nframes = 0;
        }
    }
}

void RequestEnemyAction(Enemy *ep, s32 act) {
    if (act >= 12 && act <= 20 && ep->idle_secs > 0.0f) {
        return;
    }
    if (act >= 24 && act <= 26 && ep->idle_secs > 0.0f) {
        return;
    }
    if (e_actpri[ep->daction] < e_actpri[act]) {
        ep->daction = act;
    }
}
