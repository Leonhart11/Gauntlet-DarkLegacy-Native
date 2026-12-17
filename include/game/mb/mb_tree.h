#ifndef GAME_MB_MB_TREE_H
#define GAME_MB_MB_TREE_H

#include "types.h"
#include "game/mbnode.h"

#ifdef __cplusplus
extern "C" {
#endif

/* UV scale/add slot (MB_tex_shift_node[64]); a node with flag 0x10000000 uses
 * slot tex_shift_idx; uScale > 1e36 marks a free slot. */
typedef struct MBUVScaleAdd {
    f32 uScale;
    f32 uAdd;
    f32 vScale;
    f32 vAdd;
} MBUVScaleAdd;

/* Per-texture scroll rectangle; g3d/auxanim.c fills the table. */
typedef struct MBTexScroll {
    f32 x0;
    f32 y0;
    f32 x1;
    f32 y1;
} MBTexScroll;

extern mbnode* MBEmptyNodes;
extern mbnode* gMBPsysRoot;
extern mbnode* MBPsysDrawNode;
extern mbnode* MBFontNode;
extern mbnode* parent_of_remove_node;
extern mbnode* MBNodeHead;
extern s32 MBNumNodes;
extern MBUVScaleAdd MB_tex_shift_node[64];
extern MBTexScroll MB_tex_shift_tex[64];
extern const char sTooManyUVScaleAddStr[];
extern const char sTooManyNodesStr[];

void MBRemoveNodeChild(mbnode* node);
mbnode* MBNodeLastSibling(mbnode* node);
mbnode* MBNodePrevNode(mbnode* node);
void MBNodeInit(mbnode* node, s32 type);
void MBClearTexscroll(void);
void MBTreeSetUVIndex(mbnode* node, s32 index, s32 recurse);
void MBTreeClearUVScaleAdd(mbnode* node, s32 recurse);
void MBTreeSetUVScaleAdd(f32 uScale, f32 uAdd, f32 vScale, f32 vAdd,
                         mbnode* node, s32 recurse);
void MBTreeClearFlags(mbnode* node, u32 flags, s32 recurse);
void MBTreeSetFlags(mbnode* node, u32 flags, s32 recurse);
void MBTreeSetScale(mbnode* node, f32 r, f32 g, f32 b);
void MBTreeSetColor(mbnode* node, u32 color, s32 recurse);
void MBTreeSetAmbientAdd(mbnode* node, s32 value, s32 recurse);
void MBTreeSetAltTex(mbnode* node, s32 index, s32 texture, s32 recurse);
void MBTreeSetZMod(mbnode* node, f32 value, s32 recurse);
s32 MBTreeGetAlpha(mbnode* node);
void MBTreeSetAlpha(mbnode* node, s32 alpha, s32 recurse);
void MBTreeSetZsortAdd(mbnode* node, s32 index, s32 recurse);
void MBTreeInit(void);
void MBNodeOrder(mbnode* node, mbnode* sibling);
void MBCompVertScaleAddUV(s32 color, s32 type, f32 min, f32 max, f32 nearw, f32 farw, f32 density);
void MBNodeSetParent(mbnode* node, mbnode* new_parent);
mbnode* MBRemoveNode(mbnode* node, s32 remove_children);
mbnode* MBCreateNode(void);
mbnode* MBNewNode(mbnode* parent, const f32* matrix, s32 type);

#ifdef __cplusplus
}
#endif

#endif
