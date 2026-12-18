#ifndef CODE_MB_PB_TREE_H
#define CODE_MB_PB_TREE_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* PBTREENODE is pb_tree.cpp's view of mbnode; callers cast. matrix_stack
 * (mat44[64], a C++ class) stays declared in pb_tree.cpp. */
struct PBTREENODE;

extern s32 EnableDrawBlit;
extern s32 EnableDrawFont;
extern s32 EnableDrawPoly;
extern s32 EnableDrawPsys;
extern s32 EnableDrawSort;
extern s32 EnableDrawDist;
extern f32 alpha_tree_dist;
extern f32 camfacemat[4][4];
extern s32 matrix_level;
extern s32 skiped_nodes;
extern f32 alpha_tree_dist_add;
extern s32 clear_alpha_dist;
extern s32 pb_draw_count;
extern u32 node_flags[64];
extern u32 view_flag[0x180];

void CameraFace(u32 mode);
void pbRenderNode(struct PBTREENODE* node);
s32 pbTraverseDrawObjects(struct PBTREENODE* node, struct PBTREENODE* last, s32 doparent);
void pbTreeTraverse(void);

#ifdef __cplusplus
}
#endif

#endif
