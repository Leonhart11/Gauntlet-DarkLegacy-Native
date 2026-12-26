/* Player motion and collision: Xbox PMOTION.OBJ. Between player.c and psfx.c
 * in link order (splits.txt): .text 0x8008091C..0x80089120, extab
 * 0x80006B30..0x80006BE8, extabindex 0x8000A918..0x8000AA2C.
 * Emitted in reverse of the Xbox order. Xbox PlayerGetTarget, PlayerDamageEnemy,
 * PlayerDamageItem, PlayerDamagePlayer, PlayerKnockback, PlayerWorldDamage,
 * GetAttackDir, ModifyPlayerDpos ... DoPlayerStart, try_location take the
 * same slots here (bodies: enemy/critter, Item, nearest-player and
 * world-object damage; the level-intro start action player.c calls). */
#include "common.h"
#ifdef PLATFORM_PC
#include "types.h"
extern s32 pc_mouse_aimed[MAX_PLAYERS];
extern f32 pc_mouse_world_yaw[MAX_PLAYERS];
#endif
#include "code/game/pmotion.h"
#ifdef PLATFORM_PC
#include "../../../port/host/coop.h"
#endif
#include "code/game/items.h"
#include "code/game/worldcol.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_util.h"
#include "code/mb/mb_window.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_particle.h"
#include "code/game/action.h"
#include "code/game/atree.h"
#include "code/game/sounds.h"
#include "code/game/glue.h"
#include "code/game/dyngrid.h"
#include "code/game/world.h"
#include "code/game/tower.h"
#include "code/game/camera.h"
#include "code/game/gauntworld.h"
#include "code/game/psfx.h"
#include "code/game/clock.h"
#include "code/game/combat.h"
#include "code/game/boss.h"
#include "code/game/bosscam.h"
#include "code/game/tutorial.h"
#include "code/game/options.h"
#include "code/game/auxscreen.h"
#include "code/game/gamemain.h"


#include "code/game/gamedefs.h"
#include "code/game/controls.h"
#include "code/game/player.h"

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif
#include "code/game/critter.h"
#include "game/mbobject.h"
#include "code/game/enemy.h"
#include "code/game/sfx.h"
#ifdef PLATFORM_PC
#include "../../../port/host/party.h"
#include "../../../port/host/net_game.h"
#endif
#include "game/libc.h"

/* Collision scratch, .bss 0x80282850 (0x60 bytes, player_floor_col at +0x18);
 * wall_collp, wall_normal and wall_colobj are Xbox PMOTION.OBJ names.
 * PlayerCollideWalls stores the wall hit point, normal and object;
 * PlayerMotion and PlayerCollideFloor read them. player_floor_col is the FloorCollide
 * result record of get_player_pos, PlayerMotion and PlayerCollideFloor. */
static f32 wall_collp[3];
static f32 wall_normal[3];
static worldcol player_floor_col;
static void* wall_colobj;
static f32 startxz[4][2] = {
    { 2.0f, 0.0f }, { -1.0f, 0.0f }, { 3.0f, 2.0f }, { -2.0f, 2.0f },
};
/* Per-player slot offsets: get_player_pos places player n next to player i at
 * (0.5 + col_radius) * (slot[n] - slot[i]), rotated by StartTransmitter's yaw. */
static f32 new_offset_start[MAX_PLAYERS][2] = {
    { 0.0f, 0.0f }, { 0.0f, 2.0f }, { -2.0f, 2.0f }, { -2.0f, 0.0f },
#ifdef PLATFORM_PC
    { 2.0f, 0.0f }, { 2.0f, 2.0f }, { 0.0f, -2.0f }, { -2.0f, -2.0f },
#endif
};
/* The 16 candidate offsets get_player_pos tries around a partner and around the
 * level's default start. */
static f32 new_offset[16][2] = {
    { -2.0f, -2.0f }, { -2.0f, 0.0f }, { -2.0f, 2.0f }, { 0.0f, -2.0f },
    { 0.0f, 2.0f },   { 2.0f, -2.0f }, { 2.0f, 0.0f },  { 2.0f, 2.0f },
    { -2.0f, -1.0f }, { -2.0f, 1.0f }, { -1.0f, -2.0f }, { -1.0f, 2.0f },
    { 1.0f, -2.0f },  { 1.0f, 2.0f },  { 2.0f, -1.0f }, { 2.0f, 1.0f },
};

/* Xbox ML_FMATH sinfyb/cosfyb (0xD bytes each, no GC symbol: inlined). */
static inline f32 sinfyb(f32 angle)
{
    return sin(angle);
}

static inline f32 cosfyb(f32 angle)
{
    return cos(angle);
}

/* Floor object and height (mtx[3][1]) in water_col after
 * PlayerCollideFloor's first FloorCollide probe; PlayerMotion and newcam.c read
 * them. */
worldobj* player_water_wobj;
f32 player_water_y;


static inline f32 fabsf_param(f32 x) {
    *(u32*)&x &= 0x7FFFFFFF;
    return x;
}



s32 try_location(Player *pp, Player* new_plyr, f32* tpos, f32* altpos,
                 s32* foundalt, s32 floor);
#ifdef PLATFORM_PC
static s32 pc_off_screen;   /* try_location: a place the camera does not show is good too */
#endif
static inline s32 test_location(f32 *pos, f32 radius) {
    f32 y = FloorPos(pos, 1, WldBtm, radius);

    if (floor_col.wobj == NULL) {
        return 0;
    }
    if (fabsf_param(y - pos[1]) > 3.0) {
        return 0;
    }
    pos[1] = y;
    return 1;
}

#ifdef PLATFORM_PC
/* online: hero num stands beside `at`, where hero `other` of another PC is (or will be); on `at` itself when there is no room */
void pc_place_beside(int num, int other, const f32* at) {
    Player* p = &players[num];
    f32 rad = 0.5 + p->col_radius;
    f32 from[3], to[3], pos[3];
    s32 i;
    from[0] = at[0];
    from[1] = at[1] + p->anchor_fwd[1];
    from[2] = at[2];
    for (i = -1; i < 16; i++) {
        s32 k = (num * 2 + i) & 15;
        pos[0] = at[0] + rad * (i < 0 ? new_offset_start[num][0] - new_offset_start[other][0] : new_offset[k][0]);
        pos[1] = at[1];
        pos[2] = at[2] + rad * (i < 0 ? new_offset_start[num][1] - new_offset_start[other][1] : new_offset[k][1]);
        if (!test_location(pos, 0.5 * rad)) {
            continue;
        }
        to[0] = pos[0];
        to[1] = pos[1] + p->anchor_fwd[1];
        to[2] = pos[2];
        if (PlayerWallCollide(from, to, NULL, 1.0f) == NULL) {
            break;
        }
    }
    if (i == 16) {
        pos[0] = at[0];
        pos[1] = at[1];
        pos[2] = at[2];
    }
    p->pos[0] = pos[0];
    p->pos[1] = pos[1];
    p->pos[2] = pos[2];
    p->floor_base = pos[1];
}
#endif

#ifdef PLATFORM_PC
/* spectate.c: as get_player_pos places a hero who joins, but beside this one, in view or not, and no enemy is struck down for it */
int pc_place_with(int num, int with) {
    Player *p = &players[num], *other = &players[with];
    f32 at[3], tpos[3], altpos[3], rad = 0.5 + other->col_radius;
    s32 foundalt = -1, k, ok = 0, first = RandInt(16);
    at[0] = other->pos[0];
    at[1] = other->pos[1];
    at[2] = other->pos[2];
    other->floor_wobj = FloorCollide(at, &player_floor_col, 1, 1, 0.5f, 4.0f, (-10.0f));
    other->floor_surf = player_floor_col.wobj != NULL ? player_floor_col.wobj->flags : 0;
    other->floor_base = player_floor_col.mat[3][1];
    CopyMat3(other->mat, p->mat);
    p->angles[0] = other->angles[0];
    p->angles[1] = other->angles[1];
    p->angles[2] = other->angles[2];
    p->move_yaw = p->angles[1];
    pc_off_screen = 1;
    for (k = 0; k < 16 && !ok; k++) {
        tpos[0] = other->effectpos[0] + rad * new_offset[(first + k) & 15][0];
        tpos[1] = other->effectpos[1];
        tpos[2] = other->effectpos[2] + rad * new_offset[(first + k) & 15][1];
        ok = try_location(other, p, tpos, altpos, &foundalt, 1) != 0;   /* sets p->pos */
    }
    pc_off_screen = 0;
    if (!ok) {
        return 0;
    }
    MBNodeSetParent(p->node, other->node->parent);
    p->floor_wobj = other->floor_wobj;
    p->floor_base = p->pos[1];
    return 1;
}

/* 0x1000: a part of the level that moves, now or at times */
int pc_on_firm_ground(int num) {
    f32 at[3];
    worldcol below;
    worldobj* w;
    at[0] = players[num].pos[0];
    at[1] = players[num].pos[1];
    at[2] = players[num].pos[2];
    memset(&below, 0, sizeof below);
    w = FloorCollide(at, &below, 1, 1, 0.5f, 2.0f, -2.0f);
    return w != NULL && !((w->flags | (w->parent != NULL ? w->parent->flags : 0)) & 0x1000);
}
#endif

/* Place player playerIdx (state 1 or 4). In MG_ROUND_START or during the level
 * intro, first next to the first earlier active player without hud_flags 0x20,
 * at the new_offset_start spacing (mode 2 accepts that spot even if
 * try_location fails; mode 1 skips straight to the default start). Otherwise
 * try the 16 new_offset spots around each other player (state 1, 4 or 8) from
 * a random start. If none fits but a partner exists, take the partner's
 * matrix, and either try_location's blocked spot (killing the critter or enemy
 * there) or the partner's position. With no partner, use the level's default
 * start: PlayerStartPos if its floor is within 3 units, else the first
 * new_offset spot around it that is, else PlayerInitStartPos[0]. */
void get_player_pos(s32 num, s32 start_mode) {
    f32 ppos[3];
    f32 tpos[3];
    f32 altpos[3];
    f32 sincos[2];
    f32 rad; /* both radii; declared in the second block it fails the build */
    u8 unused_74[4];
    f32 mat[16];
    s32 foundalt = -1;
    f32 offset[2];
    s32 i;
    s32 n;
    Player* p;
    s32 partner = -1;
    s32 found = -1;
    Player* other;
    f32 ang;
    f32 y;
    f64 halfR;
    s32 ok;
    s32 rand4;
    s32 k;
    Player* plist;

    if (CurWorld < 0) {
        return;
    }
    p = &players[num];
    p->floor_wobj = NULL;
    if (p->state != 1 && p->state != 4) {
        return;
    }
    GetObjWorldMat((OBJGRP*)p->mat, p->anchor_fwd, p->anchor_pos);
    rand4 = RandInt(MAX_PLAYERS);

    if (game_mode == MG_ROUND_START || start_of_stage != 0) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (i >= num) {
                break;
            }
            other = &players[i];
            if (other->state == 1 || other->state == 4) {
                if ((other->hud_flags & 0x20) == 0) {
                    break;
                }
            }
        }
        if (start_mode == 1) {
            found = -2;
        }
        if (i != num && i < MAX_PLAYERS) {
            Player* o = &players[i];
            o->floor_base = o->pos[1];
            CopyMat4(o->mat, p->mat);
            p->angles[0] = o->angles[0];
            p->angles[1] = o->angles[1];
            p->angles[2] = o->angles[2];
            rad = 0.5 + o->col_radius;
            tpos[0] = o->effectpos[0];
            tpos[1] = o->effectpos[1];
            tpos[2] = o->effectpos[2];
            offset[0] = rad * (new_offset_start[num][0] - new_offset_start[i][0]);
            offset[1] = rad * (new_offset_start[num][1] - new_offset_start[i][1]);
            ang = StartTransmitter != NULL ? StartTransmitter->pyr[1] : 0.0;
            sincos[0] = sin(ang);
            sincos[1] = cos(ang);
            tpos[0] += offset[0] * sincos[1] + offset[1] * sincos[0];
            sincos[1] = cos(ang);
            sincos[0] = sin(ang);
            tpos[2] += -offset[0] * sincos[0] + offset[1] * sincos[1];
            if (try_location(o, p, tpos, altpos, &foundalt, 1) != 0) {
                found = i;
            } else if (start_mode == 2) {
                CopyMat4(o->mat, p->mat);
                found = i;
            }
        }
    }

    if (found == -1) {
        plist = players;
        for (n = 0; n < MAX_PLAYERS; n++) {
            i = (rand4 + n) % MAX_PLAYERS;
            if (i == num) {
                continue;
            }
            other = &plist[i];
            if (other->state != 1 && other->state != 4 && other->state != 8) {
                continue;
            }
            if (other->node == NULL) {
                continue;
            }
            partner = i;
            if ((other->hud_flags & 0x20) != 0) {
                ppos[0] = other->saved_pos[0];
                ppos[1] = other->saved_pos[1];
                ppos[2] = other->saved_pos[2];
            } else {
                ppos[0] = other->pos[0];
                ppos[1] = other->pos[1];
                ppos[2] = other->pos[2];
            }
            other->floor_wobj = FloorCollide(ppos, &player_floor_col, 1, 1,
                0.5f, 4.0f, (-10.0f));
            other->floor_surf = (player_floor_col.wobj != NULL)
                                         ? player_floor_col.wobj->flags
                                         : 0;
            other->floor_base = player_floor_col.mat[3][1];
            CopyMat3(other->mat, p->mat);
            p->pos[0] = ppos[0];
            p->pos[1] = ppos[1];
            p->pos[2] = ppos[2];
            p->angles[0] = other->angles[0];
            p->angles[1] = other->angles[1];
            p->angles[2] = other->angles[2];
            rad = 0.5 + other->col_radius;
            k = 0;
            do {
                tpos[0] = other->effectpos[0];
                tpos[1] = other->effectpos[1];
                tpos[2] = other->effectpos[2];
                tpos[0] += rad * new_offset[k][0];
                tpos[2] += rad * new_offset[k][1];
                if (try_location(other, p, tpos, altpos, &foundalt, 1) != 0) {
                    found = i;
                    break;
                }
                k++;
            } while (k < 16);
            if (found >= 0) {
                MBNodeSetParent(p->node, other->node->parent);
                p->floor_wobj = other->floor_wobj;
                break;
            }
        }
    }

    if (found < 0) {
        if (partner >= 0) {
            other = &players[partner];
            CopyMat4(other->mat, p->mat);
            p->angles[0] = other->angles[0];
            p->angles[1] = other->angles[1];
            p->angles[2] = other->angles[2];
            if (foundalt >= 0) {
                p->pos[0] = altpos[0];
                p->pos[1] = altpos[1];
                p->pos[2] = altpos[2];
                if (foundalt >= 0x10000) {
                    CritterDamage(&CritterInsts[foundalt & 0xFFFF],
                                  99999.0f, -2, 0, NULL, NULL, 1);
                } else {
                    damage_enemy(&enemies[foundalt],
                                 9999.0f, -2, 0, NULL, NULL, 1);
                }
            } else {
                p->floor_base = FloorPos(p->pos, 1, p->pos[1], 0.5f);
                p->pos[1] = p->floor_base;
                MBNodeSetParent(p->node, other->node->parent);
                p->floor_wobj = other->floor_wobj;
                Errorf("Can't find start near other player");
            }
        } else {
            f32 rad;
            CopyMat4((f32*)unitmat, mat);
            ang = PlayerStartYaw;
            YawMat3(mat, ang);
            rad = 0.5 + p->col_radius;
            tpos[0] = PlayerStartPos[0];
            tpos[1] = PlayerStartPos[1];
            tpos[2] = PlayerStartPos[2];
            halfR = 0.5 * rad;
#ifdef PLATFORM_PC
            if (num != 0 && net_on()) {
                /* the first hero of another PC, before the others are seen here: the place beside the start that this
                 * slot has when all play on one PC, so that nobody stands inside somebody else */
                f32 from[3], to[3];
                offset[0] = rad * new_offset_start[num][0];
                offset[1] = rad * new_offset_start[num][1];
                tpos[0] += offset[0] * cos(ang) + offset[1] * sin(ang);
                tpos[2] += -offset[0] * sin(ang) + offset[1] * cos(ang);
                ok = test_location(tpos, halfR);
                if (ok != 0) {
                    from[0] = PlayerStartPos[0];
                    from[1] = PlayerStartPos[1] + p->anchor_fwd[1];
                    from[2] = PlayerStartPos[2];
                    to[0] = tpos[0];
                    to[1] = tpos[1] + p->anchor_fwd[1];
                    to[2] = tpos[2];
                    if (PlayerWallCollide(from, to, NULL, 1.0f) != NULL) {
                        ok = 0;
                    }
                }
                if (ok == 0) {
                    tpos[0] = PlayerStartPos[0];
                    tpos[1] = PlayerStartPos[1];
                    tpos[2] = PlayerStartPos[2];
                }
            } else {
                ok = 0;
            }
            if (ok == 0)
#endif
            ok = test_location(tpos, halfR);
            i = 0;
            do {
                if (ok != 0) {
                    break;
                }
                tpos[0] = PlayerStartPos[0];
                tpos[1] = PlayerStartPos[1];
                tpos[2] = PlayerStartPos[2];
                tpos[0] += rad * new_offset[i][0];
                tpos[2] += rad * new_offset[i][1];
                ok = test_location(tpos, halfR);
                i++;
            } while (i < 16);
            if (ok == 0) {
                tpos[0] = PlayerInitStartPos[0][0];
                tpos[1] = PlayerInitStartPos[0][1];
                tpos[2] = PlayerInitStartPos[0][2];
            }
            mat[12] = tpos[0];
            mat[13] = tpos[1];
            mat[14] = tpos[2];
            y = FloorPos(&mat[12], 1, tpos[1], 0.5f);
            mat[13] = y;
            p->floor_base = y;
            CopyMat4(mat, p->mat);
            p->angles[0] = 0.0f;
            p->angles[1] = PlayerStartYaw;
            p->angles[2] = 0.0f;
        }
    } else {
        if (game_mode == MG_ROUND_START) {
            CopyMat4((f32*)unitmat, mat);
            ang = PlayerStartYaw;
            YawMat3(mat, ang);
            CopyMat3(mat, p->mat);
            p->angles[0] = 0.0f;
            p->angles[1] = PlayerStartYaw;
            p->angles[2] = 0.0f;
        }
    }

    p->pmotion = 0;
    UpdatePlayerWorldMat(p, 0);
}
s32 PlayerCollideEnemies(Player* pp, f32* ppos, f32* npos, f32* colp, f32 prad,
                       f32 phheight);




static inline s32 PlayerMotion_SfxIndex(Player* p) {
    Player* other = p->grab_partner;
    s32 sfx;

    if (other != NULL) {
        sfx = *(s16*)(((u8 *)PlayerData[other->index]) + offsetof(plyr_data, combohit));
    } else {
        sfx = -1;
    }
    return sfx;
}









static inline f32 fabsf_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

s32 try_location(Player *pp, Player *new_plyr, f32 *tpos, f32 *altpos, s32 *foundalt, s32 floor) {
    f32 x;
    f32 y;
    f32 dy;
    f32 d;
    f32 ppos[3];
    f32 colp[3];
    worldobj *obj;
    s32 res;
    f32 prad;
    f32 phheight;
    s32 mask;

    mask = pp->floor_surf & 0x38;
    prad = new_plyr->col_radius;
    phheight = new_plyr->col_height;
    ppos[0] = pp->effectpos[0];
    ppos[1] = pp->effectpos[1];
    ppos[2] = pp->effectpos[2];
    if (floor) {
        y = FloorPos(tpos, 1, WldBtm, 0.5 * prad);
        if (floor_col.wobj == NULL) {
            return 0;
        }
        obj = pp->floor_wobj;
        if (obj != NULL && (obj->flags & 0x1000) && obj != floor_col.wobj) {
            return 0;
        }
        dy = y - pp->floor_base;
        d = fabsf_inline(dy);
        if (d > 6.0 || (d > 3.0 && mask == 0)) {
            return 0;
        }
        tpos[1] = y;
    } else {
        tpos[1] = pp->floor_base;
    }
    new_plyr->pos[0] = tpos[0];
    new_plyr->pos[1] = tpos[1];
    new_plyr->pos[2] = tpos[2];
    UpdateObjOffsets((OBJGRP*)new_plyr->mat, new_plyr->anchor_fwd, new_plyr->anchor_pos);
#ifdef PLATFORM_PC
    if (!pc_off_screen)
#endif
    if (game_mode != 0x400C && LockCamReq == 0 && BossCameraMode == 0) {
        get_screen_pos(0, &x, &y, new_plyr->col_pos);
        if (x < (f32)(LLIM + 0x1E) || x > (f32)(RLIM - 0x1E) ||
            y > (f32)(ULIM - 0x14) || y < (f32)(DLIM + 0x28)) {
            return 0;
        }
    }
    tpos[1] += new_plyr->anchor_fwd[1];
    if (PlayerWallCollide(ppos, tpos, NULL, 1.0f) != NULL) {
        return 0;
    }
    if (PlayerCollidePlayers(new_plyr, tpos, tpos, colp, 1, prad, phheight) >= 0) {
        return 0;
    }
    new_plyr->collision_item = ItemCollide(ppos, tpos, NULL, 0, prad);
    if (new_plyr->collision_item != NULL && PlayerItemCollision(new_plyr, new_plyr->collision_item) != 0) {
        return 0;
    }
    res = PlayerCollideEnemies(new_plyr, tpos, tpos, colp, prad, phheight);
    if (res >= 0) {
        altpos[0] = tpos[0];
        altpos[1] = tpos[1];
        altpos[2] = tpos[2];
        *foundalt = res;
        return 0;
    }
    return 1;
}

static inline void *playerNode(Player *obj) {
    void *p = obj->node;
    return p;
}

static inline void *playerShadow(Player *obj) {
    void *p = obj->shadow;
    return p;
}

static inline void PlayerClearNodeFlags(Player *obj, s32 a, s32 b) {
    void *p;
    MBTreeClearFlags(playerNode(obj), a, b);
    p = playerShadow(obj);
    if (p != NULL) {
        MBTreeClearFlags(p, a, b);
    }
}

static inline void PlayerSetNodeFlags(Player *obj, s32 a, s32 b) {
    void *p;
    MBTreeSetFlags(playerNode(obj), a, b);
    p = playerShadow(obj);
    if (p != NULL) {
        MBTreeSetFlags(p, a, b);
    }
}

void DoPlayerStart(Player *pp) {
    if (start_of_stage >= 2) {
        PlayerClearNodeFlags(pp, 2, 0);
        if (pp->action == 0x7C) {
            pp->hud_flags |= 0x1000;
        }
        if (!(pp->hud_flags & 0x1000)) {
            pp->daction = 0x7C;
        } else {
            pp->daction = 0;
        }
    } else {
        pp->daction = 0;
        PlayerSetNodeFlags(pp, 2, 0);
    }
    DoPlayerAction(pp);
}


#include "game/mbobject.h"




static inline f32 fabsf_(f32 x) {
    *(u32*)&x &= 0x7FFFFFFF;
    return x;
}





static inline f32 PlayerMotion_WrapAngle(f32 angle) {
    return (f32)((angle > 3.141592654)  ? angle - 6.283185308
                 : (angle <= (-3.141592654)) ? 6.283185308 + angle
                                           : angle);
}

static inline s32 PlayerMotion_FpClassify(f32 value) {
    const s32 expMask = 0x7F800000;
    const s32 mantissaMask = 0x007FFFFF;

    switch ((*(s32*)&value) & expMask) {
    case 0x7F800000:
        if (((*(s32*)&value) & mantissaMask) != 0) {
            return 1;
        } else {
            return 2;
        }
    case 0:
        if (((*(s32*)&value) & mantissaMask) != 0) {
            return 5;
        } else {
            return 3;
        }
    default:
        return 4;
    }
}

static inline f32 atan2_inline(f32 x, f32 z) {
    return atan2(x, z);
}
#define WRAPM(angle) ((f32)(((angle) > 3.141592654) ? (angle) - 6.283185308 : ((angle) <= (-3.141592654)) ? 6.283185308 + (angle) : (angle)))
typedef struct PMVec { f32 x, y, z; } PMVec;
static inline f32 Dot2D(f32 ax, f32 az, f32 bx, f32 bz) {
    return ax * bx + az * bz;
}
static inline void PlayerFacePlayer(Player* p, Player* partner) {
    f32 grabDir[3];
    f32 partnerYaw;
    grabDir[0] = p->pos[0] - partner->pos[0];
    grabDir[1] = p->pos[1] - partner->pos[1];
    grabDir[2] = p->pos[2] - partner->pos[2];
    SlowNormalVector(grabDir);
    partnerYaw = PlayerMotion_WrapAngle(
        atan2_inline(grabDir[0], grabDir[2]) + 3.1415927f);
    YawMat3(partner->mat,
            PlayerMotion_WrapAngle(partnerYaw -
               atan2_inline(partner->mat[8], partner->mat[10])));
    partner->move_yaw = partnerYaw;
}

/* Xbox/PS2 PMOTION.OBJ static UpdatePlayerShadow (0xA9, no GC symbol; PDB `(pp, pmat)`; the PS2
 * PlayerMotion calls it three times); inlined. */
static inline void UpdatePlayerShadow(Player *pp, f32 (*pmat)[4]) {
    if (pp->floor_cur > pp->floor_base) {
        pp->shadow->mat[3][0] = pmat[3][0];
        pp->shadow->mat[3][1] = pmat[3][1];
        pp->shadow->mat[3][2] = pmat[3][2];
        pp->shadow->mat[3][1] = (f32)(0.1 + pp->floor_cur);
        MBTreeSetAltTex(pp->shadow, -2, TextureSplash, 1);
        MBTreeClearFlags(pp->shadow, 2, 0);
    } else {
        pp->shadow->mat[3][0] = pmat[3][0];
        pp->shadow->mat[3][1] = pmat[3][1];
        pp->shadow->mat[3][2] = pmat[3][2];
        pp->shadow->mat[3][1] = (f32)(0.1 + pp->floor_base);
        MBTreeSetAltTex(pp->shadow, -1, 0, 1);
        MBTreeClearFlags(pp->shadow, 2, 0);
    }
}

#ifdef PLATFORM_PC
/* A lever on a wall is reached only by the step into that wall. At 30 frames a second a step is long enough; at a higher
 * frame rate the wall stopped the hero just short of the lever. So the switches are felt for as far as a 30 fps step goes. */
static void pc_touch_switches(Player *pp, f32 *ppos, f32 *dpos, f32 rad, f32 hht) {
    f32 to[3];
    f32 longer;
    s32 i;

    if (SPF <= 0.0f || SPF >= 1.0f / 30.0f || (dpos[0] == 0.0f && dpos[2] == 0.0f)) {
        return;
    }
    longer = 1.0f / 30.0f / SPF;
    to[0] = ppos[0] + dpos[0] * longer;
    to[1] = ppos[1] + dpos[1];
    to[2] = ppos[2] + dpos[2] * longer;
    StartItemGrid(to, rad);
    while ((i = NextGridItem()) >= 0) {
        if (Items[i].info->type == 5 && ItemCollSub(&Items[i], ppos, to, NULL, rad, hht) >= 0.0f) {
            PlayerItemCollision(pp, &Items[i]);
        }
    }
}
#endif

/* Per-frame player update, called from do_players: reads the pad
 * (GetPlayerDMotion), collides the move against enemies, players, walls,
 * floor and items, handles transporters and exits, knockback and attack
 * targets, runs the quest_state and act_bits effect triggers, and calls
 * DoPlayerAction. Its three switch jump tables follow new_offset in .data. */
void PlayerMotion(Player* pp) {
    /* The call passes the collision height as a fifth argument (f2) that
     * DoTransporter never reads. Adding that parameter to the definition moves
     * DoTransporter's pos local 4 bytes up its frame, so the call goes through
     * this unprototyped declaration. */
#ifndef PLATFORM_PC /* on the PC the real prototype (pmotion.h) is used: an unprototyped call would pass floats as doubles */
    extern s32 DoTransporter();
#endif
    PLAYERCONTROL* pctl = &PlayerControl[pp->index];
    s32 index;
    OBJGRP *motion;
    f32 prad = pp->col_radius;
    f32 phheight = pp->col_height;
    f32 kbyaw;
    f32 unusedPos[3];
    f32 ppos[3];
    f32 dpos[3];
    f32 unusedDir[3];
    f32 npos[3];
    f32 hit[3];
    f32 facedir[3];
    f32 attdir[3];
    f32 tmat[16];
    int enemyidx = -1;
    s32 unusedItems[2];
    Item* tgtitem;
    Item* titem;
    f32 reflectnorm[3];
    f32 unusedMatrix[16];
    f32 effectVelocity[4];
    f32 pyrvel[3];
    f32 localVector[3];
    f32 missileVelocity[3];
    s32 anim;
    f32 stickAngle;
    s32 dmotion;
    s32 directionKind;
    s32 itemcol;
    s32 floorResult;
    s32 newfloor;
    s32 transporter;
    s32 hitwall;
    s32 closeTarget = 0;
    s32 hitKind = 0;
    s32 bossType;
    f32 pang;
    f32 faceang;
    f32 joymag;
    f32 speedScale;
    f32 moveZ;
    f32 moveX;
    f32 camyaw;
    f32 moveang;
    f32 moveAmount;
    f32 moveLimit;

    index = pp->index;
    tgtitem = NULL;
    anim = pp->action;
    /* pp + 0x14 is pp->mat (Xbox OBJGRP); spelled as a field here or in the
     * three CreateYPRMatrix/MulVecMat4 calls below, registers change. */
    motion = (OBJGRP *)((u8*)pp + offsetof(Player, mat));
    if (CheckMat4(pp->mat) == 0) {
        FatalErrorC("Bad Player Matrix", 0x800000);
        get_player_pos(index, 0);
    }

    pp->hud_flags &= ~1;
#ifdef PLATFORM_PC
    {   /* the camera this hero is seen by (Party Cameras) */
        const f32 *cammat = party_camera(index, MboxWinPtr->worldcammat.mat);
        camyaw = (f32)(atan2_inline(cammat[8], cammat[10]) + 3.141592654);
        net_puppet_camera(index, &camyaw);   /* online: the one on the hero's own PC */
    }
#else
    camyaw = (f32)(atan2_inline(MboxWinPtr->worldcammat.mat[8], MboxWinPtr->worldcammat.mat[10]) + 3.141592654);
#endif
    dmotion = GetPlayerDMotion(pp, camyaw);
    if (dmotion == 15) {
        directionKind = 1;
    } else if (dmotion == 16) {
        directionKind = 2;
    } else {
        directionKind = 0;
    }

    pang = atan2_inline(motion->worldmat[2][0], motion->worldmat[2][2]);
    if (pp->action == 143 && pp->grab_partner != NULL &&
        PlayerControl[pp->grab_partner->index].joymag > 0.0f) {
        PLAYERCONTROL* otherCtl =
            &PlayerControl[pp->grab_partner->index];
        joymag = otherCtl->joymag;
        stickAngle = otherCtl->joyang;
#ifdef PLATFORM_PC
        {   /* online: the rider steers by the picture on their own PC */
            f32 ridercam = camyaw;
            if (net_puppet_camera(pp->grab_partner->index, &ridercam)) {
                stickAngle = PlayerMotion_WrapAngle(stickAngle + ridercam - camyaw);
            }
        }
#endif
    } else if (pp->action == 8) {
        if ((f64)pctl->joymag < 0.25) {
            stickAngle = pp->move_yaw - camyaw;
        } else {
            stickAngle = pctl->joyang;
        }
        joymag = 1.0f;
    } else if (!pctl->joymag && pp->char_type == 0 &&
               (pp->action == 35 || pp->action == 37)) {
        joymag = 0.5f;
        stickAngle = pp->move_yaw - camyaw;
    } else {
        joymag = pctl->joymag;
        stickAngle = pctl->joyang;
    }
    speedScale = joymag * pp->joy_mul;

    if (QuestItemState == 2) {
        dpos[0] = BossCritInst->worldpos[0] - motion->worldmat[3][0];
        dpos[1] = BossCritInst->worldpos[1] - motion->worldmat[3][1];
        dpos[2] = BossCritInst->worldpos[2] - motion->worldmat[3][2];
        { f32 tz_ = dpos[2]; f32 tw_ = atan2(dpos[0], tz_); faceang = tw_; }
        speedScale = 0.0f;
        moveang = faceang;
    } else if ((f64)pctl->firemag > 0.0) {
        faceang = pctl->fireang + camyaw;
#ifdef PLATFORM_PC
        if (pc_mouse_aimed[pp->index & 7]) {
            faceang = pc_mouse_world_yaw[pp->index & 7];   /* straight at the pointer */
        }
#endif
        stickAngle += camyaw;
        moveang = PlayerMotion_WrapAngle(stickAngle);
    } else if ((dmotion >= 2 && dmotion <= 6) ||
               (dmotion >= 9 && dmotion <= 12) ||
               (dmotion >= 17 && dmotion <= 20)) {
        faceang = pp->move_yaw;
        moveang = PlayerMotion_WrapAngle(stickAngle + camyaw);
    } else if ((f64)speedScale > 0.0) {
        {
            f64 a = stickAngle + camyaw;
            f64 w;
            if (a > 3.141592654) {
                w = a - 6.283185308;
            } else if (a <= (-3.141592654)) {
                w = 6.283185308 + a;
            } else {
                w = a;
            }
            faceang = (f32)w;
        }
        moveang = faceang;
    } else {
        moveang = faceang = pp->move_yaw;
        if (anim >= 62 && anim < 79) {
            speedScale = 0.5f;
        }
    }

    if (pp->attack_type >= 11 &&
        (pp->pdamagetype & 0x8000) == 0) {
        dpos[0] = 0.0f;
        dpos[1] = 0.0f;
        dpos[2] = 0.0f;
    } else {
        f32 angle;
        dpos[0] = pp->vel[0] * SPF;
        dpos[1] = pp->vel[1] * SPF;
        dpos[2] = pp->vel[2] * SPF;
        if (dpos[0] * dpos[0] + dpos[1] * dpos[1] +
                dpos[2] * dpos[2] >=
#ifdef PLATFORM_PC
            0.0025f * pc_frames30 * pc_frames30) {   /* a push of 1.5 a second stops the hero's own steps against it */
#else
            0.0025000000000000005) {
#endif
            angle = atan2(dpos[0], dpos[2]) - moveang; angle = PlayerMotion_WrapAngle(angle);
            if ((f64)angle < (-2.0943951026666667) ||
                (f64)angle > 2.0943951026666667) {
                speedScale = 0.0f;
            }
        }
        dpos[0] += pp->light_vec[0] * SPF;
        dpos[2] += pp->light_vec[2] * SPF;
    }

    if (PlayerMotion_FpClassify(dpos[0]) == 1 ||
        PlayerMotion_FpClassify(dpos[1]) == 1 ||
        PlayerMotion_FpClassify(dpos[2]) == 1) {
        dpos[0] = dpos[1] = dpos[2] = pp->light_vec[0] = pp->light_vec[1] =
            pp->light_vec[2] = pp->light_vel[0] = pp->light_vel[1] =
            pp->light_vel[2] = 0.0f;
    }

    moveLimit = (f32)(1.5 *
                      (pp->light_range * SPF));
    if ((pp->pdamagetype & 0x18160) != 0) {
        moveLimit = (f32)(40.0 * SPF);
    }
    if (QuestItemState >= 1 && QuestItemState <= 4 && BossType == 35 &&
        BossActive != 0) {
        moveLimit = 2.0f * SPF;
    }
    dpos[1] = dpos[1] < 0.0f
                  ? 0.0f
                  : (dpos[1] > moveLimit ? moveLimit : dpos[1]);

    if (anim == 137) {
        moveAmount = (f32)(30.0 * SPF);
        dpos[0] = moveAmount * sinfyb(moveang);
        dpos[2] = moveAmount * cosfyb(moveang);
    } else if (dmotion == 29) {
        moveAmount = (f32)(4.0 *
                           (SPF *
                            (pp->light_range * speedScale)));
        dpos[0] = moveAmount * sinfyb(moveang);
        dpos[1] = speedScale
                      ? 0.0
                      : 15.0 * SPF;
        dpos[2] = moveAmount * cosfyb(moveang);
    } else {
        moveAmount = pp->speed_mul *
                     (SPF * (pp->light_range * speedScale));
        dpos[0] += moveAmount * sinfyb(moveang);
        dpos[2] += moveAmount * cosfyb(moveang);
        dpos[0] = dpos[0] < -moveLimit
                      ? -moveLimit
                      : (dpos[0] > moveLimit ? moveLimit : dpos[0]);
        dpos[2] = dpos[2] < -moveLimit
                      ? -moveLimit
                      : (dpos[2] > moveLimit ? moveLimit : dpos[2]);
    }

    if (motion->worldmat[3][1] <= WldBtm) {
        get_player_pos(index, 0);
    }
    if (PlayerMotion_FpClassify(motion->worldmat[2][1]) == 1) {
        FatalErrorC("Bad Player Matrix", 0x800000);
        get_player_pos(index, 0);
    }

    moveX = ((PMVec*)dpos)->x;
    moveZ = ((PMVec*)dpos)->z;
    pp->dpos[0] = dpos[0];
    pp->dpos[1] = dpos[1];
    pp->dpos[2] = dpos[2];
    ppos[0] = pp->effectpos[0];
    ppos[1] = pp->effectpos[1];
    ppos[2] = pp->effectpos[2];

    if ((pp->hud_flags & 0x20) != 0) {
        GetObjWorldMat((OBJGRP*)pp->mat, pp->anchor_fwd,
                    pp->anchor_pos);
        if (skip_wave != 0 &&
            (someone_wants_to_exit != 0 || auto_exit_flag != 0)) {
            pp->state = 4;
            pp->timer_exit = 0;
        }
    } else if (dmotion != 29) {

        npos[0] = ppos[0] + dpos[0];
        npos[1] = ppos[1] + dpos[1];
        npos[2] = ppos[2] + dpos[2];
        pp->special_collision_item = 0;
        newfloor = 0;
#ifdef PLATFORM_PC
        pc_touch_switches(pp, ppos, dpos, prad, phheight);
#endif
        itemcol = PlayerCollideItems(
            pp, ppos, npos, npos, 0, &titem, prad, phheight);
        if (itemcol != 0) {
            Item* object = titem;
            if ((s8)object->armor >= 0 && object->health > 0 &&
                (directionKind != 0 || pp->attack_type != 0)) {
                dpos[0] = 0.0f;
                dpos[2] = 0.0f;
            } else {
                dpos[0] = npos[0] - ppos[0];
                dpos[2] = npos[2] - ppos[2];
            }
            if (anim == 137 || anim == 143) {
                s32 sfx;
                PlayerDamageItem(pp, titem, (f32)(anim == 137 ? 50.0 : 10.0), 32);
                {
                    s32 sfxProbe = PlayerMotion_SfxIndex(pp);
                    sfx = sfxProbe;
                    if (sfxProbe >= 0) {
                        PlyrSfxDoDamage(pp->grab_partner, sfx, (-1.0f), 1.0f, pp, npos);
                    }
                }
                hitKind = 1;
            }
        }

        npos[0] = ppos[0] + dpos[0];
        npos[1] = ppos[1] + dpos[1];
        npos[2] = ppos[2] + dpos[2];
        {
            s32 otherIndex =
#ifdef PLATFORM_PC
                !g_coop.hero_collision ? -1 :
#endif
                PlayerCollidePlayers(pp, ppos, npos, npos, 0, prad, phheight);
            if (otherIndex >= 0 && anim == 137 &&
                pp->grab_partner == &players[otherIndex] &&
                (f64)Time <
                    1.5 + pp->combo_fade) {
                otherIndex = -1;
            }
            if (otherIndex >= 0) {
                Player* op = &players[otherIndex];
                if (op->idle_timer == 0) {
                    if ((op->hud_flags & 4) == 0) {
                        op->light_vel[0] = 0.0f;
                        op->light_vel[1] = 0.0f;
                        op->light_vel[2] = 0.0f;
                    }
#ifdef PLATFORM_PC
                    {   /* the pusher's step, as long as in a GameCube frame */
                        f32 whole = pc_frames30 > 0.01f ? 1.0f / pc_frames30 : 0.0f;
                        op->light_vel[0] += dpos[0] * whole;
                        op->light_vel[1] += dpos[1] * whole;
                        op->light_vel[2] += dpos[2] * whole;
                    }
#else
                    op->light_vel[0] = dpos[0] + op->light_vel[0];
                    op->light_vel[1] = dpos[1] + op->light_vel[1];
                    op->light_vel[2] = dpos[2] + op->light_vel[2];
#endif
                    op->hud_flags = (s16)(op->hud_flags | 4);
                }
                dpos[0] = npos[0] - ppos[0];
                dpos[2] = npos[2] - ppos[2];
                if (anim == 137) {
                    hitKind = 1;
                }
                if (pp->is_it > 60) {
                    It = otherIndex;
                    players[otherIndex].is_it = 1;
                    pp->is_it = 0;
                    NewHelp(50, players[It].index,
                            &players[It].col_pos);
                    AudioItSwap((f32 *)&players[It].col_pos);
                }
            }
        }
        if (pp->is_it != 0) {
            pp->is_it += vb_elapsed;
        }

        ppos[1] += 1.0;
        hitwall = PlayerCollideWalls(prad, pp, ppos, dpos);
        if (hitwall != 0) {
            pp->wall_wobj = (worldobj*)wall_colobj;
            PlayerWorldDamage(pp, (worldobj*)wall_colobj, ppos,
                                 wall_collp);
            if (anim == 137) {
                hitKind = 2;
                reflectnorm[0] = wall_normal[0];
                reflectnorm[1] = 0.0f;
                reflectnorm[2] = wall_normal[2];
            }
        } else {
            pp->wall_wobj = NULL;
        }

        ppos[1] = (f32)((f64)ppos[1] - 1.0);
        floorResult = PlayerCollideFloor(pp, ppos, dpos, hitwall,
                                         prad, phheight);
        if (player_water_wobj != 0) {
            hit[0] = ppos[0];
            hit[1] = ppos[1];
            hit[2] = ppos[2];
            hit[1] = pp->floor_base;
            PlayerWorldDamage(pp, player_water_wobj, ppos, hit);
            pp->floor_cur = player_water_y;
        } else {
            pp->floor_cur = pp->floor_base;
        }
        if (pp->floor_wobj != NULL) {
            PlayerWorldDamage(pp, pp->floor_wobj, ppos,
                                 player_floor_col.mat[3]);
        }
        if ((floorResult >= 1) ||
            (floorResult >= 0 && (pp->floor_wobj == NULL ||
             (((worldobj *)pp->floor_wobj)->flags & 0x1000) == 0)) ||
            (floorResult == -2 && ((uptr)pp->floor_wobj == 0 ||
             (pp->damagetype & 0x8000) != 0))) {
            f32 rise = pp->floor_base - motion->worldmat[3][1];
            if ((f64)rise < (-16.0) * SPF) {
                rise = (f32)((-16.0) * SPF);
            }
            dpos[1] += rise;
        }
        if (floorResult != 1) {
            hitwall = 1;
        }

        if ((pp->pdamagetype & 0x8000) == 0) {
            s32 cameraArg = hitwall != 0 ? 0 : 1;
            s32 camLimit;
#ifdef PLATFORM_PC
            pp->camera_limit = net_remote(index) ? 0 : CameraLimitPlayerDpos(index, dpos, cameraArg);
#else
            pp->camera_limit = CameraLimitPlayerDpos(index, dpos, cameraArg);
#endif
            camLimit = pp->camera_limit;
            if (!(camLimit < 5 || camLimit > 5) && anim == 137) {
                hitKind = 1;
            }
            if (hitwall != 0) {
                pp->camera_limit = -camLimit;
            }
        } else {
            pp->camera_limit = 0;
        }

        if ((f64)dpos[1] > 0.1 * moveAmount) {
            f32 horizontal = fqdist(moveAmount, dpos[1]);
            if ((f64)horizontal > 0.01) {
                f32 scale = moveAmount / horizontal;
                dpos[0] *= scale;
                dpos[2] *= scale;
            }
        }
        if (floorResult > 0) {
            newfloor = PlayerNewFloor(&player_floor_col,
                                          pp, dpos);
        }

        if (newfloor == 0) {
            s32* savedFloor = pp->speech_req;
            s32 collision;
            npos[0] = ppos[0] + dpos[0];
            npos[1] = ppos[1] + dpos[1];
            npos[2] = ppos[2] + dpos[2];
            collision = PlayerCollideItems(
                pp, ppos, npos, hit, 1, &titem,
                (f32)(0.9 * prad), phheight);
            if (collision != 0) {
                collision = 1;
                if (titem->info->type != 7) {
                    f32 dot = Dot2D(titem->objgrp.coll_pos[0] - ppos[0], titem->objgrp.coll_pos[2] - ppos[2], moveX, moveZ);
                    if (dot < 0.0f) {
                        collision = 0;
                    }
                }
            }
            if (collision != 0) {
                if (directionKind == 0 && pp->attack_type == 0 &&
                    pp->camera_limit == 0) {
                    ModifyPlayerDpos(pp, ppos, dpos, npos, hit);
                } else {
                    dpos[0] = 0.0f;
                    dpos[2] = 0.0f;
                }
                if (anim == 137 || anim == 143) {
                    s32 sfx;
                    PlayerDamageItem(pp, titem, (f32)(anim == 137 ? 50.0 : 10.0), 32);
                    {
                        s32 sfxProbe = PlayerMotion_SfxIndex(pp);
                        sfx = sfxProbe;
                        if (sfxProbe >= 0) {
                            PlyrSfxDoDamage(pp->grab_partner, sfx, (-1.0f), 1.0f, pp, npos);
                        }
                    }
                    hitKind = 1;
                }
            }
            if (itemcol != 0) {
                pp->speech_req = savedFloor;
            }
        }

#ifdef PLATFORM_PC
        transporter = net_remote(index) ? 0 : DoTransporter(pp, ppos, dpos, prad);
#else
        transporter = DoTransporter(pp, ppos, dpos, prad, phheight);
#endif
        DoExit(pp);
        if (newfloor == 0 && transporter != 1) {
            s32 otherIndex;
            if (transporter != 0) {
                ppos[0] = pp->effectpos[0] + dpos[0];
                ppos[1] = pp->effectpos[1] + dpos[1];
                ppos[2] = pp->effectpos[2] + dpos[2];
                npos[0] = ppos[0];
                npos[1] = ppos[1];
                npos[2] = ppos[2];
            } else {
                npos[0] = ppos[0] + dpos[0];
                npos[1] = ppos[1] + dpos[1];
                npos[2] = ppos[2] + dpos[2];
            }
            otherIndex =
#ifdef PLATFORM_PC
                !g_coop.hero_collision ? -1 :
#endif
                PlayerCollidePlayers(
                pp, ppos, npos, hit, 1, (f32)(0.9 * prad), phheight);
            if (otherIndex >= 0) {
                if (transporter != 0) {
                    dpos[0] = 0.0f;
                    dpos[1] = 0.0f;
                    dpos[2] = 0.0f;
                } else if (anim == 137) {
                    if ((f64)Time >
                        1.5 + pp->combo_fade) {
                        hitKind = 1;
                        ModifyPlayerDpos(pp, ppos, dpos, npos, hit);
                    }
                } else {
                    ModifyPlayerDpos(pp, ppos, dpos, npos, hit);
                }
                transporter = 0;
            }
        }

        if (newfloor == 0 && transporter != 1) {
            f32 itemRadius = prad;
            s32 critterIndex;
            s32 specialCritter;
            if (anim == 137) {
                itemRadius = 4.0f;
            } else if (anim == 143) {
                itemRadius = 3.0f;
            }
            npos[0] = ppos[0] + dpos[0];
            npos[1] = ppos[1] + dpos[1];
            npos[2] = ppos[2] + dpos[2];
            enemyidx = PlayerCollideEnemies(pp, ppos, npos, hit, itemRadius, phheight);
            if (enemyidx >= 0) {
                specialCritter = 0;
                if (enemyidx >= 0x10000) {
                    critterIndex = enemyidx & 0xFFFF;
                    if (CritterInsts[critterIndex].hdr->desc->etype == 4) {
                        specialCritter = 1;
                    }
                } else {
                    critterIndex = -1;
                }
                if (transporter != 0) {
                    PlayerDamageEnemy(pp, enemyidx, 0, 0, 0,
                                              9999.0f, 0.0f);
                } else if (anim == 8 && specialCritter == 0 &&
                           critterIndex < 0) {
                    dpos[0] *= 0.75;
                    dpos[2] *= 0.75;
                } else if (anim == 137 || anim == 143) {
                    s32 sfx;
                    s32 damaged = PlayerDamageEnemy(
                        pp, enemyidx, 32, hit, 0,
                        (f32)(anim == 137 ? 50.0
                                      : 20.0),
                        1.0f);
                    if (damaged >= 0) {
                        {
                            s32 sfxProbe = PlayerMotion_SfxIndex(pp);
                            sfx = sfxProbe;
                            if (sfxProbe >= 0) {
                                PlyrSfxDoDamage(pp->grab_partner, sfx, (-1.0f), 1.0f, pp, hit);
                            }
                        }
                    }
                    if (specialCritter != 0 || critterIndex >= 0) {
                        dpos[0] = 0.0f;
                        dpos[2] = 0.0f;
                        hitKind = 1;
                    }
                } else if (pctl->autoattack != 0 || hitwall != 0) {
                    dpos[0] = 0.0f;
                    dpos[2] = 0.0f;
                } else {
                    ModifyPlayerDpos(pp, ppos, dpos, npos, hit);
                }
            }
        } else {
            enemyidx = -1;
        }

        if (transporter == 2) {
            pp->floor_base = floor_col.mat[3][1];
            if (player_water_wobj != 0) {
                pp->floor_cur = player_water_y;
            } else {
                pp->floor_cur = pp->floor_base;
            }
        }
    } else {
        pp->floor_wobj = NULL;
        MBNodeSetParent(pp->node, PlayerRootNode);
        pp->hud_flags |= 1;
        pp->floor_base = WldBtm;
        pp->floor_cur = WldBtm;
    }

    *(s32*)&pp->coll_flags = 0;

    {
        f32 targetAngle;
        f32 attdist;
        f32 contactRadius;
        f32 movingBias;
        s32 critterIndex;
        s32 knockback;
        s32 forceState;
        s32 specialCritter;
        Enemy* enemy;

        if ((pp->hud_flags & 0x20) != 0 &&
            (pp->damagetype & 0x4000) == 0) {
            contactRadius = 0.0f;
            movingBias = 0.0f;
            knockback = 0;
            attdist = 999999.0f;
            forceState = 0;
        } else {
            targetAngle = faceang;

            kbyaw = faceang;
#ifdef PLATFORM_PC
            {   /* being pushed back wears off by time, so it goes as far at every frame rate */
                f32 keep = 1.0f - 0.333f * (vb_elapsed_f < 2.0f ? vb_elapsed_f * 0.5f : 1.0f);
                pp->vel[0] *= keep;
                pp->vel[1] *= keep;
                pp->vel[2] *= keep;
            }
#else
            pp->vel[0] = (f32)(0.667 * pp->vel[0]);
            pp->vel[1] = (f32)(0.667 * pp->vel[1]);
            pp->vel[2] = (f32)(0.667 * pp->vel[2]);
#endif
            knockback = PlayerKnockback(pp, &kbyaw, pang);

            if (knockback < 300) {
                if (anim == 131) {
                    knockback = 20;
                } else if (anim == 133) {
                    knockback = 11;
                } else if (knockback < 10 && anim == 130) {
                    knockback = 10;
                } else if (Time < pp->stuntime &&
                           dmotion == 1) {
                    knockback = 100;
                } else if (knockback < 1 && anim == 129) {
                    knockback = 3;
                } else if (knockback < 1 && anim == 127) {
                    knockback = 2;
                }
            }

            contactRadius = prad;
            if (directionKind != 0) {
                movingBias = 1.0f;
            } else {
                movingBias = 0.0f;
            }
            forceState = 0;
            npos[0] = ppos[0] + dpos[0];
            npos[1] = ppos[1] + dpos[1];
            npos[2] = ppos[2] + dpos[2];
            attdist = 999.0f;
            if (knockback >= 2) {
                attdir[0] = motion->worldmat[2][0];
                attdir[1] = motion->worldmat[2][1];
                attdir[2] = motion->worldmat[2][2];
            }

            if (knockback == 300) {
                dmotion = 41;
            } else if (knockback == 301) {
                dmotion = 35;
            } else if (knockback == 200) {
                if (dmotion != 7) {
                    dmotion = 33;
                }
            } else if (knockback == 100) {
                dmotion = 32;
                dpos[0] = 0.0f;
                dpos[1] = 0.0f;
                dpos[2] = 0.0f;
            } else if (knockback == 30 || knockback == 31) {
                faceang = kbyaw;
                dmotion = 37;
            } else if (knockback == 21) {
                faceang = kbyaw;
                dmotion = 35;
            } else if (knockback == 20) {
                faceang = kbyaw;
                dmotion = 36;
            } else if ((u32)(knockback - 10) <= 1) {
                faceang = kbyaw;
                dmotion = 34;
            } else if ((u32)(knockback - 2) <= 1) {
                dpos[0] = 0.0f;
                dpos[1] = 0.0f;
                dpos[2] = 0.0f;
                if (anim != 127 && anim != 129) {
                    dmotion = 31;
                } else {
                    dmotion = 1;
                    knockback = 0;
                }
            } else {
                specialCritter = 0;
                facedir[0] = sinfyb(faceang);
                facedir[1] = 0.0f;
                facedir[2] = cosfyb(faceang);
                tgtitem = pp->collision_item;
                attdist = PlayerGetTarget(pp, npos, facedir, attdir,
                                                 &enemyidx, &tgtitem);
                if (enemyidx >= 0x10000) {
                    critterIndex = enemyidx & 0xFFFF;
                    enemy = NULL;
                } else if (enemyidx >= 0) {
                    enemy = &enemies[enemyidx];
                    critterIndex = -1;
                } else {
                    critterIndex = -1;
                    enemy = NULL;
                }

                if ((pp->hud_flags & 0xC000) != 0 ||
                    (pctl->levels & 0x5000) != 0 ||
                    pctl->autoaim == 0 ||
                    (f64)pctl->firemag > 0.0) {
                    attdir[0] = facedir[0];
                    attdir[2] = facedir[2];
                }
                { f32 tz_ = attdir[2]; targetAngle = atan2(attdir[0], tz_); }
                pp->melee_yaw = targetAngle - pang;
                pp->melee_yaw =
                    WRAPM(pp->melee_yaw);

                if (critterIndex >= 0) {
                    pp->coll_flags |= 0x10;
                    if (CritterInsts[critterIndex].hdr->desc->etype ==
                        4) {
                        specialCritter = 1;
                    }
                } else if (enemy != NULL) {
                    pp->coll_flags |= 0x10;
                    if (((f64)enemy->hht <= 2.0 ||
                         (f64)EnemyShrink < 1.0) &&
                        (f64)attdist < 2.0 + prad) {
                        pp->coll_flags |= 2;
                    }
                } else if (tgtitem != NULL) {
                    pp->coll_flags |= 0x20;
                    if ((f64)*(f32*)(*(u8**)tgtitem + offsetof(iteminfo, info.height)) <= 3.5 &&
                        (f64)attdist < 2.0 + prad) {
                        pp->coll_flags |= 2;
                    }
                }

                if ((AuxLevels & 0x80) != 0) {
                    pp->coll_flags |= 2;
                }

                closeTarget = pp->coll_flags & 2;
#ifdef PLATFORM_PC
                /* aiming with the mouse while walking: the twin-stick moves only throw, so with an enemy as near as a
                   walking hero would swing at (coll_flags below), swing */
                if (pc_mouse_aimed[index & 7] && dmotion >= 17 && dmotion <= 20 && attdist < 3.0f + prad &&
                    (enemyidx >= 0 || tgtitem != NULL)) {
                    dmotion = (pctl->levels & 0x400) ? 16 : 15;
                    movingBias = 1.0f;
                }
#endif
                if ((pp->shield_flags & 0x80000) != 0 && enemy != NULL &&
                    (s32)enemy->type == 30 &&
                    (f64)fabsf_(pp->melee_yaw) < 1.570796327) {
                    faceang = targetAngle;
                    dmotion = 1;
                    damage_enemy(enemy, 1.0f, index, 0, NULL, NULL,
                                 1);
                    if (pp->speak_done == 0) {
                        AudioPlayerHalo(index);
                        pp->speak_done = 1;
                    }
                    AudioDeathHurt(enemy->objgrp.coll_pos);
                    pp->powerused |= 1;
                    if (enemy->org_lvl == 2) {
                        pp->powerused |= 2;
                    }
                    pp->speak_kind = 2;
                } else if ((f64)attdist < 1.0 + prad) {
                    if ((pp->shield_flags & 0x200000) != 0 && enemyidx >= 0) {
                        if (dmotion == 1) {
                            dmotion = 8;
                        }
                        if (dmotion == 8 || dmotion == 13) {
                            PlayerDamageEnemy(pp, enemyidx, 1, npos, 0,
                                                      3.0f,
                                                      0.0f);
                        }
                    } else if ((pp->shield_flags & 0x400000) != 0 && enemyidx >= 0) {
                        s32 damaged = PlayerDamageEnemy(
                            pp, enemyidx, 34, npos, 0, 20.0f,
                            1.0f);
                        if (damaged >= 0) {
                            s32 effect = StartFXNoLoop(55, NULL);
                            if (critterIndex >= 0) {
                                Critter* critter = (Critter *)(
                                    (u8*)CritterInsts + critterIndex * sizeof(Critter));
                                hit[0] = critter->worldpos[0] -
                                         motion->worldmat[3][0];
                                hit[1] = critter->worldpos[1] -
                                         motion->worldmat[3][1];
                                hit[2] = critter->worldpos[2] -
                                         motion->worldmat[3][2];
                            } else if (enemy != NULL) {
                                hit[0] = enemy->objgrp.worldmat[3][0] -
                                         motion->worldmat[3][0];
                                hit[1] = enemy->objgrp.worldmat[3][1] -
                                         motion->worldmat[3][1];
                                hit[2] = enemy->objgrp.worldmat[3][2] -
                                         motion->worldmat[3][2];
                            } else {
                                hit[0] = npos[0] - motion->worldmat[3][0];
                                hit[1] = npos[1] - motion->worldmat[3][1];
                                hit[2] = npos[2] - motion->worldmat[3][2];
                            }
                            CreateDirMatrix((f32*)Effects[effect].node, hit, NULL);
                            GetWorldMat(pp->lhand, tmat, NULL);
                            Effects[effect].node->mat[3][0] = tmat[12];
                            Effects[effect].node->mat[3][1] = tmat[13];
                            Effects[effect].node->mat[3][2] = tmat[14];
                        }
                    } else if (anim == 8 && enemyidx >= 0 && specialCritter == 0) {
                        PlayerDamageEnemy(pp, enemyidx, 32, npos, 0,
                                                  3.0f,
                                                  1.0f);
                    } else if ((dmotion == 8 || dmotion == 13) &&
                        pp->attack_btn_hit == 0 &&
                        (anim < 39 || anim > 114) && pctl->autoattack != 0) {
                        if ((enemyidx >= 0 &&
                             (specialCritter == 0 || BossType == 37 ||
                              BossType == 41)) ||
                            (tgtitem != NULL && tgtitem->info->type == 3 &&
                             tgtitem->armor >= 0)) {
                            movingBias = 0.0f;
                            dmotion = 15;
                            forceState = 1;
                        }
                    }
                }
            }

            if (dmotion < 31) {
                if (pp->speak_kind == 2) {
                    pp->speak_kind = 0;
                    dmotion = 27;
                } else if (pp->speak_kind == 3) {
                    pp->speak_kind = 0;
                    dmotion = 32;
                } else if (pp->speak_kind == 1 && SecretWorld == 0) {
                    pp->speak_kind = 0;
                    dmotion = 14;
                }
            }

            if (pp->attack_type < 11) {
                if (anim == 8) {
                    pp->power_target =
                        (f32)(pp->power_target -
                              20.0 * SPF);
                    if ((f64)pp->power_target < 0.0) {
                        pp->power_target = 0.0f;
                    }
                } else if (anim < 120 || anim >= 8) {
                    if ((f64)pp->power_target < 100.0) {
                        if ((AuxLevels & 0x10) != 0) {
                            pp->power_target =
                                (f32)(pp->power_target +
                                      15.0 * SPF);
                        } else {
                            pp->power_target =
                                (f32)(pp->power_target +
                                      2.0 * SPF);
                        }
                    }
                    if ((f64)pp->power_target >= 100.0) {
                        if (NumVisibleEnemies >= 15) {
                            NewHelp(110, index, &pp->col_pos);
                        }
                        pp->power_target = 100.0f;
                    } else if ((f64)pp->power_target >= 40.0 &&
                               NumActivePlayers > 1 && NumVisibleEnemies >= 15) {
                        NewHelp(111, index, &pp->col_pos);
                    }
                }
            }

            if (dmotion == 8) {
                pp->movetime += SPF;
            } else if (dmotion == 13) {
                if ((f64)pp->movetime < 0.1 &&
                    BossType < 0) {
                    dmotion = 8;
                }
                pp->movetime += SPF;
            } else {
                pp->movetime = 0.0f;
            }

            if (BossType >= 0 && BossIndex >= 0 && GoodWizard <= 1 &&
                BossIsDead != 0 && (pp->hud_flags & 0x800) == 0) {
                dmotion = 28;
            }
        }

        pp->pmotion = dmotion;

        if (pp->quest_state >= 2) {
            dmotion = 1;
        }
        if (dmotion == 21) {
            movingBias = 0.0f;
        }
        if ((AuxLevels & 0x40) != 0) {
            if (joymag) {
                attdist =
                    (f32)(1.0 + contactRadius + movingBias);
            } else {
                attdist = 0.0f;
            }
        }
        if ((f64)attdist <
            1.0 + contactRadius + movingBias) {
            pp->coll_flags |= 1;
        } else if ((f64)attdist <
                   2.0 + contactRadius + movingBias) {
            pp->coll_flags |= 4;
        } else {
            pp->coll_flags |= 8;
        }

        {
            s32 forcedAnim;
            if (forceState == 0 &&
                (pp->flags & 0x1000) != 0) {
                forcedAnim = 110;
            } else if (forceState == 0 &&
                       (pp->flags & 0x2000) != 0) {
                forcedAnim = 110;
            } else if (forceState == 0 &&
                       (pp->flags & 0x8000) != 0) {
                forcedAnim = 103;
            } else if (forceState == 0 &&
                       (pp->flags & 0x4000) != 0) {
                forcedAnim = 104;
            } else if (forceState == 0 &&
                       (pp->atts_damagetype & 0x100000) != 0) {
                forcedAnim = 107;
            } else if (forceState == 0 &&
                       (pp->atts_damagetype & 0x10000000) != 0) {
                forcedAnim = 112;
            } else if (forceState == 0 &&
                       (pp->flags & 0x70) != 0) {
                forcedAnim = 110;
            } else {
                forcedAnim = 0;
            }

            switch (dmotion) {
            case 28:
                pp->daction = 123;
                break;
            case 41:
                pp->daction = 148;
                break;
            case 33:
                pp->daction = 128;
                break;
            case 14:
                pp->daction = 28;
                break;
            case 27:
                pp->daction = 29;
                break;
            case 7:
                pp->daction = 8;
                break;
            case 2:
                pp->daction = 119;
                break;
            case 3:
                pp->daction = 4;
                break;
            case 4:
                pp->daction = 5;
                break;
            case 5:
                pp->daction = 6;
                break;
            case 6:
                pp->daction = 7;
                break;
            case 9:
                pp->daction = 9;
                break;
            case 10:
                pp->daction = 11;
                break;
            case 11:
                pp->daction = 13;
                break;
            case 12:
                pp->daction = 15;
                break;
            case 17:
                if (forcedAnim != 0) {
                    pp->daction = forcedAnim;
                } else {
                    pp->daction = 71;
                }
                break;
            case 18:
                if (forcedAnim != 0) {
                    pp->daction = forcedAnim;
                } else {
                    pp->daction = 73;
                }
                break;
            case 19:
                if (forcedAnim != 0) {
                    pp->daction = forcedAnim;
                } else {
                    pp->daction = 75;
                }
                break;
            case 20:
                if (forcedAnim != 0) {
                    pp->daction = forcedAnim;
                } else {
                    pp->daction = 77;
                }
                break;
            case 38:
                if (pp->grab_partner == NULL) {
                    pp->daction = 0;
                } else {
                    switch (pp->grab_partner->char_type) {
                    default: pp->daction = 0; break;
                    case 2: pp->daction = 140; break;
                    case 1: pp->daction = 139; break;
                    case 3: pp->daction = 141; break;
                    case 0: pp->daction = 136; break;
                    case 6: pp->daction = 146; break;
                    case 4: pp->daction = 142; break;
                    case 5: pp->daction = 145; break;
                    case 7: pp->daction = 147; break;
                    }
                }
                break;
            case 39:
                if (pp->grab_partner == NULL) {
                    pp->daction = 0;
                } else {
                    switch (pp->grab_partner->char_type) {
                    default: pp->daction = 0; break;
                    case 0: pp->daction = 137; break;
                    case 4: pp->daction = 143; break;
                    }
                }
                break;
            case 22:
                pp->daction = 88;
                pp->powsub = 50.0f;
                break;
            case 23:
                pp->daction = 89;
                break;
            case 21:
                if ((pp->flags & 0x400) != 0) {
                    if ((f64)pp->power_target >= 40.0) {
                        pp->powsub = 40.0f;
                        pp->daction = 110;
                    }
                } else if ((f64)pp->power_target >= 100.0) {
                    pp->daction = 87;
                    pp->powsub = 100.0f;
                } else if ((f64)pp->power_target >= 40.0) {
                    pp->daction = 86;
                    pp->powsub = 40.0f;
                }
                break;
            case 16:
                if (forcedAnim != 0) {
                    pp->daction = forcedAnim;
                } else if (forceState == 0 &&
                           (pp->atts_damagetype & 0x480000) != 0) {
                    pp->daction = 92;
                } else if (pp->attack_count != 0 && joymag &&
                           (pp->coll_flags & 5) != 0) {
                    pp->daction = 32;
                } else if ((pp->coll_flags & 4) != 0 &&
                           !closeTarget && joymag) {
                    pp->melee_yaw = faceang - pang;
                    pp->melee_yaw =
                        WRAPM(pp->melee_yaw);
                    pp->daction = 62;
                } else if ((pp->coll_flags & 1) != 0) {
                    if (closeTarget) {
                        pp->daction = 79;
                    } else {
                        pp->daction = 32;
                    }
                } else if (forceState != 0) {
                    if (closeTarget) {
                        pp->daction = 79;
                    } else {
                        pp->daction = 32;
                    }
                } else {
                    pp->daction = 99;
                }
                break;
            case 15:
                if (forcedAnim != 0) {
                    pp->daction = forcedAnim;
                } else if ((pp->coll_flags & 4) != 0 &&
                           !closeTarget && joymag) {
                    pp->melee_yaw = faceang - pang;
                    pp->melee_yaw =
                        PlayerMotion_WrapAngle(pp->melee_yaw);
                    pp->daction = 62;
                } else if ((pp->coll_flags & 1) != 0) {
                    if (closeTarget) {
                        pp->daction = 82;
                    } else {
                        pp->daction = 39;
                    }
                } else if (forceState != 0) {
                    if (closeTarget) {
                        pp->daction = 82;
                    } else {
                        pp->daction = 39;
                    }
                } else {
                    pp->daction = 92;
                }
                break;
            case 24:
            case 25:
            case 26:
                if (pp->numpotions != 0 ||
                    (Options.unlimited & 2) != 0) {
                    if (dmotion == 25) {
                        pp->daction = 117;
                    } else if (dmotion == 26) {
                        pp->daction = 115;
                        pp->start_magic |= 2;
                    } else {
                        pp->daction = 115;
                    }
                    break;
                }
                NewHelp(6, index, &pp->col_pos);
                if ((f64)pctl->joymag > 0.75) {
                    dmotion = 13;
                } else if ((f64)pctl->joymag > 0.0) {
                    dmotion = 8;
                } else {
                    dmotion = 1;
                }
                /* fall through */
            case 1:
            case 8:
            case 13:
                if ((f64)fqdist(dpos[0], dpos[2]) > 0.01 &&
                    (pp->hud_flags & 8) != 0) {
                    pp->daction = 26;
                    { f32 tz_ = dpos[2]; faceang = atan2(dpos[0], tz_); }
                } else if (knockback == 3) {
                    pp->daction = 129;
                    faceang = kbyaw;
                } else if (knockback != 0) {
                    pp->daction = 27;
                    faceang = kbyaw;
                } else if (dmotion == 13) {
                    pp->daction = 19;
                } else if (dmotion == 8) {
                    pp->daction = 17;
                } else {
                    pp->daction = 0;
                }
                break;
            case 31:
                if (knockback == 3) {
                    pp->daction = 129;
                } else {
                    pp->daction = 127;
                }
                break;
            case 32:
                pp->daction = 122;
                break;
            case 34:
                pp->daction = 130;
                faceang = kbyaw;
                break;
            case 35:
                pp->daction = 131;
                faceang = kbyaw;
                break;
            case 36:
                pp->daction = 133;
                faceang = kbyaw;
                break;
            case 37:
                pp->daction = 135;
                faceang = kbyaw;
                break;
            default:
                pp->daction = 0;
                break;
            }
        }
        /* PlayerMotion+0x2624: quest_state on a boss level, then DoPlayerAction. */
        if (pp->quest_state != 0 && (bossType = BossType) >= 0) {
            if (QuestWeaponSfx < 0 && pp->quest_state < 4) {
                switch (bossType) {
                case 34:
                case 35:
                case 36:
                case 37:
                case 38:
                case 39:
                    QuestWeaponSfx = StartFXSub(92, NULL, 0, 0x800,
                                              999999.0f);
                    if (!(QuestWeaponSfx < 0)) {
                        MBTreeSetAmbientAdd(
                            Effects[QuestWeaponSfx].node,
                            0x1FF, 1);
                        SfxSetParent(QuestWeaponSfx,
                                     pp->hand_node);
                        pp->shield_object =
                            Effects[QuestWeaponSfx].node;
                    }
                    break;
                default: {
                                    hit[0] = 0.0f;
                hit[1] = 8.0f;
                hit[2] = 0.0f;
                QuestWeaponSfx = StartFXSub(92, hit, 0, 0x880,
                                              999999.0f);
                    if (!(QuestWeaponSfx < 0)) {
                        MBTreeSetAmbientAdd(
                            Effects[QuestWeaponSfx].node,
                            0x1FF, 1);
                        SfxSetParent(QuestWeaponSfx,
                                     pp->node);
                    }
                    break;
                }
                }
            }

            if (pp->quest_state == 2) {
                s32 combo = StartComboFX(pp->col_pos,
                                         pp->class_id, pp->class_id);
                if (combo >= 0) {
                    Effects[combo].atree.animinfo.animscale =
                        0.333f;
                }
                pp->quest_state = 3;
                pp->timer_move = 60;
                AudioLegendItem(0, pp->col_pos);
            }
            if (pp->quest_state == 3 && pp->timer_move <= 0) {
                pp->quest_state = 4;
                AudioLegendItem(1, pp->col_pos);
            }
            if (pp->quest_state >= 4 &&
                (pp->act_bits & ~1U) == 0) {
                switch (BossType) {
                case 36:
                case 37:
                    if (pp->action != 107) {
                        pp->action = 0;
                        pp->daction = 107;
                    }
                    break;
                case 34:
                case 35:
                case 38:
                case 39:
                    if (pp->action != 99 &&
                        pp->action != 100) {
                        pp->action = 0;
                        pp->daction = 99;
                    }
                    break;
                default:
                    if (pp->action != 115 &&
                        pp->action != 116) {
                        pp->action = 0;
                        pp->daction = 115;
                    }
                    break;
                }
            }
        }

        DoPlayerAction(pp);

        /* PlayerMotion+0x2870: quest_state >= 4. */
        if (pp->quest_state >= 4) {
            UpdatePlayerShadow(pp, motion->worldmat);

            if ((pp->act_bits & ~1U) != 0) {
                f32 speed = 0.0f;
                f32 amt = 0.0f;
                f32 weight = 0.0f;
                f32 rad = 2.0f;
                s32 effect = -1;
                s32 ptexidx = -1;
                u32 effectFlags = 0;
                void* hitNode = NULL;

                switch (BossType) {
                case 34:
                case 35:
                case 36:
                case 37:
                case 38:
                case 39:
                case 41:
                    if (QuestWeaponSfx >= 0) {
                        QuestWeaponSfx = DeleteEffect(QuestWeaponSfx, 1);
                        pp->shield_object = 0;
                    }
                    break;
                default:
                    break;
                }
                pp->quest_state = 0;
                pp->act_bits = 0;
                AudioLegendItem(2, pp->col_pos);

                pyrvel[0] = 0.0f;
                pyrvel[1] = 0.0f;
                pyrvel[2] = 0.0f;

                switch (BossType) {
                case 35: {
                    Critter** link = &BossCritInst->child;
                    hitNode = (*link)->child->headnode;
                    while (((mbnode *)hitNode)->child != NULL) {
                        hitNode = ((mbnode *)hitNode)->child;
                    }
                    pyrvel[0] = 12.566371f;
                    speed = 20.0f;
                    pyrvel[1] = 0.0f;
                    pyrvel[2] = 1.5707964f;
                    amt =
                        (f32)(1.5 * (*link)->child->health);
                    ptexidx =
                        MBOX_FindTexture("CHIMKEY_PART", NULL);
                    break;
                }
                case 38:
                    hitNode = BossCritInst->eyenode;
                    effectFlags = 0x20000;
                    speed = 20.0f;
                    amt =
                        (f32)(0.1 * BossCritInst->health);
                    ptexidx =
                        MBOX_FindTexture("PARTICLE1_A", NULL);
                    break;
                case 34:
                    hitNode = BossCritInst->root;
                    speed = 20.0f;
                    pyrvel[0] = 12.566371f;
                    pyrvel[1] = 0.0f;
                    pyrvel[2] = 1.5707964f;
                    amt =
                        (f32)(0.1 * BossCritInst->health);
                    ptexidx =
                        MBOX_FindTexture("PARTICLE1_A", NULL);
                    break;
                case 36:
                    weight = 5.0f;
                    hit[0] = BossCritInst->attn_pos[0];
                    rad = weight;
                    hit[1] = BossCritInst->attn_pos[1];
                    hit[2] = BossCritInst->attn_pos[2];
                    speed = 20.0f;
                    amt =
                        (f32)(0.1 * BossCritInst->health);
                    break;
                case 41:
                    hit[0] = BossCritInst->initpos[0];
                    hit[1] = BossCritInst->initpos[1];
                    hit[2] = BossCritInst->initpos[2];
                    effect = StartFXSub(93, hit, 0, 0x1000000,
                                        0.0f);
                    if (effect >= 0) {
                        SfxSetMorph(effect, 90, 0, 5.0f);
                    }
                    amt =
                        (f32)(0.25 * BossCritInst->health);
                    CritterDamage(BossCritInst, amt, pp->index, 0, NULL,
                                  NULL, 0);
                    break;
                case 39:
                    hit[0] = BossCritInst->initpos[0];
                    hit[1] = BossCritInst->initpos[1];
                    hit[2] = BossCritInst->initpos[2];
                    hit[2] += 85.0;
                    hit[1] = (f32)(hit[1] - 5.0);
                    hit[0] = (f32)(hit[0] - 7.0);
                    effect = StartFXSub(90, hit, 0, 0x80000,
                                        0.0f);
                    if (effect >= 0) {
                        SfxSetMorph(effect, 91, 0, 30.0f);
                        MBTreeSetAmbientAdd(
                            Effects[effect].node,
                            0x1FF, 1);
                        QuestWallSfx = effect;
                    }
                    amt =
                        (f32)(0.1 * BossCritInst->health);
                    CritterDamage(BossCritInst, amt, pp->index, 0, NULL,
                                  NULL, 0);
                    BossCritInst->maxfballtime = 0.5f;
                    hit[0] = BossCritInst->initpos[0];
                    hit[1] = BossCritInst->initpos[1];
                    hit[2] = BossCritInst->initpos[2];
                    hit[1] += 10.0;
                    speed = 20.0f;
                    weight = 10.0f;
                    break;
                case 40:
                    hit[0] = BossCritInst->initpos[0];
                    hit[1] = BossCritInst->initpos[1];
                    hit[2] = BossCritInst->initpos[2];
                    hit[2] += 10.0;
                    hit[1] = (f32)(hit[1] - 5.0);
                    effect = StartFXSub(93, hit, 0, 0x880,
                                        0.0f);
                    if (effect >= 0) {
                        SfxSetMorph(effect, 90, 0, 30.0f);
                        QuestWallSfx = effect;
                    }
                    amt =
                        (f32)(0.1 * BossCritInst->health);
                    CritterDamage(BossCritInst, 500.0f, pp->index, 0, NULL,
                                  NULL, 0);
                    BossCritInst->maxfballtime = 0.25f;
                    break;
                case 42:
                    hit[0] = BossCritInst->initpos[0];
                    hit[1] = BossCritInst->initpos[1];
                    hit[2] = BossCritInst->initpos[2];
                    hit[2] += 3.0;
                    hit[1] += 17.0;
                    effect = StartFXSub(93, hit, 0, 0x880,
                                        0.0f);
                    if (effect >= 0) {
                        SfxSetMorph(effect, 90, 0, 30.0f);
                        QuestWallSfx = effect;
                    }
                    amt =
                        (f32)(0.1 * BossCritInst->health);
                    CritterDamage(BossCritInst, amt, pp->index, 0, NULL,
                                  NULL, 0);
                    BossCritInst->maxfballtime = 0.1f;
                    break;
                case 37:
                    hit[0] = 0.0f;
                    hit[1] = 0.0f;
                    hit[2] = 5.0f;
                    effect = StartFXSub(93, hit, 0, 0x80880,
                                        0.0f);
                    if (effect >= 0) {
                        SfxSetParent(effect, pp->node);
                        SfxSetMorph(effect, 90, 0, 3.0f);
                    }
                    MBTreeSetColor(BossCritInst->mbnode, 0xFF40FF40, 1);
                    MBTreeSetFlags(BossCritInst->mbnode, 8, 1);
                    BossCritInst->mbnode->scale[0] =
                        0.800000011920929f;
                    BossCritInst->mbnode->scale[1] =
                        0.800000011920929f;
                    BossCritInst->mbnode->scale[2] =
                        0.800000011920929f;
                    amt =
                        (f32)(0.1 * BossCritInst->health);
                    CritterDamage(BossCritInst, amt, pp->index, 0, NULL,
                                  NULL, 0);
                    BossCritInst->maxfballtime = 0.5f;
                    break;
                }

                if ((f64)speed > 0.0) {
                    if (hitNode == NULL) {
                        effectVelocity[0] = hit[0] - pp->col_pos[0];
                        effectVelocity[1] = hit[1] - pp->col_pos[1];
                        effectVelocity[2] = hit[2] - pp->col_pos[2];
                        NormalVector(effectVelocity);
                        hit[0] = (f32)((f64)effectVelocity[0] + pp->col_pos[0]);
                        hit[1] = (f32)((f64)effectVelocity[1] + pp->col_pos[1]);
                        hit[2] = (f32)((f64)effectVelocity[2] + pp->col_pos[2]);
                        hit[1] += 2.0;
                        effect = StartFXSub(93, hit, effectFlags | 8, 0,
                                            6.0f);
                        effectVelocity[0] *= speed;
                        effectVelocity[1] *= speed;
                        effectVelocity[2] *= speed;
                        SfxSetPhysics(effect, effectVelocity, pyrvel,
                                    weight, rad);
                    } else {
                        hit[0] = (f32)(pp->mat[8] + (f64)pp->col_pos[0]);
                        hit[1] = (f32)(pp->mat[9] + (f64)pp->col_pos[1]);
                        hit[2] = (f32)(pp->mat[10] + (f64)pp->col_pos[2]);
                        hit[1] += 2.0;
                        effect = StartFXSub(93, hit, effectFlags | 8, 0,
                                            6.0f);
                        SfxSetPhysics(effect, NULL, pyrvel, 0.0f,
                                    rad);
                        SfxSetHitTarget(effect, hitNode, speed);
                    }
                    SfxSetDamage(effect, 0, pp->index, amt, 0.0f, 0.0f);
                }

                if (effect >= 0) {
                    MBTreeSetAmbientAdd(Effects[effect].node, 0x1FF, 1);
                    if (ptexidx >= 0) {
                        void* psys = MBNewPsysDefault(
                            (f32*)unitmat,
                            Effects[effect].node, 0, 1);
                        if (psys != NULL) {
                            MBTreeSetFlags(psys, 0x880, 1);
                            MBPsysSetPTime(psys, 0.5f, 0.5f);
                            MBPsysSetPParm(psys, 3, 1.0f, 1.0f, 1.0f, 0.0f);
                            MBPsysSetPParm(psys, 4, 2.0f, 2.0f, 2.0f, 2.0f);
                            MBPsysSetPTex(psys, ptexidx);
                            MBPsysSetERate4(psys, 30.0f, 30.0f, 30.0f, 30.0f);
                            MBPsysSetETime(psys, 3.0f, 0.034f);
                            MBPsysSetPSpeed(psys, 1.0f);
                        }
                    }
                }
            }

            pp->move_yaw = faceang;
            pp->angles[1] = faceang;
            CreateYPRMatrix((f32*)((u8*)pp + offsetof(Player, mat)),
                            pp->angles);
            pp->hud_flags |= 1;
        } else if ((pp->hud_flags & 0x20) != 0) {
            /* PlayerMotion+0x31D4: hud_flags 0x20, act_bits 0x02000000 and 0x01000000. */
            UpdatePlayerShadow(pp, motion->worldmat);
        } else {
            if (pp->attack_type > 0 && pp->attack_type < 11 &&
                pp->attack_type != 7 &&
                (pctl->levels & 0x5000) == 0 && pctl->autoaim != 0 &&
                0.0 == speedScale &&
                0.0 == pctl->firemag) {
                { f32 tz_ = attdir[2]; faceang = atan2(attdir[0], tz_); }
            }

            npos[0] = ppos[0] + dpos[0];
            npos[1] = ppos[1] + dpos[1];
            npos[2] = ppos[2] + dpos[2];

            if ((pp->act_bits & 0x02000000) != 0) {
                s32 effect = StartFXSub(28, NULL, 42, 0x880, 0.0f);
                SfxSetParent(effect, pp->node);
                SfxSetDamage(effect, 32, index + 1, 100.0f, 35.0f, 0.1f);
                pp->act_bits = pp->act_bits & ~0x02000000;
                PlayerUsePowerup(pp, 5, 0x10000000, 1.0f);
                ShakeCamera(0, 0, 30, 200, 0.3f);
                AudioThunderHammer(pp->index);
            }

            if ((pp->act_bits & 0x01000000) != 0) {
                s32 effect = -1;
                if ((pp->flags & 0x3000) != 0) {
                    effect = StartFXSub(56, NULL, 42, 0x800, 0.0f);
                    SfxSetDamage(effect, 33, index + 1, 50.0f, 20.0f, 0.0f);
                    if ((pp->flags & 0x1000) != 0) {
                        AudioHorn(index);
                    } else {
                        AudioMask(index);
                    }
                } else if ((pp->flags & 0x410) != 0) {
                    effect = StartFXSub(52, NULL, 42, 0x800, 0.0f);
                    SfxSetDamage(effect, 33, index + 1, 40.0f, 20.0f, 0.0f);
                    AudioPlayerBreath(index);
                } else if ((pp->flags & 0x20) != 0) {
                    effect = StartFXSub(53, NULL, 42, 0x800, 0.0f);
                    SfxSetDamage(effect, 36, index + 1, 40.0f, 20.0f, 0.0f);
                    AudioPlayerBreath(index);
                } else if ((pp->flags & 0x40) != 0) {
                    effect = StartFXSub(54, NULL, 42, 0x800, 0.0f);
                    SfxSetDamage(effect, 34, index + 1, 40.0f, 20.0f, 0.0f);
                    AudioPlayerBreath(index);
                }

                if (effect >= 0) {
                    if ((pp->flags & 0x400) != 0 &&
                        pp->special_anim.root != NULL) {
                        s32 object = MBOX_FindObject_Sub(
                            "POJOBODY1_HE#1", powerup_model,
                            powerup_model, 1);
                        sptr* found;
                        if ((found = (sptr *)AtreeFindMbidxNode(pp->special_anim.root,
                                                        object)) != NULL) {
                            SfxSetParent(effect, (void*)*found);
                        }
                        pp->power_target -= pp->powsub;
                        pp->powsub = 0.0f;
                        AudioPlayerTurbo(pp->index, 0, 0);
                    } else {
                        SfxSetParent(effect, pp->weapon_node);
                    }
                    Effects[effect].mindp =
                        0.866f;
                    PlayerUsePowerup(pp, 9, 0x70, 1.0f);
                }
                pp->act_bits = pp->act_bits & ~0x01000000;
            }

            facedir[0] = sinfyb(pang);
            facedir[1] = 0.0f;
            facedir[2] = cosfyb(pang);

            /* PlayerMotion+0x3600: act_bits 0x10000000 (StartFamiliarFireBall). */
            if ((pp->act_bits & 0x10000000) != 0) {
                if ((pp->flags & 0x80) != 0 ||
                    pp->familiar.root != NULL) {
                    f32 projectileHeight;
                    f32 adjusted;
                    localVector[0] = pp->node->scale[0] *
                                     PlayerData[pp->index]->fam_proj_offset[0];
                    localVector[1] = pp->node->scale[1] *
                                     PlayerData[pp->index]->fam_proj_offset[1];
                    localVector[2] = pp->node->scale[2] *
                                     PlayerData[pp->index]->fam_proj_offset[2];
                    MulVecMat4(localVector, hit, (f32*)((u8*)pp + offsetof(Player, mat)));
                    localVector[0] = attdir[0];
                    localVector[1] = attdir[1];
                    localVector[2] = attdir[2];

                    if (BossType >= 0) {
                        adjusted = GetAttackDir(pp, facedir, localVector, attdist, 0.03f, pp->atts_damagetype, enemyidx, (uptr)tgtitem);
                        projectileHeight = 0.0f;
                        missileVelocity[0] = localVector[0] * adjusted;
                        missileVelocity[1] = localVector[1] * adjusted;
                        missileVelocity[2] = localVector[2] * adjusted;
                        CalcTargetDir(missileVelocity, 50.0f,
                                      0.02f, projectileHeight,
                                      projectileHeight);
                    } else {
                        adjusted = GetAttackDir(pp, facedir, localVector, attdist, 0.03f, pp->atts_damagetype, enemyidx, (uptr)tgtitem);
                        projectileHeight = 10.0f;
                        missileVelocity[0] = localVector[0] * adjusted;
                        missileVelocity[1] = localVector[1] * adjusted;
                        missileVelocity[2] = localVector[2] * adjusted;
                        CalcTargetDir(missileVelocity, 50.0f,
                                      0.02f, projectileHeight,
                                      (-0.5f));
                    }

                    if ((pp->flags & 0x80) != 0) {
                        StartFamiliarFireBall(MAX_PLAYERS, index, hit, missileVelocity,
                                    35.0f, 10.0f,
                                    projectileHeight);
                    } else {
                        f32 shotSpeed =
                            (f32)(0.1 *
                                  (f32)(pp->level - 25) +
                                  2.5);
                        StartFamiliarFireBall(index, index, hit,
                                    missileVelocity, 35.0f,
                                    shotSpeed, projectileHeight);
                    }
                }
                pp->act_bits = pp->act_bits & ~0x10000000;
            }

            /* PlayerMotion+0x3824: act_bits & 0xFF (melee: PlayerGetTarget, damage). */
            if ((pp->act_bits & 0xFF) != 0) {
                if ((pp->act_bits & 0xFE) != 0) {
                    f32 damage = pp->stat_damage;
                    u32 damageFlags = pp->atts_damagetype;
                    f32 hitRange;
                    s32 critterIndex;
                    Enemy* enemy;

                    if (pp->collision_item == NULL && !pctl->joymag) {
                        hit[0] = (f32)(facedir[0] *
                                       (2.0 * pp->col_radius) +
                                       ppos[0]);
                        hit[1] = (f32)(facedir[1] *
                                       (2.0 * pp->col_radius) +
                                       ppos[1]);
                        hit[2] = (f32)(facedir[2] *
                                       (2.0 * pp->col_radius) +
                                       ppos[2]);
                        PlayerCollideItems(pp, ppos, hit, NULL, 0,
                                             NULL, prad, phheight);
                    }

                    attdist = PlayerGetTarget(
                        pp, npos, facedir, attdir, &enemyidx, &tgtitem);
                    if (enemyidx >= 0x10000) {
                        critterIndex = enemyidx & 0xFFFF;
                        enemy = NULL;
                    } else if (enemyidx >= 0) {
                        enemy = &enemies[enemyidx];
                        critterIndex = -1;
                    } else {
                        critterIndex = -1;
                        enemy = NULL;
                    }

                    if ((pp->act_bits & 0xF0) != 0) {
                        damage *= 3.0;
                        pp->power_target -= pp->powsub;
                        pp->powsub = 0.0f;
                        damageFlags |= 0x20;
                    } else if ((pp->act_bits & 4) != 0) {
                        damageFlags |= 0x10;
                        damage *= 2.0;
                    } else if ((pp->act_bits & 8) != 0 &&
                               enemy != NULL &&
                               (f64)enemy->hht <= 2.0) {
                        damageFlags |= 0x20;
                    }

                    if ((pp->act_bits & 2) != 0) {
                        hitRange = (f32)(1.0 + (1.0 + prad));
                    } else {
                        hitRange = (f32)(2.0 + prad);
                    }
                    npos[0] = ppos[0] + facedir[0] *
                                          (f32)(2.0 + prad);
                    npos[1] = ppos[1] + facedir[1] *
                                          (f32)(2.0 + prad);
                    npos[2] = ppos[2] + facedir[2] *
                                          (f32)(2.0 + prad);

                    if (attdist < hitRange) {
                        if (enemyidx >= 0) {
                            if (critterIndex >= 0) {
                                Critter* critter = (Critter *)(
                                    (u8*)CritterInsts + critterIndex * sizeof(Critter));
                                hit[0] = critter->coll_pos[0];
                                hit[1] = critter->coll_pos[1];
                                hit[2] = critter->coll_pos[2];
                            } else {
                                hit[0] = enemy->objgrp.coll_pos[0];
                                hit[1] = enemy->objgrp.coll_pos[1];
                                hit[2] = enemy->objgrp.coll_pos[2];
                            }
                            if (FastWallCollide(ppos, hit, NULL, 0) == 0) {
                                s32 damaged = PlayerDamageEnemy(
                                    pp, enemyidx, damageFlags, npos, 1,
                                    damage, 0.0f);
                                if (enemy == NULL ||
                                    (f64)enemy->hht >
                                        2.0) {
                                    pp->fall_frames +=
                                        damaged != 0 ? 3 : 1;
                                    pp->fall_time = Time;
                                }
                            }
                        } else if (tgtitem != NULL) {
                            PlayerDamageItem(pp, tgtitem, damage,
                                                   damageFlags);
                        } else if (GamePrefs.multiplayer == 2) {
                            PlayerDamagePlayer(pp, facedir,
                                                           damageFlags,
                                                           damage);
                        }
                    }
                }

                if ((pp->act_bits & 1) != 0) {
                    pp->combo_fade = Time;
                    if ((pp->flags & 0x400) != 0) {
                        pp->act_bits = pp->act_bits | 0x20000000;
                    }
                }
                pp->act_bits = pp->act_bits & ~0xFFU;
            }

            /* PlayerMotion+0x3B80: act_bits & 0xFF00 (PlayerStartMissile). */
            if ((pp->act_bits & 0xFF00) != 0) {
                s32 missileMode = 1;
                u32 missileFlags = pp->atts_damagetype;
                f32 missileDamage;
                f32 missileScale;

                if ((pp->act_bits & 0x6000) != 0) {
                    missileDamage = 0.06f;
                    missileMode = 0;
                    missileScale = 1.0f;
                } else if ((pp->act_bits & 0x1000) != 0) {
                    missileFlags |= 0x02000010;
                    missileDamage = 0.06f;
                    missileScale = 2.0f;
                    missileMode = 2;
                } else if ((pp->act_bits & 0x800) != 0) {
                    missileDamage = 0.0f;
                    if (PlayerUsePowerup(pp, 5, 0x00100000, 1.0f) != 0) {
                        if (BossType >= 0) {
                            missileScale = 1.5f;
                        } else {
                            missileScale = 2.0f;
                        }
                        missileFlags |= 0x00100000;
                    } else {
                        missileScale = 1.0f;
                    }
                    missileMode = 0;
                } else {
                    missileDamage = Time - pp->combo_fade;
                    missileDamage = missileDamage - 0.27;
                    if ((f64)missileDamage < 0.0) {
                        missileDamage = 0.0f;
                    }
                    if ((f64)missileDamage > 0.1) {
                        missileDamage = 0.1f;
                    }
                    missileScale = 1.0f;
                }

                {
                    f32 adjusted = GetAttackDir(pp, facedir, attdir, attdist, missileDamage, missileFlags, enemyidx, (uptr)tgtitem);
#ifdef PLATFORM_PC
                    pc_throw_target = enemyidx < 0x10000 ? enemyidx : -1;   /* combat.c */
#endif
                    PlayerStartMissile(pp, attdir, missileFlags,
                                       missileMode, adjusted, missileScale);
                }
                if ((pp->flags & 0x8000) != 0) {
                    AudioGauntletL(index);
                } else if ((pp->flags & 0x4000) != 0) {
                    AudioGauntletR(index);
                } else {
                    AudioThrowWeapon(index);
                }
                pp->act_bits = pp->act_bits & ~0xFF00U;
                pp->act_bits = pp->act_bits | 0x10000000;
            }

            /* PlayerMotion+0x3CE4: act_bits 0x10000 (StartMagicPlayerFX, start_magic). */
            if ((pp->act_bits & 0x10000) != 0) {
                s32 effect;
                if ((effect = StartMagicPlayerFX(zerovector)) >= 0) {
                    if (pp->lhand != NULL) {
                        MBNodeSetParent(
                            Effects[effect].node,
                            pp->lhand);
                    }
                    MBTreeSetFlags(Effects[effect].node,
                                   0x04000000, 0);
                }
                pp->act_bits = pp->act_bits & ~0x10000U;
            }

            if ((pp->act_bits & 0x60000) != 0) {
                if (pp->quest_state == 0 &&
                    (QuestItemState <= 0 || QuestItemState >= 5)) {
                    s32 magicMode;
                    if ((pp->act_bits & 0x40000) != 0) {
                        magicMode = (pctl->levels & 0x10000) != 0 ? 3 : 2;
                    } else if ((pp->start_magic & 2) != 0) {
                        magicMode = 1;
                        AudioTurboDefense(pp->index);
                    } else {
                        magicMode = 0;
                    }

                    if (pp->numpotions > 0) {
                        pp->numpotions--;
                        start_magic(1.0f, index, motion->worldmat[3],
                                    pp->potion_type[pp->numpotions],
                                    magicMode);
                    } else {
                        start_magic(1.0f, index, motion->worldmat[3],
                                    0, magicMode);
                    }
                    pp->start_magic = 128;
                }
                pp->act_bits = pp->act_bits & ~0x60000U;
            }
            {
                f32 newYaw;
                f32 deltaYaw;
                f32 turnStep;

#ifdef PLATFORM_PC
                net_puppet_move(index, motion->worldmat[3], dpos);   /* online: to where the hero's own PC has it */
#endif
                pp->prev_pos[0] = motion->worldmat[3][0];
                pp->prev_pos[1] = motion->worldmat[3][1];
                pp->prev_pos[2] = motion->worldmat[3][2];
                motion->worldmat[3][0] += dpos[0];
                motion->worldmat[3][1] += dpos[1];
                motion->worldmat[3][2] += dpos[2];

                if ((f64)(dpos[0] * dpos[0] + dpos[1] * dpos[1] +
                          dpos[2] * dpos[2]) > 0.0001) {
                    pp->hud_flags |= 1;
                }

                if (hitKind != 0 && pp->timer_reflect <= 0) {
                    f32 yaw;
                    if (hitKind == 2) {
                        NormalVector2D(reflectnorm);
                        ReflectVector2D(motion->worldmat[2], reflectnorm, hit);
                        { f32 tz_ = hit[2]; yaw = atan2(hit[0], tz_); }
                    } else {
                        yaw = (f32)(2.3561944905 + pp->move_yaw);
                    }
                    newYaw = PlayerMotion_WrapAngle(yaw);
                    pp->move_yaw = newYaw;
                    pp->timer_reflect = 10;
                } else {
                    turnStep = (f32)(15.70796327 * SPF *
                                     pp->turn_mul);
#ifdef PLATFORM_PC
                    if (pc_mouse_aimed[pp->index & 7]) {
                        turnStep = 7.0f; /* aiming with the mouse turns at once, so the first shot goes to the pointer */
                    }
#endif
                    {
                        f64 d = faceang - pang;
                        if (d > 3.141592654) {
                            d = d - 6.283185308;
                        } else if (d <= (-3.141592654)) {
                            d = 6.283185308 + d;
                        }
                        deltaYaw = (f32)d;
                    }
                    if (deltaYaw > turnStep) {
                        newYaw = pang + turnStep;
                    } else if (deltaYaw < -turnStep) {
                        newYaw = pang - turnStep;
                    } else {
                        newYaw = faceang;
                    }
                    if ((u32)(dmotion - 34) <= 1) {
                        pp->move_yaw = faceang;
                    } else {
                        pp->move_yaw = newYaw;
                    }
                }

                {
                    if ((f64)fabsf_param(pp->angles[1] - newYaw) > 0.0001) {
                        pp->hud_flags |= 1;
                    }
                }
#ifdef PLATFORM_PC
                if (net_puppet_yaw(index, &pang)) {
                    pp->move_yaw = newYaw = pang;
                }
#endif
                pp->angles[1] = newYaw;
                CreateYPRMatrix((f32*)((u8*)pp + offsetof(Player, mat)), pp->angles);

                {
                    UpdatePlayerShadow(pp, motion->worldmat);
                }

                if ((pp->flags & 1) != 0) {
                    anode* root = pp->atree.root;
                    ((mbnode *)root->node)->mat[3][1] =
                        (f32)(1.5 + ((animdata *)root->data)->xpos[1]);
                } else {
                    anode* root = pp->atree.root;
                    ((mbnode *)root->node)->mat[3][1] =
                        ((animdata *)root->data)->xpos[1];
                }

                if ((pp->grab_flags & 3) != 0) {
                    s32 kind;
                    s32 variant;
                    if (pp->floor_cur > pp->floor_base) {
                        kind = 4;
                    } else if ((pp->shield_flags & 0x10000) != 0) {
                        kind = 3;
                    } else if ((pp->floor_surf & 8) != 0) {
                        kind = 2;
                    } else {
                        kind = 0;
                    }
                    variant = (pp->grab_flags & 2) ? 1 : 0;
                    if ((pp->flags & 1) == 0) {
                        AudioWalk(index, variant, kind);
                    }
                    pp->grab_flags &= ~3;
                }
            }
        }

        {
            s32 grabKind;

            if ((pp->flags & 0x400) != 0 &&
                pp->grab_partner == NULL) {
                grabKind = -1;
            } else {
                grabKind = pp->char_type;
            }
            stickAngle = pp->atree.animinfo.frame;

#ifdef PLATFORM_PC
            net_combo_partner(pp);
#endif
            switch (pp->action) {
            case 88:
            case 89:
                if (pp->grab_pending != NULL) {
                    pp->grab_partner = pp->grab_pending;
                    pp->grab_partner->hud_flags |= 0x10;
                    pp->grab_partner->grab_partner = pp;
                    pp->grab_pending = NULL;
                    pp->power_target -= pp->powsub;
                    pp->powsub = 0.0f;
                }
                break;
            default:
                pp->grab_pending = NULL;
                break;
            }

            switch (grabKind) {
            case 2:
            case 5:
            case 6:
            case 7:
                switch (pp->action) {
                case 88:
                case 89:
                    if (pp->grab_partner != NULL &&
                        (pp->grab_partner->hud_flags & 0x20) == 0) {
                        PlayerSetParent(pp->grab_partner,
                                         pp->grab_node, NULL);
                        goto player_motion_grab_done;
                    }
                    if (grabKind != 7) {
                        goto player_motion_grab_done;
                    }
                    break;
                default:
                    break;
                }
                if (pp->grab_partner != NULL &&
                    (pp->grab_partner->hud_flags & 0x10) != 0) {
                    if ((pp->grab_partner->hud_flags & 0x20) != 0) {
                        PlayerUnsetParent(pp->grab_partner, 1);
                    }
                    pp->grab_partner->hud_flags &= ~0x10;
                    pp->grab_partner->grab_partner = NULL;
                    pp->grab_partner = NULL;
                }
                break;

            case 1:
            case 3:
                switch (pp->action) {
                case 88:
                case 89: {
                    Player* partner = pp->grab_partner;
                    if (partner != NULL && (pp->hud_flags & 0x20) == 0) {
                        PlayerFacePlayer(pp, partner);
                        PlayerSetParent(pp, pp->grab_partner->grab_node,
                                         NULL);
                    }
                    break;
                }
                default:
                    if (pp->grab_partner != NULL &&
                        (pp->grab_partner->hud_flags & 0x10) != 0) {
                        if ((pp->hud_flags & 0x20) != 0) {
                            PlayerUnsetParent(pp, 1);
                        }
                        pp->grab_partner->hud_flags &= ~0x10;
                        pp->grab_partner->grab_partner = NULL;
                        pp->grab_partner = NULL;
                    }
                    break;
                }
                break;

            case 0:
                switch (pp->action) {
                case 88:
                    if (stickAngle < 30.0f) {
                        if (pp->grab_partner != NULL &&
                            (pp->grab_partner->hud_flags & 0x20) == 0) {
                            PlayerSetParent(pp->grab_partner,
                                             pp->grab_node, NULL);
                            pp->grab_partner->combo_fade = Time;
                        }
                        break;
                    }
                    /* fall through */
                case 89:
                default:
                    if (pp->grab_partner != NULL) {
                        if ((pp->grab_partner->hud_flags & 0x10) != 0) {
                            if ((pp->grab_partner->hud_flags & 0x20) != 0) {
                                PlayerUnsetParent(pp->grab_partner, 0);
                            }
                            pp->grab_partner->hud_flags &= ~0x10;
                            pp->grab_partner->hud_flags |= 0x40;
                            pp->timer_move = 240;
                        }
                        if ((pp->grab_partner->hud_flags & 0x40) != 0 &&
                            pp->timer_move <= 0) {
                            pp->grab_partner->hud_flags &= ~0x40;
                            pp->grab_partner->grab_partner = NULL;
                            pp->grab_partner = NULL;
                            pp->hud_flags &= ~0x80;
                        }
                    }
                    break;
                }
                break;

            case 4:
                switch (pp->action) {
                case 88: {
                    Player* partner = pp->grab_partner;
                    if (partner != NULL && (pp->hud_flags & 0x20) == 0) {
                        PlayerFacePlayer(pp, partner);
                        PlayerSetParent(pp, pp->grab_partner->grab_node,
                                         NULL);
                        pp->hud_flags |= 0x80;
                        pp->grab_partner->combo_fade = Time;
                    }
                    pp->timer_move = 240;
                    break;
                }
                case 89:
                case 90:
                default:
                    if (pp->grab_partner != NULL) {
                        if ((pp->grab_partner->hud_flags & 0x10) != 0) {
                            pp->grab_partner->hud_flags &= ~0x10;
                            pp->grab_partner->hud_flags |= 0x40;
                        } else if ((pp->grab_partner->hud_flags & 0x40) != 0 &&
                                   pp->timer_move <= 0) {
                            if ((pp->hud_flags & 0x20) != 0) {
                                PlayerUnsetParent(pp, 0);
                            }
                            pp->grab_partner->hud_flags &= ~0x40;
                            pp->hud_flags &= ~0x80;
                            pp->grab_partner->grab_partner = NULL;
                            pp->grab_partner = NULL;
                        }
                    }
                    break;
                }
                break;

            default:
                break;
            }

player_motion_grab_done:
            if (pp->quest_state < 2) {
                s32 sfx1 = -1;
                s32 sfx2 = -1;
                s32 comboMode = 0;

                switch (pp->action) {
                case 60:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + offsetof(plyr_data, turboA360));
                    break;
                case 35:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + offsetof(plyr_data, turboAclose));
                    break;
                case 37:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + offsetof(plyr_data, turboAstep));
                    break;
                case 99:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + offsetof(plyr_data, turboAthrow));
                    break;
                case 84:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + offsetof(plyr_data, turboAlow));
                    break;
                case 86:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + offsetof(plyr_data, turboB));
                    break;
                case 87:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + offsetof(plyr_data, turboC1));
                    sfx2 = *(s16*)(((u8 *)PlayerData[index]) + offsetof(plyr_data, turboC2));
                    break;
                case 88:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + offsetof(plyr_data, combo1));
                    comboMode = 1;
                    break;
                case 90:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + offsetof(plyr_data, combo2));
                    break;
                case 123:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + offsetof(plyr_data, victory));
                    break;
                }

#ifdef PLATFORM_PC
                if (comboMode == 1 && pp->grab_partner == NULL) {
                    comboMode = 0;   /* online: they could not be taken here */
                }
#endif
                if (comboMode == 1) {
                    if (stickAngle >= 0.0f && pp->combo_cd < 0.0f) {
                        if (pp->char_type == 4 || pp->char_type == 7) {
                            hit[0] = pp->beacon_pos[0] + pp->anchor_pos[0];
                            hit[1] = pp->beacon_pos[1] + pp->anchor_pos[1];
                            hit[2] = pp->beacon_pos[2] + pp->anchor_pos[2];
                            StartComboFX(hit, pp->class_id,
                                         pp->grab_partner->class_id);
                        } else {
                            StartComboFX(pp->col_pos, pp->class_id,
                                         pp->grab_partner->class_id);
                        }
                    }
                } else if (comboMode >= 2 && stickAngle >= 0.0f &&
                           pp->combo_cd < 0.0f) {
                    f32 scale =
                        (f32)(1.0 + (f32)(comboMode - 2));
                    s32 effect = StartComboFX(pp->col_pos, -1,
                                              pp->class_id);
                    Effects[effect].flags = 552;
                    SfxSetDamage(effect, 32, pp->index + 1, pp->stat_damage * scale, (f32)(2.0 * scale), 0.0f);
                }

                if (sfx1 >= 0) {
                    PlyrSfxDoDamage(pp, sfx1, pp->combo_cd, stickAngle, pp->grab_partner, NULL);
                }
                if (sfx2 >= 0) {
                    PlyrSfxDoDamage(pp, sfx2, pp->combo_cd, stickAngle, pp->grab_partner, NULL);
                }
            }
            pp->combo_cd = stickAngle;
        }
    }
}








static inline f32 fabs_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

f32 GetAttackDir(Player *pp, f32 *targetDir, f32 *dir, f32 unused, f32 scale, u32 flags, s32 item, uptr target) {
    f32 dot;
    f32 len;
    f32 y;

    dot = targetDir[0] * dir[0] + targetDir[2] * dir[2];
    len = fqdist(dir[0], dir[2]);
    y = pp->floorslope;
    if (y > 0.707) {
        y = 0.707f;
    }
    if ((pp->floor_surf & 8) && y > 0.0f && y < 0.5) {
        y = 0.5f;
    }
    if (pp->char_type == 4) {
        y += 0.2;
    }
    if (dot < 0.866 * len || (flags & 0x100000)) {
        dir[0] = targetDir[0];
        dir[2] = targetDir[2];
        dir[1] = y;
    } else if (item >= 0 || target != 0) {
        if (dir[1] > 0.0f) {
            dir[1] *= 1.2;
        }
        if (fabs_inline(y) > fabs_inline(dir[1])) {
            dir[1] = 0.5 * (dir[1] + y);
        }
    } else {
        f32 s = smallsqrt(1.0f - y * y);
        dir[0] *= s;
        dir[2] *= s;
        dir[1] = y;
    }
    if (dir[1] < 0.0f) {
        dir[1] *= 0.5;
    }
    NormalVector(dir);
    if (dir[1] > 0.866) {
        dir[0] = targetDir[0];
        dir[1] = targetDir[1];
        dir[2] = targetDir[2];
    }
    return 200.0 * scale + 15.0;
}


int ModifyPlayerDpos(Player *pp, f32 *ppos, f32 *dpos, f32 *npos, f32 *newpos) {
    s32 n = 0;
    f32 dx = newpos[0] - npos[0];
    f32 dz = newpos[2] - npos[2];

    if (dx > 0.0f && dpos[0] < 0.0f) {
        dpos[0] += dx;
        if (dpos[0] > 0.0f) {
            dpos[0] = 0.0f;
        }
        n = 1;
    } else if (dx < 0.0f && dpos[0] > 0.0f) {
        dpos[0] += dx;
        if (dpos[0] < 0.0f) {
            dpos[0] = 0.0f;
        }
        n = 1;
    } else {
        pp->light_vel[0] += FPS * dx;
        dpos[0] = 0.0f;
    }
    if (dz > 0.0f && dpos[2] < 0.0f) {
        dpos[2] += dz;
        if (dpos[2] > 0.0f) {
            dpos[2] = 0.0f;
        }
        n++;
    } else if (dz < 0.0f && dpos[2] > 0.0f) {
        dpos[2] += dz;
        if (dpos[2] < 0.0f) {
            dpos[2] = 0.0f;
        }
        n++;
    } else {
        pp->light_vel[2] += FPS * (newpos[2] - npos[2]);
        dpos[2] = 0.0f;
    }
    return n;
}

void PlayerWorldDamage(Player *pp, worldobj *wobj, f32 *ppos, f32 *colpos)
{
    f32 kbdir[3];
    u32 flags;

    flags = WorldObjGetAllFlags(wobj);
    if (!(flags & 0xF0000)) {
        return;
    }
    if ((flags & 0x02000000) && !(flags & 0x08000000)) {
        return;
    }
    if (pp->pmotion >= 0x1F) {
        return;
    }
    if (Time < pp->floor_fx_time) {
        return;
    }
    kbdir[0] = ppos[0] - colpos[0];
    kbdir[1] = 0.0f;
    kbdir[2] = ppos[2] - colpos[2];
    NormalVector2D(kbdir);
    switch ((s32)flags & 0xF0000) {
    case 0x10000:
    case 0x60000:
    default:
        pp->floor_fx_time = 1.0 + Time;
        damage_player(pp->index, 5.0f, 1, 0, NULL);
        break;
    case 0x20000:
        damage_player(pp->index, 10.0f, 1, 0x10, kbdir);
        pp->floor_fx_time = 1.0 + Time;
        break;
    case 0x30000:
    case 0x40000:
    case 0x50000:
        pp->floor_fx_time = 1.0 + Time;
        damage_player(pp->index, 15.0f, 1, 0x20, kbdir);
        AudioWorldHitPlyr(pp->effectpos);
        break;
    }
}


/* Apply the queued hit (damagetype, hit_force, hit_damage). damagetype 0x4000
 * returns 300 and 0x8000 returns 301 (the latter copies hit_force to vel when
 * newly set); a 0x8000 hit that ended deals its hit_damage; shield_flags
 * 0x10000 cancels the hit. Above 1 damage the flag bits pick the reaction
 * (30, 20, 10 with a hit_force impulse; 3, 2, 1 without), and for 10 or more
 * *out gets the hit_force yaw, turned around (and the code + 1) when it is
 * more than 90 degrees from facing. At 1 or less: 2 for flag 0x80, else 200
 * for 0x4000000, else 0. Clears the queue and returns the code. */
s32 PlayerKnockback(Player *pp, f32 *kbyaw, f32 pyaw) {
    s32 ret = 0;
    u32 prev;
    u32 flags;
    f32 k;
    f32 angle;
    f32 diff;
    f64 d;

    if (pp->hit_force[1] > 0.0) {
        pp->hit_force[1] = 0.0f;
    }
    prev = pp->pdamagetype;
    pp->pdamagetype = pp->damagetype;
    if (pp->damagetype & 0x4000) {
        pp->damagetype &= 0x4000;
        return 0x12C;
    }
    if (pp->damagetype & 0x8000) {
        pp->damagetype &= 0x8000;
        if (!(prev & 0x8000)) {
            pp->vel[0] = pp->hit_force[0];
            pp->vel[1] = pp->hit_force[1];
            pp->vel[2] = pp->hit_force[2];
        }
        return 0x12D;
    }
    if (prev & 0x8000) {
        damage_player(pp->index, pp->hit_damage, 1, 0, NULL);
        pp->hit_damage = 0.0f;
    }
    if (pp->shield_flags & 0x10000) {
        pp->hit_damage = 0.0f;
        pp->damagetype = 0;
        return 0;
    }
    flags = pp->damagetype;
    if (flags & 0x4000000) {
        ret = 200;
    }
    if (pp->hit_damage > 1.0f) {
        if (flags & 0x10000) {
            ret = 30;
            k = 100.0f;
            pp->vel[0] += pp->hit_force[0] * k;
            pp->vel[1] += pp->hit_force[1] * k;
            pp->vel[2] += pp->hit_force[2] * k;
        } else if (flags & 0x40) {
            ret = 20;
            k = 100.0f;
            pp->vel[0] += pp->hit_force[0] * k;
            pp->vel[1] += pp->hit_force[1] * k;
            pp->vel[2] += pp->hit_force[2] * k;
        } else if (flags & 0x120) {
            ret = 20;
            k = (pp->flags & 0x400) ? 80.0 : 32.0;
            pp->vel[0] += pp->hit_force[0] * k;
            pp->vel[1] += pp->hit_force[1] * k;
            pp->vel[2] += pp->hit_force[2] * k;
        } else if (flags & 0x10) {
            ret = 10;
            k = 16.0f;
            pp->vel[0] += pp->hit_force[0] * k;
            pp->vel[1] += pp->hit_force[1] * k;
            pp->vel[2] += pp->hit_force[2] * k;
        } else if (flags & 0x2000) {
            ret = 3;
        } else if (flags & 0x80) {
            ret = 2;
        } else {
            ret = 1;
        }
        if (ret >= 10) {
            angle = atan2_inline(pp->hit_force[0], pp->hit_force[2]);
            diff = angle - pyaw;
            if (diff > 3.141592654) {
                d = diff - 6.283185308;
            } else if (diff <= (-3.141592654)) {
                d = 6.283185308 + diff;
            } else {
                d = diff;
            }
            if (fabsf_inline(d) > 1.570796327) {
                ret++;
                angle += 3.141592654;
            }
            if (angle > 3.141592654) {
                d = angle - 6.283185308;
            } else if (angle <= (-3.141592654)) {
                d = 6.283185308 + angle;
            } else {
                d = angle;
            }
            *kbyaw = d;
        }
        prev = pp->damagetype;
        if (!(prev & 0x1000000)) {
            AddPlayerHitCol(pp->col_pos, prev, 0);
        }
        SetSkinFX(&pp->skinfx, TextureWhite, 1, 1, 1.0f);
    } else if (flags & 0x80) {
        ret = 2;
    }
    pp->hit_force[0] = 0.0f;
    pp->hit_force[1] = 0.0f;
    pp->hit_force[2] = 0.0f;
    pp->hit_damage = 0.0f;
    pp->damagetype = 0;
    return ret;
}


static inline f32 DotVec(f32 *a, f32 *b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

void PlayerDamagePlayer(Player *pp, f32 *facedir, s32 dmgtype, f32 amt) {
    f32 attdir[4];
    s32 i;
    s32 minp;
    Player *p;
    f32 mindist;
    f32 d;

    mindist = 2.0 + pp->col_radius;
    minp = -1;
    for (i = 0; i < MAX_PLAYERS; i++) {
        p = &players[i];
        if (p != pp && p->state == 1) {
            attdir[0] = p->pos[0] - pp->pos[0];
            attdir[1] = p->pos[1] - pp->pos[1];
            attdir[2] = p->pos[2] - pp->pos[2];
            d = NormalVector(attdir);
            if (!(DotVec(attdir, facedir) < 0.707)) {
                d = d - p->col_radius;
                if (!(d >= mindist)) {
                    mindist = d;
                    minp = i;
                }
            }
        }
    }
    if (minp >= 0) {
        damage_player(minp, amt, 2, dmgtype, attdir);
    }
}


void PlayerDamageItem(Player *pp, Item *item, f32 amt, s32 type) {
    f32 ipos[3];
    f32 dist;
    iteminfo *obj;
    s32 itype;
    s32 exact;

    if (0.0f == amt) {
        amt = pp->stat_damage;
    }
    if (item != NULL) {
        ipos[0] = item->objgrp.attn_pos[0];
        ipos[1] = item->objgrp.attn_pos[1];
        ipos[2] = item->objgrp.attn_pos[2];
        ipos[1] += 3.0;
        dist = DamageItem(item, amt, type, pp->index);
        exact = (dist == 0.0) ? 1 : 0;
        if (dist >= 0.0) {
            PlayerDamagedItem(pp, item, exact);
            obj = (iteminfo *)(item->info);
            itype = obj->type;
            if (itype == 3) {
                did_action = 1;
            } else if (itype == 10) {
                if (obj->info.desc[0] == 0) {
                    NewHelp(0x14, pp->index, ipos);
                }
                did_action = 1;
            }
        }
    }
}


s32 PlayerDamageEnemy(Player *pp, s32 enemyidx, s32 type, f32 *hitpos, s32 close, f32 amt, f32 dtime) {
    Critter *obj;
    Enemy *ent;
    s32 ret = -1;
    s32 e_oldstate;
    f32 vel[5];

    if (enemyidx >= 0x10000) {
        obj = &CritterInsts[(u16)enemyidx];
        ent = NULL;
    } else if (enemyidx >= 0) {
        ent = &enemies[enemyidx];
        obj = NULL;
    } else {
        return -1;
    }
    if (dtime > 0.0) {
        if (ent != NULL) {
            if (Time < ent->fxhittime[pp->index + 1]) {
                return -1;
            }
        } else if (obj != NULL) {
            if (CritterNoHit(obj, pp->index + 1) != 0) {
                return -1;
            }
        }
    }
    if (0.0f == amt) {
        amt = pp->stat_damage;
    }
    if (pp->flags & 0x100) {
        amt *= 2.0;
    }
    vel[0] = pp->mat[8];
    vel[1] = pp->mat[9];
    vel[2] = pp->mat[10];
    vel[1] = 0.05 * amt;
    if (vel[1] > 2.0) {
        vel[1] = 2.0f;
    }
    if (ent != NULL) {
        s32 t = ent->state;
        e_oldstate = t;
        if (ent->health > 0.0 && (t == 1 || t == 6)) {
            ret = damage_enemy(ent, amt, pp->index, type, hitpos, vel, 1);
        }
        if (ret >= 0) {
            PlayerDamagedEnemy(pp, ent, e_oldstate, ret, close);
        }
        if (dtime > 0.0) {
            ent->fxhittime[pp->index + 1] = Time + dtime;
        }
    } else if (obj != NULL) {
        ret = CritterDamage(obj, amt, pp->index, type, hitpos, vel, 1);
        if (dtime > 0.0) {
            CritterSetFxHitTime(dtime, obj, pp->index + 1);
        }
    }
    return ret;
}

/* Attack target from pos along dir. Keeps the incoming *hitp (critter if
 * >= 0x10000, else enemy) or *itemp if still in range and in front; else the
 * nearest of closest_enemy, CritterGetTarget and closest_generator within
 * range (30, 200 with a boss); with option data[7] == 2 also the other
 * players. With nothing in range, *out is the facing direction. A hit behind
 * a type-7 collision_item is dropped. Returns the distance (range if none).
 * `force` is never set, so the BossCritInst block under it is dead code. */
f32 PlayerGetTarget(Player *pp, f32 *ppos, f32 *facedir, f32 *attdir, int *enemyidx, Item **tgtitem) {
    s32 force;
    f32 dist;
    f32 maxdist;
    f32 maxdp;
    f32 tdist;
    f32 trans[3];
    f32 tdir[4];
    s32 eidx;
    Item *item;
    f32 epos[4];
    u8 *e;
    u8 *p;
    s32 i;

    eidx = *enemyidx;
    force = FALSE;
    item = tgtitem != NULL ? *tgtitem : NULL;
    maxdist = 30.0f;
    dist = maxdist;
    if (BossCritInst != NULL) {
        maxdist = 200.0f;
        dist = maxdist;
    }
    if (eidx >= 0x10000) {
        e = (u8 *)CritterInsts + (u16)eidx * sizeof(Critter);
        epos[0] = ((Critter *)e)->coll_pos[0];
        epos[1] = ((Critter *)e)->coll_pos[1];
        epos[2] = ((Critter *)e)->coll_pos[2];
        dist = CritterGetTargetSub((Critter *)e, ppos, facedir, 0.707f, 0.0f, attdir);
    } else if (eidx >= 0) {
        e = (u8 *)enemies + eidx * sizeof(Enemy);
        if ((s32)((Enemy *)e)->type != 0x1F) {
            epos[0] = ((Enemy *)e)->objgrp.coll_pos[0];
            epos[1] = ((Enemy *)e)->objgrp.coll_pos[1];
            epos[2] = ((Enemy *)e)->objgrp.coll_pos[2];
            attdir[0] = epos[0] - ppos[0];
            attdir[1] = epos[1] - ppos[1];
            attdir[2] = epos[2] - ppos[2];
            dist = NormalVector(attdir) - ((Enemy *)e)->rad;
            if (dist > 0.0f || (s32)((Enemy *)e)->type == 0x1E) {
                if (attdir[0] * facedir[0] + attdir[1] * facedir[1] + attdir[2] * facedir[2] < 0.5f) {
                    dist = maxdist;
                } else {
                    force = FALSE;
                }
            } else {
                force = FALSE;
            }
        }
    }
    if (dist >= maxdist && item != NULL && item->armor >= 0) {
        attdir[0] = item->objgrp.coll_pos[0] - ppos[0];
        attdir[1] = item->objgrp.coll_pos[1] - ppos[1];
        attdir[2] = item->objgrp.coll_pos[2] - ppos[2];
        dist = NormalVector2D(attdir) - *(f32 *)(*(u8 **)item + offsetof(iteminfo, info.radius));
        if (attdir[0] * facedir[0] + attdir[1] * facedir[1] + attdir[2] * facedir[2] < 0.707f) {
            dist = maxdist;
        } else {
            force = FALSE;
        }
    }
    if (dist >= maxdist) {
        if (GamePrefs.difficulty >= 1) {
            maxdp = 0.707f;
        } else {
            maxdp = 0.5f;
        }
        dist = closest_enemy(maxdp, maxdist, ppos, facedir, attdir, &eidx, (s32)pp->stat_armor);
        p = (u8 *)CritterGetTarget(ppos, facedir, maxdp, maxdist, tdir, &tdist);
        if (p != NULL && tdist < dist) {
            if ((uptr)((Critter *)p)->hdr == 0) {
                FatalErrorC("Ack!", 0x800000);
            }
            dist = tdist;
            attdir[0] = tdir[0];
            attdir[1] = tdir[1];
            attdir[2] = tdir[2];
            eidx = ((Critter *)p)->index | 0x10000;
        }
        tdist = closest_generator(ppos, facedir, tdir, &item, maxdp, maxdist);
        if (tdist < dist) {
            dist = tdist;
            attdir[0] = tdir[0];
            force = FALSE;
            attdir[1] = tdir[1];
            attdir[2] = tdir[2];
            eidx = -1;
        }
    }
    if (GamePrefs.multiplayer == 2 && dist >= maxdist) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            p = (u8 *)players + i * sizeof(Player);
            if (p != (u8 *)pp && ((Player *)p)->state == 1) {
                attdir[0] = ((Player *)p)->pos[0] - ppos[0];
                attdir[1] = ((Player *)p)->pos[1] - ppos[1];
                attdir[2] = ((Player *)p)->pos[2] - ppos[2];
                tdist = NormalVector(attdir);
                if (attdir[0] * facedir[0] + attdir[1] * facedir[1] + attdir[2] * facedir[2] < 0.707f) {
                    continue;
                }
                tdist -= ((Player *)p)->col_radius;
                if (tdist >= dist) {
                    continue;
                }
                dist = tdist;
            }
        }
    }
    if (force) {
        if (eidx < 0) {
            eidx = *(s16 *)BossCritInst | 0x10000;
        }
    } else if (dist >= maxdist) {
        f32 len;

        eidx = -1;
        trans[0] = ppos[0] - pp->effectpos[0];
        trans[2] = ppos[2] - pp->effectpos[2];
        trans[1] = ppos[1] - pp->effectpos[1];
        len = fqdist(trans[0], trans[2]);
        if (len < 0.05) {
            attdir[1] = 0.0f;
        } else {
            attdir[1] = trans[1] / len;
        }
        attdir[0] = sinfyb(pp->angles[1]);
        attdir[2] = cosfyb(pp->angles[1]);
        NormalVector(attdir);
    }
    if (eidx >= 0) {
        if (pp->collision_item != NULL && pp->collision_item->info->type == 7) {
            tdir[0] = epos[0] - ppos[0];
            tdir[1] = epos[1] - ppos[1];
            tdir[2] = epos[2] - ppos[2];
            NormalVector(tdir);
            tdir[0] = tdir[0] * (2.0 * pp->col_radius) + ppos[0];
            tdir[1] = tdir[1] * (2.0 * pp->col_radius) + ppos[1];
            tdir[2] = tdir[2] * (2.0 * pp->col_radius) + ppos[2];
            tdist = ItemCollSub(pp->collision_item, ppos, tdir, NULL, pp->col_radius,
                               pp->col_height);
            if (tdist >= 0.0) {
                eidx = -1;
                dist = maxdist;
            }
        }
    }
    if (enemyidx != NULL) {
        *enemyidx = eidx;
    }
    if (tgtitem != NULL) {
        *tgtitem = item;
    }
    return dist;
}


typedef struct TransporterVec3 {
    f32 x, y, z;
} TransporterVec3;

static inline void TransporterVec3_Copy(TransporterVec3 *dst, TransporterVec3 *src) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

static inline void *TransporterFindFloor(TransporterVec3 *pos, f32 radius) {

    return FloorCollide((f32 *)pos, NULL, 0, 1, radius, 4.0f, (-10.0f));
}

s32 DoTransporter(Player *pp, f32 *ppos, f32 *dpos, f32 prad) {
    TransporterVec3 npos;
    f32 dx;
    f32 dz;
    s32 prev;
    u8 *target;

    prev = pp->trans_count;
    if (prev > 0) {
        if ((pp->trans_count = prev - vb_elapsed * 2) < 0) {
            pp->trans_count = 0;
        }
        if (pp->trans_count >= 30) {
            MBTreeSetAlpha(pp->node, 255 - (pp->trans_count - 30) * 255 / 30, 1);
        } else {
            MBTreeSetAlpha(pp->node, pp->trans_count * 255 / 29, 1);
        }
        if (prev >= 30 && pp->trans_count < 30) {
            TransporterVec3_Copy(&npos, (TransporterVec3 *)pp->transport_pos);
            TransporterFindFloor(&npos, prad);
            dx = npos.x - ppos[0];
            dpos[0] = dx;
            dz = npos.z - ppos[2];
            dpos[2] = dz;
            dpos[1] = floor_col.mat[3][1] - pp->pos[1];
            pp->trans_away = 1;
            NewHelp(9, pp->index, pp->col_pos);
            return 2;
        }
        return 1;
    }
    target = (u8 *)player_collis_trans(pp);
    if (target != NULL) {
        if (pp->trans_away <= 0) {
            TransporterVec3_Copy(&npos, (TransporterVec3 *)(target + offsetof(Item, objgrp.worldmat[3])));
            TransporterVec3_Copy((TransporterVec3 *)pp->transport_pos, &npos);
            if (PointVisible(-prad, (f32 *)&npos) != 0) {
                if (TransporterFindFloor(&npos, prad) != NULL) {
                    AudioTransport((f32 *)&npos);
                    pp->trans_count = 60;
                }
                return 1;
            }
        }
    } else if (pp->trans_away > 0) {
        pp->trans_away -= 1;
    }
    return 0;
}


static inline s32 DoAutoExit(Player *player) {
    if (skip_wave != 0 && (someone_wants_to_exit != 0 || auto_exit_flag != 0)) {
        player->state = 4;
        player->timer_exit = 0;
        return 1;
    }
    return 0;
}

void DoExit(Player *pp) {
    if (DoAutoExit(pp) || SumnerActive() || trig_cam_active != 0) {
        return;
    }
    if (auto_exit_flag != 0) {
        pp->idle_timer += vb_elapsed;
    } else if (player_collis_exit(pp) != 0) {
        if (someone_wants_to_exit != 0 || PlayerControl[pp->index].joymag == 0.0) {
            pp->idle_timer += vb_elapsed;
        }
    } else {
        pp->idle_timer = 0;
    }
    if (pp->idle_timer >= 6) {
        pp->state = 4;
        pp->timer_exit = 0;
        if (BossType < 0 && NumInGamePlayers > 1 && end_of_stage == 0 && skip_wave < 3) {
            NewHelp(0xB, pp->index, pp->col_pos);
        }
    } else if (pp->state == 4) {
        pp->state = 1;
    }
}


s32 PlayerCollideItems(Player *pp, f32 *ppos, f32 *npos, f32 *colp, s32 any, Item **res, f32 rad, f32 hht) {
    f32 tpos[3];
    Item *p;
    Item *result;
    s32 itemcol;
    s32 count;
    f32 dist;
    f32 mindist;
    s32 i;
    s32 skip;
    s32 hit;

    mindist = 0.0f;
    result = NULL;
    itemcol = 0;
    count = 0;
    if ((u32)(BossType - 0x2A) <= 1) {
        StartItemGrid(npos, 50.0 + rad);
    } else {
        StartItemGrid(npos, rad);
    }
    while ((i = NextGridItem()) >= 0) {
        p = (Item *)((u8 *)Items + i * sizeof(Item));
        skip = 0;
        switch (p->info->type) {
        case 1:
            if ((uptr)p->data.powerup.container != 0) {
                skip = 1;
            }
            break;
        case 8:
            if (!((p->action == 2 || p->action == 4) && (p->active & 1))) {
                skip = 1;
            }
            break;
        }
        if (skip) {
            continue;
        }
        dist = ItemCollSub(p, ppos, npos, tpos, rad, hht);
        if (!(dist >= 0.0)) {
            continue;
        }
        hit = PlayerItemCollision(pp, p);
        if (hit != 0) {
            if (hit == 1) {
                count++;
            }
            switch (p->info->type) {
            case 10:
                break;
            case 9:
            case 11:
                pp->special_collision_item = p;
                break;
            }
        }
        if (result == NULL || (hit != 0 && (dist < mindist || itemcol == 0 || p->info->type == 10))) {
            mindist = dist;
            result = p;
            itemcol = hit;
            if (colp != NULL) {
                colp[0] = tpos[0];
                colp[1] = tpos[1];
                colp[2] = tpos[2];
            }
            if (any != 0 && count != 0) {
                break;
            }
        }
    }
    if (any == 0) {
        pp->collision_item = result;
    }
    if (res != NULL) {
        *res = result;
    }
    return count;
}


s32 PlayerCollidePlayers(Player *pp, f32 *ppos, f32 *npos, f32 *colp, s32 any, f32 prad, f32 phheight) {
    f32 v1[3];
    f32 tcolp[3];
    f32 v2[4];
    f32 dir[3];
    Player *q;
    s32 i;
    s32 result;
    f32 mindist;
    f32 d;
    f32 t;

    mindist = 0.0f;
    result = -1;
    for (i = 0; i < MAX_PLAYERS; i++) {
        q = &players[i];
        if (i == pp->index) {
            continue;
        }
        if (q->state != 1 && q->state != 4) {
            continue;
        }
        if (q->hud_flags & 0x20) {
            continue;
        }
        v1[0] = q->effectpos[0] - ppos[0];
        v1[1] = 0.0f;
        v1[2] = q->effectpos[2] - ppos[2];
        v2[0] = npos[0] - ppos[0];
        v2[1] = 0.0f;
        v2[2] = npos[2] - ppos[2];
        if (v1[0] * v2[0] + v1[2] * v2[2] < 0.0f) {
            continue;
        }
        if (LineCylinderCollide(q->effectpos, prad + q->col_radius, phheight, ppos, npos, tcolp, 1) != 0) {
            d = fqdist(tcolp[0] - npos[0], tcolp[2] - npos[2]);
            if (result < 0 || d < mindist) {
                result = i;
                mindist = d;
            }
            if (any != 0) {
                break;
            }
        }
    }
    if (result >= 0) {
        q = &players[result];
        dir[0] = npos[0] - q->effectpos[0];
        dir[1] = 0.0f;
        dir[2] = npos[2] - q->effectpos[2];
        d = fqdist(dir[0], dir[2]);
        if (d > 0.001) {
            t = (prad + q->col_radius - d) / d;
            colp[0] = dir[0] * t + npos[0];
            colp[1] = dir[1] * t + npos[1];
            colp[2] = dir[2] * t + npos[2];
        } else {
            colp[0] = ppos[0];
            colp[1] = ppos[1];
            colp[2] = ppos[2];
        }
    }
    return result;
}


static inline f32 EntRadius(Enemy *e) {
    return e->rad;
}

static inline f32 EntHeight(Enemy *e) {
    return e->hht;
}

s32 PlayerCollideEnemies(Player *pp, f32 *ppos, f32 *npos, f32 *colp, f32 prad, f32 phheight) {
    f32 mindist = 0.0f;
    s32 best = -1;
    s32 colnum = 0;
    s16 *obj;
    s32 idx;
    u8 *e;
    f32 d;
    f32 rad;
    f32 hheight;
    s32 erad;
    f32 delta[3];
    f32 diff1[3];
    f32 diff2[3];
    f32 tcol[3];
    f32 dir[3];

    StartEnemyGrid(npos, prad);
    while ((idx = NextGridEnemy()) >= 0) {
        e = (u8 *)enemies + idx * sizeof(Enemy);
        if ((s32)((Enemy *)e)->state == 1 || (s32)((Enemy *)e)->state == 6 ||
            ((s32)((Enemy *)e)->state == 8 && StopTime != 0)) {
            if ((s32)((Enemy *)e)->type != 0x1F) {
                rad = prad + EntRadius((Enemy *)e);
                hheight = phheight + EntHeight((Enemy *)e);
                delta[0] = ((Enemy *)e)->objgrp.coll_pos[0] - npos[0];
                delta[2] = ((Enemy *)e)->objgrp.coll_pos[2] - npos[2];
                delta[1] = ((Enemy *)e)->objgrp.coll_pos[1] - npos[1];
                if (delta[0] * delta[0] + delta[2] * delta[2] < rad * rad &&
                    fabsf_inline(delta[1]) < *(f32 *)(e + offsetof(Enemy, hht)) /* Enemy.hht; ((Enemy *)e)->hht reorders the loads and adds 4 bytes */ &&
                    LineCylinderCollide((f32 *)(e + offsetof(Enemy, objgrp.coll_pos)), rad, hheight, ppos, npos, tcol, 1) != 0) {
                    diff1[0] = tcol[0] - npos[0];
                    diff1[2] = tcol[2] - npos[2];
                    d = fqdist(diff1[0], diff1[2]);
                    if (best < 0 || d < mindist) {
                        mindist = d;
                        best = idx;
                        colp[0] = tcol[0];
                        colp[1] = tcol[1];
                        colp[2] = tcol[2];
                    }
                    colnum++;
                }
            }
        }
    }
    if (best >= 0 && FastWallCollide(ppos, (f32 *)((u8 *)enemies + best * sizeof(Enemy) + offsetof(Enemy, objgrp.coll_pos)), NULL, 0) != 0) {
        best = -1;
    }
    CritterCollideStart(npos, prad, NULL);
    obj = CritterLineCollide(prad, 0.0f, ppos, npos, tcol, -1, 2);
    if (obj != NULL && ((Critter *)obj)->hdr->desc->etype == 4 &&
        (pp->damagetype & 0x8000)) {
        obj = NULL;
    }
    if (obj != NULL) {
        diff2[0] = tcol[0] - npos[0];
        diff2[2] = tcol[2] - npos[2];
        d = fqdist(diff2[0], diff2[2]);
        if (best < 0 || d < mindist) {
            best = *obj | 0x10000;
            colp[0] = tcol[0];
            colp[1] = tcol[1];
            colp[2] = tcol[2];
        }
        colnum++;
    }
    if (best < 0) {
        colp[0] = ppos[0];
        colp[1] = ppos[1];
        colp[2] = ppos[2];
    } else if (PlayerControl[pp->index].autoattack == 0) {
        if (colnum == 1) {
            if (best >= 0x10000) {
                e = (u8 *)CritterInsts + (u16)best * sizeof(Critter);
                dir[0] = npos[0] - ((Critter *)e)->coll_pos[0];
                dir[1] = 0.0f;
                dir[2] = npos[2] - ((Critter *)e)->coll_pos[2];
                erad = ((Critter *)e)->hdr->rad;
            } else {
                e = (u8 *)enemies + best * sizeof(Enemy);
                dir[0] = npos[0] - ((Enemy *)e)->objgrp.coll_pos[0];
                dir[1] = 0.0f;
                dir[2] = npos[2] - ((Enemy *)e)->objgrp.coll_pos[2];
                erad = ((Enemy *)e)->rad;
            }
            d = fqdist(dir[0], dir[2]);
            if (d > 0.001) {
                d = (prad + erad - d) / d;
                colp[0] = dir[0] * d + npos[0];
                colp[1] = dir[1] * d + npos[1];
                colp[2] = dir[2] * d + npos[2];
            } else {
                colp[0] = ppos[0];
                colp[1] = ppos[1];
                colp[2] = ppos[2];
            }
        } else {
            colp[0] = ppos[0];
            colp[1] = ppos[1];
            colp[2] = ppos[2];
        }
    }
    return best;
}


s32 PlayerCheckMovingFloor(Player *pp, worldobj *wobj, f32 *dpos);
int PlayerNewFloor(worldcol *floor, Player *pp, f32 *dpos) {
    worldobj *obj;
    s32 ret;
    f32 xzdist;
    f32 dist;
    f32 cross[3];

    obj = pp->floor_wobj;
    if (obj != NULL && (obj->flags & 0x0C000000) && (obj->flags & 0x20000000) && obj != floor->wobj) {
        dpos[0] = 0.0f;
        dpos[1] = 0.0f;
        dpos[2] = 0.0f;
        return 0;
    }
    CopyMat3(floor->mat[0], pp->shadow->mat[0]);
    ret = PlayerCheckMovingFloor(pp, floor->wobj, dpos);
    if (floor->wobj != NULL && (floor->wobj->flags & 8)) {
        xzdist = fqdist(dpos[0], dpos[2]);
        dist = fqdist(xzdist, dpos[1]);
        if (xzdist > 0.01 && dist > 0.01) {
            if (!(pp->floor_surf & 8) || fabsf_inline(dpos[1]) > 0.01) {
                pp->floorslope = dpos[1] / dist;
            }
        }
    } else {
        cross[0] = floor->mat[1][1] * pp->mat[10] - floor->mat[1][2] * pp->mat[9];
        cross[1] = floor->mat[1][2] * pp->mat[8] - floor->mat[1][0] * pp->mat[10];
        cross[2] = floor->mat[1][0] * pp->mat[9] - floor->mat[1][1] * pp->mat[8];
        pp->floorslope = cross[2] * floor->mat[1][0] - cross[0] * floor->mat[1][2];
    }
    pp->floor_surf = floor->wobj != NULL ? floor->wobj->flags : 0;
    return ret;
}

s32 PlayerCheckMovingFloor(Player *pp, worldobj *wobj, f32 *dpos) {
    s32 found;
    worldobj *cur;

    found = 0;
    if (wobj != NULL && wobj->nodeptr != NULL && (wobj->flags & 0x1000)) {
        if (OtherPlayerOnOtherMovingObject(pp->index, wobj) != 0) {
            found = 1;
        } else {
            MBNodeSetParent(pp->node, wobj->nodeptr);
        }
    }
    if (found != 0) {
        cur = pp->floor_wobj;
    } else {
        cur = wobj;
    }
    if (cur == NULL || !(cur->flags & 0x1000)) {
        MBNodeSetParent(pp->node, PlayerRootNode);
    }
    if (wobj != pp->floor_wobj) {
        pp->hud_flags |= 1;
    }
    pp->floor_wobj = wobj;
    if (found != 0) {
        dpos[2] = dpos[0] = 0.0f;
    }
    return found;
}

static inline f32 AbsF(f32 x) { *(u32 *)&x &= 0x7FFFFFFF; return x; }
static inline f32 VelAngle(f32 *v) { return fqdist(v[0], v[2]); }
static inline f32 AbsDiff(f32 a, f32 b) { f32 d = a - b; *(u32 *)&d &= 0x7FFFFFFF; return d; }

#ifdef PLATFORM_PC
static s32 collide_floor_step(Player *pp, f32 *ppos, f32 *dpos, s32 hitwall, f32 prad, f32 phheight)
#else
s32 PlayerCollideFloor(Player *pp, f32 *ppos, f32 *dpos, s32 hitwall, f32 prad, f32 phheight)
#endif
{
  worldobj *floorcol;
  s32 floorFlags0C;
  f32 *py;
  s32 floorFlag20;
  s32 t;
  f32 npos[3];
  f32 dpos1[3];
  f32 dx;
  f32 dz;
  f32 floory;
  f32 boty;
  f32 horizSpeed;
  f32 heightDiff;
  f32 dist;
  f32 stackPad;
  boty = -(3.0 + phheight);
  npos[0] = ppos[0] + dpos[0];
  npos[1] = ppos[1] + dpos[1];
  npos[2] = ppos[2] + dpos[2];
  floorcol = FloorCollide(npos, &player_floor_col, 1, 1, prad, 0.0f, boty);
  player_water_wobj = ((worldcol *)water_col)->wobj;
  player_water_y = ((worldcol *)water_col)->mat[3][1];
  horizSpeed = VelAngle(dpos);
  t = WorldObjGetAllFlags(pp->floor_wobj);
  floorFlags0C = t & 0x0C000000;
  floorFlag20 = t & 0x20000000;
  if (((floorFlags0C != 0) && (floorFlag20 != 0)) && (pp->floor_wobj != floorcol))
  {
    dpos[0] = 0.0f;
    dpos[1] = 0.0f;
    dpos[2] = 0.0f;
    if (floorcol != ((void *) 0))
    {
      return -1;
    }
    return -2;
  }
  if (floorcol == ((void *) 0))
  {
    if (horizSpeed < 0.001)
    {
      pp->floor_wobj = 0;
    }
    if (!(pp->damagetype & 0x8000))
    {
      dpos[0] = 0.0f;
      dpos[2] = 0.0f;
    }
    pp->floor_base = WldBtm;
    return -2;
  }
  floory = *(py = &player_floor_col.mat[3][1]);
  heightDiff = AbsF(floory - pp->floor_base);
  if (pp->damagetype & 0x8000)
  {
    if ((pp->pos[1] - floory) < 0.2)
    {
      pp->damagetype &= 0xFFFF7FFF;
    }
    else
    {
      return 0;
    }
  }
  if ((horizSpeed < 0.001) && (pp->prev_state == 1))
  {
    if ((heightDiff > 3.0) || (floorcol->flags & 0x1000))
    {
      pp->floor_base = floory;
    }
    if (heightDiff > 0.001)
    {
      return 1;
    }
    return 0;
  }
  dist = 3.0f;
  if (player_floor_col.wobj == pp->floor_wobj)
  {
    dist += 1.0;
  }
  if (heightDiff > dist)
  {
    pp->floor_base = pp->pos[1];
    dpos[0] = 0.0f;
    dpos[2] = 0.0f;
    return 0;
  }
  if ((hitwall == 2) && (floorcol != wall_colobj))
  {
    worldobj *h2;
    SlideAlongWall(ppos, dpos, wall_collp, wall_col.mat[1], prad);
    npos[0] = ppos[0] + dpos[0];
    npos[1] = ppos[1] + dpos[1];
    npos[2] = ppos[2] + dpos[2];
    h2 = FloorCollide(npos, &player_floor_col, 0, 1, prad, 0.0f, boty);
    if (((floorFlags0C != 0) && (floorFlag20 != 0)) && (pp->floor_wobj != h2))
    {
      dpos[0] = 0.0f;
      dpos[1] = 0.0f;
      dpos[2] = 0.0f;
      return -1;
    }
    if (h2 != ((void *) 0))
    {
      pp->floor_base = *py;
      return 2;
    }
    dpos[0] = 0.0f;
    dpos[2] = 0.0f;
    return 0;
  }
  {
    f32 dp;
    dx = npos[0] - player_floor_col.mat[3][0];
    dz = npos[2] - player_floor_col.mat[3][2];
    dp = ((dpos[0] * dx) + (dpos[1] * (npos[1] - (*py)))) + (dpos[2] * dz);
    dist = fqdist(dx, dz);
    if ((dist < 0.001) && (hitwall == 0))
    {
      worldobj *h2;
      dpos1[0] = dpos[0];
      dpos1[1] = dpos[1];
      dpos1[2] = dpos[2];
      NormalVector(dpos1);
      dpos1[0] *= prad;
      dpos1[1] *= prad;
      dpos1[2] *= prad;
      npos[0] += dpos1[0];
      npos[1] += dpos1[1];
      npos[2] += dpos1[2];
      h2 = FloorCollide(npos, (void *) 0, 1, 1, prad, 0.0f, boty);
      if (((floorFlags0C != 0) && (floorFlag20 != 0)) && (pp->floor_wobj != h2))
      {
        dpos[0] = 0.0f;
        dpos[1] = 0.0f;
        dpos[2] = 0.0f;
        return -1;
      }
      if (h2 != ((void *) 0))
      {
        f32 *qy = &floor_col.mat[3][1];
        f32 dy = AbsDiff(*qy, floory);
        if ((floor_col.wobj->flags & 8) && (dy < 4.0))
        {
          dist = 0.0f;
        }
        else
        {
          dx = npos[0] - floor_col.mat[3][0];
          dz = npos[2] - floor_col.mat[3][2];
          dp = ((dpos[0] * dx) + (dpos[1] * (npos[1] - (*qy)))) + (dpos[2] * dz);
          dist = fqdist(dx, dz);
        }
      }
      else
      {
        dist = prad;
        dx = dpos1[0];
        dz = dpos1[2];
        dp = 0.0f;
      }
    }
    if ((dist < 0.001) || (dp < 0.0f))
    {
      pp->floor_base = floory;
      if ((dist < 0.001) || (dp < (-0.25)))
      {
        return 1;
      }
      return 2;
    }
    dpos[0] -= dx;
    dpos[2] -= dz;
  }
  {
    worldobj *h2;
    npos[0] = ppos[0] + dpos[0];
    npos[1] = ppos[1] + dpos[1];
    npos[2] = ppos[2] + dpos[2];
    h2 = FloorCollide(npos, &player_floor_col, 0, 1, prad, 0.0f, boty);
    if (((floorFlags0C != 0) && (floorFlag20 != 0)) && (pp->floor_wobj != h2))
    {
      dpos[0] = 0.0f;
      dpos[1] = 0.0f;
      dpos[2] = 0.0f;
      return -1;
    }
    if (h2 != ((void *) 0))
    {
      pp->floor_base = *py;
      return 2;
    }
    dpos[0] = 0.0f;
    dpos[2] = 0.0f;
    return 0;
  }
}

#ifdef PLATFORM_PC
#define ORIGINAL_STEP (1.0f / 30.0f)
/* The levels have narrow gaps between floors, for example all around the sundial platform of the first Forest level. A hero is
 * held at the edge of a floor unless one step carries them more than halfway over the gap. The original's steps, at 30
 * frames a second, do; a step at 144 does not, and the hero stood there for good. So a step that is held back is tried
 * again at the original's length: if that one gets over, the short one may go on over the gap too. */
s32 PlayerCollideFloor(Player *pp, f32 *ppos, f32 *dpos, s32 hitwall, f32 prad, f32 phheight)
{
  f32 want[3], held[3], wide[3], npos[3];
  f32 base = pp->floor_base, scale, held_base, water_y, full;
  void *wobj = pp->floor_wobj, *held_wobj;
  worldobj *water;
  worldcol held_col, wide_col;
  s32 i, ret, wide_ret;

  for (i = 0; i < 3; i++) {
    want[i] = dpos[i];
  }
  ret = collide_floor_step(pp, ppos, dpos, hitwall, prad, phheight);
  if (ret < 0 || SPF <= 0.0f || SPF > 0.95f * ORIGINAL_STEP || (dpos[0] == want[0] && dpos[2] == want[2])) {
    return ret;
  }
  held_base = pp->floor_base;
  held_wobj = pp->floor_wobj;
  held_col = player_floor_col;
  water = player_water_wobj;
  water_y = player_water_y;
  scale = ORIGINAL_STEP / SPF;
  for (i = 0; i < 3; i++) {
    held[i] = dpos[i];
    wide[i] = want[i] * scale;
  }
  pp->floor_base = base;
  pp->floor_wobj = wobj;
  wide_ret = collide_floor_step(pp, ppos, wide, hitwall, prad, phheight);
  wide_col = player_floor_col;
  player_water_wobj = water;
  player_water_y = water_y;
  /* over the gap, or, if this step got nowhere at all, along the edge or around the corner that held it */
  full = AbsF(want[0]) + AbsF(want[2]);
  if (wide_ret < 1 || ((wide[0] != want[0] * scale || wide[2] != want[2] * scale) &&
                       (AbsF(held[0]) + AbsF(held[2]) > 0.05f * full || AbsF(wide[0]) + AbsF(wide[2]) < 0.25f * full * scale))) {
    pp->floor_base = held_base;
    pp->floor_wobj = held_wobj;
    player_floor_col = held_col;
    return ret;
  }
  for (i = 0; i < 3; i++) {
    if (i != 1) {
      dpos[i] = wide[i] / scale;
    } else {
      dpos[i] = want[i];
    }
    npos[i] = ppos[i] + dpos[i];
  }
  /* on the edge that is nearer, or, over a floor too far down, already on the one across */
  if (FloorCollide(npos, &player_floor_col, 1, 1, prad, 0.0f, -(3.0 + phheight)) == NULL ||
      AbsF(player_floor_col.mat[3][1] - base) > 3.0f) {
    player_floor_col = wide_col;
  }
  pp->floor_base = player_floor_col.mat[3][1];
  return 1;
}
#endif

s32 PlayerCheckFloor(Player *pp) {
    f32 boty = -(3.0 + pp->col_height);

    if (game_mode == 0x4010) {
        pp->floor_wobj = FloorCollide(pp->pos, NULL, 1, 0, pp->col_radius, 0.0f, boty);
        pp->hud_flags |= 1;
    }
    if (pp->floor_wobj != NULL) {
        return 1;
    }
    return 0;
}


#include "game/mbobject.h"













/* Test pos -> pos + dpos against the walls. No wall: 0. Wall flags & 0x38:
 * 1 if action is 0x8F, else 2, dpos unchanged. Otherwise dpos is projected
 * onto the wall plane (flags & 0x1000) or slid with SlideAlongWall, then
 * tested again at 0.95 * range; if that wall's normal is more than 60 degrees
 * from the first, dpos is zeroed. Returns 1. */
s32 PlayerCollideWalls(f32 prad, Player* pp, f32* ppos, f32* dpos) {
    f32 npos[3];
    u8 unused[20];
    worldobj* wall;
    s32 result = 0;

    npos[0] = ppos[0] + dpos[0];
    npos[1] = ppos[1] + dpos[1];
    npos[2] = ppos[2] + dpos[2];
    wall_colobj = PlayerWallCollide(ppos, npos, wall_collp, prad);
    wall = (worldobj*)wall_colobj;
    if (wall != NULL) {
        wall_normal[0] = wall_col.mat[1][0];
        wall_normal[1] = wall_col.mat[1][1];
        wall_normal[2] = wall_col.mat[1][2];
        result = 1;

        if ((wall->flags & 0x38) != 0) {
            return pp->action == 0x8F ? 1 : 2;
        } else {
            if ((wall->flags & 0x1000) != 0) {
                f32 d = -(dpos[0] * wall_normal[0] +
                          dpos[1] * wall_normal[1] +
                          dpos[2] * wall_normal[2]);
                dpos[0] = wall_normal[0] * d + dpos[0];
                dpos[1] = wall_normal[1] * d + dpos[1];
                dpos[2] = wall_normal[2] * d + dpos[2];
            } else {
                SlideAlongWall(ppos, dpos, wall_collp, wall_normal, prad);
            }

            npos[0] = ppos[0] + dpos[0];
            npos[1] = ppos[1] + dpos[1];
            npos[2] = ppos[2] + dpos[2];
            WorldInfo.coltrichecked[col_tri_idx]++;
            wall = (worldobj*)PlayerWallCollide(
                ppos, npos, wall_collp, (f32)(0.95 * prad));
            if (wall != NULL) {
                wall_colobj = wall;
                if (wall_col.mat[1][0] * wall_normal[0] + wall_col.mat[1][1] * wall_normal[1] +
                        wall_col.mat[1][2] * wall_normal[2] < 0.5) {
                    dpos[0] = 0.0f;
                    dpos[1] = 0.0f;
                    dpos[2] = 0.0f;
                }
            }
        }
    }
    return result;
}



#define PI 3.141592654

#define WRAP_ANGLE(a) ((a) > PI ? (a) - 2 * PI : (a) <= -PI ? 2 * PI + (a) : (a))


s32 GetPlayerDMotion(Player *pp, f32 camyaw) {
    PLAYERCONTROL *pad = &PlayerControl[pp->index];
    f32 dang = camyaw + pad->joyang - pp->move_yaw;
    s32 action;
    s32 target;

    dang = WRAP_ANGLE(dang);
    if (pp->quest_state != 0 && BossType >= 0) {
        pad->edges &= ~0x900;
        pad->levels &= ~0x900;
    }
    if ((pp->flags & 0x400) && (pad->levels & 0x400)) {
        pad->levels &= ~0x400;
        pad->levels |= 0x200;
    }
    if (((AuxLevels & 0x10) || Options.fly != 0) && (pad->edges & 0x2000)) {
        pad->edges &= ~0x2000;
        pad->edges |= 0x800;
    }
    action = 0;
    if (pp->hud_flags & 0x40) {
        action = 0x27;
    } else if (pp->hud_flags & 0x10) {
        action = 0x26;
    } else if (pp->hud_flags & 0x80) {
        action = 0x17;
    } else if (((AuxLevels & 0x10) || Options.fly != 0) && (pad->levels & 0x08000000)) {
        action = 0x1D;
    }
    if (action <= 0) {
        if (pad->levels & 0x10000) {
            if (!(pp->start_magic & 0x80)) {
                action = 0x19;
            }
        } else if (pad->levels & 0x8000) {
            if (!(pp->start_magic & 0x80)) {
                action = 0x1A;
            }
        } else if (pad->levels & 0x100) {
            if (!(pp->start_magic & 0x80)) {
                action = 0x18;
            }
        } else if (pp->start_magic == 0x80) {
            pp->start_magic = 0;
        }
        if (action <= 0) {
            if ((pad->levels & 0x20000) && pp->power_target >= 50.0 && (target = combo_player(pp, 5.0f, 0.707f)) >= 0) {
                pp->grab_pending = &players[target];
                action = 0x16;
            } else if ((pad->levels & 0x800) && (pad->edges & 0x200) && pp->power_target >= 0.0) {
                action = 0x15;
#ifdef PLATFORM_PC
            } else if ((pad->edges & 0x800) && (pad->levels & 0x200) && pp->power_target >= 40.0) {
                /* Turbo pressed just after the quick attack, or while it is held (a held mouse button keeps
                   attacking), with enough power: the turbo attack too, not only for a new attack press */
                action = 0x15;
#endif
            } else if (pad->edges & 0x1000) {
                action = 2;
            } else {
#ifdef PLATFORM_PC
                /* a mouse-made fire angle only aims: it fires while an attack button is down, not by itself */
                if (pad->firemag > 0.0 && !(pc_mouse_aimed[pp->index & 7] && !(pad->levels & 0x600))) {
#else
                if (pad->firemag > 0.0) {
#endif
                    if (pad->joymag > 0.0) {
                        f32 turn = WRAP_ANGLE(pad->fireang - pad->joyang);
                        if (turn > 0.75 * PI || turn < -0.75 * PI) {
                            action = 0x12;
                        } else if (turn > PI / 4) {
                            action = 0x14;
                        } else if (turn < -PI / 4) {
                            action = 0x13;
                        } else {
                            action = 0x11;
                        }
                    } else if (pad->levels & 0x400) {
                        action = 0x10;
                    } else {
                        action = 0xF;
                    }
                } else if ((pad->levels & 0x4000) && pad->joymag > 0.0) {
                    if (pad->levels & 0x600) {
                        if (dang > 0.75 * PI || dang < -0.75 * PI) {
                            action = 0x12;
                        } else if (dang > PI / 4) {
                            action = 0x14;
                        } else if (dang < -PI / 4) {
                            action = 0x13;
                        } else {
                            action = 0x11;
                        }
                    } else {
                        if (dang > 0.75 * PI || dang < -0.75 * PI) {
                            action = 0xA;
                        } else if (dang > PI / 4) {
                            action = 0xC;
                        } else if (dang < -PI / 4) {
                            action = 0xB;
                        } else {
                            action = 9;
                        }
                    }
                } else if ((pad->edges & 0x2000) && pp->power_target >= 5.0) {
                    action = 7;
                } else if (pad->levels & 0x200) {
                    action = 0xF;
                } else if (pad->levels & 0x400) {
                    action = 0x10;
                }
                if (action <= 0) {
                    if (pad->joymag > 0.75) {
                        action = 0xD;
                    } else if (pad->joymag > 0.0) {
                        action = 8;
                    } else {
                        action = 1;
                    }
                }
            }
        }
    }
    switch (pp->action) {
    case 0x73:
        if (action == 0x18) {
            if (pp->start_magic & 4) {
                pp->start_magic |= 2;
            }
        } else {
            pp->start_magic |= 4;
        }
        break;
    case 0x74:
        break;
    case 0x75:
        if (action == 0x18 || action == 0x19) {
            if (!(pp->start_magic & 8)) {
                pp->throw_str += vb_elapsed;
            }
        } else {
            pp->start_magic |= 8;
        }
        break;
    }
    if (pad->levels & 0x600) {
        pp->attack_btn_hit |= pad->levels ^ pp->attack_btn_held;
        pp->attack_btn_held |= pad->levels;
    } else if (pp->attack_btn_held != 0) {
        pp->attack_btn_held = 0;
    }
    return action;
}

static inline f32 fabsf_combo(f32 x) {
    f32 y;
    *(u32 *)&x &= 0x7FFFFFFF;
    y = x;
    return y;
}


s32 combo_player(Player *pp, f32 maxdist, f32 mindp) {
    f32 mindist;
    s32 i;
    s32 closest;
    Player *q;
    worldobj *obj;
    s32 type;
    f32 dist;
    f32 dpos[3];
    f32 zuv[3];

    mindist = maxdist;
    closest = -1;
    if (pp->grab_partner != NULL || pp->grab_pending != NULL || pp->grab_node == NULL) {
        return -1;
    }
#ifdef PLATFORM_PC
    if (net_remote(pp->index)) {
        return -1;   /* their own PC says whom they take */
    }
#endif
    if (pp->flags & 0x400) {
        return -1;
    }
    if (pp->state != 1) {
        return -1;
    }
    if (pp->power_target < 50.0) {
        return -1;
    }
    obj = pp->floor_wobj;
    if (obj == NULL || (obj->flags & 0x1000)) {
        return -1;
    }
    zuv[0] = pp->mat[8];
    zuv[1] = pp->mat[9];
    zuv[2] = pp->mat[10];
    NormalVector2D(zuv);
    for (i = 0; i < MAX_PLAYERS; i++) {
        q = &players[i];
        if (i == pp->index) {
            continue;
        }
        if (q->state != 1) {
            continue;
        }
        if (q->grab_partner != NULL) {
            continue;
        }
        if (q->hud_flags & 0x50) {
            continue;
        }
        type = q->action;
        if (type >= 0x54 && type < 0x5B) {
            continue;
        }
        if (type >= 0x6B) {
            continue;
        }
        if (q->flags & 0x400) {
            continue;
        }
        if (pp->quest_state != 0 && BossType >= 0) {
            continue;
        }
        obj = q->floor_wobj;
        if (obj == NULL || (obj->flags & 0x1000)) {
            continue;
        }
        dpos[0] = q->pos[0] - pp->pos[0];
        dpos[1] = q->pos[1] - pp->pos[1];
        dpos[2] = q->pos[2] - pp->pos[2];
        if (fabsf_combo(dpos[1]) > 3.0) {
            continue;
        }
        dist = NormalVector2D(dpos);
        if (dist > mindist) {
            continue;
        }
        if (dpos[0] * zuv[0] + dpos[2] * zuv[2] < mindp) {
            continue;
        }
        closest = i;
        mindist = dist;
    }
    return closest;
}
