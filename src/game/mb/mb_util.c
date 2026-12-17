/*
 * game/mb/mb_util.c (Xbox MB_UTIL.OBJ), .text 0x800BB5F4-0x800BB804, between
 * mb_tree.c and mb_window.c: PointVisible (wrapper over MBWorldSphereVisible),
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
 * (r3); this only swaps the order for MBWorldSphereVisible. */
int PointVisible(f32 radius, f32* sphere) {
    return MBWorldSphereVisible(sphere, radius);
}

/* 0x800BB614 */
int GetWorldMat(mbnode* node, f32* matrix, f32* offset)
{
    mbnode* parent;
    int translationOnly;

    CopyMat4(&node->mat[0][0], matrix);
    if (offset != NULL) {
        matrix[12] += offset[0];
        matrix[13] += offset[1];
        matrix[14] += offset[2];
    }

    translationOnly = (node->flags & 4) ? 1 : 0;
    parent = node->parent;
    while (parent != NULL) {
        if ((parent->flags & 4) == 0) {
            MulMat4(&parent->mat[0][0], matrix, matrix);
            translationOnly = 0;
        } else {
            matrix[12] = parent->mat[3][0] + matrix[12];
            matrix[13] = parent->mat[3][1] + matrix[13];
            matrix[14] = parent->mat[3][2] + matrix[14];
        }
        parent = parent->parent;
    }
    return translationOnly;
}

/* 0x800BB704 */
void UnparentMatrix(f32* matrix, mbnode* node)
{
    f32 inverseNode[16];
    f32 inverseParent[16];
    mbnode* parent;

    if (node != NULL) {
        if ((parent = node->parent) != NULL) {
            UnparentMatrix(matrix, parent->parent);
            if ((parent->flags & 4) == 0) {
                InvertMat4(&parent->mat[0][0], inverseParent);
                MulMat4(inverseParent, matrix, matrix);
            } else {
                matrix[12] -= parent->mat[3][0];
                matrix[13] -= parent->mat[3][1];
                matrix[14] -= parent->mat[3][2];
            }
        }

        if ((node->flags & 4) == 0) {
            InvertMat4(&node->mat[0][0], inverseNode);
            MulMat4(inverseNode, matrix, matrix);
        } else {
            matrix[12] -= node->mat[3][0];
            matrix[13] -= node->mat[3][1];
            matrix[14] -= node->mat[3][2];
        }
    }
}
