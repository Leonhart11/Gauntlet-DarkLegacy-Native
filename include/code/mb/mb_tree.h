#ifndef CODE_MB_MB_TREE_H
#define CODE_MB_MB_TREE_H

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

/* Per-texture scroll rectangle; code/game/auxanim.c fills the table. */
typedef struct MBTexScroll {
    f32 x0;
    f32 y0;
    f32 x1;
    f32 y1;
} MBTexScroll;

extern mbnode* MBEmptyNodes;
extern mbnode* MBPsysDeletedNodes;
extern mbnode* MBPsysDrawNode;
extern mbnode* MBFontNode;
extern mbnode* parent_of_remove_node;
extern mbnode* MBNodeHead;
extern s32 MBNumNodes;
#ifdef PLATFORM_PC
#define MB_UV_SLOTS 256 /* all that tex_shift_idx (u8) can name */
#else
#define MB_UV_SLOTS 64
#endif
extern MBUVScaleAdd MB_tex_shift_node[MB_UV_SLOTS];
extern MBTexScroll MB_tex_shift_tex[64];
extern const char sTooManyUVScaleAddStr[];
extern const char sTooManyNodesStr[];

void MBRemoveNodeChild(mbnode* child);
mbnode* MBNodeLastSibling(mbnode* node);
mbnode* MBNodePrevNode(mbnode* node);
void MBNodeInit(mbnode* node, s32 type);
void MBClearTexscroll(void);
void MBTreeSetUVIndex(mbnode* node, s32 index, s32 subtree);
void MBTreeClearUVScaleAdd(mbnode* node, s32 subtree);
void MBTreeSetUVScaleAdd(f32 uscale, f32 uadd, f32 vscale, f32 vadd,
                         mbnode* node, s32 subtree);
void MBTreeClearFlags(mbnode* node, u32 flags, s32 subtree);
void MBTreeSetFlags(mbnode* node, u32 flags, s32 subtree);
void MBTreeSetScale(mbnode* node, f32 scalex, f32 scaley, f32 scalez);
void MBTreeSetColor(mbnode* node, u32 color, s32 subtree);
void MBTreeSetAmbientAdd(mbnode* node, s32 ambientadd, s32 subtree);
void MBTreeSetAltTex(mbnode* node, s32 texchangeidx, s32 texaltidx, s32 subtree);
void MBTreeSetZsortAdd(mbnode* node, f32 zsort_add, s32 subtree);
s32 MBTreeGetAlpha(mbnode* node);
void MBTreeSetAlpha(mbnode* node, s32 alpha, s32 subtree);
void MBTreeSetZMod(mbnode* node, s32 zmod, s32 subtree);
void MBTreeInit(void);
void MBNodeOrder(mbnode* first, mbnode* second);
void MBFogInit(s32 color, s32 mode, f32 minfog, f32 maxfog, f32 nearw, f32 farw, f32 density);
void MBNodeSetParent(mbnode* node, mbnode* newparent);
mbnode* MBRemoveNode(mbnode* node, s32 delchildren);
mbnode* MBCreateNode(void);
mbnode* MBNewNode(mbnode* parent, const f32* mat, s32 type);

#ifdef __cplusplus
}
#endif

#endif
