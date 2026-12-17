/* Player motion and collision: Xbox PMOTION.OBJ. Between player.c and psfx.c
 * in link order (splits.txt): .text 0x8008091C..0x80089120, extab
 * 0x80006B30..0x80006BE8, extabindex 0x8000A918..0x8000AA2C.
 * Emitted in reverse of the Xbox order. Xbox PlayerGetTarget, PlayerDamageEnemy,
 * PlayerDamageItem, PlayerDamagePlayer, PlayerKnockback, PlayerWorldDamage,
 * ModifyPlayerDpos ... DoPlayerStart, try_location take the same slots here
 * (bodies: enemy/critter, Item, nearest-player and world-object damage; the
 * level-intro start action player.c calls); PlayerMotion_ClipDpos has no
 * Xbox symbol. */
#include "common.h"
#include "game/game/pmotion.h"
#include "game/world/items.h"
#include "game/world/worldcol.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/mb/mb_util.h"
#include "game/mb/mb_window.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_particle.h"
#include "game/anim/action.h"
#include "game/anim/atree.h"
#include "game/sound/sounds.h"
#include "game/world/glue.h"
#include "game/world/dyngrid.h"
#include "game/world/world.h"
#include "game/world/tower.h"
#include "game/world/camera.h"
#include "game/world/gauntworld.h"
#include "game/sfx/psfx.h"
#include "game/game/clock.h"
#include "game/game/combat.h"
#include "game/boss/boss.h"
#include "game/boss/bosscam.h"
#include "game/ui/tutorial.h"
#include "game/ui/options.h"
#include "game/ui/auxscreen.h"
#include "game/game/gamemain.h"


#include "game/game/gamedefs.h"
#include "game/game/controls.h"
#include "game/game/player.h"
#include "game/enemy/critter.h"
#include "game/mbobject.h"
#include "game/enemy/enemy.h"
#include "game/sfx/sfx.h"

/* Collision scratch, .bss 0x80282850 (0x60 bytes, player_floor_col at +0x18);
 * wall_collp, wall_normal and wall_colobj are Xbox PMOTION.OBJ names.
 * PlayerCollideWalls stores the wall hit point, normal and object;
 * PlayerMotion and PlayerCollideFloor read them. player_floor_col is the FloorCollide
 * result record of get_player_pos, PlayerMotion and PlayerCollideFloor. */
static f32 wall_collp[3];
static f32 wall_normal[3];
static FloorCollisionResult player_floor_col;
static void* wall_colobj;
extern f32 atan2(f32 y, f32 x);
static f32 startxz[4][2] = {
    { 2.0f, 0.0f }, { -1.0f, 0.0f }, { 3.0f, 2.0f }, { -2.0f, 2.0f },
};
/* Per-player slot offsets: get_player_pos places player n next to player i at
 * (0.5 + col_radius) * (slot[n] - slot[i]), rotated by StartTransmitter's yaw. */
static f32 new_offset_start[4][2] = {
    { 0.0f, 0.0f }, { 0.0f, 2.0f }, { -2.0f, 2.0f }, { -2.0f, 0.0f },
};
/* The 16 candidate offsets get_player_pos tries around a partner and around the
 * level's default start. */
static f32 new_offset[16][2] = {
    { -2.0f, -2.0f }, { -2.0f, 0.0f }, { -2.0f, 2.0f }, { 0.0f, -2.0f },
    { 0.0f, 2.0f },   { 2.0f, -2.0f }, { 2.0f, 0.0f },  { 2.0f, 2.0f },
    { -2.0f, -1.0f }, { -2.0f, 1.0f }, { -1.0f, -2.0f }, { -1.0f, 2.0f },
    { 1.0f, -2.0f },  { 1.0f, 2.0f },  { 2.0f, -1.0f }, { 2.0f, 1.0f },
};
extern f32 sin(f32 angle);
extern f32 cos(f32 angle);
/* Floor object and height (mtx[3][1]) in water_col after
 * PlayerCollideFloor's first FloorCollide probe; PlayerMotion and newcam.c read
 * them. */
WorldObj* player_water_wobj;
f32 player_water_y;


static inline f32 fabsf_param(f32 x) {
    *(u32*)&x &= 0x7FFFFFFF;
    return x;
}



s32 try_location(Player *motion, Player* p, f32* position, f32* resultPosition,
                 s32* resultItem, s32 findFloor);
static inline s32 test_location(f32 *pos, f32 radius) {
    f32 y = FloorPos(pos, 1, gWorldFloorMinY, radius);

    if (gFloorCollisionResult.obj == NULL) {
        return 0;
    }
    if (fabsf_param(y - pos[1]) > 3.0) {
        return 0;
    }
    pos[1] = y;
    return 1;
}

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
    f32 pos2[3];
    f32 pos[3];
    f32 resultPos[3];
    f32 sincos[2];
    f32 r; /* both radii; declared in the second block it fails the build */
    u8 unused_74[4];
    f32 mat[16];
    s32 resultItem = -1;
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
    Player* players;

    if (gCurWorldIdx < 0) {
        return;
    }
    p = &gPlayers[num];
    p->floor_wobj = NULL;
    if (p->state != 1 && p->state != 4) {
        return;
    }
    GetObjWorldMat((OBJGRP*)p->mat, p->anchor_fwd, p->anchor_pos);
    rand4 = RandInt(4);

    if (game_mode == MG_ROUND_START || start_of_stage != 0) {
        for (i = 0; i < 4; i++) {
            if (i >= num) {
                break;
            }
            other = &gPlayers[i];
            if (other->state == 1 || other->state == 4) {
                if ((other->hud_flags & 0x20) == 0) {
                    break;
                }
            }
        }
        if (start_mode == 1) {
            found = -2;
        }
        if (i != num && i < 4) {
            Player* o = &gPlayers[i];
            o->floor_base = o->pos[1];
            CopyMat4(o->mat, p->mat);
            p->angles[0] = o->angles[0];
            p->angles[1] = o->angles[1];
            p->angles[2] = o->angles[2];
            r = 0.5 + o->col_radius;
            pos[0] = o->effectpos[0];
            pos[1] = o->effectpos[1];
            pos[2] = o->effectpos[2];
            offset[0] = r * (new_offset_start[num][0] - new_offset_start[i][0]);
            offset[1] = r * (new_offset_start[num][1] - new_offset_start[i][1]);
            ang = StartTransmitter != NULL ? StartTransmitter->pyr[1] : 0.0;
            sincos[0] = sin(ang);
            sincos[1] = cos(ang);
            pos[0] += offset[0] * sincos[1] + offset[1] * sincos[0];
            sincos[1] = cos(ang);
            sincos[0] = sin(ang);
            pos[2] += -offset[0] * sincos[0] + offset[1] * sincos[1];
            if (try_location(o, p, pos, resultPos, &resultItem, 1) != 0) {
                found = i;
            } else if (start_mode == 2) {
                CopyMat4(o->mat, p->mat);
                found = i;
            }
        }
    }

    if (found == -1) {
        players = gPlayers;
        for (n = 0; n < 4; n++) {
            i = (rand4 + n) % 4;
            if (i == num) {
                continue;
            }
            other = &players[i];
            if (other->state != 1 && other->state != 4 && other->state != 8) {
                continue;
            }
            if (other->node == NULL) {
                continue;
            }
            partner = i;
            if ((other->hud_flags & 0x20) != 0) {
                pos2[0] = other->saved_pos[0];
                pos2[1] = other->saved_pos[1];
                pos2[2] = other->saved_pos[2];
            } else {
                pos2[0] = other->pos[0];
                pos2[1] = other->pos[1];
                pos2[2] = other->pos[2];
            }
            other->floor_wobj = FloorCollide(pos2, &player_floor_col, 1, 1,
                0.5f, 4.0f, (-10.0f));
            other->floor_surf = (player_floor_col.obj != NULL)
                                         ? player_floor_col.obj->flags
                                         : 0;
            other->floor_base = player_floor_col.mtx[3][1];
            CopyMat3(other->mat, p->mat);
            p->pos[0] = pos2[0];
            p->pos[1] = pos2[1];
            p->pos[2] = pos2[2];
            p->angles[0] = other->angles[0];
            p->angles[1] = other->angles[1];
            p->angles[2] = other->angles[2];
            r = 0.5 + other->col_radius;
            k = 0;
            do {
                pos[0] = other->effectpos[0];
                pos[1] = other->effectpos[1];
                pos[2] = other->effectpos[2];
                pos[0] += r * new_offset[k][0];
                pos[2] += r * new_offset[k][1];
                if (try_location(other, p, pos, resultPos, &resultItem, 1) != 0) {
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
            other = &gPlayers[partner];
            CopyMat4(other->mat, p->mat);
            p->angles[0] = other->angles[0];
            p->angles[1] = other->angles[1];
            p->angles[2] = other->angles[2];
            if (resultItem >= 0) {
                p->pos[0] = resultPos[0];
                p->pos[1] = resultPos[1];
                p->pos[2] = resultPos[2];
                if (resultItem >= 0x10000) {
                    CritterDamage((Critter *)((u8*)CritterInsts + (resultItem & 0xFFFF) * 2784),
                                  99999.0f, -2, 0, NULL, NULL, 1);
                } else {
                    damage_enemy((Enemy *)((u8*)enemies + resultItem * 916),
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
            f32 r;
            CopyMat4((f32*)unitmat, mat);
            ang = PlayerStartYaw;
            YawMat3(mat, ang);
            r = 0.5 + p->col_radius;
            pos[0] = PlayerStartPos[0];
            pos[1] = PlayerStartPos[1];
            pos[2] = PlayerStartPos[2];
            halfR = 0.5 * r;
            ok = test_location(pos, halfR);
            i = 0;
            do {
                if (ok != 0) {
                    break;
                }
                pos[0] = PlayerStartPos[0];
                pos[1] = PlayerStartPos[1];
                pos[2] = PlayerStartPos[2];
                pos[0] += r * new_offset[i][0];
                pos[2] += r * new_offset[i][1];
                ok = test_location(pos, halfR);
                i++;
            } while (i < 16);
            if (ok == 0) {
                pos[0] = PlayerInitStartPos[0][0];
                pos[1] = PlayerInitStartPos[0][1];
                pos[2] = PlayerInitStartPos[0][2];
            }
            mat[12] = pos[0];
            mat[13] = pos[1];
            mat[14] = pos[2];
            y = FloorPos(&mat[12], 1, pos[1], 0.5f);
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
s32 PlayerCollideEnemies(Player* p, f32* from, f32* to, f32* hit, f32 range,
                       f32 height);




static inline s32 PlayerMotion_SfxIndex(Player* p) {
    Player* other = p->grab_partner;
    s32 sfx;

    if (other != NULL) {
        sfx = *(s16*)(((u8 *)PlayerData[other->index]) + 0x20);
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
    f32 from[3];
    f32 tmp[3];
    WorldObj *obj;
    s32 res;
    f32 radius;
    f32 height;
    s32 mask;

    mask = pp->floor_surf & 0x38;
    radius = new_plyr->col_radius;
    height = new_plyr->col_height;
    from[0] = pp->effectpos[0];
    from[1] = pp->effectpos[1];
    from[2] = pp->effectpos[2];
    if (floor) {
        y = FloorPos(tpos, 1, gWorldFloorMinY, 0.5 * radius);
        if (gFloorCollisionResult.obj == NULL) {
            return 0;
        }
        obj = (WorldObj *)pp->floor_wobj;
        if (obj != NULL && (obj->flags & 0x1000) && obj != gFloorCollisionResult.obj) {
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
    if (game_mode != 0x400C && LockCamReq == 0 && BossCameraMode == 0) {
        get_actual_screen_pos(0, &x, &y, new_plyr->col_pos);
        if (x < (f32)(cam_screen_min_x + 0x1E) || x > (f32)(cam_screen_max_x - 0x1E) ||
            y > (f32)(cam_screen_max_y - 0x14) || y < (f32)(cam_screen_min_y + 0x28)) {
            return 0;
        }
    }
    tpos[1] += new_plyr->anchor_fwd[1];
    if (PlayerWallCollide(from, tpos, NULL, 1.0f) != NULL) {
        return 0;
    }
    if (PlayerCollidePlayers(new_plyr, tpos, tpos, tmp, 1, radius, height) >= 0) {
        return 0;
    }
    new_plyr->collision_item = ItemCollide(from, tpos, NULL, 0, radius);
    if (new_plyr->collision_item != NULL && PlayerItemCollision(new_plyr, new_plyr->collision_item) != 0) {
        return 0;
    }
    res = PlayerCollideEnemies(new_plyr, tpos, tpos, tmp, radius, height);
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
    extern s32 DoTransporter();
    PLAYERCONTROL* ctl = &PlayerControl[pp->index];
    s32 index;
    OBJGRP *motion;
    f32 radius = pp->col_radius;
    f32 height = pp->col_height;
    f32 savedHeading;
    f32 unusedPos[3];
    f32 oldpos[3];
    f32 dpos[3];
    f32 unusedDir[3];
    f32 to[3];
    f32 hit[3];
    f32 targetDir[3];
    f32 attackDir[3];
    f32 effectMatrix[16];
    int item = -1;
    s32 unusedItems[2];
    Item* target;
    Item* firstEnemy;
    f32 reflection[3];
    f32 unusedMatrix[16];
    f32 effectVelocity[4];
    f32 bossColor[3];
    f32 localVector[3];
    f32 missileVelocity[3];
    s32 anim;
    f32 stickAngle;
    s32 motionType;
    s32 directionKind;
    s32 firstEnemyHits;
    s32 floorResult;
    s32 floorBlocked;
    s32 transporter;
    s32 wallResult;
    s32 closeTarget = 0;
    s32 hitKind = 0;
    s32 bossType;
    f32 controlYaw;
    f32 heading;
    f32 movement;
    f32 speedScale;
    f32 moveZ;
    f32 moveX;
    f32 camYaw;
    f32 facing;
    f32 moveAmount;
    f32 moveLimit;

    index = pp->index;
    target = NULL;
    anim = pp->action;
    motion = (OBJGRP *)((u8*)pp + 0x14);
    if (CheckMat4(pp->mat) == 0) {
        FatalErrorC("Bad Player Matrix", 0x800000);
        get_player_pos(index, 0);
    }

    pp->hud_flags &= ~1;
    camYaw = (f32)(atan2_inline(MboxWinPtr->worldcammat.mat[8], MboxWinPtr->worldcammat.mat[10]) + 3.141592654);
    motionType = GetPlayerDMotion(pp, camYaw);
    if (motionType == 15) {
        directionKind = 1;
    } else if (motionType == 16) {
        directionKind = 2;
    } else {
        directionKind = 0;
    }

    controlYaw = atan2_inline(motion->worldmat[2][0], motion->worldmat[2][2]);
    if (pp->action == 143 && pp->grab_partner != NULL &&
        PlayerControl[pp->grab_partner->index].joymag > 0.0f) {
        PLAYERCONTROL* otherCtl =
            &PlayerControl[pp->grab_partner->index];
        movement = otherCtl->joymag;
        stickAngle = otherCtl->joyang;
    } else if (pp->action == 8) {
        if ((f64)ctl->joymag < 0.25) {
            stickAngle = pp->move_yaw - camYaw;
        } else {
            stickAngle = ctl->joyang;
        }
        movement = 1.0f;
    } else if (!ctl->joymag && pp->char_type == 0 &&
               (pp->action == 35 || pp->action == 37)) {
        movement = 0.5f;
        stickAngle = pp->move_yaw - camYaw;
    } else {
        movement = ctl->joymag;
        stickAngle = ctl->joyang;
    }
    speedScale = movement * pp->joy_mul;

    if (gBossRuneState == 2) {
        dpos[0] = BossCritInst->worldpos[0] - motion->worldmat[3][0];
        dpos[1] = BossCritInst->worldpos[1] - motion->worldmat[3][1];
        dpos[2] = BossCritInst->worldpos[2] - motion->worldmat[3][2];
        { f32 tz_ = dpos[2]; f32 tw_ = atan2(dpos[0], tz_); heading = tw_; }
        speedScale = 0.0f;
        facing = heading;
    } else if ((f64)ctl->firemag > 0.0) {
        heading = ctl->fireang + camYaw;
        stickAngle += camYaw;
        facing = PlayerMotion_WrapAngle(stickAngle);
    } else if ((motionType >= 2 && motionType <= 6) ||
               (motionType >= 9 && motionType <= 12) ||
               (motionType >= 17 && motionType <= 20)) {
        heading = pp->move_yaw;
        facing = PlayerMotion_WrapAngle(stickAngle + camYaw);
    } else if ((f64)speedScale > 0.0) {
        {
            f64 a = stickAngle + camYaw;
            f64 w;
            if (a > 3.141592654) {
                w = a - 6.283185308;
            } else if (a <= (-3.141592654)) {
                w = 6.283185308 + a;
            } else {
                w = a;
            }
            heading = (f32)w;
        }
        facing = heading;
    } else {
        facing = heading = pp->move_yaw;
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
                dpos[2] * dpos[2] >= 0.0025000000000000005) {
            angle = atan2(dpos[0], dpos[2]) - facing; angle = PlayerMotion_WrapAngle(angle);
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
    if (gBossRuneState >= 1 && gBossRuneState <= 4 && gBossType == 35 &&
        BossActive != 0) {
        moveLimit = 2.0f * SPF;
    }
    dpos[1] = dpos[1] < 0.0f
                  ? 0.0f
                  : (dpos[1] > moveLimit ? moveLimit : dpos[1]);

    if (anim == 137) {
        moveAmount = (f32)(30.0 * SPF);
        dpos[0] = moveAmount * sin(facing);
        dpos[2] = moveAmount * cos(facing);
    } else if (motionType == 29) {
        moveAmount = (f32)(4.0 *
                           (SPF *
                            (pp->light_range * speedScale)));
        dpos[0] = moveAmount * sin(facing);
        dpos[1] = speedScale
                      ? 0.0
                      : 15.0 * SPF;
        dpos[2] = moveAmount * cos(facing);
    } else {
        moveAmount = pp->speed_mul *
                     (SPF * (pp->light_range * speedScale));
        dpos[0] += moveAmount * sin(facing);
        dpos[2] += moveAmount * cos(facing);
        dpos[0] = dpos[0] < -moveLimit
                      ? -moveLimit
                      : (dpos[0] > moveLimit ? moveLimit : dpos[0]);
        dpos[2] = dpos[2] < -moveLimit
                      ? -moveLimit
                      : (dpos[2] > moveLimit ? moveLimit : dpos[2]);
    }

    if (motion->worldmat[3][1] <= gWorldFloorMinY) {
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
    oldpos[0] = pp->effectpos[0];
    oldpos[1] = pp->effectpos[1];
    oldpos[2] = pp->effectpos[2];

    if ((pp->hud_flags & 0x20) != 0) {
        GetObjWorldMat((OBJGRP*)pp->mat, pp->anchor_fwd,
                    pp->anchor_pos);
        if (skip_wave != 0 &&
            (someone_wants_to_exit != 0 || auto_exit_flag != 0)) {
            pp->state = 4;
            pp->timer_exit = 0;
        }
        goto collision_done;
    }
    if (motionType == 29) {
        goto detach_floor;
    }

    to[0] = oldpos[0] + dpos[0];
    to[1] = oldpos[1] + dpos[1];
    to[2] = oldpos[2] + dpos[2];
    pp->special_collision_item = 0;
    floorBlocked = 0;
    firstEnemyHits = PlayerCollideItems(
        pp, oldpos, to, to, 0, &firstEnemy, radius, height);
    if (firstEnemyHits != 0) {
        Item* object = firstEnemy;
        if ((s8)object->armor >= 0 && object->health > 0 &&
            (directionKind != 0 || pp->attack_type != 0)) {
            dpos[0] = 0.0f;
            dpos[2] = 0.0f;
        } else {
            dpos[0] = to[0] - oldpos[0];
            dpos[2] = to[2] - oldpos[2];
        }
        if (anim == 137 || anim == 143) {
            s32 sfx;
            PlayerDamageItem(pp, firstEnemy, (f32)(anim == 137 ? 50.0 : 10.0), 32);
            {
                s32 sfxProbe = PlayerMotion_SfxIndex(pp);
                sfx = sfxProbe;
                if (sfxProbe >= 0) {
                    PlyrSfxDoDamage(pp->grab_partner, sfx, (-1.0f), 1.0f, pp, to);
                }
            }
            hitKind = 1;
        }
    }

    to[0] = oldpos[0] + dpos[0];
    to[1] = oldpos[1] + dpos[1];
    to[2] = oldpos[2] + dpos[2];
    {
        s32 otherIndex =
            PlayerCollidePlayers(pp, oldpos, to, to, 0, radius, height);
        if (otherIndex >= 0 && anim == 137 &&
            pp->grab_partner == &gPlayers[otherIndex] &&
            (f64)Time <
                1.5 + pp->combo_fade) {
            otherIndex = -1;
        }
        if (otherIndex >= 0) {
            Player* op = &gPlayers[otherIndex];
            if (op->idle_timer == 0) {
                if ((op->hud_flags & 4) == 0) {
                    op->light_vel[0] = 0.0f;
                    op->light_vel[1] = 0.0f;
                    op->light_vel[2] = 0.0f;
                }
                op->light_vel[0] = dpos[0] + op->light_vel[0];
                op->light_vel[1] = dpos[1] + op->light_vel[1];
                op->light_vel[2] = dpos[2] + op->light_vel[2];
                op->hud_flags = (s16)(op->hud_flags | 4);
            }
            dpos[0] = to[0] - oldpos[0];
            dpos[2] = to[2] - oldpos[2];
            if (anim == 137) {
                hitKind = 1;
            }
            if (pp->is_it > 60) {
                It = otherIndex;
                gPlayers[otherIndex].is_it = 1;
                pp->is_it = 0;
                NewHelp(50, gPlayers[It].index,
                        &gPlayers[It].col_pos);
                AudioItSwap((f32 *)&gPlayers[It].col_pos);
            }
        }
    }
    if (pp->is_it != 0) {
        pp->is_it += vb_elapsed;
    }

    oldpos[1] += 1.0;
    wallResult = PlayerCollideWalls(radius, pp, oldpos, dpos);
    if (wallResult != 0) {
        pp->wall_wobj = (WorldObj*)wall_colobj;
        PlayerWorldDamage(pp, (WorldObj*)wall_colobj, oldpos,
                             wall_collp);
        if (anim == 137) {
            hitKind = 2;
            reflection[0] = wall_normal[0];
            reflection[1] = 0.0f;
            reflection[2] = wall_normal[2];
        }
    } else {
        pp->wall_wobj = NULL;
    }

    oldpos[1] = (f32)((f64)oldpos[1] - 1.0);
    floorResult = PlayerCollideFloor(pp, oldpos, dpos, wallResult,
                                     radius, height);
    if (player_water_wobj != 0) {
        hit[0] = oldpos[0];
        hit[1] = oldpos[1];
        hit[2] = oldpos[2];
        hit[1] = pp->floor_base;
        PlayerWorldDamage(pp, player_water_wobj, oldpos, hit);
        pp->floor_cur = player_water_y;
    } else {
        pp->floor_cur = pp->floor_base;
    }
    if (pp->floor_wobj != NULL) {
        PlayerWorldDamage(pp, pp->floor_wobj, oldpos,
                             player_floor_col.mtx[3]);
    }
    if ((floorResult >= 1) ||
        (floorResult >= 0 && (pp->floor_wobj == NULL ||
         (((WorldObj *)pp->floor_wobj)->flags & 0x1000) == 0)) ||
        (floorResult == -2 && ((u32)pp->floor_wobj == 0 ||
         (pp->damagetype & 0x8000) != 0))) {
        f32 rise = pp->floor_base - motion->worldmat[3][1];
        if ((f64)rise < (-16.0) * SPF) {
            rise = (f32)((-16.0) * SPF);
        }
        dpos[1] += rise;
    }
    if (floorResult != 1) {
        wallResult = 1;
    }

    if ((pp->pdamagetype & 0x8000) == 0) {
        s32 cameraArg = wallResult != 0 ? 0 : 1;
        s32 camLimit;
        pp->camera_limit = CameraLimitPlayerDpos(index, dpos, cameraArg);
        camLimit = pp->camera_limit;
        if (!(camLimit < 5 || camLimit > 5) && anim == 137) {
            hitKind = 1;
        }
        if (wallResult != 0) {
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
        floorBlocked = PlayerNewFloor(&player_floor_col,
                                      pp, dpos);
    }

    if (floorBlocked == 0) {
        s32* savedFloor = pp->speech_req;
        s32 collision;
        to[0] = oldpos[0] + dpos[0];
        to[1] = oldpos[1] + dpos[1];
        to[2] = oldpos[2] + dpos[2];
        collision = PlayerCollideItems(
            pp, oldpos, to, hit, 1, &firstEnemy,
            (f32)(0.9 * radius), height);
        if (collision != 0) {
            collision = 1;
            if (firstEnemy->info->type != 7) {
                f32 dot = Dot2D(firstEnemy->objgrp.coll_pos[0] - oldpos[0], firstEnemy->objgrp.coll_pos[2] - oldpos[2], moveX, moveZ);
                if (dot < 0.0f) {
                    collision = 0;
                }
            }
        }
        if (collision != 0) {
            if (directionKind == 0 && pp->attack_type == 0 &&
                pp->camera_limit == 0) {
                PlayerMotion_ClipDpos(pp, (s32)oldpos, dpos, to, hit);
            } else {
                dpos[0] = 0.0f;
                dpos[2] = 0.0f;
            }
            if (anim == 137 || anim == 143) {
                s32 sfx;
                PlayerDamageItem(pp, firstEnemy, (f32)(anim == 137 ? 50.0 : 10.0), 32);
                {
                    s32 sfxProbe = PlayerMotion_SfxIndex(pp);
                    sfx = sfxProbe;
                    if (sfxProbe >= 0) {
                        PlyrSfxDoDamage(pp->grab_partner, sfx, (-1.0f), 1.0f, pp, to);
                    }
                }
                hitKind = 1;
            }
        }
        if (firstEnemyHits != 0) {
            pp->speech_req = savedFloor;
        }
    }

    transporter = DoTransporter(pp, oldpos, dpos, radius, height);
    DoExit(pp);
    if (floorBlocked == 0 && transporter != 1) {
        s32 otherIndex;
        if (transporter != 0) {
            oldpos[0] = pp->effectpos[0] + dpos[0];
            oldpos[1] = pp->effectpos[1] + dpos[1];
            oldpos[2] = pp->effectpos[2] + dpos[2];
            to[0] = oldpos[0];
            to[1] = oldpos[1];
            to[2] = oldpos[2];
        } else {
            to[0] = oldpos[0] + dpos[0];
            to[1] = oldpos[1] + dpos[1];
            to[2] = oldpos[2] + dpos[2];
        }
        otherIndex = PlayerCollidePlayers(
            pp, oldpos, to, hit, 1, (f32)(0.9 * radius), height);
        if (otherIndex >= 0) {
            if (transporter != 0) {
                dpos[0] = 0.0f;
                dpos[1] = 0.0f;
                dpos[2] = 0.0f;
            } else if (anim == 137) {
                if ((f64)Time >
                    1.5 + pp->combo_fade) {
                    hitKind = 1;
                    PlayerMotion_ClipDpos(pp, (s32)oldpos, dpos, to, hit);
                }
            } else {
                PlayerMotion_ClipDpos(pp, (s32)oldpos, dpos, to, hit);
            }
            transporter = 0;
        }
    }

    if (floorBlocked == 0 && transporter != 1) {
        f32 itemRadius = radius;
        s32 critterIndex;
        s32 specialCritter;
        if (anim == 137) {
            itemRadius = 4.0f;
        } else if (anim == 143) {
            itemRadius = 3.0f;
        }
        to[0] = oldpos[0] + dpos[0];
        to[1] = oldpos[1] + dpos[1];
        to[2] = oldpos[2] + dpos[2];
        item = PlayerCollideEnemies(pp, oldpos, to, hit, itemRadius, height);
        if (item >= 0) {
            specialCritter = 0;
            if (item >= 0x10000) {
                critterIndex = item & 0xFFFF;
                if (CritterInsts[critterIndex].hdr->desc->etype == 4) {
                    specialCritter = 1;
                }
            } else {
                critterIndex = -1;
            }
            if (transporter != 0) {
                PlayerDamageEnemy(pp, item, 0, 0, 0,
                                          9999.0f, 0.0f);
            } else if (anim == 8 && specialCritter == 0 &&
                       critterIndex < 0) {
                dpos[0] *= 0.75;
                dpos[2] *= 0.75;
            } else if (anim == 137 || anim == 143) {
                s32 sfx;
                s32 damaged = PlayerDamageEnemy(
                    pp, item, 32, hit, 0,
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
            } else if (ctl->autoattack != 0 || wallResult != 0) {
                dpos[0] = 0.0f;
                dpos[2] = 0.0f;
            } else {
                PlayerMotion_ClipDpos(pp, (s32)oldpos, dpos, to, hit);
            }
        }
    } else {
        item = -1;
    }

    if (transporter == 2) {
        pp->floor_base = gFloorCollisionResult.mtx[3][1];
        if (player_water_wobj != 0) {
            pp->floor_cur = player_water_y;
        } else {
            pp->floor_cur = pp->floor_base;
        }
    }
    goto collision_done;

detach_floor:
    pp->floor_wobj = NULL;
    MBNodeSetParent(pp->node, (mbnode *)PlayerRootNode);
    pp->hud_flags |= 1;
    pp->floor_base = gWorldFloorMinY;
    pp->floor_cur = gWorldFloorMinY;

collision_done:
    *(s32*)&pp->coll_flags = 0;

    {
        f32 targetAngle;
        f32 targetDistance;
        f32 contactRadius;
        f32 movingBias;
        s32 critterIndex;
        s32 reaction;
        s32 forceState;
        s32 specialCritter;
        Enemy* enemy;

        if ((pp->hud_flags & 0x20) != 0 &&
            (pp->damagetype & 0x4000) == 0) {
            contactRadius = 0.0f;
            movingBias = 0.0f;
            reaction = 0;
            targetDistance = 999999.0f;
            forceState = 0;
            goto store_motion_state;
        }
        targetAngle = heading;

        savedHeading = heading;
        pp->vel[0] = (f32)(0.667 * pp->vel[0]);
        pp->vel[1] = (f32)(0.667 * pp->vel[1]);
        pp->vel[2] = (f32)(0.667 * pp->vel[2]);
        reaction = PlayerKnockback(pp, &savedHeading, controlYaw);

        if (reaction < 300) {
            if (anim == 131) {
                reaction = 20;
            } else if (anim == 133) {
                reaction = 11;
            } else if (reaction < 10 && anim == 130) {
                reaction = 10;
            } else if (Time < pp->stuntime &&
                       motionType == 1) {
                reaction = 100;
            } else if (reaction < 1 && anim == 129) {
                reaction = 3;
            } else if (reaction < 1 && anim == 127) {
                reaction = 2;
            }
        }

        contactRadius = radius;
        if (directionKind != 0) {
            movingBias = 1.0f;
        } else {
            movingBias = 0.0f;
        }
        forceState = 0;
        to[0] = oldpos[0] + dpos[0];
        to[1] = oldpos[1] + dpos[1];
        to[2] = oldpos[2] + dpos[2];
        targetDistance = 999.0f;
        if (reaction >= 2) {
            attackDir[0] = motion->worldmat[2][0];
            attackDir[1] = motion->worldmat[2][1];
            attackDir[2] = motion->worldmat[2][2];
        }

        if (reaction == 300) {
            motionType = 41;
            goto state_selected;
        }
        if (reaction == 301) {
            motionType = 35;
            goto state_selected;
        }
        if (reaction == 200) {
            if (motionType != 7) {
                motionType = 33;
            }
            goto state_selected;
        }
        if (reaction == 100) {
            motionType = 32;
            dpos[0] = 0.0f;
            dpos[1] = 0.0f;
            dpos[2] = 0.0f;
            goto state_selected;
        }
        if (reaction == 30 || reaction == 31) {
            heading = savedHeading;
            motionType = 37;
            goto state_selected;
        }
        if (reaction == 21) {
            heading = savedHeading;
            motionType = 35;
            goto state_selected;
        }
        if (reaction == 20) {
            heading = savedHeading;
            motionType = 36;
            goto state_selected;
        }
        if ((u32)(reaction - 10) <= 1) {
            heading = savedHeading;
            motionType = 34;
            goto state_selected;
        }
        if ((u32)(reaction - 2) <= 1) {
            dpos[0] = 0.0f;
            dpos[1] = 0.0f;
            dpos[2] = 0.0f;
            if (anim != 127 && anim != 129) {
                motionType = 31;
            } else {
                motionType = 1;
                reaction = 0;
            }
            goto state_selected;
        }

        specialCritter = 0;
        targetDir[0] = sin(heading);
        targetDir[1] = 0.0f;
        targetDir[2] = cos(heading);
        target = pp->collision_item;
        targetDistance = PlayerGetTarget(pp, to, targetDir, attackDir,
                                         &item, &target);
        if (item >= 0x10000) {
            critterIndex = item & 0xFFFF;
            enemy = NULL;
        } else if (item >= 0) {
            enemy = (Enemy *)((u8*)enemies + item * 916);
            critterIndex = -1;
        } else {
            critterIndex = -1;
            enemy = NULL;
        }

        if ((pp->hud_flags & 0xC000) != 0 ||
            (ctl->levels & 0x5000) != 0 ||
            ctl->autoaim == 0 ||
            (f64)ctl->firemag > 0.0) {
            attackDir[0] = targetDir[0];
            attackDir[2] = targetDir[2];
        }
        { f32 tz_ = attackDir[2]; targetAngle = atan2(attackDir[0], tz_); }
        pp->melee_yaw = targetAngle - controlYaw;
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
                (f64)targetDistance < 2.0 + radius) {
                pp->coll_flags |= 2;
            }
        } else if (target != NULL) {
            pp->coll_flags |= 0x20;
            if ((f64)*(f32*)(*(u8**)target + 0x10) <= 3.5 &&
                (f64)targetDistance < 2.0 + radius) {
                pp->coll_flags |= 2;
            }
        }

        if ((AuxLevels & 0x80) != 0) {
            pp->coll_flags |= 2;
        }

        closeTarget = pp->coll_flags & 2;
        if ((pp->shield_flags & 0x80000) != 0 && enemy != NULL &&
            (s32)enemy->type == 30 &&
            (f64)fabsf_(pp->melee_yaw) < 1.570796327) {
            heading = targetAngle;
            motionType = 1;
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
            goto state_selected;
        }

        if ((f64)targetDistance < 1.0 + radius) {
            if ((pp->shield_flags & 0x200000) != 0 && item >= 0) {
                if (motionType == 1) {
                    motionType = 8;
                }
                if (motionType == 8 || motionType == 13) {
                    PlayerDamageEnemy(pp, item, 1, to, 0,
                                              3.0f,
                                              0.0f);
                }
            } else if ((pp->shield_flags & 0x400000) != 0 && item >= 0) {
                s32 damaged = PlayerDamageEnemy(
                    pp, item, 34, to, 0, 20.0f,
                    1.0f);
                if (damaged >= 0) {
                    s32 effect = StartFXNoLoop(55, NULL);
                    if (critterIndex >= 0) {
                        Critter* critter = (Critter *)(
                            (u8*)CritterInsts + critterIndex * 2784);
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
                        hit[0] = to[0] - motion->worldmat[3][0];
                        hit[1] = to[1] - motion->worldmat[3][1];
                        hit[2] = to[2] - motion->worldmat[3][2];
                    }
                    CreateDirMatrix((f32*)Effects[effect].node, hit, NULL);
                    GetWorldMat(pp->lhand, effectMatrix, NULL);
                    Effects[effect].node->mat[3][0] = effectMatrix[12];
                    Effects[effect].node->mat[3][1] = effectMatrix[13];
                    Effects[effect].node->mat[3][2] = effectMatrix[14];
                }
            } else if (anim == 8 && item >= 0 && specialCritter == 0) {
                PlayerDamageEnemy(pp, item, 32, to, 0,
                                          3.0f,
                                          1.0f);
            } else if ((motionType == 8 || motionType == 13) &&
                pp->attack_btn_hit == 0 &&
                (anim < 39 || anim > 114) && ctl->autoattack != 0) {
                if ((item >= 0 &&
                     (specialCritter == 0 || gBossType == 37 ||
                      gBossType == 41)) ||
                    (target != NULL && target->info->type == 3 &&
                     target->armor >= 0)) {
                    movingBias = 0.0f;
                    motionType = 15;
                    forceState = 1;
                }
            }
        }

state_selected:
        if (motionType < 31) {
            if (pp->speak_kind == 2) {
                pp->speak_kind = 0;
                motionType = 27;
            } else if (pp->speak_kind == 3) {
                pp->speak_kind = 0;
                motionType = 32;
            } else if (pp->speak_kind == 1 && gInWorld12 == 0) {
                pp->speak_kind = 0;
                motionType = 14;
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

        if (motionType == 8) {
            pp->movetime += SPF;
        } else if (motionType == 13) {
            if ((f64)pp->movetime < 0.1 &&
                gBossType < 0) {
                motionType = 8;
            }
            pp->movetime += SPF;
        } else {
            pp->movetime = 0.0f;
        }

        if (gBossType >= 0 && BossIndex >= 0 && GoodWizard <= 1 &&
            BossIsDead != 0 && (pp->hud_flags & 0x800) == 0) {
            motionType = 28;
        }

store_motion_state:
        pp->pmotion = motionType;

        if (pp->quest_state >= 2) {
            motionType = 1;
        }
        if (motionType == 21) {
            movingBias = 0.0f;
        }
        if ((AuxLevels & 0x40) != 0) {
            if (movement) {
                targetDistance =
                    (f32)(1.0 + contactRadius + movingBias);
            } else {
                targetDistance = 0.0f;
            }
        }
        if ((f64)targetDistance <
            1.0 + contactRadius + movingBias) {
            pp->coll_flags |= 1;
        } else if ((f64)targetDistance <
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

            switch (motionType) {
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
                } else if (pp->attack_count != 0 && movement &&
                           (pp->coll_flags & 5) != 0) {
                    pp->daction = 32;
                } else if ((pp->coll_flags & 4) != 0 &&
                           !closeTarget && movement) {
                    pp->melee_yaw = heading - controlYaw;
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
                           !closeTarget && movement) {
                    pp->melee_yaw = heading - controlYaw;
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
                    if (motionType == 25) {
                        pp->daction = 117;
                    } else if (motionType == 26) {
                        pp->daction = 115;
                        pp->start_magic |= 2;
                    } else {
                        pp->daction = 115;
                    }
                    break;
                }
                NewHelp(6, index, &pp->col_pos);
                if ((f64)ctl->joymag > 0.75) {
                    motionType = 13;
                } else if ((f64)ctl->joymag > 0.0) {
                    motionType = 8;
                } else {
                    motionType = 1;
                }
                /* fall through */
            case 1:
            case 8:
            case 13:
                if ((f64)fqdist(dpos[0], dpos[2]) > 0.01 &&
                    (pp->hud_flags & 8) != 0) {
                    pp->daction = 26;
                    { f32 tz_ = dpos[2]; heading = atan2(dpos[0], tz_); }
                } else if (reaction == 3) {
                    pp->daction = 129;
                    heading = savedHeading;
                } else if (reaction != 0) {
                    pp->daction = 27;
                    heading = savedHeading;
                } else if (motionType == 13) {
                    pp->daction = 19;
                } else if (motionType == 8) {
                    pp->daction = 17;
                } else {
                    pp->daction = 0;
                }
                break;
            case 31:
                if (reaction == 3) {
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
                heading = savedHeading;
                break;
            case 35:
                pp->daction = 131;
                heading = savedHeading;
                break;
            case 36:
                pp->daction = 133;
                heading = savedHeading;
                break;
            case 37:
                pp->daction = 135;
                heading = savedHeading;
                break;
            default:
                pp->daction = 0;
                break;
            }
        }
        /* PlayerMotion+0x2624: quest_state on a boss level, then DoPlayerAction. */
        if (pp->quest_state != 0 && (bossType = gBossType) >= 0) {
            if (gBossRuneEffect < 0 && pp->quest_state < 4) {
                switch (bossType) {
                case 34:
                case 35:
                case 36:
                case 37:
                case 38:
                case 39:
                    gBossRuneEffect = StartFXSub(92, NULL, 0, 0x800,
                                              999999.0f);
                    if (!(gBossRuneEffect < 0)) {
                        MBTreeSetAmbientAdd(
                            Effects[gBossRuneEffect].node,
                            0x1FF, 1);
                        SfxSetParent(gBossRuneEffect,
                                     pp->hand_node);
                        pp->shield_object =
                            Effects[gBossRuneEffect].node;
                    }
                    break;
                default: {
                                    hit[0] = 0.0f;
                hit[1] = 8.0f;
                hit[2] = 0.0f;
                gBossRuneEffect = StartFXSub(92, hit, 0, 0x880,
                                              999999.0f);
                    if (!(gBossRuneEffect < 0)) {
                        MBTreeSetAmbientAdd(
                            Effects[gBossRuneEffect].node,
                            0x1FF, 1);
                        SfxSetParent(gBossRuneEffect,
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
                switch (gBossType) {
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
            if (pp->floor_cur > pp->floor_base) {
                pp->shadow->mat[3][0] = motion->worldmat[3][0];
                pp->shadow->mat[3][1] = motion->worldmat[3][1];
                pp->shadow->mat[3][2] = motion->worldmat[3][2];
                pp->shadow->mat[3][1] =
                    (f32)(0.1 + pp->floor_cur);
                MBTreeSetAltTex(pp->shadow, -2,
                                TextureSplash, 1);
                MBTreeClearFlags(pp->shadow, 2, 0);
            } else {
                pp->shadow->mat[3][0] = motion->worldmat[3][0];
                pp->shadow->mat[3][1] = motion->worldmat[3][1];
                pp->shadow->mat[3][2] = motion->worldmat[3][2];
                pp->shadow->mat[3][1] =
                    (f32)(0.1 + pp->floor_base);
                MBTreeSetAltTex(pp->shadow, -1, 0, 1);
                MBTreeClearFlags(pp->shadow, 2, 0);
            }

            if ((pp->act_bits & ~1U) != 0) {
                f32 bossDamage = 0.0f;
                f32 damageScale = 0.0f;
                f32 weight = 0.0f;
                f32 effectRadius = 2.0f;
                s32 effect = -1;
                s32 particleTexture = -1;
                u32 effectFlags = 0;
                void* hitNode = NULL;

                switch (gBossType) {
                case 34:
                case 35:
                case 36:
                case 37:
                case 38:
                case 39:
                case 41:
                    if (gBossRuneEffect >= 0) {
                        gBossRuneEffect = DeleteEffect(gBossRuneEffect, 1);
                        pp->shield_object = 0;
                    }
                    break;
                default:
                    break;
                }
                pp->quest_state = 0;
                pp->act_bits = 0;
                AudioLegendItem(2, pp->col_pos);

                bossColor[0] = 0.0f;
                bossColor[1] = 0.0f;
                bossColor[2] = 0.0f;

                switch (gBossType) {
                case 35: {
                    Critter** link = &BossCritInst->child;
                    hitNode = (*link)->child->headnode;
                    while (((mbnode *)hitNode)->child != NULL) {
                        hitNode = ((mbnode *)hitNode)->child;
                    }
                    bossColor[0] = 12.566371f;
                    bossDamage = 20.0f;
                    bossColor[1] = 0.0f;
                    bossColor[2] = 1.5707964f;
                    damageScale =
                        (f32)(1.5 * (*link)->child->health);
                    particleTexture =
                        MBOX_FindTexture("CHIMKEY_PART", NULL);
                    break;
                }
                case 38:
                    hitNode = BossCritInst->eyenode;
                    effectFlags = 0x20000;
                    bossDamage = 20.0f;
                    damageScale =
                        (f32)(0.1 * BossCritInst->health);
                    particleTexture =
                        MBOX_FindTexture("PARTICLE1_A", NULL);
                    break;
                case 34:
                    hitNode = BossCritInst->root;
                    bossDamage = 20.0f;
                    bossColor[0] = 12.566371f;
                    bossColor[1] = 0.0f;
                    bossColor[2] = 1.5707964f;
                    damageScale =
                        (f32)(0.1 * BossCritInst->health);
                    particleTexture =
                        MBOX_FindTexture("PARTICLE1_A", NULL);
                    break;
                case 36:
                    weight = 5.0f;
                    hit[0] = BossCritInst->attn_pos[0];
                    effectRadius = weight;
                    hit[1] = BossCritInst->attn_pos[1];
                    hit[2] = BossCritInst->attn_pos[2];
                    bossDamage = 20.0f;
                    damageScale =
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
                    damageScale =
                        (f32)(0.25 * BossCritInst->health);
                    CritterDamage(BossCritInst, damageScale, pp->index, 0, NULL,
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
                        gBossRuneBeamEffect = effect;
                    }
                    damageScale =
                        (f32)(0.1 * BossCritInst->health);
                    CritterDamage(BossCritInst, damageScale, pp->index, 0, NULL,
                                  NULL, 0);
                    BossCritInst->maxfballtime = 0.5f;
                    hit[0] = BossCritInst->initpos[0];
                    hit[1] = BossCritInst->initpos[1];
                    hit[2] = BossCritInst->initpos[2];
                    hit[1] += 10.0;
                    bossDamage = 20.0f;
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
                        gBossRuneBeamEffect = effect;
                    }
                    damageScale =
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
                        gBossRuneBeamEffect = effect;
                    }
                    damageScale =
                        (f32)(0.1 * BossCritInst->health);
                    CritterDamage(BossCritInst, damageScale, pp->index, 0, NULL,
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
                    damageScale =
                        (f32)(0.1 * BossCritInst->health);
                    CritterDamage(BossCritInst, damageScale, pp->index, 0, NULL,
                                  NULL, 0);
                    BossCritInst->maxfballtime = 0.5f;
                    break;
                }

                if ((f64)bossDamage > 0.0) {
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
                        effectVelocity[0] *= bossDamage;
                        effectVelocity[1] *= bossDamage;
                        effectVelocity[2] *= bossDamage;
                        SfxSetPhysics(effect, effectVelocity, bossColor,
                                    weight, effectRadius);
                    } else {
                        hit[0] = (f32)(pp->mat[8] + (f64)pp->col_pos[0]);
                        hit[1] = (f32)(pp->mat[9] + (f64)pp->col_pos[1]);
                        hit[2] = (f32)(pp->mat[10] + (f64)pp->col_pos[2]);
                        hit[1] += 2.0;
                        effect = StartFXSub(93, hit, effectFlags | 8, 0,
                                            6.0f);
                        SfxSetPhysics(effect, NULL, bossColor, 0.0f,
                                    effectRadius);
                        SfxSetHitTarget(effect, hitNode, bossDamage);
                    }
                    SfxSetDamage(effect, 0, pp->index, damageScale, 0.0f, 0.0f);
                }

                if (effect >= 0) {
                    MBTreeSetAmbientAdd(Effects[effect].node, 0x1FF, 1);
                    if (particleTexture >= 0) {
                        void* psys = MBNewPsysDefault(
                            (f32*)unitmat,
                            Effects[effect].node, 0, 1);
                        if (psys != NULL) {
                            MBTreeSetFlags(psys, 0x880, 1);
                            MBPsysSetPTime(psys, 0.5f, 0.5f);
                            MBPsysSetPParm(psys, 3, 1.0f, 1.0f, 1.0f, 0.0f);
                            MBPsysSetPParm(psys, 4, 2.0f, 2.0f, 2.0f, 2.0f);
                            MBPsysSetPTex(psys, particleTexture);
                            MBPsysSetERate4(psys, 30.0f, 30.0f, 30.0f, 30.0f);
                            MBPsysSetETime(psys, 3.0f, 0.034f);
                            MBPsysSetPSpeed(psys, 1.0f);
                        }
                    }
                }
            }

            pp->move_yaw = heading;
            pp->angles[1] = heading;
            CreateYPRMatrix((f32*)((u8*)pp + 0x14),
                            pp->angles);
            pp->hud_flags |= 1;
            goto player_motion_grab_update;
        }

        /* PlayerMotion+0x31D4: hud_flags 0x20, act_bits 0x02000000 and 0x01000000. */
        if ((pp->hud_flags & 0x20) != 0) {
            if (pp->floor_cur > pp->floor_base) {
                pp->shadow->mat[3][0] = motion->worldmat[3][0];
                pp->shadow->mat[3][1] = motion->worldmat[3][1];
                pp->shadow->mat[3][2] = motion->worldmat[3][2];
                pp->shadow->mat[3][1] =
                    (f32)(0.1 + pp->floor_cur);
                MBTreeSetAltTex(pp->shadow, -2,
                                TextureSplash, 1);
                MBTreeClearFlags(pp->shadow, 2, 0);
            } else {
                pp->shadow->mat[3][0] = motion->worldmat[3][0];
                pp->shadow->mat[3][1] = motion->worldmat[3][1];
                pp->shadow->mat[3][2] = motion->worldmat[3][2];
                pp->shadow->mat[3][1] =
                    (f32)(0.1 + pp->floor_base);
                MBTreeSetAltTex(pp->shadow, -1, 0, 1);
                MBTreeClearFlags(pp->shadow, 2, 0);
            }
            goto player_motion_grab_update;
        }

        if (pp->attack_type > 0 && pp->attack_type < 11 &&
            pp->attack_type != 7 &&
            (ctl->levels & 0x5000) == 0 && ctl->autoaim != 0 &&
            0.0 == speedScale &&
            0.0 == ctl->firemag) {
            { f32 tz_ = attackDir[2]; heading = atan2(attackDir[0], tz_); }
        }

        to[0] = oldpos[0] + dpos[0];
        to[1] = oldpos[1] + dpos[1];
        to[2] = oldpos[2] + dpos[2];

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
                    s32 object = MBOX_ReallyFindObject(
                        "POJOBODY1_HE#1", powerup_model,
                        powerup_model, 1);
                    s32* found;
                    if ((found = (s32 *)AtreeFindMbidxNode(pp->special_anim.root,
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

        targetDir[0] = sin(controlYaw);
        targetDir[1] = 0.0f;
        targetDir[2] = cos(controlYaw);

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
                MulVecMat4(localVector, hit, (f32*)((u8*)pp + 0x14));
                localVector[0] = attackDir[0];
                localVector[1] = attackDir[1];
                localVector[2] = attackDir[2];

                if (gBossType >= 0) {
                    adjusted = ModifyPlayerDpos(pp, targetDir, localVector, targetDistance, 0.03f, pp->atts_damagetype, item, (u32)target);
                    projectileHeight = 0.0f;
                    missileVelocity[0] = localVector[0] * adjusted;
                    missileVelocity[1] = localVector[1] * adjusted;
                    missileVelocity[2] = localVector[2] * adjusted;
                    CalcTargetDir(missileVelocity, 50.0f,
                                  0.02f, projectileHeight,
                                  projectileHeight);
                } else {
                    adjusted = ModifyPlayerDpos(pp, targetDir, localVector, targetDistance, 0.03f, pp->atts_damagetype, item, (u32)target);
                    projectileHeight = 10.0f;
                    missileVelocity[0] = localVector[0] * adjusted;
                    missileVelocity[1] = localVector[1] * adjusted;
                    missileVelocity[2] = localVector[2] * adjusted;
                    CalcTargetDir(missileVelocity, 50.0f,
                                  0.02f, projectileHeight,
                                  (-0.5f));
                }

                if ((pp->flags & 0x80) != 0) {
                    StartFamiliarFireBall(4, index, hit, missileVelocity,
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

                if (pp->collision_item == NULL && !ctl->joymag) {
                    hit[0] = (f32)(targetDir[0] *
                                   (2.0 * pp->col_radius) +
                                   oldpos[0]);
                    hit[1] = (f32)(targetDir[1] *
                                   (2.0 * pp->col_radius) +
                                   oldpos[1]);
                    hit[2] = (f32)(targetDir[2] *
                                   (2.0 * pp->col_radius) +
                                   oldpos[2]);
                    PlayerCollideItems(pp, oldpos, hit, NULL, 0,
                                         NULL, radius, height);
                }

                targetDistance = PlayerGetTarget(
                    pp, to, targetDir, attackDir, &item, &target);
                if (item >= 0x10000) {
                    critterIndex = item & 0xFFFF;
                    enemy = NULL;
                } else if (item >= 0) {
                    enemy = (Enemy *)((u8*)enemies + item * 916);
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
                    hitRange = (f32)(1.0 + (1.0 + radius));
                } else {
                    hitRange = (f32)(2.0 + radius);
                }
                to[0] = oldpos[0] + targetDir[0] *
                                      (f32)(2.0 + radius);
                to[1] = oldpos[1] + targetDir[1] *
                                      (f32)(2.0 + radius);
                to[2] = oldpos[2] + targetDir[2] *
                                      (f32)(2.0 + radius);

                if (targetDistance < hitRange) {
                    if (item >= 0) {
                        if (critterIndex >= 0) {
                            Critter* critter = (Critter *)(
                                (u8*)CritterInsts + critterIndex * 2784);
                            hit[0] = critter->coll_pos[0];
                            hit[1] = critter->coll_pos[1];
                            hit[2] = critter->coll_pos[2];
                        } else {
                            hit[0] = enemy->objgrp.coll_pos[0];
                            hit[1] = enemy->objgrp.coll_pos[1];
                            hit[2] = enemy->objgrp.coll_pos[2];
                        }
                        if (FastWallCollide(oldpos, hit, NULL, 0) == 0) {
                            s32 damaged = PlayerDamageEnemy(
                                pp, item, damageFlags, to, 1,
                                damage, 0.0f);
                            if (enemy == NULL ||
                                (f64)enemy->hht >
                                    2.0) {
                                pp->fall_frames +=
                                    damaged != 0 ? 3 : 1;
                                pp->fall_time = Time;
                            }
                        }
                    } else if (target != NULL) {
                        PlayerDamageItem(pp, target, damage,
                                               damageFlags);
                    } else if (GamePrefs.multiplayer == 2) {
                        PlayerDamagePlayer(pp, targetDir,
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
                    if (gBossType >= 0) {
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
                f32 adjusted = ModifyPlayerDpos(pp, targetDir, attackDir, targetDistance, missileDamage, missileFlags, item, (u32)target);
                PlayerStartMissile(pp, attackDir, missileFlags,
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
                (gBossRuneState <= 0 || gBossRuneState >= 5)) {
                s32 magicMode;
                if ((pp->act_bits & 0x40000) != 0) {
                    magicMode = (ctl->levels & 0x10000) != 0 ? 3 : 2;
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
            s32 grabKind;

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
                    NormalVector2D(reflection);
                    ReflectVector2D(motion->worldmat[2], reflection, hit);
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
                {
                    f64 d = heading - controlYaw;
                    if (d > 3.141592654) {
                        d = d - 6.283185308;
                    } else if (d <= (-3.141592654)) {
                        d = 6.283185308 + d;
                    }
                    deltaYaw = (f32)d;
                }
                if (deltaYaw > turnStep) {
                    newYaw = controlYaw + turnStep;
                } else if (deltaYaw < -turnStep) {
                    newYaw = controlYaw - turnStep;
                } else {
                    newYaw = heading;
                }
                if ((u32)(motionType - 34) <= 1) {
                    pp->move_yaw = heading;
                } else {
                    pp->move_yaw = newYaw;
                }
            }

            {
                if ((f64)fabsf_param(pp->angles[1] - newYaw) > 0.0001) {
                    pp->hud_flags |= 1;
                }
            }
            pp->angles[1] = newYaw;
            CreateYPRMatrix((f32*)((u8*)pp + 0x14), pp->angles);

            {
                if (pp->floor_cur > pp->floor_base) {
                    pp->shadow->mat[3][0] = motion->worldmat[3][0];
                    pp->shadow->mat[3][1] = motion->worldmat[3][1];
                    pp->shadow->mat[3][2] = motion->worldmat[3][2];
                    pp->shadow->mat[3][1] =
                        (f32)(0.1 + pp->floor_cur);
                    MBTreeSetAltTex(pp->shadow, -2,
                                    TextureSplash, 1);
                    MBTreeClearFlags(pp->shadow, 2, 0);
                } else {
                    pp->shadow->mat[3][0] = motion->worldmat[3][0];
                    pp->shadow->mat[3][1] = motion->worldmat[3][1];
                    pp->shadow->mat[3][2] = motion->worldmat[3][2];
                    pp->shadow->mat[3][1] =
                        (f32)(0.1 + pp->floor_base);
                    MBTreeSetAltTex(pp->shadow, -1, 0, 1);
                    MBTreeClearFlags(pp->shadow, 2, 0);
                }
            }

            if ((pp->flags & 1) != 0) {
                anode* root = pp->atree.root;
                ((mbnode *)root->obj)->mat[3][1] =
                    (f32)(1.5 + ((animdata *)root->anim)->xpos[1]);
            } else {
                anode* root = pp->atree.root;
                ((mbnode *)root->obj)->mat[3][1] =
                    ((animdata *)root->anim)->xpos[1];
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

player_motion_grab_update:
            if ((pp->flags & 0x400) != 0 &&
                pp->grab_partner == NULL) {
                grabKind = -1;
            } else {
                grabKind = pp->char_type;
            }
            stickAngle = pp->atree.animinfo.frame;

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
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + 18);
                    break;
                case 35:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + 12);
                    break;
                case 37:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + 16);
                    break;
                case 99:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + 20);
                    break;
                case 84:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + 14);
                    break;
                case 86:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + 22);
                    break;
                case 87:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + 24);
                    sfx2 = *(s16*)(((u8 *)PlayerData[index]) + 26);
                    break;
                case 88:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + 28);
                    comboMode = 1;
                    break;
                case 90:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + 30);
                    break;
                case 123:
                    sfx1 = *(s16*)(((u8 *)PlayerData[index]) + 34);
                    break;
                }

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

f32 ModifyPlayerDpos(Player *player, f32 *targetDir, f32 *dir, f32 unused, f32 scale, u32 flags, s32 item, u32 target) {
    f32 dot;
    f32 len;
    f32 y;

    dot = targetDir[0] * dir[0] + targetDir[2] * dir[2];
    len = fqdist(dir[0], dir[2]);
    y = player->floorslope;
    if (y > 0.707) {
        y = 0.707f;
    }
    if ((player->floor_surf & 8) && y > 0.0f && y < 0.5) {
        y = 0.5f;
    }
    if (player->char_type == 4) {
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


int PlayerMotion_ClipDpos(Player *self, s32 unused, f32 *vel, f32 *a, f32 *b) {
    s32 n = 0;
    f32 dx = b[0] - a[0];
    f32 dz = b[2] - a[2];

    if (dx > 0.0f && vel[0] < 0.0f) {
        vel[0] += dx;
        if (vel[0] > 0.0f) {
            vel[0] = 0.0f;
        }
        n = 1;
    } else if (dx < 0.0f && vel[0] > 0.0f) {
        vel[0] += dx;
        if (vel[0] < 0.0f) {
            vel[0] = 0.0f;
        }
        n = 1;
    } else {
        self->light_vel[0] += FPS * dx;
        vel[0] = 0.0f;
    }
    if (dz > 0.0f && vel[2] < 0.0f) {
        vel[2] += dz;
        if (vel[2] > 0.0f) {
            vel[2] = 0.0f;
        }
        n++;
    } else if (dz < 0.0f && vel[2] > 0.0f) {
        vel[2] += dz;
        if (vel[2] < 0.0f) {
            vel[2] = 0.0f;
        }
        n++;
    } else {
        self->light_vel[2] += FPS * (b[2] - a[2]);
        vel[2] = 0.0f;
    }
    return n;
}

void PlayerWorldDamage(Player *pp, WorldObj *wobj, f32 *ppos, f32 *colpos)
{
    f32 dir[3];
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
    dir[0] = ppos[0] - colpos[0];
    dir[1] = 0.0f;
    dir[2] = ppos[2] - colpos[2];
    NormalVector2D(dir);
    switch ((s32)flags & 0xF0000) {
    case 0x10000:
    case 0x60000:
    default:
        pp->floor_fx_time = 1.0 + Time;
        damage_player(pp->index, 5.0f, 1, 0, NULL);
        break;
    case 0x20000:
        damage_player(pp->index, 10.0f, 1, 0x10, dir);
        pp->floor_fx_time = 1.0 + Time;
        break;
    case 0x30000:
    case 0x40000:
    case 0x50000:
        pp->floor_fx_time = 1.0 + Time;
        damage_player(pp->index, 15.0f, 1, 0x20, dir);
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
    f32 v[4];
    s32 i;
    s32 best_i;
    Player *p;
    f32 best;
    f32 d;

    best = 2.0 + pp->col_radius;
    best_i = -1;
    for (i = 0; i < 4; i++) {
        p = &gPlayers[i];
        if (p != pp && p->state == 1) {
            v[0] = p->pos[0] - pp->pos[0];
            v[1] = p->pos[1] - pp->pos[1];
            v[2] = p->pos[2] - pp->pos[2];
            d = NormalVector(v);
            if (!(DotVec(v, facedir) < 0.707)) {
                d = d - p->col_radius;
                if (!(d >= best)) {
                    best = d;
                    best_i = i;
                }
            }
        }
    }
    if (best_i >= 0) {
        damage_player(best_i, amt, 2, dmgtype, v);
    }
}


void PlayerDamageItem(Player *player, Item *item, f32 damage, s32 flags) {
    f32 pos[3];
    f32 dist;
    iteminfo *obj;
    s32 type;
    s32 exact;

    if (0.0f == damage) {
        damage = player->stat_damage;
    }
    if (item != NULL) {
        pos[0] = item->objgrp.attn_pos[0];
        pos[1] = item->objgrp.attn_pos[1];
        pos[2] = item->objgrp.attn_pos[2];
        pos[1] += 3.0;
        dist = DamageItem(item, damage, flags, player->index);
        exact = (dist == 0.0) ? 1 : 0;
        if (dist >= 0.0) {
            PlayerDamagedItem(player, item, exact);
            obj = (iteminfo *)(item->info);
            type = obj->type;
            if (type == 3) {
                did_action = 1;
            } else if (type == 10) {
                if (obj->info.desc[0] == 0) {
                    NewHelp(0x14, player->index, pos);
                }
                did_action = 1;
            }
        }
    }
}


s32 PlayerDamageEnemy(Player *player, s32 target, s32 flags, f32 *effectPos, s32 altExp, f32 damage, f32 delay) {
    Critter *obj;
    Enemy *ent;
    s32 ret = -1;
    s32 type;
    f32 vec[5];

    if (target >= 0x10000) {
        obj = (Critter *)((u8 *)CritterInsts + (u16)target * sizeof(Critter));
        ent = NULL;
    } else if (target >= 0) {
        ent = (Enemy *)((u8 *)enemies + target * sizeof(Enemy));
        obj = NULL;
    } else {
        return -1;
    }
    if (delay > 0.0) {
        if (ent != NULL) {
            if (Time < ent->fxhittime[player->index + 1]) {
                return -1;
            }
        } else if (obj != NULL) {
            if (CritterNoHit(obj, player->index + 1) != 0) {
                return -1;
            }
        }
    }
    if (0.0f == damage) {
        damage = player->stat_damage;
    }
    if (player->flags & 0x100) {
        damage *= 2.0;
    }
    vec[0] = player->mat[8];
    vec[1] = player->mat[9];
    vec[2] = player->mat[10];
    vec[1] = 0.05 * damage;
    if (vec[1] > 2.0) {
        vec[1] = 2.0f;
    }
    if (ent != NULL) {
        s32 t = ent->state;
        type = t;
        if (ent->health > 0.0 && (t == 1 || t == 6)) {
            ret = damage_enemy(ent, damage, player->index, flags, effectPos, vec, 1);
        }
        if (ret >= 0) {
            PlayerDamagedEnemy(player, ent, type, ret, altExp);
        }
        if (delay > 0.0) {
            ent->fxhittime[player->index + 1] = Time + delay;
        }
    } else if (obj != NULL) {
        ret = CritterDamage(obj, damage, player->index, flags, effectPos, vec, 1);
        if (delay > 0.0) {
            CritterSetFxHitTime(delay, obj, player->index + 1);
        }
    }
    return ret;
}

/* Attack target from pos along dir. Keeps the incoming *hitp (critter if
 * >= 0x10000, else enemy) or *itemp if still in range and in front; else the
 * nearest of closest_enemy, CritterLineCollide and closest_generator within
 * range (30, 200 with a boss); with option data[7] == 2 also the other
 * players. With nothing in range, *out is the facing direction. A hit behind
 * a type-7 collision_item is dropped. Returns the distance (range if none).
 * `force` is never set, so the BossCritInst block under it is dead code. */
f32 PlayerGetTarget(Player *pp, f32 *ppos, f32 *facedir, f32 *attdir, int *enemyidx, Item **tgtitem) {
    s32 force;
    f32 best;
    f32 range;
    f32 cone;
    f32 dist;
    u8 pad[12];
    f32 vec[4];
    s32 hit;
    Item *item;
    f32 tpos[4];
    u8 unused[8];
    u8 *e;
    u8 *p;
    s32 i;

    hit = *enemyidx;
    force = FALSE;
    item = tgtitem != NULL ? *tgtitem : NULL;
    range = 30.0f;
    best = range;
    if (BossCritInst != NULL) {
        range = 200.0f;
        best = range;
    }
    if (hit >= 0x10000) {
        e = (u8 *)CritterInsts + (u16)hit * sizeof(Critter);
        tpos[0] = ((Critter *)e)->coll_pos[0];
        tpos[1] = ((Critter *)e)->coll_pos[1];
        tpos[2] = ((Critter *)e)->coll_pos[2];
        best = CritterLineRootColSub((Critter *)e, ppos, facedir, 0.707f, 0.0f, attdir);
    } else if (hit >= 0) {
        e = (u8 *)enemies + hit * sizeof(Enemy);
        if ((s32)((Enemy *)e)->type != 0x1F) {
            tpos[0] = ((Enemy *)e)->objgrp.coll_pos[0];
            tpos[1] = ((Enemy *)e)->objgrp.coll_pos[1];
            tpos[2] = ((Enemy *)e)->objgrp.coll_pos[2];
            attdir[0] = tpos[0] - ppos[0];
            attdir[1] = tpos[1] - ppos[1];
            attdir[2] = tpos[2] - ppos[2];
            best = NormalVector(attdir) - ((Enemy *)e)->rad;
            if (best > 0.0f || (s32)((Enemy *)e)->type == 0x1E) {
                if (attdir[0] * facedir[0] + attdir[1] * facedir[1] + attdir[2] * facedir[2] < 0.5f) {
                    best = range;
                } else {
                    force = FALSE;
                }
            } else {
                force = FALSE;
            }
        }
    }
    if (best >= range && item != NULL && item->armor >= 0) {
        attdir[0] = item->objgrp.coll_pos[0] - ppos[0];
        attdir[1] = item->objgrp.coll_pos[1] - ppos[1];
        attdir[2] = item->objgrp.coll_pos[2] - ppos[2];
        best = NormalVector2D(attdir) - *(f32 *)(*(u8 **)item + 0xC);
        if (attdir[0] * facedir[0] + attdir[1] * facedir[1] + attdir[2] * facedir[2] < 0.707f) {
            best = range;
        } else {
            force = FALSE;
        }
    }
    if (best >= range) {
        if (GamePrefs.difficulty >= 1) {
            cone = 0.707f;
        } else {
            cone = 0.5f;
        }
        best = closest_enemy(cone, range, ppos, facedir, attdir, &hit, (s32)pp->stat_armor);
        p = (u8 *)CritterLineCollide(ppos, facedir, cone, range, vec, &dist);
        if (p != NULL && dist < best) {
            if ((u32)((Critter *)p)->hdr == 0) {
                FatalErrorC("Ack!", 0x800000);
            }
            best = dist;
            attdir[0] = vec[0];
            attdir[1] = vec[1];
            attdir[2] = vec[2];
            hit = ((Critter *)p)->index | 0x10000;
        }
        dist = closest_generator(ppos, facedir, vec, &item, cone, range);
        if (dist < best) {
            best = dist;
            attdir[0] = vec[0];
            force = FALSE;
            attdir[1] = vec[1];
            attdir[2] = vec[2];
            hit = -1;
        }
    }
    if (GamePrefs.multiplayer == 2 && best >= range) {
        for (i = 0; i < 4; i++) {
            p = (u8 *)gPlayers + i * 0x335C;
            if (p != (u8 *)pp && ((Player *)p)->state == 1) {
                attdir[0] = ((Player *)p)->pos[0] - ppos[0];
                attdir[1] = ((Player *)p)->pos[1] - ppos[1];
                attdir[2] = ((Player *)p)->pos[2] - ppos[2];
                dist = NormalVector(attdir);
                if (attdir[0] * facedir[0] + attdir[1] * facedir[1] + attdir[2] * facedir[2] < 0.707f) {
                    continue;
                }
                dist -= ((Player *)p)->col_radius;
                if (dist >= best) {
                    continue;
                }
                best = dist;
            }
        }
    }
    if (force) {
        if (hit < 0) {
            hit = *(s16 *)BossCritInst | 0x10000;
        }
    } else if (best >= range) {
        f32 dx;
        f32 dy;
        f32 dz;
        f32 len;

        hit = -1;
        dx = ppos[0] - pp->effectpos[0];
        dz = ppos[2] - pp->effectpos[2];
        dy = ppos[1] - pp->effectpos[1];
        len = fqdist(dx, dz);
        if (len < 0.05) {
            attdir[1] = 0.0f;
        } else {
            attdir[1] = dy / len;
        }
        attdir[0] = sin(pp->angles[1]);
        attdir[2] = cos(pp->angles[1]);
        NormalVector(attdir);
    }
    if (hit >= 0) {
        if (pp->collision_item != NULL && pp->collision_item->info->type == 7) {
            vec[0] = tpos[0] - ppos[0];
            vec[1] = tpos[1] - ppos[1];
            vec[2] = tpos[2] - ppos[2];
            NormalVector(vec);
            vec[0] = vec[0] * (2.0 * pp->col_radius) + ppos[0];
            vec[1] = vec[1] * (2.0 * pp->col_radius) + ppos[1];
            vec[2] = vec[2] * (2.0 * pp->col_radius) + ppos[2];
            dist = ItemCollSub(pp->collision_item, ppos, vec, NULL, pp->col_radius,
                               pp->col_height);
            if (dist >= 0.0) {
                hit = -1;
                best = range;
            }
        }
    }
    if (enemyidx != NULL) {
        *enemyidx = hit;
    }
    if (tgtitem != NULL) {
        *tgtitem = item;
    }
    return best;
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

s32 DoTransporter(Player *player, f32 *from, f32 *dpos, f32 radius) {
    TransporterVec3 pos;
    f32 dx;
    f32 dz;
    s32 prev;
    u8 *target;

    prev = player->trans_count;
    if (prev > 0) {
        if ((player->trans_count = prev - vb_elapsed * 2) < 0) {
            player->trans_count = 0;
        }
        if (player->trans_count >= 30) {
            MBTreeSetAlpha((mbnode *)player->node, 255 - (player->trans_count - 30) * 255 / 30, 1);
        } else {
            MBTreeSetAlpha((mbnode *)player->node, player->trans_count * 255 / 29, 1);
        }
        if (prev >= 30 && player->trans_count < 30) {
            TransporterVec3_Copy(&pos, (TransporterVec3 *)player->transport_pos);
            TransporterFindFloor(&pos, radius);
            dx = pos.x - from[0];
            dpos[0] = dx;
            dz = pos.z - from[2];
            dpos[2] = dz;
            dpos[1] = gFloorCollisionResult.mtx[3][1] - player->pos[1];
            player->trans_away = 1;
            NewHelp(9, player->index, player->col_pos);
            return 2;
        }
        return 1;
    }
    target = (u8 *)player_collis_trans(player);
    if (target != NULL) {
        if (player->trans_away <= 0) {
            TransporterVec3_Copy(&pos, (TransporterVec3 *)(target + 0x34));
            TransporterVec3_Copy((TransporterVec3 *)player->transport_pos, &pos);
            if (PointVisible(-radius, (f32 *)&pos) != 0) {
                if (TransporterFindFloor(&pos, radius) != NULL) {
                    AudioTransport((f32 *)&pos);
                    player->trans_count = 60;
                }
                return 1;
            }
        }
    } else if (player->trans_away > 0) {
        player->trans_away -= 1;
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
        if (gBossType < 0 && NumInGamePlayers > 1 && end_of_stage == 0 && skip_wave < 3) {
            NewHelp(0xB, pp->index, pp->col_pos);
        }
    } else if (pp->state == 4) {
        pp->state = 1;
    }
}


s32 PlayerCollideItems(Player *pp, f32 *ppos, f32 *npos, f32 *colp, s32 any, Item **res, f32 rad, f32 hht) {
    f32 pos[3];
    Item *p;
    Item *result;
    s32 resultHit;
    s32 count;
    f32 d;
    f32 best;
    s32 i;
    s32 skip;
    s32 hit;

    best = 0.0f;
    result = NULL;
    resultHit = 0;
    count = 0;
    if ((u32)(gBossType - 0x2A) <= 1) {
        StartItemGrid(npos, 50.0 + rad);
    } else {
        StartItemGrid(npos, rad);
    }
    while ((i = NextGridItem()) >= 0) {
        p = (Item *)((u8 *)Items + i * sizeof(Item));
        skip = 0;
        switch (p->info->type) {
        case 1:
            if ((u32)p->data.powerup.container != 0) {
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
        d = ItemCollSub(p, ppos, npos, pos, rad, hht);
        if (!(d >= 0.0)) {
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
        if (result == NULL || (hit != 0 && (d < best || resultHit == 0 || p->info->type == 10))) {
            best = d;
            result = p;
            resultHit = hit;
            if (colp != NULL) {
                colp[0] = pos[0];
                colp[1] = pos[1];
                colp[2] = pos[2];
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
    f32 hit[3];
    f32 v2[4];
    f32 dir[3];
    Player *q;
    s32 i;
    s32 result;
    f32 best;
    f32 d;
    f32 t;

    best = 0.0f;
    result = -1;
    for (i = 0; i < 4; i++) {
        q = &gPlayers[i];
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
        if (LineCylinderCollide(q->effectpos, prad + q->col_radius, phheight, ppos, npos, hit, 1) != 0) {
            d = fqdist(hit[0] - npos[0], hit[2] - npos[2]);
            if (result < 0 || d < best) {
                result = i;
                best = d;
            }
            if (any != 0) {
                break;
            }
        }
    }
    if (result >= 0) {
        q = &gPlayers[result];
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
    f32 bestDist = 0.0f;
    s32 best = -1;
    s32 count = 0;
    s16 *obj;
    s32 idx;
    u8 *e;
    f32 d;
    f32 rad;
    f32 h;
    s32 r;
    f32 delta[3];
    f32 diff1[3];
    f32 diff2[3];
    f32 hit[3];
    f32 dir[3];

    StartEnemyGrid(npos, prad);
    while ((idx = NextGridEnemy()) >= 0) {
        e = (u8 *)enemies + idx * sizeof(Enemy);
        if ((s32)((Enemy *)e)->state == 1 || (s32)((Enemy *)e)->state == 6 ||
            ((s32)((Enemy *)e)->state == 8 && StopTime != 0)) {
            if ((s32)((Enemy *)e)->type != 0x1F) {
                rad = prad + EntRadius((Enemy *)e);
                h = phheight + EntHeight((Enemy *)e);
                delta[0] = ((Enemy *)e)->objgrp.coll_pos[0] - npos[0];
                delta[2] = ((Enemy *)e)->objgrp.coll_pos[2] - npos[2];
                delta[1] = ((Enemy *)e)->objgrp.coll_pos[1] - npos[1];
                if (delta[0] * delta[0] + delta[2] * delta[2] < rad * rad &&
                    fabsf_inline(delta[1]) < *(f32 *)(e + 0x23C) /* Enemy.hht; ((Enemy *)e)->hht reorders the loads and adds 4 bytes */ &&
                    LineCylinderCollide((f32 *)(e + 0x54), rad, h, ppos, npos, hit, 1) != 0) {
                    diff1[0] = hit[0] - npos[0];
                    diff1[2] = hit[2] - npos[2];
                    d = fqdist(diff1[0], diff1[2]);
                    if (best < 0 || d < bestDist) {
                        bestDist = d;
                        best = idx;
                        colp[0] = hit[0];
                        colp[1] = hit[1];
                        colp[2] = hit[2];
                    }
                    count++;
                }
            }
        }
    }
    if (best >= 0 && FastWallCollide(ppos, (f32 *)((u8 *)enemies + best * sizeof(Enemy) + 0x54), NULL, 0) != 0) {
        best = -1;
    }
    CritterCollideStart(npos, prad, NULL);
    obj = CritterMoveNodeCol(prad, 0.0f, ppos, npos, hit, -1, 2);
    if (obj != NULL && ((Critter *)obj)->hdr->desc->etype == 4 &&
        (pp->damagetype & 0x8000)) {
        obj = NULL;
    }
    if (obj != NULL) {
        diff2[0] = hit[0] - npos[0];
        diff2[2] = hit[2] - npos[2];
        d = fqdist(diff2[0], diff2[2]);
        if (best < 0 || d < bestDist) {
            best = *obj | 0x10000;
            colp[0] = hit[0];
            colp[1] = hit[1];
            colp[2] = hit[2];
        }
        count++;
    }
    if (best < 0) {
        colp[0] = ppos[0];
        colp[1] = ppos[1];
        colp[2] = ppos[2];
    } else if (PlayerControl[pp->index].autoattack == 0) {
        if (count == 1) {
            if (best >= 0x10000) {
                e = (u8 *)CritterInsts + (u16)best * sizeof(Critter);
                dir[0] = npos[0] - ((Critter *)e)->coll_pos[0];
                dir[1] = 0.0f;
                dir[2] = npos[2] - ((Critter *)e)->coll_pos[2];
                r = ((Critter *)e)->hdr->rad;
            } else {
                e = (u8 *)enemies + best * sizeof(Enemy);
                dir[0] = npos[0] - ((Enemy *)e)->objgrp.coll_pos[0];
                dir[1] = 0.0f;
                dir[2] = npos[2] - ((Enemy *)e)->objgrp.coll_pos[2];
                r = ((Enemy *)e)->rad;
            }
            d = fqdist(dir[0], dir[2]);
            if (d > 0.001) {
                d = (prad + r - d) / d;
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


s32 PlayerCheckMovingFloor(Player *p, WorldObj *obj, f32 *dpos);
int PlayerNewFloor(FloorCollisionResult *floor, Player *pp, f32 *dpos) {
    WorldObj *obj;
    s32 ret;
    f32 h;
    f32 len;
    f32 cross[3];

    obj = pp->floor_wobj;
    if (obj != NULL && (obj->flags & 0x0C000000) && (obj->flags & 0x20000000) && obj != floor->obj) {
        dpos[0] = 0.0f;
        dpos[1] = 0.0f;
        dpos[2] = 0.0f;
        return 0;
    }
    CopyMat3(floor->mtx[0], pp->shadow->mat[0]);
    ret = PlayerCheckMovingFloor(pp, floor->obj, dpos);
    if (floor->obj != NULL && (floor->obj->flags & 8)) {
        h = fqdist(dpos[0], dpos[2]);
        len = fqdist(h, dpos[1]);
        if (h > 0.01 && len > 0.01) {
            if (!(pp->floor_surf & 8) || fabsf_inline(dpos[1]) > 0.01) {
                pp->floorslope = dpos[1] / len;
            }
        }
    } else {
        cross[0] = floor->mtx[1][1] * pp->mat[10] - floor->mtx[1][2] * pp->mat[9];
        cross[1] = floor->mtx[1][2] * pp->mat[8] - floor->mtx[1][0] * pp->mat[10];
        cross[2] = floor->mtx[1][0] * pp->mat[9] - floor->mtx[1][1] * pp->mat[8];
        pp->floorslope = cross[2] * floor->mtx[1][0] - cross[0] * floor->mtx[1][2];
    }
    pp->floor_surf = floor->obj != NULL ? floor->obj->flags : 0;
    return ret;
}

s32 PlayerCheckMovingFloor(Player *pp, WorldObj *wobj, f32 *dpos) {
    s32 found;
    WorldObj *cur;

    found = 0;
    if (wobj != NULL && wobj->nodeptr != NULL && (wobj->flags & 0x1000)) {
        if (OtherPlayerOnOtherMovingObject(pp->index, (WorldObj *)wobj) != 0) {
            found = 1;
        } else {
            MBNodeSetParent((mbnode *)pp->node, (mbnode *)wobj->nodeptr);
        }
    }
    if (found != 0) {
        cur = pp->floor_wobj;
    } else {
        cur = wobj;
    }
    if (cur == NULL || !(cur->flags & 0x1000)) {
        MBNodeSetParent((mbnode *)pp->node, (mbnode *)PlayerRootNode);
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

s32 PlayerCollideFloor(Player *pp, f32 *ppos, f32 *dpos, s32 hitwall, f32 prad, f32 phheight)
{
  WorldObj *h;
  s32 floorFlags0C;
  f32 *py;
  s32 floorFlag20;
  s32 t;
  f32 p[3];
  f32 d[3];
  f32 dx;
  f32 dz;
  f32 floorY;
  f32 probeDepth;
  f32 horizSpeed;
  f32 heightDiff;
  f32 dist;
  f32 stackPad;
  probeDepth = -(3.0 + phheight);
  p[0] = ppos[0] + dpos[0];
  p[1] = ppos[1] + dpos[1];
  p[2] = ppos[2] + dpos[2];
  h = FloorCollide(p, &player_floor_col, 1, 1, prad, 0.0f, probeDepth);
  player_water_wobj = ((FloorCollisionResult *)water_col)->obj;
  player_water_y = ((FloorCollisionResult *)water_col)->mtx[3][1];
  horizSpeed = VelAngle(dpos);
  t = WorldObjGetAllFlags(pp->floor_wobj);
  floorFlags0C = t & 0x0C000000;
  floorFlag20 = t & 0x20000000;
  if (((floorFlags0C != 0) && (floorFlag20 != 0)) && (pp->floor_wobj != h))
  {
    dpos[0] = 0.0f;
    dpos[1] = 0.0f;
    dpos[2] = 0.0f;
    if (h != ((void *) 0))
    {
      return -1;
    }
    return -2;
  }
  if (h == ((void *) 0))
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
    pp->floor_base = gWorldFloorMinY;
    return -2;
  }
  floorY = *(py = &player_floor_col.mtx[3][1]);
  heightDiff = AbsF(floorY - pp->floor_base);
  if (pp->damagetype & 0x8000)
  {
    if ((pp->pos[1] - floorY) < 0.2)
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
    if ((heightDiff > 3.0) || (h->flags & 0x1000))
    {
      pp->floor_base = floorY;
    }
    if (heightDiff > 0.001)
    {
      return 1;
    }
    return 0;
  }
  dist = 3.0f;
  if (player_floor_col.obj == pp->floor_wobj)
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
  if ((hitwall == 2) && (h != wall_colobj))
  {
    WorldObj *h2;
    SlideAlongWall(ppos, dpos, wall_collp, wall_col.mtx[1], prad);
    p[0] = ppos[0] + dpos[0];
    p[1] = ppos[1] + dpos[1];
    p[2] = ppos[2] + dpos[2];
    h2 = FloorCollide(p, &player_floor_col, 0, 1, prad, 0.0f, probeDepth);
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
    f32 dot;
    dx = p[0] - player_floor_col.mtx[3][0];
    dz = p[2] - player_floor_col.mtx[3][2];
    dot = ((dpos[0] * dx) + (dpos[1] * (p[1] - (*py)))) + (dpos[2] * dz);
    dist = fqdist(dx, dz);
    if ((dist < 0.001) && (hitwall == 0))
    {
      WorldObj *h2;
      d[0] = dpos[0];
      d[1] = dpos[1];
      d[2] = dpos[2];
      NormalVector(d);
      d[0] *= prad;
      d[1] *= prad;
      d[2] *= prad;
      p[0] += d[0];
      p[1] += d[1];
      p[2] += d[2];
      h2 = FloorCollide(p, (void *) 0, 1, 1, prad, 0.0f, probeDepth);
      if (((floorFlags0C != 0) && (floorFlag20 != 0)) && (pp->floor_wobj != h2))
      {
        dpos[0] = 0.0f;
        dpos[1] = 0.0f;
        dpos[2] = 0.0f;
        return -1;
      }
      if (h2 != ((void *) 0))
      {
        f32 *qy = &gFloorCollisionResult.mtx[3][1];
        f32 dy = AbsDiff(*qy, floorY);
        if ((gFloorCollisionResult.obj->flags & 8) && (dy < 4.0))
        {
          dist = 0.0f;
        }
        else
        {
          dx = p[0] - gFloorCollisionResult.mtx[3][0];
          dz = p[2] - gFloorCollisionResult.mtx[3][2];
          dot = ((dpos[0] * dx) + (dpos[1] * (p[1] - (*qy)))) + (dpos[2] * dz);
          dist = fqdist(dx, dz);
        }
      }
      else
      {
        dist = prad;
        dx = d[0];
        dz = d[2];
        dot = 0.0f;
      }
    }
    if ((dist < 0.001) || (dot < 0.0f))
    {
      pp->floor_base = floorY;
      if ((dist < 0.001) || (dot < (-0.25)))
      {
        return 1;
      }
      return 2;
    }
    dpos[0] -= dx;
    dpos[2] -= dz;
  }
  {
    WorldObj *h2;
    p[0] = ppos[0] + dpos[0];
    p[1] = ppos[1] + dpos[1];
    p[2] = ppos[2] + dpos[2];
    h2 = FloorCollide(p, &player_floor_col, 0, 1, prad, 0.0f, probeDepth);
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

s32 PlayerCheckFloor(Player *pp) {
    f32 angle = -(3.0 + pp->col_height);

    if (game_mode == 0x4010) {
        pp->floor_wobj = FloorCollide(pp->pos, NULL, 1, 0, pp->col_radius, 0.0f, angle);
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
    f32 to[3];
    u8 unused[20];
    WorldObj* wall;
    s32 result = 0;

    to[0] = ppos[0] + dpos[0];
    to[1] = ppos[1] + dpos[1];
    to[2] = ppos[2] + dpos[2];
    wall_colobj = PlayerWallCollide(ppos, to, wall_collp, prad);
    wall = (WorldObj*)wall_colobj;
    if (wall != NULL) {
        wall_normal[0] = wall_col.mtx[1][0];
        wall_normal[1] = wall_col.mtx[1][1];
        wall_normal[2] = wall_col.mtx[1][2];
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

            to[0] = ppos[0] + dpos[0];
            to[1] = ppos[1] + dpos[1];
            to[2] = ppos[2] + dpos[2];
            gWorldInfo.coltrichecked[col_tri_idx]++;
            wall = (WorldObj*)PlayerWallCollide(
                ppos, to, wall_collp, (f32)(0.95 * prad));
            if (wall != NULL) {
                wall_colobj = wall;
                if (wall_col.mtx[1][0] * wall_normal[0] + wall_col.mtx[1][1] * wall_normal[1] +
                        wall_col.mtx[1][2] * wall_normal[2] < 0.5) {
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
    f32 angle = camyaw + pad->joyang - pp->move_yaw;
    s32 action;
    s32 target;

    angle = WRAP_ANGLE(angle);
    if (pp->quest_state != 0 && gBossType >= 0) {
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
                pp->grab_pending = &gPlayers[target];
                action = 0x16;
            } else if ((pad->levels & 0x800) && (pad->edges & 0x200) && pp->power_target >= 0.0) {
                action = 0x15;
            } else if (pad->edges & 0x1000) {
                action = 2;
            } else {
                if (pad->firemag > 0.0) {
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
                        if (angle > 0.75 * PI || angle < -0.75 * PI) {
                            action = 0x12;
                        } else if (angle > PI / 4) {
                            action = 0x14;
                        } else if (angle < -PI / 4) {
                            action = 0x13;
                        } else {
                            action = 0x11;
                        }
                    } else {
                        if (angle > 0.75 * PI || angle < -0.75 * PI) {
                            action = 0xA;
                        } else if (angle > PI / 4) {
                            action = 0xC;
                        } else if (angle < -PI / 4) {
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
    f32 bestDist;
    s32 i;
    s32 best;
    Player *q;
    WorldObj *obj;
    s32 type;
    f32 dist;
    f32 d[3];
    f32 dir[3];

    bestDist = maxdist;
    best = -1;
    if (pp->grab_partner != NULL || pp->grab_pending != NULL || pp->grab_node == NULL) {
        return -1;
    }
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
    dir[0] = pp->mat[8];
    dir[1] = pp->mat[9];
    dir[2] = pp->mat[10];
    NormalVector2D(dir);
    for (i = 0; i < 4; i++) {
        q = &gPlayers[i];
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
        if (pp->quest_state != 0 && gBossType >= 0) {
            continue;
        }
        obj = q->floor_wobj;
        if (obj == NULL || (obj->flags & 0x1000)) {
            continue;
        }
        d[0] = q->pos[0] - pp->pos[0];
        d[1] = q->pos[1] - pp->pos[1];
        d[2] = q->pos[2] - pp->pos[2];
        if (fabsf_combo(d[1]) > 3.0) {
            continue;
        }
        dist = NormalVector2D(d);
        if (dist > bestDist) {
            continue;
        }
        if (d[0] * dir[0] + d[2] * dir[2] < mindp) {
            continue;
        }
        best = i;
        bestDist = dist;
    }
    return best;
}
