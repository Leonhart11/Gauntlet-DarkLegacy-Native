#include "code/mb/ml_error.h"
#include "code/mb/pb_tree.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_poly.h"
#include "code/mb/mb_window.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_particle.h"
#include "code/mb/mb_blit.h"
#include "code/mb/pb_attribute.h"
#include "code/mb/pb_dma.h"
#include "code/mb/pb_texture.h"
#include "game/pbwindow.h"
#include "code/fakeps2/fakelib.h"
#include "code/fakeps2/vucode.h"
/*
 * pb_tree.cpp - scene-tree traversal + per-node render dispatch (Xbox PB_TREE.OBJ).
 *
 * .text 0x800C79E4-0x800C8044, between pb_texture and pb_utils (Xbox
 * PB_UTILS), the same neighbours PB_TREE.OBJ has in the Xbox link order.
 * Walks the MB tree from the root (MBNodeHead), maintaining a 64-level
 * matrix stack, and dispatches each node by type to the MB draw subsystems
 * (objects / psys / polys / blits / text / sort queues).
 *
 * Xbox PB_TREE.OBJ functions: MBNodeSetVis, MBNodeIsVis, init_geo_traverse,
 * PushMatrix, PopMatrix, CameraFace, pbRenderNode, pbTraverseDrawObjects,
 * pbTreeTraverse. GC has only the last four: PushMatrix/PopMatrix are
 * inlined into pbTraverseDrawObjects (its "PushMatrix: Too many levels"
 * message); MBNodeSetVis/IsVis and init_geo_traverse are not GC functions.
 * Xbox's static init_geo_traverse (PDB: void(), 0x39 bytes) has no GC copy;
 * pbTreeTraverse does its setup (CopyMat4..clear_alpha_dist) inline. A static
 * helper holding that block also inlines there and matches (tested), so the
 * code cannot tell whether the GC source called one, or which lines it held.
 * pbRenderNode's switch uses jumptable_80128468.
 */

class vec3 {
  public:
    f32 x, y, z;
};

class vec4 {
  public:
    f32 x, y, z, w;
};

class mat44 {
  public:
    f32 m[4][4];
};


/* Scene-tree node: struct mbnode (game/mbnode.h), field for field; this unit
 * has its own primitive typedefs, so it keeps a copy. */
typedef struct PBTREENODE {
    /* 0x00 */ f32 mtx[4][4]; /* local transform; row 3 = position */
    /* 0x40 */ f32 scale[4];  /* extra transform data (flags & 8) */
    /* 0x50 */ u16 id;        /* node index (vis bitmask bit) */
    /* 0x52 */ s8 type;       /* render dispatch type */
    /* 0x53 */ u8 alpha;
    /* 0x54 */ f32 zsort_add;
    /* 0x58 */ u32 texaltidx;
    /* 0x5C */ s16 texchangeidx;
    /* 0x5E */ u8 tex_shift_idx;
    /* 0x5F */ u8 extra_byte;
    /* 0x60 */ u32 flags;
    /* 0x64 */ u32 color;
    /* 0x68 */ s16 zmod;
    /* 0x6A */ s16 ambient_add;
    /* 0x6C */ u32 index;
    /* 0x70 */ void* data;
    /* 0x74 */ struct PBTREENODE* parent;
    /* 0x78 */ struct PBTREENODE* child;
    /* 0x7C */ struct PBTREENODE* next;
} PBTREENODE;

extern "C" {

/* this TU's fns (definitions below, target emission order) */
void pbTreeTraverse(void);
s32 pbTraverseDrawObjects(PBTREENODE* node, PBTREENODE* last, s32 doparent);
void pbRenderNode(PBTREENODE* node);
void CameraFace(u32 mode);

/* ---- data ------------------------------------------------------------ */

/* .sdata draw-enable toggles + alpha-tree distance (forward order) */
s32 EnableDrawBlit = 1;
s32 EnableDrawFont = 1;
s32 EnableDrawPoly = 1;
s32 EnableDrawPsys = 1;
s32 EnableDrawSort = 1;
s32 EnableDrawDist = 1;
f32 alpha_tree_dist = -1.0f;

/* .data default camera-facing matrix (mirrored X/Z) */
f32 camfacemat[4][4] = {
    { -1.0f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 1.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, -1.0f, 0.0f },
    { 0.0f, 0.0f, 0.0f, 1.0f },
};

/* .sbss, laid out in definition order: MWCC (GC/1.2.5n) keeps definition
 * order for C++ and reverses it for C (tested on a three-int file, wherever
 * the definitions stand); reversing these fails the build. */
s32 matrix_level;          /* 0x80345120 */
s32 skiped_nodes;          /* 0x80345124 */
f32 alpha_tree_dist_add;   /* 0x80345128 */
s32 clear_alpha_dist;      /* 0x8034512C */
s32 pb_draw_count;          /* 0x80345130  counted up by mb_blit.c/pb_objregs.cpp; cleared after each traverse */

/* .bss: matrix stack, then flag stack + vis bitmask */
mat44 matrix_stack[64];    /* 0x802C7CF8 */
u32 node_flags[64];        /* 0x802C8CF8  per-level flag stack */
u32 view_flag[0x180];      /* 0x802C8DF8  node-vis bitmask, set in pbRenderNode; nothing on GC reads it
                              (Xbox MBNodeSetVis/IsVis, not on GC) */

/* ---- code ------------------------------------------------------------ */

/* 0x800C79E4  pbTreeTraverse: per-frame render traversal entry.  Seeds the
 * matrix stack from the current window camera, resets the traversal state,
 * then walks the whole tree from the root. */
void pbTreeTraverse(void)
{
    InitSortObjects();
    CopyMat4(MboxWinPtr->cammat, (f32 *)matrix_stack);
    node_flags[0] = 1;
    matrix_level = 0;
    alpha_tree_dist = -1.0f;
    clear_alpha_dist = 0;
    pbNextTexPage();
    pbLoadPalettes();
    pbLoadLightMaps();
    pbPageEnd(0);
    pbTraverseDrawObjects((PBTREENODE *)MBNodeHead, 0, 1);
    pb_draw_count = 0;
    pbPageEnd(1);
}

#ifdef PLATFORM_PC
/* port/host/itemicon.c: one node and what hangs from it, without the rest of the scene */
static void draw_alone(void* node, PolyContext* polys, int world)
{
    InitSortObjects();
    CopyMat4(MboxWinPtr->cammat, (f32 *)matrix_stack);
    node_flags[0] = 1;
    matrix_level = 0;
    alpha_tree_dist = -1.0f;
    clear_alpha_dist = 0;
    pbNextTexPage();
    pbLoadPalettes();
    pbLoadLightMaps();
    pbPageEnd(0);
    pbTraverseDrawObjects((PBTREENODE *)node, 0, 0);
    MBDrawDistObjects();
    MBDrawSortObjects();
    if (world) {
        MBDrawPolyInsts(polys);
        MBDrawPsysObjects();
    }
    pb_draw_count = 0;
    pbPageEnd(1);
}
extern "C" void pc_tree_draw_alone(void* node) { draw_alone(node, 0, 0); }
/* heroview.c: with its particles, and polygons of the caller's own */
extern "C" void pc_tree_draw_world(void* node, PolyContext* polys) { draw_alone(node, polys, 1); }
#endif

/* 0x800C7A70  pbTraverseDrawObjects: recursive sibling-list walker with the
 * Xbox PushMatrix/PopMatrix statics inlined.  doparent 0 = walk this sibling
 * list only; doparent 1 = also resume with the parent's next sibling when the
 * list is exhausted; doparent 2 = like 1 but start at node->next (the upward
 * resume itself).  Returns 1 when `last` is reached. */
s32 pbTraverseDrawObjects(PBTREENODE* node, PBTREENODE* last, s32 doparent)
{
    PBTREENODE* up = 0;
    s32 l;

    if (doparent != 0) {
        up = node->parent;
        if (doparent == 2) {
            node = node->next;
        }
    }

    while (node != 0) {
        if (node == last) {
            return 1;
        }
        if (node->flags & 2) {
            node = node->next;
            continue;
        }

        /* PushMatrix (inlined) */
        matrix_level++;
        if (matrix_level >= 64) {
            FatalErrorC("PushMatrix: Too many levels", 0x800000);
        }
        l = matrix_level;
        node_flags[l] = node_flags[l - 1];

        if (node->flags & 8) {
            MulMat4Scale((f32 *)&matrix_stack[l - 1], (f32 *)node, (f32 *)&matrix_stack[l],
                         (f32 *)node->scale);
            node_flags[matrix_level] |= 2;
        } else {
            MulMat4((f32 *)&matrix_stack[l - 1], (f32 *)node, (f32 *)&matrix_stack[l]);
        }

        if (node->flags & 0x0F000000) {
            CameraFace(node->flags);
        }
        if (!(node->flags & 1)) {
            pbRenderNode(node);
        }

        if (node->child != 0) {
            if (pbTraverseDrawObjects(node->child, last, 0)) {
                return 1;
            }
        }

        /* PopMatrix (inlined) */
        matrix_level--;
        node = node->next;
        if (clear_alpha_dist != 0) {
            alpha_tree_dist = -1.0f;
            clear_alpha_dist = 0;
        }
    }

    if (up != 0) {
        matrix_level--;
        if (pbTraverseDrawObjects(up, last, 2)) {
            return 1;
        }
    }
    return 0;
}

/* 0x800C7C4C  pbRenderNode: dispatch one node by type.  Type 2 = object
 * (vis test / setup, alpha-tree fade, parent vis-bit marking), 3 = alpha
 * tree distance marker, 4 = clear level flag bit, 7/8/9 = flush sort /
 * dist / psys queues, 10 = poly insts, 13 = blits, 14 = particle system,
 * 15 = text. */
void pbRenderNode(PBTREENODE* node)
{
    vec4 res;
    u8 unused[12];
    PBTREENODE* p;
    u32* fp;
    u32 fl;
    PBGLOBAL* win;
    mat44* mat;

    mat = &matrix_stack[matrix_level];
    fp = &node_flags[matrix_level];
    fl = *fp;
    win = pbg;

    switch (node->type) {
    case 3:
        if (alpha_tree_dist >= 0.0) {
            Errorf("ALPHATREE_NODE child of ALPHATREE_NODE");
        }
        pbApplyMatrix(&res.x, mat->m[3], win->cwin_p->world_screen);
        alpha_tree_dist = res.w;
        alpha_tree_dist_add = 0.0f;
        clear_alpha_dist = 1;
        break;

    case 2:
        if (!MBDrawObjectTest((mbnode *)node, mat, (fl << 31) >> 31)) {
            skiped_nodes++;
            break;
        }
        if (alpha_tree_dist >= 0.0) {
            MBSetupObject((mbnode *)node, (MBObjEntry *)mat, fl & 1, alpha_tree_dist,
                          alpha_tree_dist_add);
            alpha_tree_dist_add -= 1.0;
        } else {
            MBSetupObject((mbnode *)node, (MBObjEntry *)mat, fl & 1, 0.0f, 0.0f);
        }
        p = node->parent;
        if (p != 0) {
            if ((p->flags & 1) || p->type == 1) {
                view_flag[p->id >> 5] |= 1 << (p->id & 31);
            }
        }
        break;

    case 14:
        if (!MBDrawPsysTest((mbnode*)node, (sptr)mat)) {
            skiped_nodes++;
            break;
        }
        if (EnableDrawPsys != 0) {
            MBTraversePsys((mbnode*)node, (sptr)mat);
        }
        break;

    case 7:
        if (EnableDrawSort != 0) {
            MBDrawSortObjects();
        }
        break;

    case 8:
        if (EnableDrawDist != 0) {
            MBDrawDistObjects();
        }
        break;

    case 9:
        if (EnableDrawPsys != 0) {
            MBDrawPsysObjects();
        }
        break;

    case 10:
        if (EnableDrawPoly != 0) {
            MBDrawPolyInsts((PolyContext *)node);
        }
        break;

    case 13:
        if (EnableDrawBlit != 0) {
            MBDrawBlits((mbnode *)node);
        }
        break;

    case 15:
        if (EnableDrawFont != 0) {
            MBRenderText();
        }
        break;

    case 4:
        *fp &= ~1;
        break;
    }
}

/* 0x800C7EB0  CameraFace: overwrite the current stack matrix with a
 * camera-facing variant selected by the node's billboard mode bits
 * (flags & 0x0F000000).  Modes 1/3/5/6/7 = FaceCamMat with fixed tilts
 * (0, -1, PI/12, PI/6, PI/4), 2 = QuickYawMat, 8 = TopFaceMat, 4 = the
 * camfacemat default (re-applying the scale when the level flag 2, set for
 * scaled nodes, is on). */
void CameraFace(u32 mode)
{
    vec3 tscale;
    PBGLOBAL* win = pbg;
    mat44* mat = &matrix_stack[matrix_level];
    u32 fl = node_flags[matrix_level];

    switch (u32 facemode = mode & 0x0F000000) {
    case 0x01000000:
        FaceCamMat((f32 *)mat, 0.0f);
        break;
    case 0x08000000:
        TopFaceMat((f32 *)mat);
        break;
    case 0x02000000:
        QuickYawMat((f32 *)mat);
        break;
    case 0x03000000:
        FaceCamMat((f32 *)mat, -1.0f);
        break;
    case 0x04000000:
        if (fl & 2) {
            ExtractScaleMat4((f32 *)mat, (f32 *)&tscale);
            MulMat3((f32 *)camfacemat, (f32 *)win->cwin_p->icamera, (f32 *)mat);
            ScaleMat3Vec3((f32 *)mat, (f32 *)mat, (f32 *)&tscale);
        } else {
            MulMat3((f32 *)camfacemat, (f32 *)win->cwin_p->icamera, (f32 *)mat);
        }
        break;
    case 0x05000000:
        FaceCamMat((f32 *)mat, 0.2617993950843811f); /* PI/12 */
        break;
    case 0x06000000:
        FaceCamMat((f32 *)mat, 0.5235987901687622f); /* PI/6 */
        break;
    case 0x07000000:
        FaceCamMat((f32 *)mat, 0.7853981852531433f); /* PI/4 */
        break;
    }
}

} /* extern "C" */
