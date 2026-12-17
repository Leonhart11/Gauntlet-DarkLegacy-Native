/*
 * game/mb/mb_util.c (Xbox MB_UTIL.OBJ), .text 0x800BB5F4-0x800BB804, between
 * mb_tree.c and mb_window.c: PointVisible (wrapper over MBWorldSphereVisible3),
 * GetWorldMat (a node's matrix, optionally offset, multiplied out through its
 * parents) and UnparentMatrix (the inverse: undoes every parent transform,
 * root first). Parents with flags bit 2 (4) only translate. Xbox MB_UTIL.OBJ
 * also has safe_expf, the fog-table helpers, GetScreen/GetScreenSub and the
 * MBOX_*Dump stubs, which are not on GC. No .data/.rodata/.sdata2.
 */
#include "types.h"
#include "game/mbnode.h"
#include "game/mb/mb_util.h"
#include "game/ps2/ml_fmath.h"
#include "game/mb/mb_camera.h"



/* 0x800BB5F4 */
/* Callers (pmotion.c, player.c) pass the radius (f1) and the sphere centre
 * (r3); this only swaps the order for MBWorldSphereVisible3. */
int PointVisible(f32 rad, f32* pt) {
    return MBWorldSphereVisible3(pt, rad);
}

/* 0x800BB614 */
int GetWorldMat(mbnode* node, f32* mat, f32* offset)
{
    mbnode* parent;
    int translationOnly;

    CopyMat4(&node->mat[0][0], mat);
    if (offset != NULL) {
        mat[12] += offset[0];
        mat[13] += offset[1];
        mat[14] += offset[2];
    }

    translationOnly = (node->flags & 4) ? 1 : 0;
    parent = node->parent;
    while (parent != NULL) {
        if ((parent->flags & 4) == 0) {
            MulMat4(&parent->mat[0][0], mat, mat);
            translationOnly = 0;
        } else {
            mat[12] = parent->mat[3][0] + mat[12];
            mat[13] = parent->mat[3][1] + mat[13];
            mat[14] = parent->mat[3][2] + mat[14];
        }
        parent = parent->parent;
    }
    return translationOnly;
}

/* 0x800BB704 */
void UnparentMatrix(f32* mat, mbnode* pnode)
{
    f32 inverseNode[16];
    f32 inverseParent[16];
    mbnode* parent;

    if (pnode != NULL) {
        if ((parent = pnode->parent) != NULL) {
            UnparentMatrix(mat, parent->parent);
            if ((parent->flags & 4) == 0) {
                InvertMat4(&parent->mat[0][0], inverseParent);
                MulMat4(inverseParent, mat, mat);
            } else {
                mat[12] -= parent->mat[3][0];
                mat[13] -= parent->mat[3][1];
                mat[14] -= parent->mat[3][2];
            }
        }

        if ((pnode->flags & 4) == 0) {
            InvertMat4(&pnode->mat[0][0], inverseNode);
            MulMat4(inverseNode, mat, mat);
        } else {
            mat[12] -= pnode->mat[3][0];
            mat[13] -= pnode->mat[3][1];
            mat[14] -= pnode->mat[3][2];
        }
    }
}
