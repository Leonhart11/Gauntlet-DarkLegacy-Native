/* game/mb/mb_particle.c: 0x800cbc4c-0x800d190c, merged from 44 single-function units. */
#include "common.h"

/* ===== auto/text_800CBC4C.c ===== */
#pragma push
/* auto/text_800CBC4C.c: MBDrawPsys from sabishii-bit's draft of MBDrawPsys (game/mb/mb_particle.c): their file with the other functions removed, names mapped to this project's symbols. */
/*
 * mb_particle.c - MB particle system (MB_PARTICLE.OBJ).
 *
 * The engine's general particle-system module: emitters that spawn, animate
 * and draw sprite particles (fireworks, flames, sparks, "FIREWORK" preset,
 * etc.). A particle system ("psys") is described by a 0x130-byte Psys
 * descriptor that hangs off a scene node at mbnode->data.psys (mbnode + 0x70).
 * MBInitPsys builds a 120000-byte block pool (allocPsysMem / freePsysMem) plus
 * per-psys index and usage arrays, and validates the built-in preset table
 * (initPresetList).
 *
 * Creation path: MBNewPsysDefault / MBNewWorldPsys / MBNewPsysDescrip build a
 * scene node (createPsysNode -> allocPsys) and apply a descriptor blob
 * (setWorldParms). MBPsysSet* apply individual attributes (guarded so they are
 * rejected once emitting has begun: e_phase > 1). MBPsysStartFrame advances the
 * global clock, frees queued psys and spawns deferred world/firework/flame
 * effects.
 *
 * Per frame MBDrawPsys runs the emitter state machine (delay/emit/active/fade/
 * dead, psys->e_phase @ 0x37), emits new particles by calling the mode-selected
 * pos_func / dir_func generators wired by setupNewPMode_800CDCE4, advances live
 * particles through the ppos_func integrators and submits each sprite through
 * DrawPsysSub (GX quads). MBDrawPsysTest is the visibility pre-cull.
 *
 * Structs come from include/game/psys.h (Psys/PsysParm/PsysDescrip/PsysMem*)
 * and include/game/mbobject.h (MBObject scene node), both offset-verified from
 * the Xbox shell3D PDB against this TU's GC asm.
 *
 * Text range 0x800CBC4C..0x800D190C. GC function order is scrambled relative to
 * the Xbox source. The small integrators / generators / setters are exact
 * reconstructions from the target asm (many byte-matching); the large bodies
 * (MBDrawPsys, DrawPsysSub, setWorldParms, setupNewPMode_800CDCE4, MBNewPsysDescrip) are
 * documented reconstructions of the observed call/flow shape, not exact math.
 * Functions that touch the module-global block are NonMatching on the global
 * access alone (target reaches them through a pooled absolute base at
 * 0x80128710; our statics land in the SDA).
 *
 * Uncertain PDB assignments (behaviorally inferred, not string-anchored):
 *   MBPsysSetDebugNode (0x800CEA18), MBPsysSetERate4 (0x800D0E3C),
 *   MBPsysSetEVolume  (0x800D0EB0).
 */
/* ---- from types.h ---- */
#ifndef TYPES_H
#define TYPES_H

typedef signed char s8;
typedef signed short s16;
typedef signed long s32;
typedef signed long long s64;
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef unsigned long long u64;

typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile u64 vu64;
typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;
typedef volatile s64 vs64;

typedef float f32;
typedef double f64;
typedef volatile f32 vf32;
typedef volatile f64 vf64;

typedef int BOOL;
typedef unsigned int uint;
typedef unsigned long size_t;

#define TRUE 1
#define FALSE 0

#ifndef NULL
#define NULL 0
#endif

#ifdef __MWERKS__
#define DECL_SECT(name) __declspec(section name)
#define WEAKFUNC __declspec(weak)
#define ASM asm
#else
#define DECL_SECT(name)
#define WEAKFUNC
#define ASM
#endif

#define SECTION_INIT DECL_SECT(".init")

#ifdef __MWERKS__
#define ATTRIBUTE_ALIGN(n) __attribute__((aligned(n)))
#else
#define ATTRIBUTE_ALIGN(n)
#endif

#endif

/* ---- end types.h ---- */
/* ---- from game/psys.h ---- */
#ifndef GAME_PSYS_H
#define GAME_PSYS_H

/*
 * psys.h - MB particle-system node/descriptor.
 *
 * Reconstructed from the Xbox shell3D PDB (research/xbox_symbols/misc.h):
 *   struct PSYS         Size=0x130 (Id=3340)
 *   struct PSYSDESCRIP  Size=0xe8  (Id=3429)  - setWorldParms input blob
 *   union  PSYSPARM     Size=0x10  (Id=3549)  + PSYSIPARM/OPARM/KPARM/PPARM
 *   struct PSYSMEMPOOL  Size=0x24  (Id=3547)  + PSYSMEMBLOCK Size=0x10
 *
 * The GameCube (GUNE5D) layout is byte-for-byte identical to the Xbox struct
 * for every field verified against src/game/mb/mb_particle.c asm
 * (build/GUNE5D/asm/game/mb/mb_particle.s). A live psys hangs off a scene
 * node at node->psys (mbnode + 0x70); MBInitPsys builds a 120000-byte block
 * pool over PSYSMEMPOOL and validates the preset table.
 *
 * GC offsets confirmed from asm (mb_particle.s):
 *   node->psys        mbnode + 0x70   (every MBPsysSet* loads lwz r,0x70(r3))
 *   e_phase   @ 0x37  drawing-begun guard (lbz r,0x37; ble)   0x800D0B44,+
 *   flags     @ 0x2c  u16 (lhz/sth halfword ops)              0x800D1010
 *   e_life    @ 0x3a  u16                                     0x800D0FD0
 *   e_fade    @ 0x3c  u16                                     0x800D100C
 *   e_angle   @ 0x40  f32 (deg->rad convert store)            0x800D0D6C
 *   p_life    @ 0x60  u8                                      0x800D0F18
 *   p_fade    @ 0x61  u8                                      0x800D0F54
 *   p_speed   @ 0x84  f32                                     0x800D0E28
 *   p_texidx  @ 0x88  u32                                     0x800D0B24
 *   p_tex     @ 0x8c  ROMTEX*                                 0x800D0B3C
 *   e_rate    @ 0xd0  4 x f32                                 0x800D0E84..
 *   p_parms   @ 0xe0  5 x 4 x f32                             0x800D0B98..
 * GC delta vs the local mb_particle.c reconstruction: the setter at 0x800D0CF0
 * (labelled "MBPsysSetPTime" there) actually writes e_angle @ 0x40 via a
 * degrees->radians conversion, matching the Xbox e_angle field - not a "pTime".
 */

/* types.h: already included above */

struct mbnode; /* scene node (mbnode + 0x70 == the live Psys); opaque here */
struct ROMTEX; /* bound particle texture; opaque here */

/* --- per-particle / per-emitter 0x10 parameter cell (union of 4 views) --- */

typedef struct PsysIParm { /* interpolated: start -> end over life */
    /* 0x00 */ f32 life_start;
    /* 0x04 */ f32 life_end;
    /* 0x08 */ f32 fade_start;
    /* 0x0C */ f32 fade_end;
} PsysIParm;

typedef struct PsysOParm { /* linear: start + slope*t */
    /* 0x00 */ f32 life_start;
    /* 0x04 */ f32 life_slope;
    /* 0x08 */ f32 fade_start;
    /* 0x0C */ f32 fade_slope;
} PsysOParm;

typedef struct PsysKParm { /* keyed to an animation channel */
    /* 0x00 */ f32 life_value;
    /* 0x04 */ s32 life_anim;
    /* 0x08 */ f32 fade_value;
    /* 0x0C */ s32 fade_anim;
} PsysKParm;

typedef union PsysParm { /* 0x10 - PSYSPARM (Id=3549) */
    PsysIParm i;
    PsysOParm o;
    PsysKParm k;
} PsysParm;

/* Linked per-particle parameter (PSYSPPARM, Id=3553). */
typedef struct PsysPParm {
    /* 0x00 */ f32 value;
    /* 0x04 */ f32 start;
    /* 0x08 */ f32 slope;
    /* 0x0C */ struct PsysPParm* next;
} PsysPParm;

/* Emitter function-pointer generators (setupNewPMode wires these). */
struct Psys;
typedef int (*PsysDirFunc)(struct Psys*, f32* [4], int);
typedef int (*PsysPosFunc)(struct Psys*, f32* [4], int);
typedef void (*PsysPPosFunc)(struct Psys*, f32*, f32*, f32*, f32);

/* --- live particle system (node->psys, 0x130 bytes) - PSYS (Id=3340) --- */
typedef struct Psys {
    /* 0x000 */ s32 id;
    /* 0x004 */ char* worldname;         /* world-psys name / owner            */
    /* 0x008 */ u16* p_lst;              /* particle ring (packed pos|dir idx) */
    /* 0x00C */ f32 (*init_dir_lst)[3];  /* -> direction-slot vec3 pool (ptr)  */
    /* 0x010 */ f32 (*init_pos_lst)[3];  /* -> position-slot vec3 pool (ptr)   */
    /* 0x014 */ u8* dir_use_lst;         /* dir-slot usage bytes               */
    /* 0x018 */ u8* pos_use_lst;         /* pos-slot usage bytes               */
    /* 0x01C */ u16 dir_next;
    /* 0x01E */ u16 dir_last;
    /* 0x020 */ u16 pos_next;
    /* 0x022 */ u16 pos_last;
    /* 0x024 */ struct Psys* next;       /* active/free list link              */
    /* 0x028 */ struct mbnode* node;     /* owning scene node                  */
    /* 0x02C */ u16 flags;               /* PSYS state flags (bit1 = built)    */
    /* 0x02E */ u16 p_max;               /* max live particles                 */
    /* 0x030 */ u16 dir_max;
    /* 0x032 */ u16 pos_max;
    /* 0x034 */ u8 age_bits;
    /* 0x035 */ u8 dir_bits;
    /* 0x036 */ u8 pos_bits;
    /* 0x037 */ u8 e_phase;              /* emitter phase (delay/emit/.../dead) */
    /* 0x038 */ u16 e_delay;
    /* 0x03A */ u16 e_life;              /* emit duration (frames)             */
    /* 0x03C */ u16 e_fade;              /* emit fade / repeat count           */
    /* 0x03E */ u8 __align0[2];
    /* 0x040 */ f32 e_angle;             /* emission cone angle (radians)      */
    /* 0x044 */ f32 e_dir[3];            /* emission direction basis           */
    /* 0x050 */ f32 e_vol[3];            /* emission volume extents            */
    /* 0x05C */ s32 texcnt;
    /* 0x060 */ u8 p_life;               /* base particle life (clamped byte)  */
    /* 0x061 */ u8 p_fade;               /* particle fade (clamped byte)       */
    /* 0x062 */ u8 __align1[2];
    /* 0x064 */ PsysDirFunc dir_func;    /* new-direction generator            */
    /* 0x068 */ PsysPosFunc pos_func;    /* new-position generator             */
    /* 0x06C */ PsysPPosFunc ppos_func;  /* per-particle position integrator   */
    /* 0x070 */ u16* p_oldest_ptr;
    /* 0x074 */ u16* p_newest_ptr;
    /* 0x078 */ u16 p_oldest_age;
    /* 0x07A */ u16 p_newest_age;
    /* 0x07C */ f32 p_save_cnt;
    /* 0x080 */ s16 p_nactive;
    /* 0x082 */ s16 e_isvis;
    /* 0x084 */ f32 p_speed;             /* particle speed multiplier          */
    /* 0x088 */ u32 p_texidx;            /* packed texture handle              */
    /* 0x08C */ struct ROMTEX* p_tex;    /* resolved particle texture          */
    /* 0x090 */ u32 e_last_time;
    /* 0x094 */ u32 e_age;
    /* 0x098 */ f32 p_gravity;
    /* 0x09C */ f32 p_drag;
    /* 0x0A0 */ f32 nearest_z;
    /* 0x0A4 */ f32 max_dist;
    /* 0x0A8 */ f32 max_width;
    /* 0x0AC */ f32 vol_radius;
    /* 0x0B0 */ f32 pos_start[3];
    /* 0x0BC */ f32 pos_far[3];
    /* 0x0C8 */ f32 distsq;
    /* 0x0CC */ f32 e_rate_rand;
    /* 0x0D0 */ PsysParm e_rate;         /* emission-rate envelope (4 keys)    */
    /* 0x0E0 */ PsysParm p_parms[5];     /* per-particle gradients (b/g/r/i/w) */
} Psys; /* 0x130 */

/* MBPsysSetPParm parameter index (PSYSPPARMS enum). */
enum {
    MB_PSYSPPARM_blue = 0,
    MB_PSYSPPARM_green = 1,
    MB_PSYSPPARM_red = 2,
    MB_PSYSPPARM_intensity = 3,
    MB_PSYSPPARM_width = 4,
    MB_PSYSPPARM_END = 5
};

/* --- descriptor blob consumed by setWorldParms (PSYSDESCRIP, 0xe8) --- */
typedef struct PsysDescrip {
    /* 0x00 */ u32 pversion;
    /* 0x04 */ char dynamic;
    /* 0x05 */ char oneshot;
    /* 0x06 */ char forever;
    /* 0x07 */ char gravity;
    /* 0x08 */ char drag;
    /* 0x09 */ char notex_rgb;
    /* 0x0A */ char notex_a;
    /* 0x0B */ char fbadd;
    /* 0x0C */ char fbmul;
    /* 0x0D */ char sort;
    /* 0x0E */ char nozcompare;
    /* 0x0F */ char nozwrite;
    /* 0x10 */ char reserved[20];
    /* 0x24 */ u32 fields_used;          /* WORLDPSYS_EN_* enable mask         */
    /* 0x28 */ s32 max_particles;
    /* 0x2C */ s32 max_directions;
    /* 0x30 */ s32 max_positions;
    /* 0x34 */ struct mbnode* parent;
    /* 0x38 */ s32 preset_idx;
    /* 0x3C */ f32 e_lifefade[2];
    /* 0x44 */ f32 p_lifefade[2];
    /* 0x4C */ f32 e_pos[3];
    /* 0x58 */ f32 e_dir[3];
    /* 0x64 */ f32 e_angle;
    /* 0x68 */ f32 e_vol[3];
    /* 0x74 */ f32 e_rate[4];
    /* 0x84 */ f32 e_rate_rand;
    /* 0x88 */ f32 p_gravity;
    /* 0x8C */ f32 p_drag;
    /* 0x90 */ f32 p_speed;
    /* 0x94 */ char p_texname1[40];
    /* 0xBC */ char* p_texname2;
    /* 0xC0 */ u32 p_texidx;
    /* 0xC4 */ struct ROMTEX* p_romtex;
    /* 0xC8 */ u32 p_rgba[4];
    /* 0xD8 */ f32 p_width[4];
} PsysDescrip; /* 0xe8 */

/* --- block-pool allocator backing MBInitPsys (PSYSMEMPOOL/PSYSMEMBLOCK) --- */
typedef struct PsysMemBlock { /* 0x10 - PSYSMEMBLOCK (Id=3548) */
    /* 0x00 */ s32 bytes;
    /* 0x04 */ struct PsysMemBlock* next;
    /* 0x08 */ struct PsysMemBlock* prev;
    /* 0x0C */ s32 id;
} PsysMemBlock;

typedef struct PsysMemPool { /* 0x24 - PSYSMEMPOOL (Id=3547) */
    /* 0x00 */ u32 world_bytes;
    /* 0x04 */ u32 pool_bytes;           /* == 120000 (0x1D4C0) from MBInitPsys */
    /* 0x08 */ u32 free_bytes;
    /* 0x0C */ u32 free_cnt;
    /* 0x10 */ u32 alloc_cnt;
    /* 0x14 */ void* addr;               /* AllocMem block-pool base           */
    /* 0x18 */ PsysMemBlock* frst;
    /* 0x1C */ PsysMemBlock* last;
    /* 0x20 */ PsysMemBlock* next;
} PsysMemPool;

#endif /* GAME_PSYS_H */

/* ---- end game/psys.h ---- */
/* ---- from game/mbobject.h ---- */
#ifndef GAME_MBOBJECT_H
#define GAME_MBOBJECT_H

/*
 * mbobject.h - Midway "MB" 2D/scene-graph record structs.
 *
 * The MB layer draws menu-board / HUD / billboard content through a small set
 * of fixed-pool record types: textured 2D sprites ("blits"), instanced screen
 * polygons ("poly instances" + their vertex arena), a deferred alpha-sort draw
 * queue, and the shared scene-graph node (mbnode) every drawable hangs off of.
 *
 * Layouts are the Xbox shell3D PDB structs (blitinst / polyinst / PolyVert /
 * polyheader / mbnode, in research/xbox_symbols/misc.h), each field verified
 * offset-for-offset against the GameCube DOL asm (dtk-extracted mb_blit.o /
 * mb_objects.o / mb_poly.o via tools/gdl/fnasm.py). The GC and Xbox record
 * layouts are identical; the one GC-only type is MBObjEntry (the 0x4C
 * alpha-sort queue entry, which has no Xbox PDB counterpart).
 *
 * Sources:
 *   research/xbox_symbols/misc.h:
 *     blitinst   Size=0x38 (Id=2170)   -> MBBlit
 *     polyinst   Size=0x24 (Id=3299)   -> PolyInstance
 *     PolyVert   Size=0x20 (Id=3336)   -> PolyVert
 *     polyheader Size=0x10 (Id=3339)   -> PolyHeader
 *     mbnode     Size=0x80 (Id=3249)   -> MBObject
 *     enum MBNODE_TYPE (Id near 15236) -> MBNodeType
 *   GC asm (offset verification, fnasm.py on the mb_* TUs):
 *     MBCreateBlit / MBNewObject / DrawSortObjectsSub / AddDistObject
 *     MBNewPoly / MBPolyInstUpdateTex / DoPolyInst
 *
 * NonMatching TUs that model these records inline today:
 *   src/game/mb/mb_blit.c    (MBBLIT / MBNODE)
 *   src/game/mb/mb_objects.c (MBObject / MBObjEntry)
 *   src/game/mb/mb_poly.c    (PolyVert / PolyInstance / PolyHeader / PolyContext)
 */

/* types.h: already included above */

struct MBBlit;
struct MBObject;
struct PolyVert;
struct PolyInstance;
struct PolyHeader;

/* Xbox: enum MBNODE_TYPE. The mbnode "type" byte (+0x52) selects both the
 * scene-graph behaviour and, for leaf nodes, which member of MBNodeData is
 * live. Verified in DrawSortObjectsSub (type read via lbz+extsb, compared to
 * 2 / 12 / 14) and in the MBNewNode(...) node-alloc calls across the MB TUs
 * (blit=13, object=2, poly=10). */
typedef enum MBNodeType {
    MB_EMPTY_NODE        = 0,
    MB_NULL_NODE         = 1,
    MB_OBJECT_NODE       = 2,
    MB_ALPHATREE_NODE    = 3,
    MB_NOALPHASORT_NODE  = 4,
    MB_DRAW_SPECIAL_NODE = 5,
    MB_MESH_OBJECT_NODE  = 6,
    MB_SORT_OBJECTS_NODE = 7,
    MB_DIST_OBJECTS_NODE = 8,
    MB_PSYS_DRAW_NODE    = 9,
    MB_POLY_NODE         = 10,
    MB_POLY_SHADOW_NODE  = 11,
    MB_OBJECT_BLIT_NODE  = 12,
    MB_BLIT_NODE         = 13,
    MB_PSYS_NODE         = 14,
    MB_FONT_NODE         = 15
} MBNodeType;

/*
 * One 2D blit (textured screen quad). Xbox: struct blitinst, Size=0x38.
 * GC-verified in MBCreateBlit: pool stride 56 (0x38), flags@0, tex@0x04=-1,
 * argb[4]@0x1C, prev@0x2C, next@0x30, node@0x34; the owning node's list head
 * lives in mbnode.data.blit (+0x70). flags bit1 (0x2) = live/removed marker
 * (tested via rlwinm.,30,30), bit6 (0x40) = hidden-from-window-reproject.
 */
typedef struct MBBlit {
    /* 0x00 */ u32 flags;
    /* 0x04 */ s32 tex_idx;          /* texture handle, init -1 */
    /* 0x08 */ s16 x;                /* screen x */
    /* 0x0A */ s16 y;                /* screen y */
    /* 0x0C */ u32 z;                /* depth / scale (fp -> u32) */
    /* 0x10 */ u16 width;
    /* 0x12 */ u16 height;
    /* 0x14 */ u16 s_left;           /* texcoord rect */
    /* 0x16 */ u16 s_right;
    /* 0x18 */ u16 t_top;
    /* 0x1A */ u16 t_bot;
    /* 0x1C */ u32 argb[4];          /* four corner colors, init 0x80808080 */
    /* 0x2C */ struct MBBlit* prev;
    /* 0x30 */ struct MBBlit* next;
    /* 0x34 */ struct MBObject* node;/* owning scene-graph (BLIT_NODE) */
} MBBlit;                            /* 0x38 */

/*
 * One screen-poly vertex. Xbox: struct PolyVert, Size=0x20.
 * GC-verified in MBNewPoly / MBPolyInstUpdateTex: arena stride 32 (0x20),
 * s@0x18 / t@0x1A written via sth, used@0x1C written via sth. pos[0..2] are
 * model-space x/y/z; pos[3] is the projection clip scratch (mb_poly's sClip).
 */
typedef struct PolyVert {
    /* 0x00 */ f32 pos[4];           /* model-space xyz + clip-w scratch */
    /* 0x10 */ u16 x;                /* projected screen x (12.4) */
    /* 0x12 */ u16 y;                /* projected screen y (12.4) */
    /* 0x14 */ u32 z;                /* projected screen z / clip flag */
    /* 0x18 */ u16 s;                /* texcoord s (fixed point) */
    /* 0x1A */ u16 t;                /* texcoord t (fixed point) */
    /* 0x1C */ u16 used;             /* 1 = active vertex */
    /* 0x1E */ u16 dummy;
} PolyVert;                          /* 0x20 */

/*
 * One poly instance (tri/quad). Xbox: struct polyinst, Size=0x24.
 * GC-verified in MBNewPoly / DoPolyInst: nverts@0 read via lha (signed),
 * hide@0x02 read via lhz (UNSIGNED - so u16, matching prior matching-work
 * notes), tex@0x04, argb@0x08, zmod@0x0C / dzmod@0x0E stored via sth,
 * vertidx@0x10, verts@0x14, prev@0x18, next@0x1C, header@0x20.
 * (mb_poly.c's reconstruction labelled 0x0C/0x0E "texW"/"span"; the
 *  authoritative PDB names are zmod/dzmod, and DoPolyInst uses dzmod as the
 *  running tex/z-offset advance.)
 */
typedef struct PolyInstance {
    /* 0x00 */ s16 nverts;           /* vertex count: 3=tri, 4=quad */
    /* 0x02 */ u16 hide;             /* nonzero = hidden */
    /* 0x04 */ s32 tex_idx;          /* texture id, -1 = none */
    /* 0x08 */ u32 argb;             /* packed color */
    /* 0x0C */ s16 zmod;             /* z-sort modifier */
    /* 0x0E */ s16 dzmod;            /* delta-z / draw advance */
    /* 0x10 */ s32 vertidx;          /* first vertex index in the arena */
    /* 0x14 */ struct PolyVert* verts;
    /* 0x18 */ struct PolyInstance* prev;
    /* 0x1C */ struct PolyInstance* next;
    /* 0x20 */ struct PolyHeader* header;
} PolyInstance;                      /* 0x24 */

/*
 * Poly-instance list header + its vertex arena. Xbox: struct polyheader,
 * Size=0x10. GC-verified in MBCreatePolyHeader / MBNewPoly: polys@0 (list
 * head), vertlist@0x04 (base into the shared vertex pool), maxverts@0x08,
 * numverts@0x0C.
 */
typedef struct PolyHeader {
    /* 0x00 */ struct PolyInstance* polys;
    /* 0x04 */ struct PolyVert* vertlist;
    /* 0x08 */ s32 maxverts;
    /* 0x0C */ s32 numverts;
} PolyHeader;                        /* 0x10 */

/*
 * Leaf-node payload union at mbnode+0x70. Xbox: mbnode.data is a union of
 * { polyheader* poly; blitinst* blit; PSYS* psys; }. On GC an OBJECT_NODE
 * stores its resolved rom-object/texture pointer in the same slot (mb_objects
 * derefs it at +4 / +8), so a generic member is included for that case.
 */
typedef union MBNodeData {
    struct PolyHeader* poly;         /* POLY_NODE / POLY_SHADOW_NODE */
    struct MBBlit*     blit;         /* BLIT_NODE / OBJECT_BLIT_NODE list head */
    void*              psys;         /* PSYS_NODE */
    void*              romobj;       /* OBJECT_NODE resolved rom object/texture */
} MBNodeData;

/*
 * The shared MB scene-graph node. Xbox: struct mbnode, Size=0x80.
 * Every drawable (object, blit list, poly list, particle system) is an mbnode;
 * mb_objects.c calls it "MBObject", mb_blit.c "MBNODE", mb_poly.c "PolyContext"
 * - they are the same 0x80 record viewed through different leaf payloads.
 * GC-verified in MBNewObject / DrawSortObjectsSub / AddDistObject:
 *   type@0x52 (signed byte: MBNodeType), zsort_add@0x54, flags@0x60,
 *   index@0x6C, data@0x70.
 */
typedef struct MBObject {
    /* 0x00 */ f32 mat[4][4];        /* local transform */
    /* 0x40 */ f32 scale[4];
    /* 0x50 */ u16 id;
    /* 0x52 */ s8  type;             /* MBNodeType */
    /* 0x53 */ u8  alpha;
    /* 0x54 */ f32 zsort_add;        /* per-node sort-key bias */
    /* 0x58 */ u32 texaltidx;
    /* 0x5C */ s16 texchangeidx;
    /* 0x5E */ u8  tex_shift_idx;
    /* 0x5F */ u8  extra_byte;
    /* 0x60 */ u32 flags;            /* draw / category flag bits */
    /* 0x64 */ u32 color;
    /* 0x68 */ s16 zmod;
    /* 0x6A */ s16 ambient_add;
    /* 0x6C */ u32 index;            /* rom object index / node index */
    /* 0x70 */ MBNodeData data;      /* leaf payload (poly/blit/psys/romobj) */
    /* 0x74 */ struct MBObject* parent;
    /* 0x78 */ struct MBObject* child;
    /* 0x7C */ struct MBObject* next;
} MBObject;                          /* 0x80 */

/*
 * One deferred alpha-sort draw-queue entry. GC-only (no Xbox PDB struct):
 * the psys/dist/sort queues in mb_objects.c are fixed arrays of this record.
 * GC-verified in AddDistObject: array stride 76 (0x4C); key@0x40 (float),
 * obj@0x44, page@0x48; CopyMat4(mtx, e) fills the 0x40-byte transform.
 */
typedef struct MBObjEntry {
    /* 0x00 */ f32 mtx[16];          /* 4x4 transform */
    /* 0x40 */ f32 key;              /* sort key (camera distance / explicit z) */
    /* 0x44 */ struct MBObject* obj;
    /* 0x48 */ u32 page;             /* blit / texture page */
} MBObjEntry;                        /* 0x4C */

#endif /* GAME_MBOBJECT_H */

/* ---- end game/mbobject.h ---- */

/* The GameCube write-gather pipe.  include/dolphin/gx/GXVert.h spells this
 * address `#define GXFIFO_ADDR 0xCC008000` and declares
 * `volatile PPCWGPipe GXWGFifo : GXFIFO_ADDR` over it; the peer engine TU
 * src/game/pb/pb_objregs.c declares the same union at the same address.
 * Only the address constant is adopted here: writing the stores through a
 * union instead moves 25 words in DrawPsysSub (size unchanged, 1160), because
 * the union base is materialised once instead of per store. */
#define GXFIFO_ADDR 0xCC008000


#ifndef offsetof
#define offsetof(type, member) ((u32)&(((type*)0)->member))
#endif

/* --- externs (other TUs) --- */
void* memset(void* p, int c, u32 n);
void  ErrorPrintf(const char* fmt, ...);
void  FatalErrorf(const char* fmt, ...);
u32   pbRand(void);
void* AllocMem(s32 size);
s32   MBOX_FindTexture(const char* name, s32* out);   /* texture-by-name lookup */
MBObject* MBNewNode(MBObject* parent, void* tmpl, s32 mode);     /* scene-node create */
void  MBRemoveNode(MBObject* node, s32 mode);              /* scene-node free */
int   AddPsysObject(void* fn, MBObject* node);            /* traverse visitor */
int   MBWorldSphereVisible3(f32* sphere, f32 radius);              /* frustum/sphere cull */
f32   mbInvSqrtLookup(f64 x);                                 /* rsqrt / normalize */
f32   fqdist(f32 a, f32 b);                          /* hypot accumulate */
void  pbBlitSetTexture(s32 tex);                               /* bind texture page */
void  pbBlitSetDrawRegs(u32 a, u32 b, u32 c);                   /* set blend/tev mode */
void  pbGetCurrentTextureDim(void* a, void* b);                      /* project helper */
void  __as__4vec3FRC4vec3(f32* a, f32* b);                          /* copy vec */
void  sceSamp0MultVec(void* out, const f32* m, const f32* v);
void  GXBegin(s32 prim, s32 fmt, s32 count);
#define GX_TRIANGLESTRIP 0x98 /* dolphin/gx/GXEnum.h */
void  SetMultiPassTextureParams(s32 n);
void  SetVertexFormat(s32 fmt);
void  SetCullMode(s32 mode);
void  SetPerspectiveMode(s32 mode);
void  SetViewportHeight(f32 h);
void  pbBlitSetTexture(s32 tex);

extern void* gWinGlobals;
extern f32   gVpScaleY;
extern f32   gCameraMtx[16];
extern f32*  gMBCurWindow;   /* active view/frustum basis */
extern s32   psys_num_rendered;   /* quads drawn this frame */
extern f32   psys_clip_left;   /* screen cull min x */
extern f32   psys_clip_right;   /* screen cull max x */
extern f32   psys_clip_top;   /* screen cull min y */
extern f32   psys_clip_bot;   /* screen cull max y */
extern f32   psys_projpix_x;   /* min quad width */
extern f32   psys_projpix_y;   /* min quad height */
extern s32 psys_proj_left;
extern s32 psys_proj_right;
extern s32 psys_proj_top;
extern s32 psys_proj_bot;
extern f32 psys_proj16pix_x;
extern f32 psys_proj16pix_y;

typedef struct PSYSPRESETDEF { s32 id; char* name; } PSYSPRESETDEF;
extern PSYSPRESETDEF preset_list[8]; /* Xbox PSYSPRESETDEF preset_list[PSYSPRESET_END]: {id, name} */

/* psi, viewed from preset_list's base (psi follows it at +0x40).  Offsets 0x40..0x98 are verified by
 * MBDrawPsys, allocPsys, MBPsysStartFrame, and exact MBInitPsys. */
typedef struct PsysInfoRuntimeView {
    s32 activeCount;            /* +0x00 */
    Psys* activeList;           /* +0x04 */
    s32 retiredCount;           /* +0x08 */
    Psys* retiredList;          /* +0x0C */
    s32 idCounter;              /* +0x10 */
    u32 frame;                  /* +0x14 */
    f32 frameFrac;              /* +0x18 */
    struct ROMTEX* defaultTexA;  /* +0x1C */
    struct ROMTEX* defaultTexXp; /* +0x20 */
    PsysMemPool pool;           /* +0x24 */
    s32 maxEntries;             /* +0x48 */
    void* directionEntries;     /* +0x4C */
    void* positionUsage;        /* +0x50 */
    s16 directionSlot;          /* +0x54 */
    s16 positionSlot;           /* +0x56 */
} PsysInfoRuntimeView;

typedef struct PsysInfoCoreView {
    u8 _pad00[0x40];
    PsysInfoRuntimeView runtime;
    u8 _pad098[0x0C];
    void* deferredConfig;       /* 0x0A4 */
    u32 deferredDebugNode;      /* 0x0A8 */
    MBObject* deferredNode;     /* 0x0AC */
    u8 _pad0B0[0x6C];
    f32 particleScale;          /* 0x11C */
} PsysInfoCoreView;

/* Module .bss, in original order: an unidentified 0xE8-byte block (not
 * referenced by the GameCube code), a 0x20-byte block whose word at +0x14
 * MBInitPsys clears, and the debug-node stack used by MBPsysSetDebugNode. */
static u8 sPsysBss0[0xE8];
static u8 psd[0x20];
static void *debug_node_list[100];

/* Per-PSYSPPARM clamp range (blue/green/red/intensity/width), psi+0x9C. */
typedef struct PsysRange {
    f32 scale; /* setter input scale (255 for colours)           */
    f32 min;
    f32 max;
    f32 init;  /* initial p_parms value written by the allocator */
} PsysRange;

typedef struct PsysModuleGlobals {
    s32 active;
    Psys* list;
    s32 removed;
    MBObject* removeQueue;
    s32 idCounter;
    s32 frame;
    f32 frameFrac;
    struct ROMTEX* defaultTexA;
    struct ROMTEX* defaultTexXp;
    PsysMemPool pool;
    u8 pad48[0x0c];
    s16 dirSlot;
    s16 posSlot;
    s32 disabled;
    s32 pad5C[6];
    s32 wait[10];
    PsysRange ranges[5];
} PsysModuleGlobals;

extern PsysModuleGlobals psi; /* retail module-global data block */
typedef struct PsysPresetRecord {
    u32 id;
    u32 payload[76];
    u32 checksum;
} PsysPresetRecord;
typedef struct PsysPresetBlock {
    PsysPresetRecord rec[9];
    u32 rest[148]; /* firework + flame PsysDescrip scratch blocks and tail */
} PsysPresetBlock;
extern PsysPresetBlock psysPresetTable;
extern s32 preset_list_done;
extern s8 preset_list_done_init;

/* --- TU-owned globals (real addresses in .data/.bss/.sbss) --- */
extern s32   gPsysDisabled;        /* 0x80128768 traverse filter / disable id */

/* ---- TU data (.data / .sdata / .sbss / .bss), in original section order ---- */
PSYSPRESETDEF preset_list[8] = {
    {0, "FIREWORK"}, {1, "CANNON"}, {2, "SPRAY"}, {3, "SMOKE"},
    {4, "FIREWORKG"}, {5, "CANNONG"}, {6, "SPRAYG"}, {7, "SMOKEG"},
};

/* Unreferenced in the GameCube build but kept in .rodata: debug labels for
 * the particle ring indices and the sprite quad's texcoord/corner tables. */
static const char sMidIdxLabel[] = "<--- mid_idx";
static const char sFadIdxLabel[] = "<--- fad_idx";
static const char sEndIdxLabel[] = "<--- end_idx";
static const f32 sQuadTexCoords[8] = { 0.0f, 0.0f, 16.0f, 0.0f, 16.0f, 16.0f, 0.0f, 16.0f };
static const f32 sQuadCorners[8] = { -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f };

PsysModuleGlobals psi = {
    0, 0, 0, 0, 0, 0, 0.0f, 0, 0, {0}, {0}, -1, -1, 0, {0}, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3},
    {{255.0f, 0.0f, 255.0f, 255.0f}, {255.0f, 0.0f, 255.0f, 255.0f}, {255.0f, 0.0f, 255.0f, 255.0f},
     {255.0f, 0.0f, 255.0f, 255.0f}, {450.0f, 1.0f, 100000.0f, 225.0f}},
};

PsysPresetBlock psysPresetTable = {
    {
        { 0x00000100,
          {
            0x00000000, 0x00000800, 0x00000800, 0x00072270, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x3ECCCCCD, 0x3ECCCCCD, 0x00000000, 0x00000000, 0x43B40000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x42C80000, 0x42C80000, 0x42C80000,
            0x42C80000, 0x00000000, 0x00000000, 0x00000000, 0x41200000, 0xFFFF0000, 0xFF0000FF, 0xFF0000FF,
            0x000000FF, 0x3DCCCCCD, 0x3F800000, 0x3F800000, 0x3DCCCCCD, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00010000, 0x00000800, 0x00000800, 0x00072670, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x41200000, 0x40A00000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x3F800000, 0x3F800000, 0x3F800000,
            0x3F800000, 0x3F800000, 0x00000000, 0x00000000, 0x41700000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0xFFFFFFFF, 0x3F800000, 0x3F800000, 0x3F800000, 0x3F800000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00020000, 0x00000800, 0x00000800, 0x00072270, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x3ECCCCCD, 0x3E99999A, 0x00000000, 0x00000000, 0x41A00000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x42700000, 0x42700000, 0x42700000,
            0x42700000, 0x00000000, 0x00000000, 0x00000000, 0x41700000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0x00FFFFFF, 0x3E99999A, 0x3E99999A, 0x3E99999A, 0x3E99999A, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00030000, 0x00000800, 0x00000800, 0x00072270, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x3F800000, 0x40A00000, 0x00000000, 0x00000000, 0x42200000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x40E00000, 0x40E00000, 0x40E00000,
            0x40E00000, 0x00000000, 0x00000000, 0x00000000, 0x40400000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0x00FFFFFF, 0x3F800000, 0x40400000, 0x40400000, 0x40E00000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00040000, 0x00000808, 0x00000808, 0x00072270, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x3ECCCCCD, 0x3ECCCCCD, 0x00000000, 0x00000000, 0x43B40000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x42C80000, 0x42C80000, 0x42C80000,
            0x42C80000, 0x00000000, 0x00000000, 0x00000000, 0x41200000, 0xFFFF0000, 0xFF0000FF, 0xFF0000FF,
            0x000000FF, 0x3DCCCCCD, 0x3F800000, 0x3F800000, 0x3DCCCCCD, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00050000, 0x00000808, 0x00000808, 0x00072670, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x41200000, 0x40A00000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x3F800000, 0x3F800000, 0x3F800000,
            0x3F800000, 0x3F800000, 0x00000000, 0x00000000, 0x42340000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0xFFFFFFFF, 0x3F800000, 0x3F800000, 0x3F800000, 0x3F800000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00060000, 0x00000808, 0x00000808, 0x00072270, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x3F800000, 0x00000000, 0x00000000, 0x00000000, 0x41A00000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x42700000, 0x42700000, 0x42700000,
            0x42700000, 0x00000000, 0x00000000, 0x00000000, 0x41F00000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0xFFFFFFFF, 0x3E99999A, 0x3E99999A, 0x3E99999A, 0x3E99999A, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0x00070000, 0x00000808, 0x00000808, 0x00072A70, 0x00000000, 0x00000000, 0x00000000, 0x4479C000,
            0x4479C000, 0x3F800000, 0x40A00000, 0x00000000, 0x00000000, 0x43B40000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x40E00000, 0x40E00000, 0x40E00000,
            0x40E00000, 0x00000000, 0xBDCCCCCD, 0x00000000, 0x40400000, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
            0xFFFFFFFF, 0x3F800000, 0x40400000, 0x40400000, 0x40E00000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
        { 0x00000100,
          {
            0xFFFF0000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
            0x00000000, 0x00000000, 0x00000000, 0x00000000,
          },
          0x00000000 },
    },
    {
        0x000003E8, 0x00010001, 0x01000001, 0x00010001, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00185241, 0x00000064, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x3F800000, 0x3E800000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x43B40000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x3CF5C28F, 0x00000000, 0x00000000, 0x70617274, 0x69636C65, 0x5F787000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x000003E8, 0x00000000, 0x00010101, 0x00010001, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00185F60, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x41200000, 0x3F800000, 0x3E99999A, 0x3E19999A, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0xBF800000, 0x00000000, 0x00000000, 0x3E051EB8, 0x3E051EB8, 0x3E051EB8, 0x43480000,
        0x43480000, 0x43480000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x40A00000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xFFFF2020, 0xFFF0F00F, 0xFFF0F00F, 0xFF000000,
        0x3C23D70A, 0x3D4CCCCD, 0x3D4CCCCD, 0x3C23D70A, 0x00000000, 0x00000000, 0x00000000, 0x3F800000,
        0x00000000, 0x00000000, 0x00000000, 0x00010000, 0x00000000, 0x00000000, 0x00000000, 0x3F800000,
        0x00000000, 0x00000000, 0x00000000, 0x00010000, 0x00000000, 0x00000000, 0x00000000, 0x3F800000,
        0x00000000, 0x00000000, 0x00000000, 0x00010000, 0x00000000, 0x00000000, 0x00000000, 0x3F800000,
        0x00000000, 0x00000000, 0x00000000, 0x00010000,
    },
};

f32 dbg_fw_rate = 2.0f;
f32 dbg_fw_power = 3.0f;
s32 dbg_fw_count = 0xFF;
s32 dbg_fw_color0 = (s32)0xFFFF0000;
s32 dbg_fw_color1 = (s32)0xFF0000FF;
s32 dbg_fw_color2 = (s32)0xFF000000;
f32 dbg_fw_scale0 = 0.01f;
f32 dbg_fw_scale1 = 0.5f;
f32 dbg_fw_scale2 = 0.1f;
f32 dbg_flame_f2 = 0.28f;
f32 dbg_flame_f3 = 2.0f;

f32 psys_proj16pix_y;
f32 psys_proj16pix_x;
f32 psys_projpix_y;
f32 psys_projpix_x;
f32 psys_clip_bot;
f32 psys_clip_top;
f32 psys_clip_right;
f32 psys_clip_left;
s32 psys_proj_bot;
s32 psys_proj_top;
s32 psys_proj_right;
s32 psys_proj_left;
s8 debug_node_cnt_init;
s32 debug_node_cnt;
s8 new_world_psys_unused_init;
s32 new_world_psys_unused;
s8 slow_mode_init;
s32 slow_mode;
s8 start_frame_unused_init;
s32 start_frame_unused;
s32 MBdebugPsys;
s32 MBdebugTask;
s8 preset_list_done_init;
s32 preset_list_done;
s32 debug_node_pushed;
s32 MBdebugFlag;
s32 psys_num_rendered;


/* --- forward decls (behavioural helpers, static in the PDB) --- */
void DrawPsysSub(f32* pos, u32 color, s32 c, s32 sx, s32 sy, f32 size);
void getOrthoVecs(f32* a, f32* b, f32* dir);
void getCurrentDir(Psys* p, f32* m, f32* out);
f32 getSinCos(f32* out, f32 x);
static void setupNewPMode_800CDCE4(Psys* p);
void setupParms(Psys* p);
void setWorldParms(MBObject* node, Psys* p, PsysDescrip* wp, f32* over);
void* allocPsys(s32 flag);
void** listFindHandle(void* node, void* list);
void freePsys(Psys* p);
void* allocPsysMem(s32 size, s32 tag);
void freePsysMem(void* blk);
void initPresetList(void);
void setPTimeVal(Psys* p, f32 sec);


void* createPsysNode();  /* 4 params; two callers pass only three */
MBObject* MBNewPsysDescrip(s32 a, u32 b, s32 c, void* cfg);
MBObject* MBPsysFirework(s32 a, s32 b, f32 rate, f32 power, s32 count, s32 m0, s32 m1, s32 m2,
                         f32 sc0, f32 sc1, f32 sc2);
MBObject* MBPsysFlame(s32 arg0, s32 arg1, f32* dir, f32 f1, f32 f2, f32 f3);

typedef struct PsysList {
    s32 cnt;
    Psys* list;
} PsysList;

static inline void psysListRemove(PsysList* l, Psys* p) {
    Psys** h = (Psys**)listFindHandle(p, l);
    l->cnt--;
    *h = p->next;
    p->next = NULL;
}

static inline void psysListAdd(PsysList* l, Psys* p) {
    l->cnt++;
    p->next = l->list;
    l->list = p;
}









/* ======================================================================= *
 *  New-position generators (psys->pos_func, initial spawn positions)      *
 * ======================================================================= */

/* 0x800CCE8C - cycling (shared) rect position */
#pragma opt_lifetimes on
#pragma opt_propagation off

#pragma opt_lifetimes reset
#pragma opt_propagation reset

/* 0x800CD02C - unique (free-slot) rect position */
#pragma opt_lifetimes on
#pragma opt_propagation off

#pragma opt_lifetimes reset
#pragma opt_propagation reset

/* 0x800CD254 - one shared position per frame (from node origin) */
#pragma opt_lifetimes on
#pragma opt_propagation off

#pragma opt_lifetimes reset
#pragma opt_propagation reset







/* 0x800CDA94 - transform the psys base direction by the node basis, normalize.
 * Never inlined in the target (bl getCurrentDir from every caller). */
#pragma dont_inline on

#pragma dont_inline off



/* 0x800CD330 - cycling (shared) cone direction */
#pragma opt_lifetimes on
#pragma opt_propagation off

#pragma opt_lifetimes reset
#pragma opt_propagation reset

/* 0x800CD4DC - unique (free-slot) cone direction */
#pragma opt_lifetimes off

#pragma opt_lifetimes reset

/* 0x800CD718 - random spherical direction (unit cube rejection + normalize) */
#pragma opt_lifetimes off

#pragma opt_lifetimes reset

/* 0x800CD90C - cycling (frame) direction */
#pragma opt_lifetimes on
#pragma opt_propagation off

#pragma opt_lifetimes reset
#pragma opt_propagation reset







/* 0x800CBC4C - per-frame emitter state machine + particle draw pass.
 * Documented flow: run the emitter phase machine (psys->e_phase: 0 delay .. 8
 * dead), emit new particles via pos_func/dir_func, age the ring through
 * ppos_func and draw each live particle with DrawPsysSub. Giant (NonMatching). */
s32 MBDrawPsys(MBObject* node, void* arg) {
    u8* pi = (u8*)preset_list;
    Psys* p = (Psys*)node->data.psys;
    f32 rate = 1000.0f;
    u32 dt;
    u32 age;
    f32 agef;
    u16* ringbase;
    u16* ringend;
    u16* oldest;
    u16* emitStart;
    u16* cursor;
    u16* stop;
    u32 agemask;
    s32 age_bits, dir_bits, shiftDA;
    s32 plsum;
    s32 over;
    u32 color;
    u32 cmask;
    PsysPParm* list;
    u8 pad[12];
    f32 pos[4];
    PsysPParm slots[5];
    PsysPPosFunc ppfn;
    s32 texw;
    s32 texh;
    f32 budget;
    u16 dmask;
    u8* blk;

    *(s16*)(pi + offsetof(PsysInfoCoreView, runtime.directionSlot)) = -1;
    blk = pi + offsetof(PsysInfoCoreView, runtime);
    *(s16*)(pi + offsetof(PsysInfoCoreView, runtime.positionSlot)) = -1;
    list = NULL;
    dt = *(u32*)(pi + offsetof(PsysInfoCoreView, runtime.frame)) - p->e_last_time;
    if (dt > 15) {
        dt = 1;
    }
    age = p->e_age + dt;
    agef = (f32)age;
    p->e_last_time = *(u32*)(blk + offsetof(PsysInfoRuntimeView, frame));

    switch (p->e_phase) {
    case 0:
    {
        u32 d = p->e_delay;
        if (d != 0) {
            if (age <= d) {
                p->e_age = age;
                return 0;
            }
            age -= d;
            dt = age;
        }
        p->e_phase = 1;
    }
    case 1:
        setupParms(p);
        setupNewPMode_800CDCE4(p);
        p->p_oldest_ptr = NULL;
        p->p_oldest_age = 0;
        p->p_newest_age = 0;
        p->p_newest_ptr = (u16*)((u8*)p->p_lst + p->p_max * 2 - 2);
        p->p_save_cnt = 0.0f;
        p->nearest_z = 30.0f;
        if (p->p_lst == NULL) {
            {
                PsysList* al = (PsysList*)(pi + offsetof(PsysInfoCoreView, runtime.activeCount));
                Psys** h = (Psys**)listFindHandle(p, al);
                ((PsysList*)(pi + offsetof(PsysInfoCoreView, runtime.activeCount)))->cnt--;
                *h = p->next;
                p->next = NULL;
            }
            psysListAdd((PsysList*)(pi + offsetof(PsysInfoCoreView, runtime.retiredCount)), p);
            p->flags |= 0x8000;
            p->e_phase = 8;
            p->e_phase = 8;
            return 0;
        }
        if (dt == 0) {
            dt = 1;
            age += 1;
            agef += 1.0f;
        }
        p->e_phase = 2;
        if (p->flags & 1) {
            rate = 100000.0f;
            dt = 1;
            p->e_phase = 6;
            age = 1;
            goto phaseD;
        }
        if ((p->flags & 2) && p->e_life == 0xFFFF) {
            p->e_phase = 4;
    case 4:
            rate = p->e_rate.o.life_start;
            goto phaseD;
        }
    case 2:
        if (age <= p->e_life) {
            rate = p->e_rate.o.life_slope * agef + p->e_rate.o.life_start;
            goto phaseD;
        }
        if ((p->flags & 2) && p->e_fade == 0xFFFF) {
            p->e_phase = 5;
    case 5:
            rate = p->e_rate.o.fade_start;
            goto phaseD;
        }
        p->e_phase = 3;
    case 3:
        if (age <= (u32)p->e_life + p->e_fade) {
            rate = p->e_rate.o.fade_slope * agef + p->e_rate.o.fade_start;
            goto phaseD;
        }
        if (p->flags & 2) {
            p->e_phase = 2;
            age = 0;
            rate = p->e_rate.o.life_start;
            goto phaseD;
        }
        p->e_phase = 6;
    case 6:
        p->p_save_cnt = rate = 0.0f;
        if (p->p_oldest_ptr == NULL) {
    case 7:
        {
            {
                PsysList* al = (PsysList*)(pi + offsetof(PsysInfoCoreView, runtime.activeCount));
                Psys** h = (Psys**)listFindHandle(p, al);
                ((PsysList*)(pi + offsetof(PsysInfoCoreView, runtime.activeCount)))->cnt--;
                *h = p->next;
                p->next = NULL;
            }
            psysListAdd((PsysList*)(pi + offsetof(PsysInfoCoreView, runtime.retiredCount)), p);
            p->flags |= 0x8000;
            p->e_phase = 8;
            p->e_phase = 8;
        }
    case 8:
            return 0;
        }
        break;
    }
phaseD:
    if (p->e_isvis == 0 || (node->flags & 0x200000)) {
        rate = 0.0f;
    }
    p->e_age = age;
    ringbase = p->p_lst;
    ringend = ringbase + p->p_max;
    if (rate > 0.0f) {
        f32 rr = p->e_rate_rand;
        if (rr > 0.0f) {
            f32 r = (f32)(pbRand() & 0x7FFF);
            rate = (f32)(rate * (rr * (6.103701895199438e-05 * r - 1.0) + 1.0));
        }
    }
    {
        u32 nfl = node->flags;
        u32 m;
        if (p->p_tex != NULL) {
            pbBlitSetTexture(p->p_texidx);
            texw = *(u16*)((u8*)p->p_tex + 10);
            texh = *(u16*)((u8*)p->p_tex + 12);
        } else {
            texw = 16;
            texh = 16;
        }
        m = 0;
        if (p->flags & 0x20) {
            m |= 0x100000;
        } else if (p->flags & 0x10) {
            m |= 0x200000;
        }
        pbBlitSetDrawRegs(m, nfl, 0);
    }
    {
    u16 entry;
    u16* newest;
    age_bits = p->age_bits;
    newest = p->p_newest_ptr;
    oldest = p->p_oldest_ptr;
    dir_bits = p->dir_bits;
    agemask = (1 << age_bits) - 1;
    shiftDA = dir_bits + age_bits;
    plsum = (u32)p->p_life + p->p_fade;
    over = (s32)(dt + p->p_oldest_age) - plsum;
    dmask = (1 << dir_bits) - 1;
    if (over >= 0 && oldest != NULL) {
        entry = *oldest;
        stop = (newest >= oldest) ? newest : ringend - 1;
        do {
            if (p->pos_use_lst != NULL) {
                p->pos_use_lst[(s32)entry >> shiftDA] -= 1;
            }
            if (p->dir_use_lst != NULL) {
                p->dir_use_lst[dmask & ((s32)entry >> age_bits)] -= 1;
            }
            if (oldest == stop) {
                if (oldest == newest) {
                    newest = ringend - 1;
                    oldest = NULL;
                    break;
                }
                oldest = ringbase - 1;
                stop = newest;
            }
            oldest += 1;
            entry = *oldest;
            over -= entry & (agemask & 0xFFFF);
        } while (over >= 0);
        if (oldest != NULL) {
            p->pos_last = (s32)entry >> shiftDA;
            p->dir_last = dmask & ((s32)entry >> age_bits);
        } else {
            p->pos_last = 0xFFFF;
            p->dir_last = 0xFFFF;
        }
    }
    p->p_oldest_age = plsum + over;
    budget = rate * (f32)dt + p->p_save_cnt;
    stop = (oldest > newest) ? oldest : ringend;
    cursor = emitStart = (newest == ringend - 1) ? ringbase : newest + 1;
    if (cursor == oldest) {
        p->p_save_cnt = 0.0f;
        p->p_newest_age = p->p_newest_age + dt;
    } else {
        f32 startBudget = budget;
        u16 am16;
        f32 zero = 0.0f;
        while (budget > zero) {
            s32 posIdx;
            s32 dirIdx;
            if ((posIdx = ((s32(*)(Psys*,void*,s32))p->pos_func)(p, arg, 0)) < 0) {
                break;
            }
            dirIdx = ((s32(*)(Psys*,void*,s32))p->dir_func)(p, arg, 0);
            if (dirIdx < 0) {
                if (p->pos_use_lst != NULL) {
                    p->pos_use_lst[dirIdx] -= 1;
                }
                break;
            }
            budget = (f32)(budget - 1.0);
            *cursor = (posIdx << shiftDA) | (dirIdx << age_bits);
            cursor += 1;
            if (cursor == stop) {
                if (cursor != ringend) {
                    break;
                }
                if (oldest == NULL) {
                    oldest = emitStart;
                }
                if (oldest == ringbase) {
                    break;
                }
                cursor = ringbase;
                stop = oldest;
            }
        }
        p->p_save_cnt = (budget > 0.0f) ? 0.0f : budget;
        if (budget == startBudget) {
            p->p_newest_age = p->p_newest_age + dt;
        } else {
            u16* last;
            u16* limit;
            s32 filled;
            f32 acc;
            if (oldest == NULL) {
                oldest = emitStart;
            }
            p->p_newest_ptr = (cursor == ringbase) ? ringend - 1 : cursor - 1;
            acc = rate;
            last = cursor;
            filled = 0;
            if (emitStart < last) { limit = emitStart; } else { limit = ringbase - 1; }
            am16 = agemask;
            while (1) {
                cursor -= 1;
                acc = acc - 1.0f;
                if (cursor == limit) {
                    if (cursor == emitStart) {
                        break;
                    }
                    cursor = ringend - 1;
                    limit = emitStart;
                    if (cursor == emitStart) {
                        break;
                    }
                }
                if (acc <= 0.0f) {
                    s32 n = 0;
                    do {
                        acc = acc + rate;
                        n += 1;
                        filled += 1;
                    } while (acc <= 0.0f && n != (s32)am16);
                    *cursor = *cursor | n;
                }
            }
            if (oldest == emitStart) {
                p->p_oldest_age = filled;
                p->p_newest_age = 0;
            } else {
                s32 carry;
                u32 e;
                carry = p->p_newest_age;
                p->p_newest_age = 0;
                carry = (carry + dt) - filled;
                e = *cursor;
                limit = (last > cursor) ? last : ringend;
                if (carry > (s32)am16) {
                    do {
                        *cursor = e | am16;
                        cursor += 1;
                        if (cursor == limit) {
                            if (cursor == last) {
                                e = 0;
                                carry = *cursor & am16;
                                p->p_newest_age = carry;
                                break;
                            }
                            limit = last;
                            cursor = ringbase;
                        }
                        e = *cursor;
                        carry = carry + ((e & am16) - am16);
                    } while (carry > (s32)am16);
                    e = e & ~am16;
                }
                *cursor = e | carry;
            }
        }
    }
    }
    p->p_oldest_ptr = oldest;
    {
        u16* newest;
        u16* prevOld = oldest - 1;
        PsysPParm* sl;
        f32 page;
        f32 plf = (f32)(u32)p->p_life;
        u32 e8;
        u16* wrapStop;
        color = 0xFFFFFFFF;
        cmask = 0;
        page = (f32)(u32)p->p_newest_age;
        cursor = newest = p->p_newest_ptr;
        if (oldest <= newest) {
            wrapStop = prevOld;
        } else {
            wrapStop = ringbase - 1;
        }
        e8 = *cursor;
        if (page < plf) {
            f32* src;
            sl = &slots[4];
            src = (f32*)&p->p_parms[4];
            list = NULL;
            do {
                if (*(s32*)(src + 1) == 0) {
                    sl->value = src[0];
                } else {
                    sl->start = src[0];
                    sl->slope = src[1];
                    sl->next = list;
                    list = sl;
                    if (sl <= &slots[3]) {
                        cmask = cmask | (0xFF << (sl - slots) * 8);
                    }
                }
                src -= 4;
            } while (sl-- != &slots[0]);
            color = (s32)(p->p_parms[0].k.life_value) |
                    ((s32)(p->p_parms[1].k.life_value) << 8) |
                    ((s32)(p->p_parms[2].k.life_value) << 16) |
                    ((s32)(p->p_parms[3].k.life_value) << 24);
        }
        ppfn = p->ppos_func;
        {
            u8* g = (u8*)gWinGlobals;
            u8* w = *(u8**)(g + 56);
            u8** gp = (u8**)(((u8*)gWinGlobals) + 56);
            psys_proj_left = *(s32*)(w + 8) - 256;
            psys_proj_right = *(s32*)(*gp + 8) +
                           *(s32*)(*gp + 16) + 256;
            psys_proj_top = *(s32*)(*gp + 12) - 256;
            psys_proj_bot = *(s32*)(*gp + 12) +
                           *(s32*)(*gp + 20) - 256;
            psys_proj16pix_x = 16.0f /
                           ((f32)(*(s32*)(*gp + 16)) / 16.0f / 2.0f);
            psys_projpix_x = psys_proj16pix_x / 16.0f;
            psys_clip_left = -1.0f - psys_proj16pix_x;
            psys_clip_right = 1.0f + psys_proj16pix_x;
            psys_proj16pix_y = 16.0f /
                           ((f32)(*(s32*)(*gp + 20)) / 16.0f / 2.0f);
            psys_projpix_y = psys_proj16pix_y / 16.0f;
            psys_clip_top = -1.0f - psys_proj16pix_y;
            psys_clip_bot = 1.0f + psys_proj16pix_y;
        }
        p->p_nactive = 0;
        if (oldest != NULL) {
            do {
                u32 ent = e8 & 0xFFFF;
                u32 di = dmask & ((s32)ent >> age_bits);
                s32 pIdx = (s32)ent >> shiftDA;
                if (page >= plf) {
                    s32* src = (s32*)&p->p_parms[4];
                    sl = &slots[4];
                    plf = 65536.0f;
                    cmask = 0;
                    list = NULL;
                    do {
                        if (src[3] == 0) {
                            sl->value = *(f32*)(src + 2);
                        } else {
                            sl->start = *(f32*)(src + 2);
                            sl->slope = *(f32*)(src + 3);
                            sl->next = list;
                            list = sl;
                            if (sl <= &slots[3]) {
                                cmask = cmask | (0xFF << (sl - slots) * 8);
                            }
                        }
                        src -= 4;
                    } while (sl-- != &slots[0]);
                    color = (s32)(p->p_parms[0].k.fade_value) |
                            ((s32)(p->p_parms[1].k.fade_value) << 8) |
                            ((s32)(p->p_parms[2].k.fade_value) << 16) |
                            ((s32)(p->p_parms[3].k.fade_value) << 24);
                }
                { f32* dd = p->init_dir_lst[di]; f32* pp = p->init_pos_lst[pIdx]; ppfn(p, pos, dd, pp, page); }
                pos[3] = 1.0f;
                SetMultiPassTextureParams(0);
                SetVertexFormat(2);
                SetCullMode(0);
                SetPerspectiveMode(1);
                SetViewportHeight(gVpScaleY);
                {
                    sl = list;
                    if (cmask != 0) {
                        color = color & ~cmask;
                        while (sl != NULL && sl <= &slots[3]) {
                            s32 v = (s32)(sl->slope * page + sl->start);
                            color = color | (v << (sl - slots) * 8);
                            sl = sl->next;
                        }
                    }
                    for (; sl != NULL; sl = sl->next) {
                        sl->value = sl->slope * page + sl->start;
                    }
                }
                {
                    f32 sz = slots[4].value /
                                *(f32*)(pi + offsetof(PsysInfoCoreView, particleScale));
                    sz = sz * node->scale[1];
                    p->p_nactive = p->p_nactive + 1;
                    DrawPsysSub(pos, color, p->p_texidx, texw, texh, sz);
                }
                cursor -= 1;
                if (cursor == wrapStop) {
                    if (cursor == prevOld) {
                        break;
                    }
                    cursor = ringend - 1;
                    wrapStop = prevOld;
                }
                e8 = *cursor;
                page = page + (f32)(s32)(ent & (agemask & 0xFFFF));
            } while (1);
        }
    }
    return 0;
}





/* ======================================================================= *
 *  Emitter setup                                                          *
 * ======================================================================= */

#pragma opt_propagation off

#pragma opt_propagation reset

/* Average a linear rate over the beginning, end, or all of its interval.
 * The Xbox PDB retains these five parameters; the PS2 body and its calls
 * corroborate the repeated inlined arithmetic in the GameCube setup path. */
static inline f32 calcLineAvg(f32 start, f32 slope, f32 totaltime,
                              f32 calctime, int section) {
    f32 average;
    switch (section) {
    case 1:
        start = start + slope * totaltime;
        average = (f32)(start + 0.5 * (-slope * calctime));
        break;
    case 2:
        average = (f32)(start + 0.5 * (slope * totaltime));
        break;
    default:
        average = (f32)(start + 0.5 * (slope * calctime));
        break;
    }
    return average;
}



/* ======================================================================= *
 *  World-psys descriptor application                                       *
 * ======================================================================= */

/* 0x800CEBC0 - apply a WORLDPSYS descriptor blob to a live psys node.
 * Walks the blob's fields_used bitfield, applying each present attribute (emit
 * time, counts, lifetime, colour envelope, speed, gravity, textures, flags)
 * with the same clamping the individual MBPsysSet* setters use.
 * The blob layout here is the packed WORLDPSYS wire format (distinct from
 * PsysDescrip, which MBNewPsysDescrip consumes). */
typedef struct WorldPsys { /* 0x138 - WORLDPSYS (Id=3284) */
    /* 0x00 */ u32 version;
    /* 0x04 */ s16 preset;
    /* 0x06 */ s8 id;
    /* 0x07 */ s8 dummy;
    /* 0x08 */ u32 flags;
    /* 0x0C */ u32 flag_enables;
    /* 0x10 */ u32 enables;      /* WORLDPSYS_EN_* field-present mask      */
    /* 0x14 */ s32 maxp;
    /* 0x18 */ s32 maxdir;
    /* 0x1C */ s32 maxpos;
    /* 0x20 */ f32 e_lifefade[2];
    /* 0x28 */ f32 p_lifefade[2];
    /* 0x30 */ u32 reserved1;
    /* 0x34 */ u32 reserved2;
    /* 0x38 */ f32 e_angle;
    /* 0x3C */ s32 p_texcnt;
    /* 0x40 */ char p_texname[32];
    /* 0x60 */ f32 e_dir[3];
    /* 0x6C */ f32 e_vol[3];
    /* 0x78 */ f32 e_rate[4];
    /* 0x88 */ f32 e_rate_rand;
    /* 0x8C */ f32 p_gravity;
    /* 0x90 */ f32 p_drag;
    /* 0x94 */ f32 p_speed;
    /* 0x98 */ u32 p_rgba[4];    /* packed per-key RGBA colour envelope    */
    /* 0xA8 */ f32 p_width[4];
    /* 0xB8 */ f32 e_delay;
    /* 0xBC */ u32 p_reserved1b;
    /* 0xC0 */ u32 p_reserved1c;
    /* 0xC4 */ u32 p_reserved1d;
    /* 0xC8 */ u32 p_reserved2[4];
    /* 0xD8 */ u32 p_reserved3[4];
    /* 0xE8 */ u32 p_reserved4[4];
    /* 0xF8 */ u32 p_reserved5[4];
    /* 0x108 */ u32 p_reserved6[4];
    /* 0x118 */ u32 p_reserved7[4];
    /* 0x128 */ u32 p_reserved8a;
    /* 0x12C */ u32 p_reserved8b;
    /* 0x130 */ u32 p_reserved8c;
    /* 0x134 */ u32 checksum;
} WorldPsys; /* 0x138 */




/* ======================================================================= *
 *  Node stack / traversal registration                                    *
 * ======================================================================= */

/* 0x800CEA18 - push/remove/query the "current draw node" stack (<=100).
 * NOTE: PDB name MBPsysSetDebugNode is inferred, not string-anchored. */

#pragma opt_propagation off

#pragma opt_propagation reset

/* ======================================================================= *
 *  Creation API                                                           *
 * ======================================================================= */

/* 0x800CEAF0 - create a named world psys node and apply a descriptor */
extern s8 new_world_psys_unused_init;
extern s32 new_world_psys_unused;





extern MBObject* gMBPreSceneRoot;
extern MBObject* gSceneRoot;

/* Two PsysDescrip (0xE8) preset scratch descriptors live inside the preset_list
 * block and are filled in place, then handed straight to MBNewPsysDescrip.
 * Both bases are proven by the target's own argument setup -- MBPsysFirework's
 * `addi r6,r9,3108` and MBPsysFlame's `addi r4,r31,3340`, each off a register
 * relocated @preset_list(ADDR16_HA/LO) -- and every field displacement used below
 * matches PsysDescrip's declared offset AND its access width (stb for the two
 * char flags, stw for the u32 rgba quad, stfs for the f32 width/speed fields).
 * The two blocks are exactly sizeof(PsysDescrip) apart (3340 - 3108 == 0xE8).
 * NOTE: symbols.txt records preset_list with size 0x40, but the target's own
 * relocations name preset_list for these accesses, so per
 * claim.law.walked-base-symbol-identity preset_list is the correct base symbol. */
#define PSYSINFO_DESCRIP_FIREWORK 3108
#define PSYSINFO_DESCRIP_FLAME    3340

/* 0x800CFA84 - firework preset (deferred build through MBNewPsysDescrip) */

/* 0x800CF8EC - flame preset */





/* 0x800D08FC - allocate + default-init a psys descriptor (0x130 bytes) */

struct TexPageEnt {
    u32 f0;
    u8* obj;
    u32 f8;
    u32 fC;
};





















/* ======================================================================= *
 *  Per-frame driver, removal, and pool management                         *
 * ======================================================================= */

/* 0x800D1074 - advance the clock, free queued psys, spawn deferred effects. */
extern s8  start_frame_unused_init;
extern s32 start_frame_unused;
extern s8  slow_mode_init;
extern s32 slow_mode;
extern u32 gClockElapsedTime;
extern s32 psys_num_rendered;
extern s32 MBdebugTask;
extern s32 MBdebugPsys;
extern s32 MBdebugFlag;
extern f32 dbg_fw_rate;   /* 2.0f  */
extern f32 dbg_fw_power;   /* 3.0f  */
extern s32 dbg_fw_count;         /* 255   */
extern s32 dbg_fw_color0;
extern s32 dbg_fw_color1;
extern s32 dbg_fw_color2;
extern f32 dbg_fw_scale0;   /* 0.01f */
extern f32 dbg_fw_scale1;   /* 0.5f  */
extern f32 dbg_fw_scale2;   /* 0.1f  */
extern f32 dbg_flame_f2;   /* 0.28f */
extern f32 dbg_flame_f3;   





/* 0x800D138C - release a Psys, its scene node and its pool-backed buffers.
 * The argument is the retired-list record: GC loads Psys.node at +0x28,
 * then clears that scene node's data.psys at +0x70 before removing it. */
#pragma opt_common_subs off

#pragma opt_common_subs reset



/* 0x800D1530 - freePsysMem: return a block, coalescing neighbours.
 * Documented reconstruction (NonMatching). */
#pragma opt_lifetimes off

#pragma opt_lifetimes reset



/* 0x800D1800 - MBInitPsys: build the 120000-byte block pool + index arrays.
 * Documented reconstruction (NonMatching). */
#pragma pop

/* ===== auto/text_800CC8F4.c ===== */
#pragma push
/* PBWINDOW seen from DrawPsysSub: clip planes and the projection scale terms. */
typedef struct PsysWindowView { u8 pad[0x58]; f32 near_z; f32 far_z; u8 pad2[0x20]; f32 proj_xx; u8 pad3[0x10]; f32 proj_yy; } PsysWindowView;
/* *gWinGlobals (PBGLOBAL): cwin_p = current window. */
typedef struct PsysWinGlobals { void *initialized; PsysWindowView *cwin_p; } PsysWinGlobals;
typedef struct { u8 r, g, b, a; } GXColor;

typedef union {
    u8 u8;
    s32 s32;
    f32 f32;
} PPCWGPipe;

volatile PPCWGPipe GXWGFifo : 0xCC008000;

static inline void GXPosition3f32(f32 x, f32 y, f32 z) {
    GXWGFifo.f32 = x;
    GXWGFifo.f32 = y;
    GXWGFifo.f32 = z;
}

static inline void GXTexCoord2f32(f32 s, f32 t) {
    GXWGFifo.f32 = s;
    GXWGFifo.f32 = t;
}

static inline void VecScaleAdd(f32 *out, f32 *axis, f32 s, f32 *base) {
    out[0] = axis[0] * s + base[0];
    out[1] = axis[1] * s + base[1];
    out[2] = axis[2] * s + base[2];
}

void GXSetChanMatColor(s32, GXColor);

#pragma optimize_for_size on
void DrawPsysSub(f32 *pos, u32 color, s32 unused, s32 s, s32 t, f32 size) {
    unsigned int alpha;
    u8 red;
    u8 green;
    PsysWinGlobals *mgr = (PsysWinGlobals *) gWinGlobals;
    f32 *cam = (f32 *) ((u8 *) gMBCurWindow + 0x64);
    f32 p[4];
    f32 q[4];
    f32 a[4];
    f32 b[4];
    s16 sv;
    s16 tv;
    s32 w;
    s32 h;
    GXColor c;

    if (psys_num_rendered <= 0x800) {
        f32 x0;
        f32 y0;
        f32 x1;
        f32 y1;
        f32 v0;
        f32 v1;
        f32 u0;
        f32 u1;

        alpha = (color >> 24) & 0xFE;
        red = color >> 16;
        green = color >> 8;
        color &= 0xFF;
        if (alpha > 0xFF) {
            alpha = 0xFF;
        }
        c.r = red;
        c.g = green;
        c.b = color;
        c.a = alpha;
        GXSetChanMatColor(4, c);
        size *= 0.5;
        VecScaleAdd(p, cam, -size, pos);
        VecScaleAdd(p, cam + 4, -size, p);
        __as__4vec3FRC4vec3(q, p);
        sceSamp0MultVec(a, gCameraMtx, q);
        if (a[2] <= mgr->cwin_p->near_z || a[2] >= mgr->cwin_p->far_z) {
            return;
        }
        x0 = a[0] * mgr->cwin_p->proj_xx / a[2];
        y0 = a[1] * mgr->cwin_p->proj_yy / a[2];
        if (x0 < psys_clip_left || x0 >= psys_clip_right) {
            return;
        }
        if (y0 < psys_clip_top || y0 >= psys_clip_bot) {
            return;
        }
        VecScaleAdd(p, cam, size, pos);
        VecScaleAdd(p, cam + 4, size, p);
        __as__4vec3FRC4vec3(q, p);
        sceSamp0MultVec(b, gCameraMtx, q);
        x1 = b[0] * mgr->cwin_p->proj_xx / b[2];
        y1 = b[1] * mgr->cwin_p->proj_yy / b[2];
        if (x1 < psys_clip_left || x1 >= psys_clip_right) {
            return;
        }
        if (y1 < psys_clip_top || y1 >= psys_clip_bot) {
            return;
        }
        {
            f32 d = x1 - x0;
            if (d < 0.0f) {
                d = -d;
            }
            if (d < psys_projpix_x) {
                return;
            }
        }
        {
            f32 d = y1 - y0;
            if (d < 0.0f) {
                d = -d;
            }
            if (d < psys_projpix_y) {
                return;
            }
        }
        a[2] *= -1.0f;
        pbGetCurrentTextureDim(&w, &h);
        sv = 16.0 * s + 0.5;
        tv = 16.0 * t + 0.5;
        u0 = 8.0f / w / 16.0f;
        u1 = (f32) (sv - 8) / w / 16.0f;
        v0 = 8.0f / h / 16.0f;
        v1 = (f32) (tv - 8) / h / 16.0f;
        GXBegin(0x98, 0, 4);
        GXPosition3f32(a[0], a[1], a[2]);
        GXTexCoord2f32(u0, v0);
        GXPosition3f32(a[0], b[1], a[2]);
        GXTexCoord2f32(u0, v1);
        GXPosition3f32(b[0], a[1], a[2]);
        GXTexCoord2f32(u1, v0);
        GXPosition3f32(b[0], b[1], a[2]);
        GXTexCoord2f32(u1, v1);
        psys_num_rendered++;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800CCD7C.c ===== */
#pragma push
/* Functions from 0x800CCD7C to 0x800CCE8C, found by decomp-toolkit. */
#include "common.h"

void getPPosSpeedGrav(Psys *arg0, f32 *arg1, f32 *arg2, f32 *arg3, f32 farg0) {
    M2C_FIELD(arg1, f32 *, 0) = (f32) ((farg0 * (M2C_FIELD(arg0, f32 *, (unsigned short)0x84) * M2C_FIELD(arg2, f32 *, 0))) + M2C_FIELD((unsigned)arg3, f32 *, 0));
    M2C_FIELD(arg1, f32 *, 4) = (f32) ((farg0 * ((M2C_FIELD(arg0, f32 *, 0x98) * farg0) + (M2C_FIELD(arg0, f32 *, 0x84) * M2C_FIELD(arg2, f32 *, 4)))) + M2C_FIELD(arg3, f32 *, 4));
    M2C_FIELD(arg1, f32 *, 8) = (f32) ((farg0 * (M2C_FIELD(arg0, f32 *, 0x84) * M2C_FIELD(arg2, f32 *, 8))) + M2C_FIELD(arg3, f32 *, 8));
}

void getPPosSpeed(Psys *arg0, f32 *arg1, f32 *arg2, f32 *arg3, f32 farg0) {
    M2C_FIELD(arg1, f32 *, 0) = (f32) ((farg0 * (M2C_FIELD(arg0, f32 *, 0x84) * M2C_FIELD(arg2, f32 *, 0))) + M2C_FIELD(arg3, f32 *, 0));
    M2C_FIELD(arg1, f32 *, 4) = (f32) ((farg0 * (M2C_FIELD(arg0, f32 *, (s32)0x84) * M2C_FIELD(arg2, f32 *, 4))) + M2C_FIELD(arg3, f32 *, 4));
    M2C_FIELD(arg1, f32 *, 8) = (f32) ((farg0 * (M2C_FIELD(arg0, f32 *, (unsigned)0x84) * M2C_FIELD(arg2, f32 *, 8))) + M2C_FIELD(arg3, f32 *, 8));
}

void getPPosGrav(Psys *arg0, f32 *arg1, f32 *arg2, f32 *arg3, f32 farg0) {
    M2C_FIELD(arg1, f32 *, 0) = (f32) ((M2C_FIELD(arg2, f32 *, 0) * farg0) + M2C_FIELD(arg3, f32 *, 0));
    M2C_FIELD(arg1, f32 *, 4) = (f32) ((farg0 * ((M2C_FIELD(arg0, f32 *, 0x98) * farg0) + M2C_FIELD(arg2, f32 *, 4))) + M2C_FIELD(arg3, f32 *, 4));
    M2C_FIELD(arg1, f32 *, 8) = (f32) ((M2C_FIELD(arg2, f32 *, 8) * farg0) + M2C_FIELD(arg3, f32 *, 8));
}

void getPPosLinear(Psys *arg0, f32 *arg1, f32 *arg2, f32 *arg3, f32 farg0) {
    M2C_FIELD(arg1, f32 *, 0) = (f32) ((M2C_FIELD(arg2, f32 *, 0) * farg0) + M2C_FIELD(arg3, f32 *, 0));
    M2C_FIELD(arg1, f32 *, 4) = (f32) ((M2C_FIELD(arg2, f32 *, 4) * farg0) + M2C_FIELD(arg3, f32 *, 4));
    M2C_FIELD(arg1, f32 *, 8) = (f32) ((M2C_FIELD(arg2, f32 *, 8) * farg0) + M2C_FIELD(arg3, f32 *, 8));
}
#pragma pop

/* ===== auto/text_800CCE8C.c ===== */
#pragma push
typedef struct PsysVec3 {
    f32 x, y, z;
} PsysVec3;

typedef struct {
    u8 pad0[0x10];
    PsysVec3* init_pos_lst;
    u8 pad14[0x20 - 0x14];
    u16 pos_next;
    u16 pos_last;
    u8 pad24[0x32 - 0x24];
    u16 pos_max;
    u8 pad34[0x50 - 0x34];
    f32 e_vol_x;
    f32 e_vol_y;
    f32 e_vol_z;
} PsysPosShareView;

extern u32 pbRand(void);

static inline s32 Emitter_PopIndex(PsysPosShareView* e) {
    s32 idx = e->pos_next;
    s32 end = e->pos_last;
    s32 count = e->pos_max;
    s32 ret;
    if (idx == end) {
        ret = -1;
    } else {
        if (idx == 0) {
            e->pos_next = count - 1;
        } else {
            e->pos_next = idx - 1;
        }
        ret = idx;
    }
    return ret;
}

static inline void Emitter_Xform(PsysVec3* p, f32 (*m)[4], f32 x, f32 y, f32 z) {
    p->x = x * m[0][0] + y * m[1][0] + z * m[2][0] + m[3][0];
    p->y = x * m[0][1] + y * m[1][1] + z * m[2][1] + m[3][1];
    p->z = x * m[0][2] + y * m[1][2] + z * m[2][2] + m[3][2];
}

static inline void Emitter_InitPoint(PsysPosShareView* e, PsysVec3* p, f32 (*m)[4]) {
    f32 x, y, z;

    x = e->e_vol_x * ((f32)(pbRand() & 0x7FFF) * (1.0 / 32767.0) - 0.5);
    y = e->e_vol_y * ((f32)(pbRand() & 0x7FFF) * (1.0 / 32767.0) - 0.5);
    z = e->e_vol_z * ((f32)(pbRand() & 0x7FFF) * (1.0 / 32767.0) - 0.5);
    p->x = x * m[0][0] + y * m[1][0] + z * m[2][0] + m[3][0];
    p->y = x * m[0][1] + y * m[1][1] + z * m[2][1] + m[3][1];
    p->z = x * m[0][2] + y * m[1][2] + z * m[2][2] + m[3][2];
}

static inline PsysVec3* Emitter_GetPoint(PsysPosShareView* e, s32 idx) {
    return &e->init_pos_lst[idx];
}

#pragma optimize_for_size on
s32 getNewPosRectShare(PsysPosShareView* e, f32 (*m)[4]) {
    s32 idx;

    idx = Emitter_PopIndex(e);
    if (idx < 0) {
        return idx;
    }
    Emitter_InitPoint(e, Emitter_GetPoint(e, idx), m);
    return idx;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800CD02C.c ===== */
#pragma push
#pragma exceptions on
typedef struct {
    u8 pad0[0x10];
    f32 *init_pos_lst;
    u8 pad14[0x4];
    u8 *pos_use_lst;
    u8 pad1C[0x32 - 0x1C];
    u16 pos_max;
    u8 pad34[0x50 - 0x34];
    f32 e_vol[3];
} PsysPosUniqueView;

extern u32 pbRand(void);

#pragma optimize_for_size on
s32 getNewPosRectUnique(PsysPosUniqueView *e, f32 (*m)[4]) {
    s32 count;
    s32 idx;
    u8 *used;
    s32 start;
    s32 c;
    f32 *p;
    f32 z, y, x;
    f32 pad[2];

    used = e->pos_use_lst;
    count = e->pos_max;
    idx = (1.0 / 32767.0) * (f32)count * (f32)(pbRand() & 0x7FFF);
    if (idx >= count) {
        idx = count - 1;
    }
    c = used[idx];
    if (c == 0xFF) {
        start = idx;
        do {
            if (idx-- == 0) {
                idx = count - 1;
            }
            if (idx == start) {
                idx = 0;
                goto done;
            }
            c = used[idx];
        } while (c == 0xFF);
    }
    used[idx] = c + 1;
done:
    if (idx < 0) {
        return idx;
    }
    if (e->pos_use_lst[idx] > 1) {
        return idx;
    }
    p = &e->init_pos_lst[idx * 3];
    x = e->e_vol[0] * ((1.0 / 32767.0) * (f32)(pbRand() & 0x7FFF) - 0.5);
    y = e->e_vol[1] * ((1.0 / 32767.0) * (f32)(pbRand() & 0x7FFF) - 0.5);
    z = e->e_vol[2] * ((1.0 / 32767.0) * (f32)(pbRand() & 0x7FFF) - 0.5);
    p[0] = x * m[0][0] + y * m[1][0] + z * m[2][0] + m[3][0];
    p[1] = x * m[0][1] + y * m[1][1] + z * m[2][1] + m[3][1];
    p[2] = x * m[0][2] + y * m[1][2] + z * m[2][2] + m[3][2];
    return idx;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800CD254.c ===== */
#pragma push
/* Functions from 0x800CD254 to 0x800CD330, found by decomp-toolkit. */
#include "common.h"

typedef struct {
    u8 pad0[0x10];
    f32 *init_pos_lst;
    u8 pad14[0xC];
    u16 pos_next;
    u16 pos_last;
    u8 pad24[8];
    u16 flags;
    u8 pad2E[4];
    u16 pos_max;
    u8 pad34[0x34];
    void *pos_func;
} PsysPosSlotView;

typedef struct {
    u8 pad0[0x30];
    f32 trans_x;
    f32 trans_y;
    f32 trans_z;
} PsysMtxTrans;

static inline s32 fn_800CD254_prev(PsysPosSlotView *arg0) {
    s32 idx = arg0->pos_next;
    s32 start = arg0->pos_last;
    s32 count = arg0->pos_max;

    if (idx == start) {
        return -1;
    }
    if (idx == 0) {
        arg0->pos_next = count - 1;
    } else {
        arg0->pos_next = idx - 1;
    }
    return idx;
}

s32 getNewPosFrame(PsysPosSlotView *arg0, PsysMtxTrans *arg1) {
    PsysModuleGlobals *s = &psi;
    s32 idx;
    f32 *v;

    if (s->posSlot >= 0) {
        return s->posSlot;
    }
    idx = fn_800CD254_prev(arg0);
    if (idx < 0) {
        return idx;
    }
    v = arg0->init_pos_lst + idx * 3;
    v[0] = arg1->trans_x;
    v[1] = arg1->trans_y;
    v[2] = arg1->trans_z;
    s->posSlot = idx;
    return idx;
}

s32 getNewPosSingle2(void) {
    return 0;
}

s32 getNewPosSingle1(PsysPosSlotView *arg0, PsysMtxTrans *arg1) {
    f32 *v;

    arg0->pos_func = getNewPosSingle2;
    arg0->flags &= ~8;
    v = arg0->init_pos_lst;
    v[0] = arg1->trans_x;
    v[1] = arg1->trans_y;
    v[2] = arg1->trans_z;
    return 0;
}
#pragma pop

/* ===== auto/text_800CD330.c ===== */
#pragma push
typedef struct {
    u8 pad0[0xC];
    PsysVec3 *init_dir_lst;
    u8 pad10[0xC];
    u16 dir_next;
    u16 dir_last;
    u8 pad20[0x10];
    u16 dir_max;
    u8 pad32[0x40 - 0x32];
    f32 e_angle;
} PsysDirShareView;

static inline s32 Emitter_800CD330_Prev(PsysDirShareView *e) {
    s32 count = e->dir_max;
    s32 idx = e->dir_next;

    if (idx == e->dir_last) {
        return -1;
    }
    if (idx == 0) {
        e->dir_next = count - 1;
    } else {
        e->dir_next = idx - 1;
    }
    return idx;
}

static inline PsysVec3 *Emitter_800CD330_Point(PsysDirShareView *e, s32 idx) {
    return &e->init_dir_lst[idx];
}



#pragma exceptions on
#pragma optimize_for_size on
s32 getNewDirConeShare(PsysDirShareView *e, s32 arg1) {
    s32 idx;
    f32 v38[3];
    f32 v2C[3];
    f32 v20[3];
    f32 unk;
    f32 c2;
    f32 c1;
    PsysVec3 *p;
    f32 scale;
    f32 a;
    f32 s1;
    f32 s2;

    idx = Emitter_800CD330_Prev(e);
    if (idx < 0) {
        return idx;
    }
    getCurrentDir((Psys *)e, (f32 *)arg1, v20);
    getOrthoVecs(v38, v2C, v20);
    scale = e->e_angle;
    p = Emitter_800CD330_Point(e, idx);
    a = (1.0 / 32767.0) * scale * (f32)(pbRand() & 0x7FFF);
    s1 = getSinCos(&c1, a);
    a = (3.1415927f / 32767.0) * (f32)(pbRand() & 0x7FFF);
    s2 = getSinCos(&c2, a);
    if (pbRand() & 4) {
        s2 = -s2;
    }
    s2 *= s1;
    c2 *= s1;
    p->x = c1 * v20[0] + c2 * v38[0] + s2 * v2C[0];
    p->y = c1 * v20[1] + c2 * v38[1] + s2 * v2C[1];
    p->z = c1 * v20[2] + c2 * v38[2] + s2 * v2C[2];
    return idx;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800CD4DC.c ===== */
#pragma push
#pragma exceptions on
typedef struct {
    u8 pad0[0xC];
    PsysVec3 *init_dir_lst;
    u8 pad10[0x4];
    u8 *dir_use_lst;
    u8 pad18[0x30 - 0x18];
    u16 dir_max;
    u8 pad32[0x40 - 0x32];
    f32 e_angle;
} PsysDirUniqueView;

extern u32 pbRand(void);



static inline s32 Emitter_800CD4DC_Alloc(PsysDirUniqueView *e) {
    u8 *used;
    s32 count;
    s32 idx;
    s32 start;
    s32 c;

    used = e->dir_use_lst;
    count = e->dir_max;
    idx = (1.0 / 32767.0) * (f32)count * (f32)(pbRand() & 0x7FFF);
    if (idx >= count) {
        idx = count - 1;
    }
    c = used[idx];
    if (c == 0xFF) {
        start = idx;
        do {
            if (idx-- == 0) {
                idx = count - 1;
            }
            if (idx == start) {
                return 0;
            }
            c = used[idx];
        } while (c == 0xFF);
    }
    used[idx] = c + 1;
    return idx;
}


#pragma optimize_for_size on
s32 getNewDirConeUnique(PsysDirUniqueView *e, s32 arg1)
{
  s32 idx;
  f32 unk2;
  f32 v38[3];
  f32 v2C[3];
  f32 v20[3];
  f32 c2;
  f32 c1;
  f32 *new_var;
  f32 unk;
  PsysVec3 *p;
  f32 a;
  f32 s1;
  f32 s2;
  idx = Emitter_800CD4DC_Alloc(e);
  if (idx < 0)
  {
    return idx;
  }
  if (e->dir_use_lst[idx] > 1)
  {
    return idx;
  }
  getCurrentDir((Psys *)e, (f32 *)(arg1 & 0xFFFFFFFFFFFFFFFF), v20);
  new_var = v38;
  getOrthoVecs(new_var, v2C, v20);
  p = &e->init_dir_lst[idx];
  {
    f32 scale = e->e_angle;
    a = ((1.0 / 32767.0) * scale) * ((f32) (pbRand() & 0x7FFF));
  }
  s1 = getSinCos(&c1, a);
  a = (3.1415927f / 32767.0) * ((f32) (pbRand() & 0x7FFF));
  s2 = getSinCos(&c2, a);
  if (pbRand() & 4)
  {
    s2 = -s2;
  }
  s2 *= s1;
  c2 *= s1;
  p->x = ((c1 * v20[0]) + (c2 * v38[0])) + (s2 * v2C[0]);
  p->y = ((c1 * v20[1]) + (c2 * v38[1])) + (s2 * v2C[1]);
  p->z = ((c1 * v20[2]) + (c2 * v38[2])) + (s2 * v2C[2]);
  return idx;
}
#pragma pop

/* Unreferenced static sin/cos helper between the cone and sphere generators.
 * The linker dead-strips it, but compiling it here is what pools getSinCos's
 * constants (pi/2, pi, the sine polynomial) before getNewDirSphere's in
 * .sdata2.  Body reconstructed from getSinCos (guess). */
static f32 calcSinCos(f32 *out, f32 x) {
    f32 c = 1.570796327 - x;
    f32 c2, x2;
    f32 t, u;

    if (x > 1.570796327) {
        x = 3.141592654 - x;
    }
    c2 = c * c;
    x2 = x * x;
    t = x2;
    t *= -1.9841270e-4f;
    t = 8.3333338e-3f + t;
    *out = c * (c2 * (-0.16666667f + c2 * (8.3333338e-3f + c2 * -1.9841270e-4f))) + c;
    u = x2 * t;
    t = -0.16666667f + u;
    u = x2 * t;
    return x * u + x;
}

/* ===== auto/text_800CD718.c ===== */
#pragma push
#pragma exceptions on
typedef struct {
    u8 pad0[0xC];
    f32 *init_dir_lst;
    u8 pad10[0x4];
    u8 *dir_use_lst;
    u8 pad18[0x30 - 0x18];
    u16 dir_max;
} PsysDirSphereView;

extern u32 pbRand(void);
#pragma optimize_for_size on
s32 getNewDirSphere(PsysDirSphereView *e) {
    s32 count;
    s32 idx;
    u8 *used;
    s32 start;
    s32 c;
    f32 *p;
    f32 x, y, z, len, inv;

    used = e->dir_use_lst;
    count = e->dir_max;
    idx = (1.0 / 32767.0) * (f32)count * (f32)(pbRand() & 0x7FFF);
    if (idx >= count) {
        idx = count - 1;
    }
    c = used[idx];
    if (c == 0xFF) {
        start = idx;
        do {
            if (idx-- == 0) {
                idx = count - 1;
            }
            if (idx == start) {
                idx = 0;
                goto done;
            }
            c = used[idx];
        } while (c == 0xFF);
    }
    used[idx] = c + 1;
done:
    if (idx < 0) {
        return idx;
    }
    if (e->dir_use_lst[idx] > 1) {
        return idx;
    }
    p = &e->init_dir_lst[idx * 3];
    {
        f32 v[4];
        v[0] = (0.2f / 32767.0) * (f32)(pbRand() & 0x7FFF) - 0.1;
        v[1] = (0.2f / 32767.0) * (f32)(pbRand() & 0x7FFF) - 0.1;
        v[2] = (0.2f / 32767.0) * (f32)(pbRand() & 0x7FFF) - 0.1;
        x = v[0];
        y = v[1];
        z = v[2];
    }
    len = fqdist(fqdist(x, z), y);
    if (len > 0.0) {
        inv = 1.0 / len;
        p[2] = z * inv;
        p[1] = y * inv;
        p[0] = x * inv;
    } else {
        p[2] = z;
        p[1] = y;
        p[0] = x;
    }
    return idx;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800CD90C.c ===== */
#pragma push
#pragma exceptions on
typedef struct {
    u8 pad0[0xC];
    u8 *init_dir_lst;
    u8 pad10[0xC];
    u16 dir_next;
    u16 dir_last;
    u8 pad20[0x10];
    u16 dir_max;
} PsysDirSlotView;

static inline s32 fn_800CD90C_prev(PsysDirSlotView *arg0) {
    s32 idx = arg0->dir_next;
    s32 start = arg0->dir_last;
    s32 count = arg0->dir_max;

    if (idx == start) {
        return -1;
    }
    if (idx == 0) {
        arg0->dir_next = count - 1;
    } else {
        arg0->dir_next = idx - 1;
    }
    return idx;
}

#pragma optimize_for_size on
s32 getNewDirFrame(PsysDirSlotView *arg0, s32 arg1) {
    PsysModuleGlobals *s = &psi;
    s32 idx;

    if (s->dirSlot >= 0) {
        return s->dirSlot;
    }
    idx = fn_800CD90C_prev(arg0);
    if (idx < 0) {
        return idx;
    }
    getCurrentDir((Psys *)arg0, (f32 *)arg1, (f32 *)(arg0->init_dir_lst + idx * 0xC));
    s->dirSlot = idx;
    return idx;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800CD9B0.c ===== */
#pragma push
/* Functions from 0x800CD9B0 to 0x800CD9B8, found by decomp-toolkit. */
#include "common.h"

s32 getNewDirSingle2(void) {
    return 0;
}
#pragma pop

/* ===== auto/text_800CD9B8.c ===== */
#pragma push
typedef struct PsysDirSingleView {
    /* 0x00 */ u8 unk_0x00[0xC];
    /* 0x0C */ s32 init_dir_lst;
    /* 0x10 */ u8 unk_0x10[0x1C];
    /* 0x2C */ u16 flags;
    /* 0x2E */ u8 unk_0x2E[0x36];
    /* 0x64 */ s32 (*dir_func)(void);
} PsysDirSingleView;

s32 getNewDirSingle1(PsysDirSingleView *arg0, s32 arg1) {
    arg0->dir_func = getNewDirSingle2;
    arg0->flags &= ~8;
    getCurrentDir((Psys *)arg0, (f32 *)arg1, (f32 *)arg0->init_dir_lst);
    return 0;
}
#pragma pop

/* ===== auto/text_800CD9F8.c ===== */
#pragma push
/* Functions from 0x800CD9F8 to 0x800CDA94, found by decomp-toolkit. */
#include "common.h"

void getOrthoVecs(f32 *arg0, f32 *arg1, f32 *arg2) {
    f32 x = arg2[0];
    f32 y = arg2[1];
    f32 z = arg2[2];

    if (x < 0.1 && y < 0.1 && 0.0 != z) {
        arg0[0] = -z;
        arg0[1] = 0.0f;
        arg0[2] = x;
        arg1[0] = y * x;
        arg1[1] = -(z * z) - x * x;
        arg1[2] = y * z;
        return;
    }
    arg0[0] = y;
    arg0[1] = -x;
    arg0[2] = 0.0f;
    arg1[0] = z * x;
    arg1[1] = z * y;
    arg1[2] = -(x * x) - y * y;
}
#pragma pop

/* ===== auto/text_800CDA94.c ===== */
#pragma push
#pragma exceptions on
#pragma cplusplus on
#pragma optimize_for_size on
extern "C" void getCurrentDir(Psys *obj, f32 *m, f32 *out) {
    f32 rx, ry, rz;
    f32 len;
    f32 scale;

    rx = obj->e_dir[0] * m[0] + obj->e_dir[1] * m[4] + obj->e_dir[2] * m[8];
    ry = obj->e_dir[0] * m[1] + obj->e_dir[1] * m[5] + obj->e_dir[2] * m[9];
    rz = obj->e_dir[0] * m[2] + obj->e_dir[1] * m[6] + obj->e_dir[2] * m[10];
    len = rx * rx + ry * ry + rz * rz;

    if (len < 0.7 || len > 1.3) {
        scale = obj->p_speed * mbInvSqrtLookup(len);
    } else {
        scale = obj->p_speed;
    }
    out[0] = rx * scale;
    out[1] = ry * scale;
    out[2] = rz * scale;
}
#pragma pop

/* ===== auto/text_800CDB74.c ===== */
#pragma push
/* Functions from 0x800CDB74 to 0x800CDBE0, found by decomp-toolkit. */
#include "common.h"


static inline f32 sinPoly(f32 x2) {
    f32 t;

    t = x2;
    t *= -1.9841270e-4f;
    t = 8.3333338e-3f + t;
    t = x2 * t;
    t = -0.16666667f + t;
    return x2 * t;
}

f32 getSinCos(f32 *out, f32 x) {
    f32 c = 1.570796327 - x;
    f32 c2, x2;
    f32 t, u;

    if (x > 1.570796327) {
        x = 3.141592654 - x;
    }
    c2 = c * c;
    x2 = x * x;
    t = x2;
    t *= -1.9841270e-4f;
    t = 8.3333338e-3f + t;
    *out = c * sinPoly(c2) + c;
    u = x2 * t;
    t = -0.16666667f + u;
    u = x2 * t;
    return x * u + x;
}
#pragma pop

/* ===== auto/text_800CDBE0.c ===== */
#pragma push
static inline s32 fn_800CDBE0_inline(void *temp_r31, s32 arg1) {
    s32 var_r3;

    if (M2C_FIELD(temp_r31, u8 *, 0x37) >= 6U) {
        var_r3 = 1;
    } else {
        var_r3 = MBWorldSphereVisible3((f32 *)(arg1 + 0x30), M2C_FIELD(temp_r31, f32 *, 0xA4));
    }
    M2C_FIELD(temp_r31, s16 *, 0x82) = var_r3;
    if ((var_r3 == 0) && (M2C_FIELD(temp_r31, s16 *, 0x80) != 0)) {
        var_r3 = 1;
    }
    return var_r3;
}

s32 MBDrawPsysTest(void *arg0, s32 arg1) {
    if (fn_800CDBE0_inline(M2C_FIELD(arg0, void **, 0x70), arg1) != 0) {
        return 1;
    }
    return 0;
}
#pragma pop

/* ===== auto/text_800CDC5C.c ===== */
#pragma push
s32 MBTraversePsys(void *arg0, s32 arg1) {
    void AddPsysObject(s32, void *);
    s32 *p;
    PsysModuleGlobals *g;

    p = M2C_FIELD(arg0, s32 **, 0x70);
    g = &psi;
    if (p == NULL || g->disabled != 0) {
        if (p == NULL) {
            ErrorPrintf("MBTraversePsys: PSYS node with psys=0");
            return 1;
        }
        if (g->disabled != *p) {
            return 0;
        }
    }
    AddPsysObject(arg1, arg0);
    return 0;
}
#pragma pop

/* ===== auto/text_800CDCE4.c ===== */
#pragma push
/* auto/text_800CDCE4.c: setupNewPMode_800CDCE4 from sabishii-bit's draft of setupNewPMode_800CDCE4 (game/mb/mb_particle.c): their file with the other functions removed, names mapped to this project's symbols. */
/*
 * mb_particle.c - MB particle system (MB_PARTICLE.OBJ).
 *
 * The engine's general particle-system module: emitters that spawn, animate
 * and draw sprite particles (fireworks, flames, sparks, "FIREWORK" preset,
 * etc.). A particle system ("psys") is described by a 0x130-byte Psys
 * descriptor that hangs off a scene node at mbnode->data.psys (mbnode + 0x70).
 * MBInitPsys builds a 120000-byte block pool (allocPsysMem / freePsysMem) plus
 * per-psys index and usage arrays, and validates the built-in preset table
 * (initPresetList).
 *
 * Creation path: MBNewPsysDefault / MBNewWorldPsys / MBNewPsysDescrip build a
 * scene node (createPsysNode -> allocPsys) and apply a descriptor blob
 * (setWorldParms). MBPsysSet* apply individual attributes (guarded so they are
 * rejected once emitting has begun: e_phase > 1). MBPsysStartFrame advances the
 * global clock, frees queued psys and spawns deferred world/firework/flame
 * effects.
 *
 * Per frame MBDrawPsys runs the emitter state machine (delay/emit/active/fade/
 * dead, psys->e_phase @ 0x37), emits new particles by calling the mode-selected
 * pos_func / dir_func generators wired by setupNewPMode_800CDCE4, advances live
 * particles through the ppos_func integrators and submits each sprite through
 * DrawPsysSub (GX quads). MBDrawPsysTest is the visibility pre-cull.
 *
 * Structs come from include/game/psys.h (Psys/PsysParm/PsysDescrip/PsysMem*)
 * and include/game/mbobject.h (MBObject scene node), both offset-verified from
 * the Xbox shell3D PDB against this TU's GC asm.
 *
 * Text range 0x800CBC4C..0x800D190C. GC function order is scrambled relative to
 * the Xbox source. The small integrators / generators / setters are exact
 * reconstructions from the target asm (many byte-matching); the large bodies
 * (MBDrawPsys, DrawPsysSub, setWorldParms, setupNewPMode_800CDCE4, MBNewPsysDescrip) are
 * documented reconstructions of the observed call/flow shape, not exact math.
 * Functions that touch the module-global block are NonMatching on the global
 * access alone (target reaches them through a pooled absolute base at
 * 0x80128710; our statics land in the SDA).
 *
 * Uncertain PDB assignments (behaviorally inferred, not string-anchored):
 *   MBPsysSetDebugNode (0x800CEA18), MBPsysSetERate4 (0x800D0E3C),
 *   MBPsysSetEVolume  (0x800D0EB0).
 */

/* 0x800CCE8C - cycling (shared) rect position */
#pragma opt_lifetimes on
#pragma opt_propagation off

#pragma opt_lifetimes reset
#pragma opt_propagation reset

/* 0x800CD02C - unique (free-slot) rect position */
#pragma opt_lifetimes on
#pragma opt_propagation off

#pragma opt_lifetimes reset
#pragma opt_propagation reset

/* 0x800CD254 - one shared position per frame (from node origin) */
#pragma opt_lifetimes on
#pragma opt_propagation off

#pragma opt_lifetimes reset
#pragma opt_propagation reset







/* 0x800CDA94 - transform the psys base direction by the node basis, normalize.
 * Never inlined in the target (bl getCurrentDir from every caller). */
#pragma dont_inline on

#pragma dont_inline off



/* 0x800CD330 - cycling (shared) cone direction */
#pragma opt_lifetimes on
#pragma opt_propagation off

#pragma opt_lifetimes reset
#pragma opt_propagation reset

/* 0x800CD4DC - unique (free-slot) cone direction */
#pragma opt_lifetimes off

#pragma opt_lifetimes reset

/* 0x800CD718 - random spherical direction (unit cube rejection + normalize) */
#pragma opt_lifetimes off

#pragma opt_lifetimes reset

/* 0x800CD90C - cycling (frame) direction */
#pragma opt_lifetimes on
#pragma opt_propagation off

#pragma opt_lifetimes reset
#pragma opt_propagation reset













/* ======================================================================= *
 *  Emitter setup                                                          *
 * ======================================================================= */

#pragma opt_propagation off

#pragma opt_propagation reset

/* Average a linear rate over the beginning, end, or all of its interval.
 * The Xbox PDB retains these five parameters; the PS2 body and its calls
 * corroborate the repeated inlined arithmetic in the GameCube setup path. */
static inline f32 calcLineAvg_800CDCE4(f32 start, f32 slope, f32 totaltime,
                              f32 calctime, int section) {
    return (section == 1) ? (f32)((start + slope * totaltime) + 0.5 * (-slope * calctime))
         : (section == 2) ? (f32)(start + 0.5 * (slope * totaltime))
         : (f32)(start + 0.5 * (slope * calctime));
}

/* Area under a linear segment: its average rate times its duration. */
static inline f32 calcLineArea_800CDCE4(f32 avg, f32 time) {
    return avg * time;
}
/* 1 when the emitter's direction flag (0x80) is set. */
static inline s32 psysDirFlag(u16 fl) {
    s32 m;
    if (fl & 0x80) {
        m = 1;
    } else {
        m = 0;
    }
    return m;
}

/* Does the emitter have a spawn volume?  An area needs e_vol[0] or e_vol[1];
 * without an area, a nonzero e_vol[2] still makes a (line) volume. */
static inline u8 psysHasVolume(Psys* p) {
    u8 area;
    u8 vol;
    vol = 1;
    area = 1;
    if (0.0 == p->e_vol[0] && 0.0 == p->e_vol[1]) {
        area = 0;
    }
    if (area == 0 && 0.0 == p->e_vol[2]) {
        vol = 0;
    }
    return vol;
}

#pragma opt_propagation off
static inline int inline_fn(Psys *arg0, Psys *arg1)
{
  return arg0->dir_bits + arg1->pos_bits;
}
#pragma opt_propagation reset

/* 0x800CDCE4 - choose spawn generators + size the ring/index/usage buffers.
 * Wires dir_func/pos_func/ppos_func based on the emit distribution and
 * animation flags, then carves the per-psys buffers out of the block pool (or
 * the world arena). Giant (NonMatching); documented flow. */
#pragma opt_propagation off
static void setupNewPMode_800CDCE4(Psys* p) {
    char msg[200];
    s32 n;
    f32 c0;
    f32 d0;
    f32 a0;
    f32 b0;
    f32 est = 0.0f;
    f32 elife;
    f32 efade;
    f32 pl = 0.0f;
    f32 el;
    f32 t;
    f32 pt;
    s32*  pi = (s32*)preset_list;
    u16 fl = p->flags;
    s32 posUse;
    s32 hasDir;
    s32 dirUse;
    s32 nPos;
    s32 nDir;
    s32 ringHalf;
    s32 total;
    u8* buf;
    s32 dirCap;
    void* dirFn;
    void* posFn;
    s32 posMode;
    s32 dirMode;
    s32 mode0;
    s32 flag40;
    s32 r8;
    u8 vf;
    s32 bits;
    u8* nxt;
    s32 b;
    s32 one;
    u16 pm;
    s32 posCap;
    u16 dm;
    s32 ab;

    if ((fl & 1) || (u32)(n = p->p_max) != 0) {
        n = p->p_max ? p->p_max : (s32)(30.0 * p->e_rate.o.life_start);
    } else {
        s32 n32;

        {
        u16 fd;
        u16 lf;
        lf = p->e_life;
        fd = p->e_fade;
        elife = (f32)lf;
        efade = (f32)fd;
        pt = (f32)p->p_life + (f32)p->p_fade;
        el = (f32)lf + (f32)fd;
        }
        a0 = p->e_rate.o.life_start;
        b0 = p->e_rate.o.fade_start;
        c0 = p->e_rate.o.life_slope;
        d0 = p->e_rate.o.fade_slope;
        pl = pt;
        t = el;
        if (el > pt) {
            if (c0 <= 0.0f && d0 < 0.0f) {
                if (pl > elife) {
                    f32 rem = pl - elife;
                    f32 q0 = (f32)(a0 + 0.5 * (c0 * elife));
                    f32 q1 = (f32)(b0 + 0.5 * (d0 * rem));
                    q1 = q1 * rem;
                    est = q0 * elife + q1;
                    est = est / pl;
                } else {
                    est = (f32)(a0 + 0.5 * (c0 * pl));
                }
            } else if (c0 <= 0.0f) {
                f32 rem;
                f32 avg1;
                if (pl > elife) {
                    f32 q0;
                    f32 q1;
                    rem = pl - elife;
                    q0 = (f32)(a0 + 0.5 * (c0 * elife));
                    q1 = (f32)(b0 + 0.5 * (d0 * rem));
                    q1 = q1 * rem;
                    q1 = q0 * elife + q1;
                    avg1 = q1 / pl;
                } else {
                    avg1 = (f32)(a0 + 0.5 * (c0 * pl));
                }
                if (pl > efade) {
                    f32 q2;
                    f32 s;
                    rem = pl - efade;
                    s = a0 + c0 * elife;
                    q2 = (f32)(s + 0.5 * (-c0 * rem));
                    est = q2 * rem + calcLineArea_800CDCE4((f32)(b0 + 0.5 * (d0 * efade)), efade);
                    est = est / pl;
                } else {
                    {
                        f32 s;
                        f32 k;
                        s = b0 + d0 * efade;
                        k = -d0;
                        est = (f32)(s + 0.5 * (k * pl));
                    }
                }
                if (avg1 > est) {
                    est = avg1;
                }
            } else if (d0 < 0.0f) {
                f32 up;
                f32 dn;
                f32 x = d0 / b0;
                x = -x;
                up = pl * x;
                dn = pl - up;
                if (up > elife) {
                    up = elife;
                    dn = pl - elife;
                } else if (dn > efade) {
                    dn = efade;
                    up = pl - efade;
                }
                {
                    f32 q2;
                    f32 s;
                    s = a0 + c0 * elife;
                    q2 = (f32)(s + 0.5 * (-c0 * up));
                    est = q2 * up + calcLineArea_800CDCE4((f32)(b0 + 0.5 * (d0 * dn)), dn);
                    est = est / pl;
                }
            } else {
                if (pl > efade) {
                    f32 rem = pl - efade;
                    f32 q2;
                    f32 s;
                    s = a0 + c0 * elife;
                    q2 = (f32)(s + 0.5 * (-c0 * rem));
                    est = q2 * rem + calcLineArea_800CDCE4((f32)(b0 + 0.5 * (d0 * efade)), efade);
                    est = est / pl;
                } else {
                    {
                        f32 s;
                        f32 k;
                        s = b0 + d0 * efade;
                        k = -d0;
                        est = (f32)(s + 0.5 * (k * pl));
                    }
                }
            }
        } else {
            pl = t;
            {
                f32 q0 = (f32)(a0 + 0.5 * (c0 * elife));
                est = (q0 * elife + calcLineArea_800CDCE4((f32)(b0 + 0.5 * (d0 * efade)), efade)) / t;
            }
        }
        n32 = (s32)(est * pl);
        n = p->p_max ? p->p_max : 300;
        if (n32 < n) {
            n = n32;
        }
    }
    if (n < 1) {
        n = 1;
    }

    mode0 = psysDirFlag(fl);
    dirMode = mode0 | ((0.0 == p->e_angle) ? 0 : ((-1.0 == p->e_angle) ? 2 : 4));
    vf = psysHasVolume(p);
    r8 = (u8)vf;
    flag40 = (fl & 0x40) ? 1 : 0;
    posMode = flag40 | ((r8 != 0) ? 2 : 0);
    if (p->flags & 1) {
        s32 dm2;
        if (0.0 == p->e_angle) {
            dm2 = 0;
        } else if (-1.0 == p->e_angle) {
            dm2 = 3;
        } else {
            dm2 = 5;
        }
        dirMode = dm2;
        if (r8 != 0) {
            dm2 = 3;
        } else {
            dm2 = 0;
        }
        posMode = dm2;
    }

    pm = p->pos_max;
    posUse = 0;
    posCap = 100;
    if (pm != 0) {
        posCap = pm;
    }
    if (posCap > n) {
        posCap = n;
    }
    switch (posMode) {
    case 0:
    {
        void* t = (void*)getNewPosSingle1;
        p->flags |= 4;
        posFn = t;
        nPos = 1;
        break;
    }
    case 1:
        nPos = (s32)pl;
        { void* tt = (void*)getNewPosFrame;
        p->flags |= 4;
        posFn = tt; }
        break;
    case 2:
    case 4:
    {
        s32 t2;
        if (pl < 10.0f) {
            t2 = n;
        } else {
            t2 = (s32)(10.0f * est);
        }
        if (t2 < 8) {
            t2 = 8;
        }
        if (t2 < 1) {
            nPos = 1;
        } else if (t2 > n) {
            nPos = n;
        } else {
            nPos = t2;
        }
        if (pm != 0) {
            nPos = pm;
        }
    }
        { void* tt = (void*)getNewPosRectUnique;
        p->flags |= 4;
        posFn = tt; }
        posUse = 1;
        break;
    case 3:
    case 5:
    default:
        { void* tt = (void*)getNewPosRectShare;
        p->flags |= 4;
        posFn = tt; }
        nPos = n;
        break;
    }
    if (nPos > posCap) {
        nPos = posCap;
    }

    dm = p->dir_max;
    hasDir = 1;
    dirUse = 0;
    dirCap = 31;
    if (dm != 0) {
        dirCap = dm;
    }
    if (dirCap > n) {
        dirCap = n;
    }
    switch (dirMode) {
    case 0:
        { void* tt = (void*)getNewDirSingle1;
        p->flags |= 8;
        dirFn = tt; }
        nDir = 1;
        break;
    case 1:
        nDir = (s32)pl;
        { void* tt = (void*)getNewDirFrame;
        p->flags |= 8;
        dirFn = tt; }
        break;
    case 2:
    case 3:
        nDir = pi[34];
        { void* tt = (void*)getNewDirSphere;
        dirFn = tt; }
        p->init_dir_lst = (f32(*)[3])pi[35];
        hasDir = 0;
        dirCap = nDir;
        p->dir_use_lst = (u8*)pi[36];
        break;
    case 4:
    {
        s32 t3;
        if (pl < 10.0f) {
            t3 = n;
        } else {
            t3 = (s32)(10.0f * est);
        }
        if (t3 < 8) {
            t3 = 8;
        }
        if (t3 < 1) {
            nDir = 1;
        } else if (t3 > n) {
            nDir = n;
        } else {
            nDir = t3;
        }
    }
        if (dm != 0) {
            nDir = p->dir_max;
        }
        { void* tt = (void*)getNewDirConeUnique;
        p->flags |= 8;
        dirFn = tt; }
        dirUse = 1;
        break;
    case 5:
    default:
        dirFn = (void*)getNewDirConeShare;
        p->flags |= 8;
        nDir = n;
        break;
    }
    if (nDir > dirCap) {
        nDir = dirCap;
    }
    if (nDir < 1) {
        nDir = 1;
    }
    if (nDir > 31) {
        nDir = 31;
    }

    {
        u16 pm2 = p->pos_max;
        s32 lim2;
        if (pm2 == 0 && nPos > 100) {
            nPos = 100;
        }
        if (pm2 == 0 && nPos > 100) {
            nPos = 100;
        }
        lim2 = 100;
        if (pm2 != 0) {
            lim2 = pm2;
        }
        if (nPos < lim2) {
            (void)nPos;
        } else {
            nPos = lim2;
        }
    }

    bits = 0;
    if (p->init_dir_lst == (f32(*)[3])pi[35]) {
        bits |= 1;
    }
    if (0.0 != p->p_drag) {
        bits |= 2;
    }
    if (0.0 != p->p_gravity) {
        bits |= 4;
    }
    switch (bits) {
    case 0: p->ppos_func = getPPosLinear;    break;
    case 1: p->ppos_func = getPPosSpeed;     break;
    case 2: p->ppos_func = getPPosLinear;    break;
    case 3: p->ppos_func = getPPosSpeed;     break;
    case 4: p->ppos_func = getPPosGrav;      break;
    case 5: p->ppos_func = getPPosSpeedGrav; break;
    case 6: p->ppos_func = getPPosGrav;      break;
    case 7: p->ppos_func = getPPosSpeedGrav; break;
    }

    p->p_max = n;
    ringHalf = (n + 1) & ~1;
    p->pos_max = nPos;
    p->dir_max = nDir;
    p->pos_func = (PsysPosFunc)posFn;
    p->dir_func = (PsysDirFunc)dirFn;
    if (hasDir != 0) {
        hasDir = nDir;
    }
    if (posUse != 0) {
        posUse = nPos;
    }
    if (dirUse != 0) {
        dirUse = nDir;
    }
    total = ringHalf * 2;
    total += hasDir * 12;
    total += nPos * 12;
    total += dirUse;
    total += posUse;
    if (p->worldname != NULL) {
        buf = AllocMem(total);
        pi[25] += total;
    } else {
        buf = allocPsysMem(total, p->id);
    }
    if (buf == NULL) {
        if (p->worldname != NULL) {
            ErrorPrintf("No mem for world psys %s", p->worldname);
        } else {
            ErrorPrintf("No mem for psys id=%d", p->id);
        }
        p->p_lst = NULL;
        return;
    }
    memset(buf, 0, total);
    p->p_lst = (u16*)buf;
    nxt = (u8*)p->p_lst + (ringHalf << 1);
    if (hasDir != 0) {
        p->init_dir_lst = (f32(*)[3])nxt;
        nxt = (u8*)p->init_dir_lst + (u32)hasDir * 12;
    }
    if (nPos != 0) {
        p->init_pos_lst = (f32(*)[3])nxt;
        nxt = (u8*)p->init_pos_lst + (u32)nPos * 12;
    }
    if (dirUse != 0) {
        p->dir_use_lst = nxt;
        nxt = p->dir_use_lst + dirUse;
    }
    if (posUse != 0) {
        p->pos_use_lst = nxt;
    }
    for (b = 0; (1 << b) < nDir + 1; b++) {
    }
    p->dir_bits = b;
    for (b = 0; (1 << b) < nPos + 1; b++) {
    }
    p->pos_bits = b;
    ab = 16 - p->dir_bits - p->pos_bits;
    p->age_bits = ab;
    if (ab < 1) {
        ErrorPrintf("PSYS requires too many bits (%d+%d+1=%d > %d)\n", p->pos_bits, p->dir_bits,
                    inline_fn(p, p) + 1, 16);
        {
            Psys* q = (Psys*)((MBObject*)p->node)->data.psys;
            if (q->e_phase < 7) {
                q->e_phase = 7;
            }
        }
    } else {
        p->dir_next = nDir - 1;
        p->pos_next = nPos - 1;
        p->dir_last = 0xFFFF;
        p->pos_last = 0xFFFF;
    }
}
#pragma opt_propagation reset
#pragma pop

/* ===== auto/text_800CE758.c ===== */
#pragma push
/* Functions from 0x800CE758 to 0x800CEAF0, found by decomp-toolkit. */
#include "common.h"

typedef struct {
    u8 pad0[0x28];
    u8 *node;
    u16 flags;
    u8 pad2E[0xC];
    u16 e_life;
    u16 e_fade;
    u8 pad3E[0x22];
    u8 p_life;
    u8 p_fade;
    u8 pad62[0x2A];
    u32 p_tex;
    u8 pad90[0x18];
    f32 max_width;
    u8 padAC[0x24];
    PsysOParm e_rate;
    PsysOParm p_parms[5];
} PsysSetupView;

extern s32 debug_node_pushed;
extern s32 debug_node_cnt;
extern s8 debug_node_cnt_init;

void setupParms(Psys *pp) {
    PsysSetupView *p = (PsysSetupView *)pp;
    u8 *g = (u8 *)gWinGlobals;
    f32 a;
    f32 da;
    f32 b;
    f32 db;
    f32 m;
    f32 t;
    f32 inv;
    f32 inv2;
    PsysOParm *k;

    if (p->e_life == 0) {
        p->e_life = 1;
    }
    if (p->e_fade == 0) {
        inv2 = 0.0f;
    } else {
        inv2 = 1.0 / p->e_fade;
    }
    inv = 1.0 / p->e_life;
    t = (f32)p->e_life * inv2;
    a = p->e_rate.life_start;
    da = p->e_rate.life_slope;
    b = p->e_rate.fade_start;
    db = p->e_rate.fade_slope;
    p->e_rate.life_start = a;
    p->e_rate.life_slope = inv * (da - a);
    if (0.0 == inv2) {
        p->e_rate.fade_start = b;
        p->e_rate.fade_slope = 0.0f;
    } else {
        p->e_rate.fade_start = t * (b - db) + b;
        p->e_rate.fade_slope = inv2 * (db - b);
    }
    m = p->p_parms[4].life_start;
    m = p->p_parms[4].life_slope > m ? p->p_parms[4].life_slope : m;
    m = p->p_parms[4].fade_start > m ? p->p_parms[4].fade_start : m;
    m = p->p_parms[4].fade_slope > m ? p->p_parms[4].fade_slope : m;
    p->max_width = 0.5 * m;

    if (p->p_life == 0) {
        p->p_life = 1;
    }
    if (p->p_fade == 0) {
        inv = 0.0f;
    } else {
        inv = 1.0 / p->p_fade;
    }
    inv2 = 1.0 / p->p_life;
    t = (f32)p->p_life * inv;
    k = &p->p_parms[5];
    while (k-- != p->p_parms) {
        f32 b2;
        f32 db2;
        a = k->life_start;
        da = k->life_slope;
        b2 = k->fade_start;
        db2 = k->fade_slope;
        if (0.0 == inv2 || a == da) {
            k->life_start = a;
            *(s32 *)&k->life_slope = 0;
        } else {
            k->life_start = a;
            k->life_slope = inv2 * (da - a);
        }
        if (0.0 == inv || b2 == db2) {
            k->fade_start = b2;
            *(s32 *)&k->fade_slope = 0;
        } else {
            k->fade_start = t * (b2 - db2) + b2;
            k->fade_slope = inv * (db2 - b2);
        }
    }
    if (p->p_tex == 0) {
        p->p_tex = (u32)psi.defaultTexA;
        if ((*(u32 *)(p->node + 0x60) & 0x800000) && (u32)psi.defaultTexXp != 0) {
            p->p_tex = (u32)psi.defaultTexXp;
        }
        if (p->p_tex == 0) {
            p->p_tex = *(u32 *)(*(u8 **)(*(u8 **)(g + 0x30) + 4) + 0x58);
            p->flags |= 0x30;
        }
    }
}



#pragma optimize_for_size on
s32 MBPsysSetDebugNode(u32 arg0, s32 arg1) {
    s32 i;
    s32 j;

    if (debug_node_cnt_init == 0) {
        debug_node_cnt = 0;
        debug_node_cnt_init = 1;
    }
    if (arg0 != 0) {
        if (arg1 != 0) {
            for (i = 0, j = 0; i < debug_node_cnt; i++, j++) {
                debug_node_list[j] = debug_node_list[i];
                if (debug_node_list[i] == (void *)arg0) {
                    j--;
                }
            }
            debug_node_cnt = j;
        } else {
            if (debug_node_cnt > 99) {
                debug_node_list[0] = (void *)arg0;
            } else {
                debug_node_list[debug_node_cnt++] = (void *)arg0;
            }
            debug_node_pushed = 1;
        }
    }
    if (debug_node_cnt > 0) {
        return (s32)debug_node_list[debug_node_cnt - 1];
    }
    return 0;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800CEAF0.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
#pragma cplusplus on
#pragma exceptions on
#pragma optimize_for_size on
#pragma cplusplus on
extern "C" u8 *MBNewWorldPsys(s32 arg0, s32 arg1, u32 arg2, s32 arg3, char *arg4, s32 arg5) {
    u8 *data;
    u8 *obj;

    if (new_world_psys_unused_init == 0) {
        new_world_psys_unused = 0;
        new_world_psys_unused_init = 1;
    }
    obj = (u8 *)createPsysNode(arg0, arg1, arg4 != 0 ? 1 : 0);
    if (obj == 0) {
        return 0;
    }
    data = *(u8 **)(obj + 0x70);
    if (arg4 != 0 && *arg4 != 0) {
        *(char **)(data + 4) = arg4;
    } else {
        *(char **)(data + 4) = 0;
    }
    if (arg2 != 0) {
        setWorldParms((MBObject *)obj, (Psys *)data, (PsysDescrip *)arg2, (f32 *)arg5);
    }
    if (arg4 != 0) {
        *(u16 *)(data + 0x2C) |= 2;
    }
    return obj;
}
#pragma cplusplus reset
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800CEBC0.c ===== */
#pragma push
/* PSYS viewed with its PSYSPARM unions as plain float quads (the MBPsysSet*
 * setters and setWorldParms write e_rate / p_parms element-wise). */
typedef struct PsysFlat {
    /* 0x00 */ s32 id;
    /* 0x04 */ u8 _pad04[0x20];
    /* 0x24 */ struct PsysFlat *next;
    /* 0x28 */ u8 _pad28[4];
    /* 0x2C */ u16 flags;
    /* 0x2E */ u16 p_max;
    /* 0x30 */ u16 dir_max;
    /* 0x32 */ u16 pos_max;
    /* 0x34 */ u8 age_bits;
    /* 0x35 */ u8 dir_bits;
    /* 0x36 */ u8 pos_bits;
    /* 0x37 */ u8 e_phase;
    /* 0x38 */ u16 e_delay;
    /* 0x3A */ u16 e_life;
    /* 0x3C */ u16 e_fade;
    /* 0x3E */ u8 __align0[2];
    /* 0x40 */ f32 e_angle;
    /* 0x44 */ f32 e_dir[3];
    /* 0x50 */ f32 e_vol[3];
    /* 0x5C */ s32 texcnt;
    /* 0x60 */ u8 p_life;
    /* 0x61 */ u8 p_fade;
    /* 0x62 */ u8 _pad62[0x22];
    /* 0x84 */ f32 p_speed;
    /* 0x88 */ u32 p_texidx;
    /* 0x8C */ void *p_tex;
    /* 0x90 */ u8 _pad90[8];
    /* 0x98 */ f32 p_gravity;
    /* 0x9C */ f32 p_drag;
    /* 0xA0 */ u8 _padA0[0x2C];
    /* 0xCC */ f32 e_rate_rand;
    /* 0xD0 */ f32 e_rate[4];
    /* 0xE0 */ f32 p_parms[5][4];
} PsysFlat; /* 0x130 */

/* The psys scene node (mbnode) seen from the particle setters. */
typedef struct PsysNode {
    /* 0x00 */ u8 _pad00[0x60];
    /* 0x60 */ u32 flags;
    /* 0x64 */ u8 _pad64[0xC];
    /* 0x70 */ PsysFlat *psys;   /* mbnode.data.psys */
} PsysNode;

/* Texture lookup through the pb model table: a texture handle is
 * (model index << 16) | rom-texture index.  Xbox: PBGLOBAL.model_p (@0x30) ->
 * PBGLOBAL_MODEL { count; PBMODELINFO info[21]; } -> MODELHEADER.romtexs (@0x58). */
typedef struct PsysRomTex { u8 _data[0x10]; } PsysRomTex; /* GC ROMTEX record */
typedef struct PsysModelHeader {
    /* 0x00 */ u8 _pad00[0x58];
    /* 0x58 */ PsysRomTex *romtexs;
} PsysModelHeader;
typedef struct PsysModelInfo { /* PBMODELINFO */
    /* 0x0 */ PsysModelHeader *header;
    /* 0x4 */ u32 geo_size;
    /* 0x8 */ u32 tex_size;
    /* 0xC */ s32 unready;
} PsysModelInfo;
typedef struct PsysModelTable { /* PBGLOBAL_MODEL */
    /* 0x0 */ s32 count;
    /* 0x4 */ PsysModelInfo info[21];
} PsysModelTable;
typedef struct PsysPbGlobal { /* *gWinGlobals (PBGLOBAL) */
    /* 0x00 */ u8 _pad00[0x30];
    /* 0x30 */ PsysModelTable *model_p;
} PsysPbGlobal;

/* psi's clamp ranges and the WORLDPSYS preset records, addressed from preset_list's base. */
typedef struct PsysPresetView {
    /* 0x000 */ u8 _pad000[0xDC];          /* preset_list (0x40) + psi up to ranges */
    /* 0x0DC */ PsysRange ranges[5];       /* == psi.ranges                         */
    /* 0x12C */ WorldPsys params[1];       /* == psysPresetTable.rec                */
} PsysPresetView;

#define CLAMP_800CEBC0(x, lo, hi) ((x) < (lo) ? (lo) : (x) > (hi) ? (hi) : (x))

static inline void SetRange_800CEBC0(PsysPresetView *defs, PsysNode *obj, s32 type, f32 a, f32 b,
                                     f32 c, f32 d) {
    PsysFlat *mat = obj->psys;

    if (mat->e_phase > 1) {
        ErrorPrintf("Setting PSYS attribute after draw begins");
    } else {
        f32 scale = defs->ranges[type].scale;
        f32 min = defs->ranges[type].min;
        f32 max = defs->ranges[type].max;

        mat->p_parms[type][0] = CLAMP_800CEBC0(a * scale, min, max);
        mat->p_parms[type][1] = CLAMP_800CEBC0(b * scale, min, max);
        mat->p_parms[type][2] = CLAMP_800CEBC0(c * scale, min, max);
        mat->p_parms[type][3] = CLAMP_800CEBC0(d * scale, min, max);
    }
}



#pragma optimize_for_size on
#pragma exceptions on
void setWorldParms(MBObject *obj_, Psys *emit_, PsysDescrip *param_, f32 *dir) {
    PsysNode *obj = (PsysNode *)obj_;
    PsysFlat *emit = (PsysFlat *)emit_;
    WorldPsys *param = (WorldPsys *)param_;
    PsysPresetView *defs = (PsysPresetView *)preset_list;
    u32 flags;
    s32 i;
    WorldPsys *def;
    f32 unused[2];

    if (param->version < 0x100 || (u8 *)&param->preset - (u8 *)param != 4 || (u8 *)&param->flags - (u8 *)param != 8 ||
        (u8 *)&param->flag_enables - (u8 *)param != 0xC || (u8 *)&param->enables - (u8 *)param != 0x10 ||
        (u8 *)&param->e_delay - (u8 *)param != 0xB8) {
        ErrorPrintf("setWorldParms: WORLDPSYS type is bad");
        return;
    }
    if (param->enables & 1) {
        for (i = 0; def = &defs->params[i], defs->params[i].preset != -1; i++) {
            if (param->preset == defs->params[i].preset) {
                setWorldParms(obj_, emit_, (PsysDescrip *)def, NULL);
                break;
            }
        }
    }
    if (param->enables & 2) {
        emit->p_max = param->maxp;
    }
    if (param->enables & 8) {
        emit->pos_max = param->maxpos;
    }
    if (param->enables & 4) {
        emit->dir_max = param->maxdir;
    }
    if (param->enables & 0x10) {
        emit->e_life = CLAMP_800CEBC0(30.0 * param->e_lifefade[0], 1.0, 65535.0);
        emit->e_fade = CLAMP_800CEBC0(30.0 * param->e_lifefade[1], 0.0, 65535.0);
        if (param->e_lifefade[0] < 0.0f) {
            emit->e_life = 0xFFFF;
            emit->flags |= 2;
        } else if (param->e_lifefade[1] < 0.0f) {
            emit->e_fade = 0xFFFF;
            emit->flags |= 2;
        }
    }
    if (param->enables & 0x20) {
        emit->p_life = CLAMP_800CEBC0(30.0 * param->p_lifefade[0], 1.0, 255.0);
        emit->p_fade = CLAMP_800CEBC0(30.0 * param->p_lifefade[1], 0.0, 255.0);
    }
    if (param->enables & 0x40) {
        if (param->e_angle < 0.0f) {
            emit->e_angle = -1.0f;
        } else if (param->e_angle < 1.0f) {
            emit->e_angle = 0.0f;
        } else if (param->e_angle < 359.0f) {
            emit->e_angle = 3.141592654 * param->e_angle / 360.0;
        } else {
            emit->e_angle = -1.0f;
        }
    }
    if (param->enables & 0x80000) {
        emit->e_delay = 30.0 * param->e_delay > 0.0 ? 30.0 * param->e_delay : 0.0;
    }
    if (param->enables & 0x80) {
        emit->e_dir[0] = param->e_dir[0];
        emit->e_dir[1] = param->e_dir[1];
        emit->e_dir[2] = param->e_dir[2];
    } else if (dir != NULL && (dir[0] || dir[1] || dir[2])) {
        emit->e_dir[0] = dir[0];
        emit->e_dir[1] = dir[1];
        emit->e_dir[2] = dir[2];
    } else {
        emit->e_dir[0] = 0.0f;
        emit->e_dir[1] = 1.0f;
        emit->e_dir[2] = 0.0f;
    }
    if (param->enables & 0x100) {
        emit->e_vol[0] = param->e_vol[0];
        emit->e_vol[1] = param->e_vol[1];
        emit->e_vol[2] = param->e_vol[2];
    }
    if (param->enables & 0x200) {
        emit->e_rate[0] = (1.0 / 30.0) * param->e_rate[0];
        emit->e_rate[1] = (1.0 / 30.0) * param->e_rate[1];
        emit->e_rate[2] = (1.0 / 30.0) * param->e_rate[2];
        emit->e_rate[3] = (1.0 / 30.0) * param->e_rate[3];
    }
    if (param->enables & 0x400) {
        emit->e_rate_rand = 0.01 * param->e_rate_rand;
    }
    if (param->enables & 0x800) {
        emit->p_gravity = (-32.0 / 900.0) * param->p_gravity;
    }
    if (param->enables & 0x1000) {
        emit->p_drag = -1.0 * param->p_drag;
    }
    if (param->enables & 0x2000) {
        emit->p_speed = (1.0 / 30.0) * param->p_speed;
    }
    if (param->enables & 0x10000) {
        SetRange_800CEBC0(defs, obj, 2, (1.0 / 255.0) * (f32)((param->p_rgba[0] >> 16) & 0xFF),
                          (1.0 / 255.0) * (f32)((param->p_rgba[1] >> 16) & 0xFF),
                          (1.0 / 255.0) * (f32)((param->p_rgba[2] >> 16) & 0xFF),
                          (1.0 / 255.0) * (f32)((param->p_rgba[3] >> 16) & 0xFF));
        SetRange_800CEBC0(defs, obj, 1, (1.0 / 255.0) * (f32)((param->p_rgba[0] >> 8) & 0xFF),
                          (1.0 / 255.0) * (f32)((param->p_rgba[1] >> 8) & 0xFF),
                          (1.0 / 255.0) * (f32)((param->p_rgba[2] >> 8) & 0xFF),
                          (1.0 / 255.0) * (f32)((param->p_rgba[3] >> 8) & 0xFF));
        SetRange_800CEBC0(defs, obj, 0, (1.0 / 255.0) * (f32)(param->p_rgba[0] & 0xFF),
                          (1.0 / 255.0) * (f32)(param->p_rgba[1] & 0xFF),
                          (1.0 / 255.0) * (f32)(param->p_rgba[2] & 0xFF),
                          (1.0 / 255.0) * (f32)(param->p_rgba[3] & 0xFF));
    }
    if (param->enables & 0x20000) {
        SetRange_800CEBC0(defs, obj, 3, (1.0 / 255.0) * (f32)(param->p_rgba[0] >> 24),
                          (1.0 / 255.0) * (f32)(param->p_rgba[1] >> 24),
                          (1.0 / 255.0) * (f32)(param->p_rgba[2] >> 24),
                          (1.0 / 255.0) * (f32)(param->p_rgba[3] >> 24));
    }
    if (param->enables & 0x40000) {
        SetRange_800CEBC0(defs, obj, 4, param->p_width[0], param->p_width[1], param->p_width[2],
                          param->p_width[3]);
    }
    if (param->enables & 0x4000) {
        u32 tex = MBOX_FindTexture(param->p_texname, 0);
        PsysFlat *mat;
        PsysPbGlobal *mgr;

        mgr = (PsysPbGlobal *)gWinGlobals;
        mat = obj->psys;
        mat->p_texidx = tex;
        mat->p_tex = &mgr->model_p->info[tex >> 16].header->romtexs[tex & 0xFFFF];
    }
    if (param->enables & 0x8000) {
        emit->texcnt = param->p_texcnt;
    }
    if ((param->flags & 8) && 0.0 == emit->p_gravity) {
        emit->p_gravity = -32.0 / 900.0;
    }
    if ((param->flags & 0x10) && 0.0 == emit->p_drag) {
        emit->p_drag = -1.0f;
    }
    flags = emit->flags;
    if (param->flag_enables & 1) {
        flags = (flags & ~0xC0) | ((param->flags & 1) ? 0xC0 : 0);
    }
    if (param->flag_enables & 2) {
        flags = (flags & ~1) | ((param->flags & 2) ? 1 : 0);
    }
    if (param->flag_enables & 4) {
        flags = (flags & ~2) | ((param->flags & 4) ? 2 : 0);
    }
    if (param->flag_enables & 0x40) {
        flags = (flags & ~0x20) | ((param->flags & 0x40) ? 0x20 : 0);
    }
    if (param->flag_enables & 0x20) {
        flags = (flags & ~0x10) | ((param->flags & 0x20) ? 0x10 : 0);
    }
    emit->flags = flags;
    flags = obj->flags;
    if (param->flag_enables & 0x80) {
        flags = (flags & ~0x800000) | ((param->flags & 0x80) ? 0x800000 : 0);
    }
    if (param->flag_enables & 0x100) {
        flags = (flags & ~0x40000000) | ((param->flags & 0x100) ? 0x40000000 : 0);
    }
    if (param->flag_enables & 0x200) {
        flags = (flags & ~0x800) | ((param->flags & 0x200) ? 0x800 : 0);
    }
    if (param->flag_enables & 0x400) {
        flags = (flags & ~0x40) | ((param->flags & 0x400) ? 0x40 : 0);
    }
    if (param->flag_enables & 0x800) {
        flags = (flags & ~0x80) | ((param->flags & 0x800) ? 0x80 : 0);
    }
    obj->flags = flags;
}
#pragma pop

/* ===== auto/text_800CF8EC.c ===== */
#pragma push

static inline void normalize(f32 *out, f32 *in) {
    f32 len;
    f32 s;
    f32 z;
    f32 y;
    f32 x;

    x = in[0];
    y = in[1];
    z = in[2];
    len = x * x + y * y + z * z;

    if (0.0f == len) {
        x = z = 0.0f;
        y = -1.0f;
    } else if (len < 0.94 || len > 1.06) {
        s = mbInvSqrtLookup(len);
        x *= s;
        y *= s;
        z *= s;
    }
    out[0] = x;
    out[1] = y;
    out[2] = z;
}
#pragma optimize_for_size on
MBObject *MBPsysFlame(s32 arg0, s32 arg1, f32 *dir, f32 f1, f32 f2, f32 f3) {
    u8 *base = (u8 *)preset_list;

    if (f3 <= 0.0f) {
        *(f32 *)(base + 0xD50) = 0.3f;
        *(f32 *)(base + 0xD54) = 0.15f;
    } else {
        *(f32 *)(base + 0xD50) = 0.2 * f3;
        *(f32 *)(base + 0xD54) = 0.1 * f3;
    }
    f2 *= 0.5;
    if (f2 <= 0.0f) {
        *(f32 *)(base + 0xD74) = 0.13f;
        *(f32 *)(base + 0xD78) = 0.13f;
        *(f32 *)(base + 0xD7C) = 0.13f;
    } else {
        *(f32 *)(base + 0xD74) = f2;
        *(f32 *)(base + 0xD78) = f2;
        *(f32 *)(base + 0xD7C) = f2;
    }
    if (f1 <= 0.0f) {
        *(f32 *)(base + 0xD48) = 10.0f;
        *(f32 *)(base + 0xD4C) = 1.0f;
    } else {
        *(f32 *)(base + 0xD48) = f1;
        *(f32 *)(base + 0xD4C) = 0.1 * f1;
    }
    if (dir != NULL) {
        normalize((f32 *)(base + 0xD64), dir);
    } else {
        *(f32 *)(base + 0xD64) = 0.0f;
        *(f32 *)(base + 0xD68) = -1.0f;
        *(f32 *)(base + 0xD6C) = 0.0f;
    }
    return MBNewPsysDescrip(arg0, arg1, 0, base + 0xD0C);
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800CFA84.c ===== */
#pragma push
#pragma exceptions on
#pragma exceptions on
MBObject *MBPsysFirework(s32 arg0, s32 arg1, f32 f1, f32 f2, s32 arg2, s32 arg3, s32 arg4, s32 arg5, f32 f3, f32 f4, f32 f5) {
    u8 *p = (u8 *)preset_list;
    MBObject *r;

    *(f32 *)(p + 0xCFC) = f3;
    *(f32 *)(p + 0xD00) = f4;
    *(f32 *)(p + 0xD04) = f4;
    *(f32 *)(p + 0xD08) = f5;
    *(s32 *)(p + 0xCEC) = arg3;
    *(s32 *)(p + 0xCF0) = arg4;
    *(s32 *)(p + 0xCF4) = arg4;
    *(s32 *)(p + 0xCF8) = arg5;
    *(f32 *)(p + 0xCB4) = f1 / 1.25;
    *(u8 *)(p + 0xC2D) = 0;
    *(u8 *)(p + 0xC2E) = 0;
    if (arg2 == 0) {
        *(s32 *)(p + 0xC4C) = 100;
    } else {
        *(s32 *)(p + 0xC4C) = arg2;
    }
    r = MBNewPsysDescrip(arg0, arg1, 0, p + 0xC24);
    if (r != NULL) {
        *(s16 *)(*(u8 **)((u8 *)r + 0x70) + 0x38) = 30.0 * f2;
    }
    return r;
}
#pragma pop

/* ===== auto/text_800CFB38.c ===== */
#pragma push
#define PSYS_CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
#define PSYS_BYTE(c, shift) ((1.0f / 255.0f) * (u8)((c) >> (shift)))


#define PSYS_ERRORS() ErrorPrintf("Setting PSYS attribute after draw begins")

static inline void psysSetLifeS(PsysFlat *s, f32 a, f32 b) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->e_life = (s32)PSYS_CLAMP(30.0 * a, 1.0, 65535.0);
        s->e_fade = (s32)PSYS_CLAMP(30.0 * b, 0.0, 65535.0);
        s->flags &= ~1;
        if (a < 0.0f) {
            s->e_life = 0xFFFF;
            s->flags |= 2;
        } else if (b < 0.0f) {
            s->e_fade = 0xFFFF;
            s->flags |= 2;
        }
    }
}

static inline void psysSetRateS(PsysFlat *s, f32 a, f32 b) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->p_life = (s32)PSYS_CLAMP(30.0 * a, 1.0, 255.0);
        s->p_fade = (s32)PSYS_CLAMP(30.0 * b, 0.0, 255.0);
    }
}

static inline void psysSetVec44S(PsysFlat *s, f32 x, f32 y, f32 z) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->e_dir[0] = x;
        s->e_dir[1] = y;
        s->e_dir[2] = z;
    }
}

static inline void psysSetUnk40S(PsysFlat *s, f32 v) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        setPTimeVal((Psys *)s, v);
    }
}

static inline void psysSetVec50S(PsysFlat *s, f32 x, f32 y, f32 z) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->e_vol[0] = x;
        s->e_vol[1] = y;
        s->e_vol[2] = z;
    }
}

static inline void psysSetTimesS(PsysFlat *s, f32 a, f32 b, f32 c, f32 d) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->e_rate[0] = (1.0 / 30.0) * a;
        s->e_rate[1] = (1.0 / 30.0) * b;
        s->e_rate[2] = (1.0 / 30.0) * c;
        s->e_rate[3] = (1.0 / 30.0) * d;
    }
}

static inline void psysSetUnk84S(PsysFlat *s, f32 v) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->p_speed = (1.0 / 30.0) * v;
    }
}

static inline void psysSetColorS(PsysFlat *s, PsysPresetView *g, s32 i, f32 a, f32 b, f32 c, f32 d) {
    f32 scale;
    f32 min;

    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        f32 max;

        scale = g->ranges[i].scale;
        min = g->ranges[i].min;
        max = g->ranges[i].max;

        s->p_parms[i][0] = PSYS_CLAMP(a * scale, min, max);
        s->p_parms[i][1] = PSYS_CLAMP(b * scale, min, max);
        s->p_parms[i][2] = PSYS_CLAMP(c * scale, min, max);
        s->p_parms[i][3] = PSYS_CLAMP(d * scale, min, max);
    }
}

static inline void psysSetEmitS(PsysFlat *s, u16 v) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->flags |= 1;
        s->p_max = v;
    }
}

static inline void psysSetForeverS(PsysFlat *s) {
    if (s->e_phase > 1) {
        PSYS_ERRORS();
    } else {
        s->flags |= 2;
    }
}

static inline void psysSetTexObj(PsysNode *obj, u32 id) {
    PsysPbGlobal *mgr = gWinGlobals;
    PsysFlat *s = obj->psys;

    s->p_texidx = id;
    s->p_tex = &mgr->model_p->info[id >> 16].header->romtexs[id & 0xFFFF];
}

static inline void psysSetTexName(PsysNode *obj, char *name) {
    u32 id = MBOX_FindTexture(name, 0);

    psysSetTexObj(obj, id);
}

#pragma optimize_for_size on
MBObject *MBNewPsysDescrip(s32 arg0, u32 arg1, s32 arg2, void *params) {
    PsysPresetView *g = (PsysPresetView *)preset_list;
    PsysDescrip *p = params;
    PsysFlat *psys;
    PsysNode *obj;

    if (p->fields_used & 8) {
        arg1 = (u32)p->parent;
    }
    if (arg1 == 0) {
        return NULL;
    }
    obj = createPsysNode(arg0, arg1, 0, 1);
    if (obj == NULL) {
        return NULL;
    }
    psys = obj->psys;
    if (p->fields_used & 1) {
        psys->p_max = p->max_particles;
    }
    if (p->fields_used & 2) {
        psys->dir_max = p->max_directions;
    }
    if (p->fields_used & 4) {
        psys->pos_max = p->max_positions;
    }
    if (p->fields_used & 0x20) {
        psysSetLifeS(obj->psys, p->e_lifefade[0], p->e_lifefade[1]);
    }
    if (p->fields_used & 0x40) {
        psysSetRateS(obj->psys, p->p_lifefade[0], p->p_lifefade[1]);
    }
    if (p->fields_used & 0x100) {
        psysSetVec44S(obj->psys, p->e_dir[0], p->e_dir[1], p->e_dir[2]);
    }
    if (p->fields_used & 0x200) {
        psysSetUnk40S(obj->psys, p->e_angle);
    }
    if (p->fields_used & 0x400) {
        psysSetVec50S(obj->psys, p->e_vol[0], p->e_vol[1], p->e_vol[2]);
    }
    if (p->fields_used & 0x800) {
        psysSetTimesS(obj->psys, p->e_rate[0], p->e_rate[1], p->e_rate[2], p->e_rate[3]);
    }
    if (p->fields_used & 0x1000) {
        psys->p_gravity = (-32.0 / 900.0) * p->p_gravity;
    }
    if (p->fields_used & 0x2000) {
        psys->p_drag = -1.0 * p->p_drag;
    }
    if (p->fields_used & 0x4000) {
        psysSetUnk84S(obj->psys, p->p_speed);
    }
    if (p->fields_used & 0x8000) {
        psysSetTexName(obj, p->p_texname1);
    }
    if (p->fields_used & 0x10000) {
        psysSetTexName(obj, p->p_texname2);
    }
    if (p->fields_used & 0x20000) {
        psysSetTexObj(obj, p->p_texidx);
    }
    if (p->fields_used & 0x40000) {
        obj->psys->p_texidx = p->p_texidx;
        obj->psys->p_tex = p->p_romtex;
    }
    if (p->fields_used & 0x80000) {
        psysSetColorS(obj->psys, g, 3, (1.0f / 255.0f) * (p->p_rgba[0] >> 24), (1.0f / 255.0f) * (p->p_rgba[1] >> 24),
                      (1.0f / 255.0f) * (p->p_rgba[2] >> 24), (1.0f / 255.0f) * (p->p_rgba[3] >> 24));
        psysSetColorS(obj->psys, g, 2, (1.0f / 255.0f) * ((p->p_rgba[0] >> 16) & 0xFF), (1.0f / 255.0f) * ((p->p_rgba[1] >> 16) & 0xFF),
                      (1.0f / 255.0f) * ((p->p_rgba[2] >> 16) & 0xFF), (1.0f / 255.0f) * ((p->p_rgba[3] >> 16) & 0xFF));
        psysSetColorS(obj->psys, g, 1, (1.0f / 255.0f) * ((p->p_rgba[0] >> 8) & 0xFF), (1.0f / 255.0f) * ((p->p_rgba[1] >> 8) & 0xFF),
                      (1.0f / 255.0f) * ((p->p_rgba[2] >> 8) & 0xFF), (1.0f / 255.0f) * ((p->p_rgba[3] >> 8) & 0xFF));
        psysSetColorS(obj->psys, g, 0, (1.0f / 255.0f) * (p->p_rgba[0] & 0xFF), (1.0f / 255.0f) * (p->p_rgba[1] & 0xFF),
                      (1.0f / 255.0f) * (p->p_rgba[2] & 0xFF), (1.0f / 255.0f) * (p->p_rgba[3] & 0xFF));
    }
    if (p->fields_used & 0x100000) {
        psysSetColorS(obj->psys, g, 4, p->p_width[0], p->p_width[1], p->p_width[2], p->p_width[3]);
    }
    if (p->dynamic != 0) {
        switch (p->dynamic) {
        case -1:
            psys->flags &= ~0xC0;
            break;
        case 2:
            psys->flags |= 0x80;
            break;
        case 3:
            psys->flags |= 0x40;
            break;
        case 1:
        default:
            psys->flags |= 0xC0;
            break;
        }
    }
    if (p->oneshot > 0) {
        psysSetEmitS(obj->psys, psys->p_max);
    }
    if (p->forever > 0) {
        psysSetForeverS(obj->psys);
    }
    if (p->notex_rgb > 0) {
        psys->flags |= 0x10;
    }
    if (p->notex_a > 0) {
        psys->flags |= 0x20;
    }
    if (p->fbadd > 0) {
        obj->flags |= 0x800000;
    }
    if (p->fbmul > 0) {
        obj->flags |= 0x40000000;
    }
    if (p->sort > 0) {
        obj->flags |= 0x800;
    }
    if (p->nozcompare > 0) {
        obj->flags |= 0x40;
    }
    if (p->nozwrite > 0) {
        obj->flags |= 0x80;
    }
    return (MBObject *)obj;
}
#pragma pop

/* ===== auto/text_800D079C.c ===== */
#pragma push
static inline void *fn_800D079C_default(void *arg1, s32 arg2) {
    if (arg1 == NULL) {
        if (arg2 & 0x2000) {
            arg1 = gMBPreSceneRoot;
        } else {
            arg1 = gSceneRoot;
        }
    }
    return arg1;
}

MBObject *MBNewPsysDefault(void *arg0, void *arg1, s32 arg2) {
    MBObject *ret;
    void *def;
    s32 pad[2];

    if (arg1 == NULL) {
        def = (arg2 & 0x2000) ? gMBPreSceneRoot : gSceneRoot;
        arg1 = def;
    }
    ret = createPsysNode(arg0, arg1, 0);
    if (ret == NULL) {
        return NULL;
    }
    ret->flags = arg2;
    return ret;
}
#pragma pop

/* ===== auto/text_800D07FC.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
void *createPsysNode(s32 arg0, s32 arg1, s32 arg2, s32 arg3) {
    u8 *base = (u8 *)&psi;
    u8 *obj;
    u8 *sub;

    if (*(s32 *)(base + 0x58) == -1) {
        return NULL;
    }
    obj = (u8 *)MBNewNode((MBObject *)arg1, (void *)arg0, 0xE);
    if (obj == NULL) {
        return NULL;
    }
    sub = allocPsys(arg2);
    if (sub == NULL) {
        *(void **)(obj + 0x70) = NULL;
        MBRemoveNode((MBObject *)obj, 1);
        return NULL;
    }
    *(void **)(obj + 0x70) = sub;
    *(void **)(sub + 0x28) = obj;
    if (arg3 != 0) {
        if (arg3 == -1) {
            *(u16 *)(sub + 0x2C) |= 0x80;
        } else if (arg3 == -2) {
            *(u16 *)(sub + 0x2C) |= 0x40;
        } else {
            *(u16 *)(sub + 0x2C) |= 0xC0;
        }
    }
    *(s32 *)(sub + 0x90) = *(s32 *)(base + 0x14);
    *(s8 *)(sub + 0x37) = 0;
    *(f32 *)(sub + 0xA4) = 10.0f;
    return obj;
}
#pragma pop

/* ===== auto/text_800D08FC.c ===== */
#pragma push


/* psi (PSYSINFO) seen as the active-psys list head (PSYSLIST active @0). */
typedef struct PsysInfoListView {
    /* 0x00 */ s32 cnt;                /* active.cnt  */
    /* 0x04 */ PsysFlat *list;         /* active.list */
    /* 0x08 */ u8 pad8[0x8];           /* removeq     */
    /* 0x10 */ s32 max_id;
    /* 0x14 */ u8 pad14[0x8];          /* current_time, time_frac */
    /* 0x1C */ u32 default_tex_a;
    /* 0x20 */ u32 default_tex_xp;
    /* 0x24 */ s32 mempool;            /* mempool.world_bytes */
    /* 0x28 */ u8 pad28[0x74];
    /* 0x9C */ PsysRange ranges[5];
} PsysInfoListView;



#define psiListView (*(PsysInfoListView *)&psi)

static inline void Unk800D08FC_Link(PsysFlat *obj) {
    psiListView.cnt++;
    obj->next = psiListView.list;
    psiListView.list = obj;
}

static inline void Unk800D08FC_Push(PsysInfoListView *list, PsysFlat *obj) {
    list->cnt++;
    obj->next = list->list;
    list->list = obj;
}

static inline void Unk800D08FC_SetColors(PsysFlat *obj) {
    s32 i;

    for (i = 0; i < 5; i++) {
        obj->p_parms[i][0] = psiListView.ranges[i].init;
        obj->p_parms[i][1] = psiListView.ranges[i].init;
        obj->p_parms[i][2] = psiListView.ranges[i].init;
        obj->p_parms[i][3] = psiListView.ranges[i].init;
    }
}

static inline void Unk800D08FC_SetRow(PsysFlat *obj, s32 i) {
    obj->p_parms[i][0] = psiListView.ranges[i].init;
    obj->p_parms[i][1] = psiListView.ranges[i].init;
    obj->p_parms[i][2] = psiListView.ranges[i].init;
    obj->p_parms[i][3] = psiListView.ranges[i].init;
}

static inline void Unk800D08FC_SetDefaults(PsysFlat *obj) {
    obj->e_life = 300;
    obj->e_fade = 300;
    obj->e_dir[0] = 0.0f;
    obj->e_dir[1] = 1.0f;
    obj->e_dir[2] = 0.0f;
    obj->e_angle = -1.0f;
    obj->e_vol[0] = 0.0f;
    obj->e_vol[1] = 0.0f;
    obj->e_vol[2] = 0.0f;
    obj->e_rate_rand = 0.0f;
    obj->e_rate[0] = 1.0f;
    obj->e_rate[1] = 1.0f;
    obj->e_rate[2] = 1.0f;
    obj->e_rate[3] = 1.0f;
    obj->p_life = 20;
    obj->p_fade = 10;
    obj->p_speed = 0.06f;
}


static inline void Unk800D08FC_Init(PsysFlat *obj, s32 id) {
    s32 i;

    Unk800D08FC_Link(obj);
    obj->flags |= 0x4000;
    obj->id = id;
    obj->e_life = 300;
    obj->e_fade = 300;
    obj->e_dir[0] = 0.0f;
    obj->e_dir[1] = 1.0f;
    obj->e_dir[2] = 0.0f;
    obj->e_angle = -1.0f;
    obj->e_vol[0] = 0.0f;
    obj->e_vol[1] = 0.0f;
    obj->e_vol[2] = 0.0f;
    obj->e_rate_rand = 0.0f;
    obj->e_rate[0] = 1.0f;
    obj->e_rate[1] = 1.0f;
    obj->e_rate[2] = 1.0f;
    obj->e_rate[3] = 1.0f;
    obj->p_life = 20;
    obj->p_fade = 10;
    obj->p_speed = 0.06f;
    for (i = 0; i < 5; i++) {
        obj->p_parms[i][0] = psiListView.ranges[i].init;
        obj->p_parms[i][1] = psiListView.ranges[i].init;
        obj->p_parms[i][2] = psiListView.ranges[i].init;
        obj->p_parms[i][3] = psiListView.ranges[i].init;
    }
}

static inline PsysPbGlobal *Unk800D08FC_GetMgr(void) {
    return (PsysPbGlobal *)gWinGlobals;
}

static inline u32 Unk800D08FC_GetEntry(PsysPbGlobal *mgr, long id) {
    return (u32)&mgr->model_p->info[id >> 16].header->romtexs[id & 0xFFFF];
}

#pragma optimize_for_size on
void *allocPsys(s32 arg0)
{
  PsysPbGlobal *mgr = Unk800D08FC_GetMgr();
  PsysModuleGlobals *s = &psi;
  PsysFlat *obj;
  s32 i;
  psi.idCounter++;
  if (arg0 != 0)
  {
    obj = AllocMem(sizeof(PsysFlat));
    psi.pool.world_bytes += sizeof(PsysFlat);
  }
  else
  {
    obj = allocPsysMem(sizeof(PsysFlat), s->idCounter);
  }
  if (obj == NULL)
  {
    return NULL;
  }
  memset(obj, 0, sizeof(PsysFlat));
  psi.active++;
  obj->next = ((PsysInfoListView *)&psi)->list;
  psi.list = (Psys *)obj;
  obj->flags |= 0x4000;
  obj->id = s->idCounter;
  obj->e_life = 300;
  obj->e_fade = 300;
  obj->e_dir[0] = 0.0f;
  obj->e_dir[1] = 1.0f;
  obj->e_dir[2] = 0.0f;
  obj->e_angle = -1.0f;
  obj->e_vol[0] = 0.0f;
  obj->e_vol[1] = 0.0f;
  obj->e_vol[2] = 0.0f;
  obj->e_rate_rand = 0.0f;
  obj->e_rate[0] = 1.0f;
  obj->e_rate[1] = 1.0f;
  obj->e_rate[2] = 1.0f;
  obj->e_rate[3] = 1.0f;
  obj->p_life = 20;
  obj->p_fade = 10;
  obj->p_speed = 0.06f;
  for (i = 0; i < 5; i++)
  {
    {
    obj->p_parms[i][0] = psi.ranges[i].init;
    obj->p_parms[i][1] = psi.ranges[i].init;
    obj->p_parms[i][2] = psi.ranges[i].init;
    obj->p_parms[i][3] = psi.ranges[i].init;
  }
  }

  if (((u32)s->defaultTexXp == 0) || ((u32)s->defaultTexA == 0))
  {
    s32 a = MBOX_FindTexture("particle2_a", 0);
    s32 b = MBOX_FindTexture("particle2_xp", 0);
    if (a)
    {
      s->defaultTexA = (struct ROMTEX *)Unk800D08FC_GetEntry(mgr, a);
      s->defaultTexXp = (struct ROMTEX *)Unk800D08FC_GetEntry(mgr, b);
    }
    else
    {
      s->defaultTexA = (struct ROMTEX *)mgr->model_p->info[0].header->romtexs;
      s->defaultTexXp = 0;
    }
  }
  obj->p_texidx = 0;
  obj->p_tex = 0;
  return obj;
}
#pragma pop

/* ===== auto/text_800D0B14.c ===== */
#pragma push
/* Functions from 0x800D0B14 to 0x800D0B44, found by decomp-toolkit. */
#include "common.h"
#pragma exceptions on

void MBPsysSetPTex(void *arg0, u32 arg1) {
    extern void *gWinGlobals;
    void *p;
    void *temp_r6;

    temp_r6 = M2C_FIELD(arg0, void **, 0x70);
    p = gWinGlobals;
    M2C_FIELD(temp_r6, u32 *, 0x88) = arg1;
    M2C_FIELD(temp_r6, PsysRomTex **, 0x8C) =
        &((PsysPbGlobal *)p)->model_p->info[arg1 >> 16].header->romtexs[arg1 & 0xFFFF];
}
#pragma pop

/* ===== auto/text_800D0B44.c ===== */
#pragma push
#pragma exceptions on

void MBPsysScalePParm(void *arg0, s32 arg1, f32 arg2) {
    u8 *p = M2C_FIELD(arg0, u8 **, 0x70);
    if (M2C_FIELD(p, u8 *, 0x37) > 1) {
        ErrorPrintf("Setting PSYS attribute after draw begins");
    } else if (arg1 >= 5) {
        ErrorPrintf("MBPsysSetPParm: parm %d too big");
    } else {
        p += arg1 * 0x10;
        M2C_FIELD(p, f32 *, 0xE0) *= arg2;
        M2C_FIELD(p, f32 *, 0xE4) *= arg2;
        M2C_FIELD(p, f32 *, 0xE8) *= arg2;
        M2C_FIELD(p, f32 *, 0xEC) *= arg2;
    }
}
#pragma pop

/* ===== auto/text_800D0BD8.c ===== */
#pragma push
#pragma exceptions on


void MBPsysSetPParm(void *arg0, int arg1, float a, float b, float c, float d) {
    PsysFlat *p = *(PsysFlat **)((char *)arg0 + 0x70);
    PsysPresetView *tb = (PsysPresetView *)preset_list;
    float s, lo, hi, v;
    if (p->e_phase > 1) {
        ErrorPrintf("Setting PSYS attribute after draw begins");
        return;
    }
    if (arg1 >= 5) {
        ErrorPrintf("MBPsysSetPParm: parm %d too big");
        return;
    }
    s = tb->ranges[arg1].scale;
    lo = tb->ranges[arg1].min;
    hi = tb->ranges[arg1].max;
    v = a * s;
    if (v < lo) v = lo; else if (v > hi) v = hi;
    p->p_parms[arg1][0] = v;
    v = b * s;
    if (v < lo) v = lo; else if (v > hi) v = hi;
    p->p_parms[arg1][1] = v;
    v = c * s;
    if (v < lo) v = lo; else if (v > hi) v = hi;
    p->p_parms[arg1][2] = v;
    v = d * s;
    if (v < lo) v = lo; else if (v > hi) v = hi;
    p->p_parms[arg1][3] = v;
}
#pragma pop

/* ===== auto/text_800D0CF0.c ===== */
#pragma push
#pragma exceptions on

void MBPsysSetPTime(void *arg0, f32 arg1) {
    void *p = M2C_FIELD(arg0, void **, 0x70);
    if (M2C_FIELD(p, u8 *, 0x37) > 1) {
        ErrorPrintf("Setting PSYS attribute after draw begins");
    } else if (arg1 < 0.0f) {
        M2C_FIELD(p, f32 *, 0x40) = -1.0f;
    } else if (arg1 < 1.0f) {
        M2C_FIELD(p, f32 *, 0x40) = 0.0f;
    } else if (arg1 < 359.0f) {
        M2C_FIELD(p, f32 *, 0x40) = (3.141592654 * arg1) / 360.0;
    } else {
        M2C_FIELD(p, f32 *, 0x40) = -1.0f;
    }
}
#pragma pop

/* ===== auto/text_800D0D8C.c ===== */
#pragma push
/* Functions from 0x800D0D8C to 0x800D0DEC, found by decomp-toolkit. */
#include "common.h"

void setPTimeVal(Psys *arg0, f32 farg0) {
    if (farg0 < 0.0f) {
        M2C_FIELD(arg0, f32 *, 0x40) = (f32) -1.0f;
        return;
    }
    if (farg0 < 1.0f) {
        M2C_FIELD(arg0, f32 *, 0x40) = (f32) 0.0f;
        return;
    }
    if (farg0 < 359.0f) {
        M2C_FIELD(arg0, f32 *, 0x40) = (f32) ((3.141592654 * (f64) farg0) / 360.0);
        return;
    }
    M2C_FIELD(arg0, f32 *, 0x40) = (f32) -1.0f;
}
#pragma pop

/* ===== auto/text_800D0DEC.c ===== */
#pragma push
void MBPsysSetPSpeed(void *arg0, f32 arg1) {
    void *p = M2C_FIELD(arg0, void **, 0x70);
    if (M2C_FIELD(p, u8 *, 0x37) > 1) {
        ErrorPrintf("Setting PSYS attribute after draw begins");
    } else {
        M2C_FIELD(p, f32 *, 0x84) = (1.0 / 30.0) * arg1;
    }
}
#pragma pop

/* ===== auto/text_800D0E3C.c ===== */
#pragma push
void MBPsysSetERate4(void *arg0, f32 r, f32 g, f32 b, f32 a) {
    void *p = M2C_FIELD(arg0, void **, 0x70);
    if (M2C_FIELD(p, u8 *, 0x37) > 1) {
        ErrorPrintf("Setting PSYS attribute after draw begins");
    } else {
        f64 scale = (1.0 / 30.0);
        M2C_FIELD(p, f32 *, 0xD0) = scale * r;
        M2C_FIELD(p, f32 *, 0xD4) = scale * g;
        M2C_FIELD(p, f32 *, 0xD8) = scale * b;
        M2C_FIELD(p, f32 *, 0xDC) = scale * a;
    }
}
#pragma pop

/* ===== auto/text_800D0EB0.c ===== */
#pragma push
void MBPsysSetEVolume(void *arg0, f32 x, f32 y) {
    u8 *p = *(u8 **)((u8 *)arg0 + 0x70);
    f64 v;
    if (p[0x37] > 1) {
        ErrorPrintf("Setting PSYS attribute after draw begins");
        return;
    }
    v = 30.0 * x;
    p[0x60] = (v < 1.0) ? 1.0 : ((v > 255.0) ? 255.0 : v);
    v = 30.0 * y;
    p[0x61] = (v < 0.0) ? 0.0 : ((v > 255.0) ? 255.0 : v);
}
#pragma pop

/* ===== auto/text_800D0F68.c ===== */
#pragma push
#pragma exceptions on

void MBPsysSetETime(PsysNode *arg0, f32 x, f32 y) {
    PsysFlat *p = arg0->psys;
    f64 v;
    if (p->e_phase > 1) {
        ErrorPrintf("Setting PSYS attribute after draw begins");
        return;
    }
    v = 30.0 * x;
    p->e_life = (v < 1.0) ? 1.0 : ((v > 65535.0) ? 65535.0 : v);
    v = 30.0 * y;
    p->e_fade = (v < 0.0) ? 0.0 : ((v > 65535.0) ? 65535.0 : v);
    p->flags &= ~1;
    if (x < 0.0f) {
        p->e_life = 0xFFFF;
        p->flags |= 2;
        return;
    }
    if (y < 0.0f) {
        p->e_fade = 0xFFFF;
        p->flags |= 2;
    }
}
#pragma pop

/* ===== auto/text_800D1074.c ===== */
#pragma push
typedef struct {
    s32 active_cnt;
    s32 active_list;
    s32 removeq_cnt;
    s32 removeq_list;
    s32 max_id;
    s32 current_time;
    f32 time_frac;
    u8 pad1C[0x64 - 0x1C];
    void *ddebug;
    void *ndebug;
    s32 debug_node;
} PsysInfoDebugView;

typedef struct {
    u8 pad0[0x40];
    s32 active_cnt;
    s32 active_list;
    s32 removeq_cnt;
    PsysFlat *removeq_list;
    u8 pad50[0xA8 - 0x50];
    s32 ndebug;
} PsysStartFrameView;


static inline void fn_800D1074_FreeAll(PsysStartFrameView *b) {
    PsysInfoDebugView *x = (PsysInfoDebugView *)&b->active_cnt;
    PsysFlat *n = (PsysFlat *)x->removeq_list;
    PsysFlat *next;
    while (n != NULL) {
        next = n->next;
        freePsys((Psys *)n);
        n = next;
    }
    x->removeq_list = 0;
    x->removeq_cnt = 0;
}

static inline void fn_800D1074_Play(PsysStartFrameView *b, void *p) {
    PsysInfoDebugView *x = (PsysInfoDebugView *)&b->active_cnt;
    void *r = x->ndebug;
    if (r == NULL) {
        r = (void *)MBPsysSetDebugNode(0, 0);
    }
    x->debug_node = (s32)MBNewPsysDescrip(0, (s32)r, 0, p);
}

static inline void fn_800D1074_Flush2(PsysStartFrameView *b, PsysInfoDebugView *s) {
    void *p = s->ddebug;
    if (p != NULL) {
        fn_800D1074_Play(b, p);
        s->ddebug = NULL;
    }
}

extern f32 dbg_fw_rate;
extern f32 dbg_fw_power;
extern s32 dbg_fw_count;
extern s32 dbg_fw_color0;
extern s32 dbg_fw_color1;
extern s32 dbg_fw_color2;
extern f32 dbg_fw_scale0;
extern f32 dbg_fw_scale1;
extern f32 dbg_fw_scale2;
extern f32 dbg_flame_f2;
extern f32 dbg_flame_f3;
extern s32 psys_num_rendered;
extern s32 MBdebugFlag;
extern s32 MBdebugTask;
extern s32 MBdebugPsys;
extern s32 start_frame_unused;
extern s8 start_frame_unused_init;
extern s32 slow_mode;
extern s8 slow_mode_init;
#pragma optimize_for_size on
void MBPsysStartFrame(void) {
    PsysStartFrameView *b = (PsysStartFrameView *)preset_list;
    PsysInfoDebugView *s = (PsysInfoDebugView *)&b->active_cnt;
    u32 t;
    u32 limit;

    if (!start_frame_unused_init) {
        start_frame_unused = 0;
        start_frame_unused_init = 1;
    }
    if (!slow_mode_init) {
        slow_mode = 0;
        slow_mode_init = 1;
    }
    psys_num_rendered = 0;
    t = gClockElapsedTime + 5000000;
    limit = 150000000;
    if (t > limit) {
        s->current_time++;
        s->time_frac = 0.0f;
        if (slow_mode <= 15) {
            slow_mode = 15;
        }
    } else if (slow_mode != 0) {
        s->current_time++;
        s->time_frac = 0.0f;
        if (slow_mode <= 15) {
            slow_mode--;
        }
    } else {
        s->time_frac = (f32)t / 10000000.0f;
        s->current_time += (s32)s->time_frac;
        s->time_frac -= (s32)s->time_frac;
    }
    fn_800D1074_FreeAll(b);
    fn_800D1074_Flush2(b, s);
    if (MBdebugTask != 0) {
        if (MBdebugTask == 1) {
            MBdebugPsys = (s32)MBPsysFirework(0, MBPsysSetDebugNode(0, 0), dbg_fw_rate, dbg_fw_power, dbg_fw_count, dbg_fw_color0, dbg_fw_color1, dbg_fw_color2, dbg_fw_scale0, dbg_fw_scale1, dbg_fw_scale2);
        } else if (MBdebugTask == 2) {
            MBdebugPsys = (s32)MBPsysFlame(0, MBPsysSetDebugNode(0, 0), NULL, 10.0f, dbg_flame_f2, dbg_flame_f3);
        }
        MBdebugTask = 0;
    }
    if (MBdebugFlag != 0) {
        MBdebugFlag = 0;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800D12F0.c ===== */
#pragma push
void MBRemovePsys(u8 *obj) {
    u8 *p;

    if (obj == NULL) {
        return;
    }
    if ((s32)obj[0x52] != 0xE) {
        obj = *(u8 **)(obj + 0x78);
    }
    if (obj == NULL || (s32)obj[0x52] != 0xE) {
        ErrorPrintf("MBRemovePsys: Non psys node");
        return;
    }
    p = *(u8 **)(obj + 0x70);
    if (p[0x37] < 6) {
        p[0x37] = 6;
    }
}
#pragma pop

/* ===== auto/text_800D1364.c ===== */
#pragma push
/* Functions from 0x800D1364 to 0x800D138C, found by decomp-toolkit. */
#include "common.h"
void **listFindHandle(void *node_, void *list_) {
    Psys *node = (Psys *)node_;
    PsysList *list = (PsysList *)list_;
    Psys **link;

    for (link = &list->list; *link != NULL && *link != node; link = &(*link)->next) {
    }
    return (void **)link;
}
#pragma pop

/* ===== auto/text_800D138C.c ===== */
#pragma push
#pragma optimize_for_size on
void freePsys(Psys *arg0) {
    if (arg0->node != NULL) {
        ((MBObject *)arg0->node)->data.psys = NULL;
        MBRemoveNode((MBObject *)arg0->node, 1);
        arg0->node = NULL;
    }
    if (arg0->worldname == NULL) {
        if (arg0->p_lst != NULL) {
            freePsysMem(arg0->p_lst);
            arg0->p_lst = NULL;
        }
        freePsysMem(arg0);
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800D1404.c ===== */
#pragma push
/* Functions from 0x800D1404 to 0x800D1530, found by decomp-toolkit. */
#include "common.h"
typedef struct PsysMemPoolView {
    s32 world_bytes;
    s32 pool_bytes;
    s32 free_bytes;
    s32 free_cnt;
    s32 alloc_cnt;
    s32 addr;
    PsysMemBlock *frst;
    PsysMemBlock *last;
    PsysMemBlock *next;
} PsysMemPoolView;

void *allocPsysMem(s32 size, s32 tag) {
    PsysMemPoolView *heap = (PsysMemPoolView *)((u8 *)&psi + 0x24);
    PsysMemBlock *start;
    PsysMemBlock *blk;
    PsysMemBlock *nb;
    PsysMemBlock *next;
    s32 bsize;
    s32 n;

    if (size <= 0 || size > heap->free_bytes) {
        return NULL;
    }
    start = heap->next;
    bsize = (size + 0x1F) & ~0xF;
    blk = start;
    for (;;) {
        if (blk->bytes >= bsize) {
            break;
        }
        blk = blk->next;
        if (blk == NULL) {
            blk = heap->frst;
        }
        if (blk == start) {
            return NULL;
        }
    }
    blk->id = tag;
    if ((u32)(blk->bytes - bsize) > 0x130) {
        next = blk->next;
        nb = (PsysMemBlock *)((u8 *)blk + bsize);
        blk->next = nb;
        nb->prev = blk;
        nb->next = next;
        if (next != NULL) {
            next->prev = nb;
        } else {
            heap->last = nb;
        }
        heap->next = nb;
        nb->bytes = blk->bytes - bsize;
        blk->bytes = -bsize;
        heap->alloc_cnt++;
        heap->free_bytes -= bsize;
        return (u8 *)blk + 0x10;
    }
    if (blk->next == NULL) {
        heap->next = heap->frst;
    } else {
        heap->next = blk->next;
    }
    n = blk->bytes;
    blk->bytes = -n;
    heap->alloc_cnt++;
    heap->free_cnt--;
    heap->free_bytes -= n;
    return (u8 *)blk + 0x10;
}
#pragma pop

/* ===== auto/text_800D1530.c ===== */
#pragma push

static inline void Heap_Merge(PsysMemPoolView *heap, PsysMemBlock *blk, PsysMemBlock *other) {
    PsysMemBlock *next = other->next;

    blk->next = next;
    heap->next = blk;
    if (next != NULL) {
        next->prev = blk;
    } else {
        heap->last = blk;
    }
    heap->free_cnt--;
}

void freePsysMem(void *ptr) {
    s32 err;
    PsysMemBlock *mnext;
    s32 n;
    PsysMemBlock *new_var;
    PsysMemBlock *next;
    PsysMemPoolView *heap;
    unsigned nsize;
    int size;
    PsysMemBlock *prev;
    PsysMemBlock *blk;
    s32 psize;

    heap = (PsysMemPoolView *)((u8 *)&psi + 0x24);
    blk = (PsysMemBlock *)((u8 *)ptr - 0x10);
    nsize = 0;
    psize = 0;
    size = -blk->bytes;
    next = blk->next;
    prev = blk->prev;
    mnext = next;
    if (next == NULL) {
        if (heap->last != blk) {
            err = 1;
            goto error;
        }
        if ((u8 *)blk + size != (u8 *)(heap->addr + heap->pool_bytes)) {
            err = 0xB;
            goto error;
        }
    } else {
        mnext = next;
        if (blk != next->prev) {
            err = 2;
            goto error;
        }
        if (size != (u8 *)next - (u8 *)blk) {
            err = 3;
            goto error;
        }
        n = next->bytes;
        nsize = n;
        if (n <= 0) {
            if (n == 0) {
                err = 0xA;
                goto error;
            }
            mnext = NULL;
        }
    }
    if (prev == NULL) {
        prev = NULL;
        if (heap->frst != blk) {
            err = 4;
            goto error;
        }
    } else {
        psize = (s32)prev->next;
        if ((PsysMemBlock *)psize != blk) {
            err = 5;
            goto error;
        }
        psize = prev->bytes;
        if (psize <= 0) {
            if (psize == 0) {
                err = 9;
                goto error;
            }
            psize = -psize;
            prev = NULL;
        } else if (psize != (u8 *)blk - (u8 *)prev) {
            err = 6;
            goto error;
        }
    }
    heap->free_bytes += size;
    heap->free_cnt += 1;
    heap->alloc_cnt -= 1;
    if (mnext != NULL) {
        new_var = mnext->next;
        next = new_var;
        ((PsysMemBlock *)((u8 *)ptr - 0x10))->next = next;
        heap->next = (PsysMemBlock *)((u8 *)ptr - 0x10);
        if (next != NULL) {
            new_var->prev = (PsysMemBlock *)((u8 *)ptr - 0x10);
        } else {
            heap->last = (PsysMemBlock *)((u8 *)ptr - 0x10);
        }
        size += nsize;
        heap->free_cnt--;
    }
    (void)new_var;
    if (prev != NULL) {
        prev->next = (next = blk->next);
        heap->next = prev;
        if (next != NULL) {
            next->prev = prev;
        } else {
            heap->last = prev;
        }
        blk = prev;
        size += psize;
        heap->free_cnt -= 1;
    }
    blk->bytes = size;
    blk->id = -1;
    return;
error:
    FatalErrorf("freePsysMem: bad free block. Error=%d", err);
}
#pragma pop

/* ===== auto/text_800D1724.c ===== */
#pragma push
/* Functions from 0x800D1724 to 0x800D1800, found by decomp-toolkit. */
#include "common.h"

extern s32 preset_list_done;
extern s8 preset_list_done_init;
void initPresetList(void) {
    s32 i;
    WorldPsys* e;
    u32 sum;
    u8* p;
    s32 n;

    if (preset_list_done_init == 0) {
        preset_list_done = 0;
        preset_list_done_init = 1;
    }
    if (preset_list_done == 0) {
        for (i = 8; i >= 0; i--) {
            if ((e = (WorldPsys*)((u32)&psysPresetTable + i * sizeof(WorldPsys)))->version < 0x101) {
                e->checksum = 0;
                continue;
            }
            p = (u8*)e;
            sum = 0;
            n = sizeof(WorldPsys);
            while ((n -= 4) != 0) {
                if (p >= (u8*)e + 0x40 && p <= (u8*)e + 0x60) {
                    sum += *p++;
                    sum += *p++;
                    sum += *p++;
                    sum += *p++;
                } else {
                    sum += *(u32*)p;
                    p += 4;
                }
            }
            e->checksum = sum ^ 0xAAAA5555;
        }
        preset_list_done = 1;
    }
}
#pragma pop

/* ===== auto/text_800D1800.c ===== */
#pragma push
typedef struct {
    s32 bytes;
    s32 next;
    s32 prev;
    s32 id;
} PsysMemBlockWords;

typedef struct {
    s32 active_cnt;
    s32 active_list;
    s32 removeq_cnt;
    s32 removeq_list;
    s32 max_id;
    s32 current_time;
    f32 time_frac;
    s32 default_tex_a;
    s32 default_tex_xp;
    s32 world_bytes;
    s32 pool_bytes;
    s32 free_bytes;
    s32 free_cnt;
    s32 alloc_cnt;
    PsysMemBlockWords *addr;
    PsysMemBlockWords *frst;
    PsysMemBlockWords *last;
    PsysMemBlockWords *next;
    s32 global_dir_max;
    void *global_dir_lst;
    void *global_dir_use_lst;
} PsysInfoFlat;

typedef struct {
    u8 pad0[0x40];
    s32 active_cnt;
    s32 active_list;
    s32 removeq_cnt;
    s32 removeq_list;
    s32 max_id;
    s32 current_time;
    f32 time_frac;
    s32 default_tex_a;
    s32 default_tex_xp;
    s32 world_bytes;
    s32 pool_bytes;
    s32 free_bytes;
    s32 free_cnt;
    s32 alloc_cnt;
    PsysMemBlockWords *addr;
    PsysMemBlockWords *frst;
    PsysMemBlockWords *last;
    PsysMemBlockWords *next;
    s32 global_dir_max;
    void *global_dir_lst;
    void *global_dir_use_lst;
} PsysInfoFlatFromPresetList;


static inline void fn_800D1800_Alloc(PsysInfoFlat *s) {
    s32 n = s->global_dir_max;
    s->global_dir_lst = AllocMem(n * 0xC);
    s->global_dir_use_lst = AllocMem(n);
    memset(s->global_dir_use_lst, 0, n);
}

#pragma optimize_for_size on
#pragma opt_lifetimes on
void MBInitPsys(void) {
    u8 *pi = (u8 *)preset_list;
    s32 *psize = (s32 *)(pi + 0x6C);
    u8 *m = pi + 0x40;
    s32 size;
    s32 *q;

    *(s32 *)(pi + 0x44) = 0;
    *(s32 *)(pi + 0x40) = 0;
    *(s32 *)(pi + 0x4C) = 0;
    *(s32 *)(pi + 0x48) = 0;
    *(s32 *)(pi + 0x50) = 0;
    *(s32 *)(pi + 0x5C) = 0;
    *(s32 *)(pi + 0x60) = 0;
    *(s32 *)(pi + 0x54) = 0;
    *(f32 *)(pi + 0x58) = 0.0f;
    *(s32 *)(psd + 20) = 0;
    *(s32 *)(pi + 0x64) = 0;
    size = 120000;
    *(s32 *)(pi + 0x68) = size;
    *psize = size;
    *(s32 *)(pi + 0x70) = 1;
    *(s32 *)(pi + 0x74) = 0;
    *(s32 *)(pi + 0x78) = (s32)AllocMem(size);
    *(s32 *)(pi + 0x84) = *(s32 *)(pi + 0x78);
    *(s32 *)(pi + 0x7C) = *(s32 *)(pi + 0x78);
    *(s32 *)(pi + 0x80) = *(s32 *)(pi + 0x78);
    q = (s32 *)(pi + 0x84);
    q = *(s32 **)q;
    q[0] = *psize;
    q[1] = 0;
    q[2] = 0;
    q[3] = 0;
    if (*(s32 *)(m + 0x48) == 0) {
        *(s32 *)(m + 0x48) = 1023;
    }
    size = *(s32 *)(m + 0x48);
    *(s32 *)(m + 0x4C) = (s32)AllocMem(size * 12);
    *(s32 *)(m + 0x50) = (s32)AllocMem(size);
    memset(*(void **)(m + 0x50), 0, size);
    initPresetList();
}
#pragma opt_lifetimes reset
#pragma pop
