/* Xbox GLUE.OBJ: model loading and OBJGRP world-matrix helpers
 * (.text 0x8005A1EC..0x8005A738). */
#include "types.h"
#include "game/world/glue.h"
#include "game/enemy/enemy.h"
#include "game/mbobject.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/ml_mem.h"
#include "game/sys/staticdata.h"
#include "game/mb/mb_util.h"
#include "game/mb/mb_model.h"
#include "game/anim/atree.h"


extern int   strcmp(const char* lhs, const char* rhs);

/* AllocModel reserves a model slot and memory for the model's "anim" file.
 * LoadModel loads the model (or takes the given slot), then the "anim" file
 * ("static" uses the embedded gStaticAnimData), sets up its atree list and,
 * if asked, its texture modifiers. */

s32 AllocModel(const char* dir, void** atreelist)
{
    s32 model = MBOX_AllocModel(dir);

    if (atreelist != 0) {
        if (FileExists(dir, "anim")) {
            *atreelist = AllocMem(FileSize(dir, "anim"));
        } else {
            *atreelist = 0;
        }
    }

    return model;
}

s32 LoadModel(const char* dir, void** atreelist, s32 dotexmodinit, s32 preload_model)
{
    s32 result;

    if (preload_model < 0) {
        result = MBOX_LoadModel(dir);
    } else {
        result = preload_model;
    }

    if (atreelist != 0) {
        if (FileExists(dir, "anim")) {
            if (strcmp(dir, "static") != 0) {
                *atreelist = AllocFile(dir, "anim");
            } else {
                *atreelist = gStaticAnimData;
            }
            SetupAtreeList(*atreelist, result, -1);
        } else {
            *atreelist = 0;
        }

        if (*atreelist != 0 && dotexmodinit != 0) {
            InitTexMods(*atreelist, result);
        }
    }

    return result;
}

/* OBJGRP helpers: the world matrix from the group's node, and the collision
 * and attention points: at the origin when there is no offset or flags & 1,
 * origin + offset when flags & 2, else origin + offset rotated by the matrix. */

void UpdateObjAttnOffset(OBJGRP* obj, f32* attn_offset);
void UpdateObjColOffset(OBJGRP* obj, f32* coll_offset);

void GetObjWorldMat(OBJGRP* obj, f32* coll_offset, f32* attn_offset)
{
    if (obj != 0 && obj->node != 0) {
        GetWorldMat(obj->node, &obj->worldmat[0][0], 0);
        UpdateObjColOffset(obj, coll_offset);
        UpdateObjAttnOffset(obj, attn_offset);
    } else if (obj != 0) {
        CopyMat4(unitmat, &obj->worldmat[0][0]);
    }
}

void UpdateObjWorldMat(OBJGRP* obj)
{
    if (obj != 0 && obj->node != 0) {
        CopyMat4(&obj->worldmat[0][0], (f32*)obj->node);
        UnparentMatrix((f32*)obj->node,
                       (mbnode*)((mbnode*)obj->node)->parent);
    }
}

void UpdateObjOffsets(OBJGRP* obj, f32* coll_offset, f32* attn_offset)
{
    f32 coll[3];
    f32 attn[3];

    if (coll_offset == 0 || (obj->flags & 1) != 0) {
        obj->coll_pos[0] = obj->worldmat[3][0];
        obj->coll_pos[1] = obj->worldmat[3][1];
        obj->coll_pos[2] = obj->worldmat[3][2];
    } else if ((obj->flags & 2) != 0) {
        obj->coll_pos[0] = obj->worldmat[3][0] + coll_offset[0];
        obj->coll_pos[1] = obj->worldmat[3][1] + coll_offset[1];
        obj->coll_pos[2] = obj->worldmat[3][2] + coll_offset[2];
    } else {
        WorldVector(coll_offset, coll, &obj->worldmat[0][0]);
        obj->coll_pos[0] = obj->worldmat[3][0] + coll[0];
        obj->coll_pos[1] = obj->worldmat[3][1] + coll[1];
        obj->coll_pos[2] = obj->worldmat[3][2] + coll[2];
    }

    if (attn_offset == 0 || (obj->flags & 1) != 0) {
        obj->attn_pos[0] = obj->worldmat[3][0];
        obj->attn_pos[1] = obj->worldmat[3][1];
        obj->attn_pos[2] = obj->worldmat[3][2];
    } else if ((obj->flags & 2) != 0) {
        obj->attn_pos[0] = obj->worldmat[3][0] + attn_offset[0];
        obj->attn_pos[1] = obj->worldmat[3][1] + attn_offset[1];
        obj->attn_pos[2] = obj->worldmat[3][2] + attn_offset[2];
    } else {
        WorldVector(attn_offset, attn, &obj->worldmat[0][0]);
        obj->attn_pos[0] = obj->worldmat[3][0] + attn[0];
        obj->attn_pos[1] = obj->worldmat[3][1] + attn[1];
        obj->attn_pos[2] = obj->worldmat[3][2] + attn[2];
    }
}

void UpdateObjAttnOffset(OBJGRP* obj, f32* attn_offset)
{
    f32 transformed[3];

    if (attn_offset == 0 || (obj->flags & 1) != 0) {
        obj->attn_pos[0] = obj->worldmat[3][0];
        obj->attn_pos[1] = obj->worldmat[3][1];
        obj->attn_pos[2] = obj->worldmat[3][2];
    } else if ((obj->flags & 2) != 0) {
        obj->attn_pos[0] = obj->worldmat[3][0] + attn_offset[0];
        obj->attn_pos[1] = obj->worldmat[3][1] + attn_offset[1];
        obj->attn_pos[2] = obj->worldmat[3][2] + attn_offset[2];
    } else {
        WorldVector(attn_offset, transformed, &obj->worldmat[0][0]);
        obj->attn_pos[0] = obj->worldmat[3][0] + transformed[0];
        obj->attn_pos[1] = obj->worldmat[3][1] + transformed[1];
        obj->attn_pos[2] = obj->worldmat[3][2] + transformed[2];
    }
}

void UpdateObjColOffset(OBJGRP* obj, f32* coll_offset)
{
    f32 transformed[3];

    if (coll_offset == 0 || (obj->flags & 1) != 0) {
        obj->coll_pos[0] = obj->worldmat[3][0];
        obj->coll_pos[1] = obj->worldmat[3][1];
        obj->coll_pos[2] = obj->worldmat[3][2];
    } else if ((obj->flags & 2) != 0) {
        obj->coll_pos[0] = obj->worldmat[3][0] + coll_offset[0];
        obj->coll_pos[1] = obj->worldmat[3][1] + coll_offset[1];
        obj->coll_pos[2] = obj->worldmat[3][2] + coll_offset[2];
    } else {
        WorldVector(coll_offset, transformed, &obj->worldmat[0][0]);
        obj->coll_pos[0] = obj->worldmat[3][0] + transformed[0];
        obj->coll_pos[1] = obj->worldmat[3][1] + transformed[1];
        obj->coll_pos[2] = obj->worldmat[3][2] + transformed[2];
    }
}

int CheckMat4(f32* mat)
{
    return 1;
}

