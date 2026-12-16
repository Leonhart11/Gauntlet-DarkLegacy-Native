/* game/world/world.c: 0x800A87C8-0x800AB8E0. From sabishii-bit's Gauntlet decomp (game/world/world.c), names mapped to this project's symbols. */
#include "game/ps2/ml_error.h"
#include "game/world/items.h"
#include "game/world/world.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/ml_mem.h"
#include "game/mb/mb_util.h"
#include "game/mb/mb_objects.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_particle.h"
#include "game/anim/anim_play.h"
#include "game/anim/anim.h"
#include "game/anim/atree.h"
#include "game/world/dynobjgrid.h"
#include "game/world/gauntworld.h"
#include "game/game/clock.h"
#include "game/game/gamemain.h"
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
#else
#define DECL_SECT(name)
#define WEAKFUNC
#endif

#define SECTION_INIT DECL_SECT(".init")

#ifdef __MWERKS__
#define ATTRIBUTE_ALIGN(n) __attribute__((aligned(n)))
#else
#define ATTRIBUTE_ALIGN(n)
#endif

#endif

/* ---- end types.h ---- */


/* Gauntlet world-object/scene module (Xbox WORLD.OBJ), region
 * 0x800A87C8 - 0x800AB8E0. It manages the loaded "worlds/<name>" scene: a tree of
 * WorldObj nodes (0x3C stride), their g3d display nodes, particle systems
 * ("PSYS"-tagged objects), keyframe animation, and the save/restore of each
 * object's initial transform.
 *
 * === HEADERS ADOPTED / TYPEDEF RECONCILED ==========================
 * This TU used to carry its own local `struct WorldInfo` based at 0x8028C9A8,
 * i.e. 228 (0xE4) bytes BEFORE the real struct, with synthetic field names
 * (f64/f196/f232/...).  It also carried a bogus `AtreeCB` at 0x8028CA8C.  Both
 * are gone; the canonical headers include/game/worldinfo.h (WorldInfo 0xA4 @
 * gWorldInfo 0x8028CA8C) and include/game/worldobj.h (WorldObj 0x3C) are now
 * adopted.  The 0xE4 blob preceding gWorldInfo decomposes cleanly as
 *
 *   0x8028C9A8  char       gWorldName[64]   world directory name (strcpy target)
 *   0x8028C9E8  WorldInfo  gWorldInfo2      secondary / overlay world  (0xA4)
 *   0x8028CA8C  WorldInfo  gWorldInfo       primary world              (0xA4)
 *
 * so 64 + 0xA4 == 0xE4, and the two InitWorldInfo(base+64) / (base+228) calls
 * in WorldSaveInitState land exactly on gWorldInfo2 and gWorldInfo.  The old
 * "AtreeCB" at 0x8028CA8C was simply gWorldInfo viewed with wrong names:
 *   AtreeCB.finfo(+128) == gWorldInfo.atreelist (0x80)
 *   AtreeCB.buf  (+132) == gWorldInfo.model     (0x84)
 * Every f<N> access maps to gWorldInfo.<field> at offset N-228 (e.g. f232 ->
 * wobjs@0x04, f324 -> nwobjs@0x60, f360 -> model@0x84, f368 -> worldanims@0x8C,
 * f372 -> nworldanims@0x90, f380 -> animdata@0x98).
 *
 * === FUNCTION NAMES (Xbox shell3D.pdb, module WORLD.OBJ) =============
 * Real names recovered via tools/gdl/xbmod.py --module WORLD.OBJ:
 *   DoWorldAnimSub      advance one object's keyframe animation      (0x800A87C8)
 *   FindWorldAnimNode   nearest animated-object node to a point      (0x800A8CD8)
 *   ResetWorlds         reset both worlds' state (a.k.a. InitWorlds) (0x800A8E30)
 *   NewWorld            create the two scene-root display nodes      (0x800A8E6C)
 *   WorldSaveInitState  alloc + snapshot each object's init xform    (0x800A8ECC)
 *   WorldRestoreInitState  restore that snapshot                     (0x800A9088)
 *   ToggleWorldDisplay  show/hide scene roots per WorldDisplay       (0x800A91B0)
 *   FinishLoadWorldAnim / StartLoadWorldAnim  atree file read        (0x800A92xx)
 *   WorldLoadModelStart / WorldLoadModelDone  model-load wrappers    (0x800A93xx)
 *   StartWorldLoad      multi-file "worlds"/"anim" load machine      (0x800A93C4)
 *   BGLoadWorldFile     streamed-read progress callback              (0x800A95AC)
 *   LoadWorldDone       finish load: alloc, copy name, report mem    (0x800A95CC)
 *   sSetupWorldHeader   big-endian fixup of loaded world header      (0x800A971C)
 *   FindWORLDOBJ / FindWorldObject  by-name subtree search           (0x800A9Cxx)
 *   InitWorldInfo       build a world-data block ("World Data")      (0x800A9E1C)
 *   WorldObjGetAllFlags OR the flag word down a parent list          (0x800AB47C)
 *   CreateWorldNode     recursively build g3d nodes for the tree     (0x800AB4A0)
 *   WorldPsysDeActivate / WorldPsysActivate  particle systems        (0x800AB5xx)
 *   NewWorldObject      create one object's g3d node                 (0x800AB780)
 *
 * sSetupWorldHeader is 1 byte (an empty stub) in the little-endian Xbox build
 * and only becomes the 0x534-byte byte-swap here because the GameCube is
 * big-endian.  GetWorldPsysIdx (Xbox local) is inlined into WorldPsysActivate.
 *
 * Native validation (2026-09-13) covers all 23 bodies, positional bindings,
 * data and exception metadata, plus an exact source-selected DOL. This does
 * not establish original source identity: combined-global addressing and the
 * explicitly approved WorldNameRef wrapper remain reconstruction debt. */

#define WORLD_BSWAP16(v) \
    ((u16)((((u16)(v) & 0xFF) << 8) | (((u16)(v) >> 8) & 0xFF)))
#define WORLD_BSWAP32(v)                                                 \
    ((u32)((((u32)(v) & 0xFFu) << 24) | (((u32)(v) & 0xFF00u) << 8) |    \
           (((u32)(v) >> 8) & 0xFF00u) | (((u32)(v) >> 24) & 0xFFu)))

/* --- structs forward-declared in worldinfo.h, completed here as needed --- */


/* WORLDPSYS (Xbox 0x138): a particle-system template; +0x06 is the id char
 * matched against the digit following "PSYS" in the object name. */
struct WORLDPSYS {
    /* 0x00 */ u8 _pad0[6];
    /* 0x06 */ s8 id;
    /* 0x07 */ u8 _pad7[0x138 - 7];
};

/* g3d display node (created by MBNewNode): translation @0x30, scale @0x40,
 * flags @0x60.  WorldObj.nodeptr points at one of these. */
typedef struct G3DNode {
    /* 0x00 */ u8  _pad0[48];
    /* 0x30 */ f32 x, y, z;      /* local translation                       */
    /* 0x3C */ u8  _pad3C[4];
    /* 0x40 */ f32 sx, sy, sz;   /* scale                                   */
    /* 0x4C */ u8  _pad4C[0x60 - 0x4C];
    /* 0x60 */ s32 dflags;       /* display flags                           */
} G3DNode;

/* streamed file-read handle: +16 status word. */
typedef struct FInfo {
    u8  _pad0[16];
    s32 status; /* +16 */
} FInfo;

/* sWorldNameAndInfo2 and gWorldInfo as the original addresses them, from the
 * first one. */
typedef struct WorldStaticsView {
    /* 0x00 */ char name[64];       /* gWorldName  */
    /* 0x40 */ WorldInfo colinfo;   /* gWorldInfo2 */
    /* 0xE4 */ WorldInfo info;      /* gWorldInfo  */
} WorldStaticsView;

/* --- .bss: the world name buffer and the secondary world record, then
 * gWorldInfo. The first two are only addressed from the sWorldNameAndInfo2 base. */
static char sWorldNameAndInfo2[64 + sizeof(WorldInfo)]; /* gWorldName, then gWorldInfo2 (0x8028C9E8) */
WorldInfo gWorldInfo;                   /* 0x8028CA8C */

/* --- .sbss (emitted in reverse definition order) --- */
s32    gWinPacketBase;     /* referenced by pb_window.c; placement inferred from address */
s32    gWinPacketEnd;     /* referenced by pb_window.c; placement inferred from address */
char   gDmaNullPacket[4];  /* referenced by main.c/mb_main.c; placement inferred from address */
void*  loaded_world;     /* primary loaded world block                  */
void*  loaded_colworld;     /* secondary loaded world block                */
WorldObj* world_objects; /* current world object array base             */
WorldObj* colworld_objects;  /* secondary world object array base           */
void*  world_root0;      /* scene root 1                                */
void*  world_root1;      /* scene root 2                                */
void*  world_default_root;     /* default parent node                         */
s32    worldcol_mem_size;
s32    worldanim_mem_size;
s32    worldobj_mem_size;
FInfo* world_finfo;     /* world file read handle                      */
float* world_init_pos;     /* saved x/y/z                                 */
s32*   world_init_parents;     /* saved parent (+0x18) fields                 */
s32    WorldDisplay;     /* display mode                                */
FInfo* atree_finfo;      /* anim-tree file read handle                  */
s32    world_load_state; /* load state machine (0..5)                   */


/* --- external API --- */
extern int   strcmp(const char*, const char*);
extern char* strstr(const char*, const char*);
extern char* strcpy(char*, const char*);

/* InitWorldInfo (0x800A9E1C): allocate + initialise one WorldInfo's runtime
 * data from a just-loaded world block, and return the wobjs array base. */
WorldObj* InitWorldInfo(WorldInfo* wi, void* data);

/* forward declarations (same TU) */
static void sSetupWorldHeader(u32* w);
void  BGLoadWorldFile(s32* h);
void* NewWorldObject(WorldObj* obj, WorldObj* parent);
s32   WorldPsysActivate(WorldObj* obj);
void  CreateWorldNode(WorldObj* base, WorldObj* obj, void* parent);
void  ToggleWorldDisplay(void);
WorldObj* FindWorldObject(WorldObj* node, char* name);

static const float sWorldZeroF = 0.0f;
static const double sWorldZero = 0.0;  /* invgridsize fallback   */
static const double sWorldHalf = 0.5;  /* Newton half / center weight */
static const double sWorldThree = 3.0;  /* Newton three            */
static const double sWorldOne = 1.0;  /* invgridsize numerator  */
extern f64 __frsqrte(f64 x);

/* byte-swap helpers: written through memory so each takes its value's
 * address (matches the original's stack-slot swap sequences).  Defined
 * before DoWorldAnimSub so they inline into its stream-header fixup. */
static inline u16 sSwapU16(u16 v) {
    u8* b = (u8*)&v;
    return (u16)(b[0] | (b[1] << 8));
}

static inline u32 sSwapU32(u32 v) {
    u32 r;
    u8* s = (u8*)&v;
    u8* d = (u8*)&r;
    d[0] = s[3];
    d[1] = s[2];
    d[2] = s[1];
    d[3] = s[0];
    return r;
}

static inline f32 sSwapF32(f32 v) {
    f32 r;
    *(u32*)&r = sSwapU32(*(u32*)&v);
    return r;
}

static inline int sWorldFloatEqual(f32 a, f32 b) {
    return a == b;
}

/* DoWorldAnimSub: advance one object's keyframe animation by one frame.
 * `wa` is the worldanim track; `panim` points at the object's animdata pointer
 * (panim[0] is the little-endian keyframe stream). `animBase` is the shared
 * animation-data block used by the stream's byte-swapped +4 offset. Returns
 * the swapped mode word from the stream header, or 0 when nothing animated. */
s32 DoWorldAnimSub(struct worldanim* wa, void** panim, u8* animBase) {
    s32 mode;
    WorldObj* obj;
    G3DNode* node;
    void* data;
    u8* d;
    u8* sequence;
    u32 f;
    s32 m1;
    s32 hdr2;
    f32 curframe;
    f32 xf[11]; /* sampled transform (pos @16, scale @32) from CalcAnimData */

    obj = &gWorldInfo.wobjs[wa->objidx];
    data = panim[0];

    if (data == NULL) {
        return 0;
    }
    if ((node = (G3DNode*)obj->nodeptr) == NULL) {
        return 0;
    }

    /* Derive the per-track direction/mode bits from the object flags. */
    f = obj->flags;
    m1 = f & 0x00100000;
    if (m1 && (f & 0x00200000)) {
        wa->state &= ~1;               /* both set -> disable this frame */
    } else if (m1) {
        wa->state |= 1;
        wa->state &= ~0x300;
        wa->state |= 2;
    } else if (f & 0x00200000) {
        wa->state |= 1;
        wa->state &= ~0x300;
        wa->state &= ~2;
    } else {
        wa->state |= 1;
        wa->state &= ~2;
        wa->state |= 0x100;
    }

    if (!(wa->state & 1)) {
        obj->flags &= ~0x08000000;
        return 0;
    }

    /* Read the stream header (stored little-endian).  Byte-swaps go through
     * memory (the sSwap* helpers), matching the original's stack-slot swaps. */
    d = (u8*)data;
    sequence = animBase + sSwapU32(*(u32*)(d + 4));
    mode = sSwapU16(*(u16*)(d + 0));
    hdr2 = sSwapU16(*(u16*)(d + 2));

    if ((mode & 0xFFF) == 0) {
        /* No keyframes: reset to the template pose. */
        CopyMat4(gIdentityMatrix, (f32 *)node);
        ZeroAnimData((AnimData*)panim);
    } else {
        curframe = wa->curframe;
        if (CalcAnimData(curframe, (AnimData*)panim, xf, (u32*)sequence, mode, hdr2, wa->nframes) != 0) {
            /* Rotation. */
            if (mode & 7) {
                if (mode & 0x8000) {
                    CreatePYRMatrix((f32 *)node, xf);
                } else {
                    CreateRYPMatrix((f32 *)node, xf);
                }
            }
            /* Translation = object origin + sampled offset. */
            if (mode & 0x70) {
                node->x = obj->pos[0] + xf[4];
                node->y = obj->pos[1] + xf[5];
                node->z = obj->pos[2] + xf[6];
            }
            /* Scale. */
            if (mode & 0x700) {
                node->dflags |= 8;
                node->sx = xf[8];
                node->sy = xf[9];
                node->sz = xf[10];
            }
        }
    }

    /* Time step, unless globally paused or dt has stalled. */
    if ((time_stop_active != 0 && (wa->state & 0x100)) || gClockFrameStep <= 0.0) {
        return mode;
    }

    obj->flags &= ~0x00C00000;
    obj->flags |= 0x08000000;

    if (wa->state & 2) {
        /* Reverse. */
        wa->curframe = wa->curframe - 30.0 * gClockFrameStep;
        if (wa->curframe < 0.0) {
            if (wa->state & 0x200) {          /* ping-pong */
                wa->curframe = 0.0f;
                wa->state ^= 2;
            } else if (wa->state & 0x100) {   /* loop */
                wa->curframe = (f32)(wa->nframes - 1);
                if ((obj->flags & 0x100F0000) == 0x00050000) {
                    f32 m[16];
                    GetWorldMat(obj->nodeptr, m, 0);
                    WorldObjectExplode(obj, m + 12);
                }
            } else {                          /* one-shot: stop at start */
                wa->curframe = 0.0f;
                obj->flags &= ~0x08000000;
            }
            obj->flags |= 0x00400000;
        } else if ((s16)wa->curframe >= wa->nframes - 2) {
            if (obj->flags & 0x10000000) {
                obj->flags &= ~0x10000000;
                MBTreeClearFlags(obj->nodeptr, 2, 0);
            }
        }
    } else {
        /* Forward. */
        wa->curframe = wa->curframe + 30.0 * gClockFrameStep;
        if ((s16)wa->curframe >= wa->nframes - 1) {
            if (wa->state & 0x200) {          /* ping-pong */
                wa->curframe = (f32)(wa->nframes - 1);
                wa->state ^= 2;
            } else if (wa->state & 0x100) {   /* loop */
                wa->curframe = 0.0f;
                if ((obj->flags & 0x100F0000) == 0x00050000) {
                    f32 m[16];
                    GetWorldMat(obj->nodeptr, m, 0);
                    WorldObjectExplode(obj, m + 12);
                }
            } else {                          /* one-shot: clamp at end */
                wa->curframe = (f32)(wa->nframes - 1);
                obj->flags &= ~0x08000000;
            }
            obj->flags |= 0x00800000;
        } else if ((s16)wa->curframe <= 1) {
            if (obj->flags & 0x10000000) {
                obj->flags &= ~0x10000000;
                MBTreeClearFlags(obj->nodeptr, 2, 0);
            }
        }
    }
    return mode;
}

/* FindWorldAnimNode: return the display node of the animated world object
 * nearest to `point`, within `maxdist`.  (The original computes the true
 * distance via frsqrte+Newton; the squared-distance comparison used here
 * selects the identical object.) */
struct mbnode* FindWorldAnimNode(f32* point, f32 maxdist) {
    WorldStaticsView* base = (WorldStaticsView*)sWorldNameAndInfo2;
    WorldObj* obj;
    WorldObj* best = NULL;
    f32 bestd = maxdist;
    s32 i;

    /* nworldanims, worldanims and wobjs are re-read every iteration */
    for (i = 0; i < base->info.nworldanims; i++) {
        struct worldanim* wa =
            base->info.worldanims + i;
        f32 m[16]; /* node world-state; translation at +0x30 (index 12..14) */
        u8 _pad[16];
        f32 dx, dy, dz;
        volatile f32 tmp;
        f32 d2;

        if (wa->data == 0) {
            continue;
        }
        obj = base->info.wobjs + wa->objidx;
        GetWorldMat(obj->nodeptr, m, 0);
        dy = m[12] - point[0];
        dx = m[13] - point[1];
        dz = m[14] - point[2];
        d2 = dz * dz + (d2 = dy * dy + dx * dx);
        if (d2 > sWorldZeroF) {
            f64 y = __frsqrte(d2);
            y = sWorldHalf * y * (sWorldThree - y * y * d2);
            y = sWorldHalf * y * (sWorldThree - y * y * d2);
            y = sWorldHalf * y * (sWorldThree - y * y * d2);
            tmp = (f32)(d2 * (sWorldHalf * y * (sWorldThree - y * y * d2)));
            d2 = tmp;
        }
        if (d2 < bestd) {
            best = obj;
            bestd = d2;
        }
    }
    if (best != NULL) {
        return (struct mbnode*)best->nodeptr;
    }
    return NULL;
}

/* ResetWorlds: clear both worlds' runtime state (Xbox PDB name; InitWorlds is
 * the sibling candidate for this slot - both zero the same fields). */
void ResetWorlds(void) {
    register s32 zero;
    register WorldStaticsView* statics;

    zero = 0;
    statics = (WorldStaticsView*)sWorldNameAndInfo2;
    world_root0 = (void*)zero;
    world_root1 = (void*)zero;
    loaded_world = (void*)zero;
    loaded_colworld = (void*)zero;
    statics->info.model = -1;
    statics->colinfo.model = -1;
    statics->info.inited = zero;
    statics->colinfo.inited = zero;
    world_init_parents = (s32*)zero;
    world_init_pos = (float*)zero;
}

/* NewWorld: create the two scene-root display nodes. */
void NewWorld(void* parent) {
    if (parent == 0) {
        parent = gSceneRoot;
    }
    world_root0 = MBNewNode(parent, gIdentityMatrix, 1);
    world_root1 = MBNewNode(parent, gIdentityMatrix, 1);
}

/* A separate allocation/snapshot/report routine is corroborated by PS2
 * WorldSaveInitState (0x0011C900) and Xbox retail 0x0008D100. Inlining this
 * boundary reproduces the GameCube entry's native zero/index lifetimes.
 * sSaveWorldInitState is a local descriptive name; the original GameCube
 * helper name and linkage have not been recovered. */
static inline void sSaveWorldInitState(void) {
    s32 i;
    s32 memBase;
    WorldStaticsView* base = (WorldStaticsView*)sWorldNameAndInfo2;
    WorldObj** wobjsp;

    memBase = mlmMemUsed;
    world_init_parents = AllocMem(*(s32*)loaded_world * 4);
    world_init_pos = AllocMem(*(s32*)loaded_world * 12);
    /* Keep the field address so each store is followed by a fresh array-base
     * read. In this inline context (2026-09-13), a WorldInfo* with &info->wobjs
     * and/or info->nwobjs changed the native body; the combined-global base
     * remains debt. Object fields and three-float snapshot rows are typed. */
    wobjsp = &base->info.wobjs;
    for (i = 0; i < base->info.nwobjs; i++) {
        world_init_parents[i] =
            (s32)(*wobjsp)[i].parent;
        ((f32 (*)[3])world_init_pos)[i][0] = (*wobjsp)[i].pos[0];
        ((f32 (*)[3])world_init_pos)[i][1] = (*wobjsp)[i].pos[1];
        ((f32 (*)[3])world_init_pos)[i][2] = (*wobjsp)[i].pos[2];
    }
    bulletproof_printf("---- ALLOC World Save State [%dK]\n", (mlmMemUsed - memBase) >> 10);
}

/* WorldSaveInitState: init each world, snapshot every object's parent link and
 * position for later restore, and build the display-node trees. The existing
 * exported name is retained pending a complete caller/name audit. */
void WorldSaveInitState(void) {
    WorldStaticsView* base;

    WorldDisplay = 0;
    base = (WorldStaticsView*)sWorldNameAndInfo2;
    if (loaded_world != 0) {
        world_objects = InitWorldInfo(&base->info, loaded_world);
        sSaveWorldInitState();
        world_default_root = world_root0;
        CreateWorldNode(world_objects, world_objects, 0);
        MBTreeSetFlags(world_root0, 0x1000, 1);
        WorldDisplay = 1;
    } else {
        world_objects = 0;
    }

    if (loaded_colworld != 0) {
        colworld_objects = InitWorldInfo(&base->colinfo, loaded_colworld);
        world_default_root = world_root1;
        CreateWorldNode(colworld_objects, colworld_objects, 0);
        MBTreeSetAltTex(world_root1, -2,
                        base->info.whitetex, 1);
        WorldDisplay = 2;
    } else {
        colworld_objects = 0;
    }

    WorldDisplay = WorldDisplay - 1;
    ToggleWorldDisplay();
}

/* WorldRestoreInitState: restore each object's snapshotted parent + position
 * and re-arm each active animation track. */
void WorldRestoreInitState(void) {
    WorldStaticsView* base = (WorldStaticsView*)sWorldNameAndInfo2;

    if ((world_init_parents == 0) || (world_init_pos == 0)) {
        return;
    }
    {
        WorldObj** wobjsp = &base->info.wobjs;
        s32 i;
        for (i = 0; i < base->info.nwobjs; i++) {
            (*wobjsp)[i].flags &= 0xC31FFFFF;
            (*wobjsp)[i].parent = ((WorldObj**)world_init_parents)[i];
            (*wobjsp)[i].pos[0] =
                world_init_pos[i * 3];
            (*wobjsp)[i].pos[1] =
                world_init_pos[i * 3 + 1];
            (*wobjsp)[i].pos[2] =
                world_init_pos[i * 3 + 2];
        }
        for (i = 0; i < base->info.nworldanims; i++) {
            if (base->info.animdata[i].seq != NULL) {
                base->info.worldanims[i].curframe = sWorldZeroF;
            }
        }
    }
}

/* ToggleWorldDisplay: advance the display mode and show/hide the two scene
 * roots according to its low two bits. */
void ToggleWorldDisplay(void) {
    if (loaded_colworld != 0) {
        switch (WorldDisplay) {
        default: WorldDisplay = 1; break;
        case 1:  WorldDisplay = 2; break;
        case 2:  WorldDisplay = 3; break;
        case 3:  WorldDisplay = 1; break;
        }
    } else {
        WorldDisplay = 1;
    }
    if (world_root0 != 0) {
        if (WorldDisplay & 1) {
            MBTreeClearFlags(world_root0, 2, 0);
        } else {
            MBTreeSetFlags(world_root0, 2, 0);
        }
    }
    if (world_root1 != 0) {
        if (WorldDisplay & 2) {
            MBTreeClearFlags(world_root1, 2, 0);
        } else {
            MBTreeSetFlags(world_root1, 2, 0);
        }
    }
}

/* FinishLoadWorldAnim: poll/close the anim-tree read. */
s32 FinishLoadWorldAnim(void) {
    if (atree_finfo->status != 0) {
        atree_finfo->status = -1;
        SetupAtreeList(gWorldInfo.atreelist, gWorldInfo.model, -1);
        return 1;
    }
    return 0;
}

/* StartLoadWorldAnim: begin reading the "anim" file into the atree buffer. */
s32 StartLoadWorldAnim(void* dir) {
    if (gWorldInfo.atreelist != 0) {
        s32 size = FileSize(dir, "anim");
        atree_finfo = (FInfo *)StartFileRead(dir, "anim", 0, size,
                                    gWorldInfo.atreelist, BGLoadWorldFile);
        return 1;
    }
    return 0;
}

/* WorldLoadModelStart: kick off the world model load. */
s32 WorldLoadModelStart(void) {
    return MBOX_BGLoadModelDone();
}

/* WorldLoadModelDone: finish the world model load using the loaded handle. */
void WorldLoadModelDone(const char *name) {
    MBOX_BGLoadModelStart(name, gWorldInfo.model);
}

/* StartWorldLoad: multi-file "worlds"/"anim" load state machine. */
/* Compiler-compatibility wrapper, explicitly approved 2026-09-04; this is not
 * a recovered game structure. MWCC promotes the member to a register and forms
 * its address directly in that register. A plain pointer local instead pays an
 * extra home copy in StartWorldLoad and LoadWorldDone. This uses ordinary C,
 * adds no runtime memory access, and imposes no fixed bytes on modified builds. */
typedef struct WorldNameRef {
    WorldStaticsView* base;
} WorldNameRef;

s32 StartWorldLoad(s32 arg) {
    WorldNameRef load;
    load.base = (WorldStaticsView*)sWorldNameAndInfo2;

    if (world_load_state < 0)
        return 1;
    switch (world_load_state) {
    case 0:
        if (loaded_world != 0) {
            s32 size = FileSize(load.base->name, "worlds");
            world_finfo = (FInfo *)StartFileRead(load.base->name, "worlds", 0, size,
                                         loaded_world, BGLoadWorldFile);
            world_load_state = 1;
        } else {
            world_load_state = 2;
        }
        break;
    case 1:
        if (world_finfo->status != 0) {
            if (arg == 0)
                sSetupWorldHeader(loaded_world);
            world_finfo->status = -1;
            world_load_state = arg ? 100 : 2;
        }
        break;
    case 2:
        if (loaded_colworld != 0) {
            s32 size = FileSize(load.base->name, "colworlds");
            world_finfo = (FInfo *)StartFileRead(load.base->name, "colworlds", 0, size,
                                         loaded_colworld, BGLoadWorldFile);
            world_load_state = 3;
        } else {
            world_load_state = 4;
        }
        break;
    case 3:
        if (world_finfo->status != 0) {
            if (arg == 0)
                sSetupWorldHeader(loaded_colworld);
            world_finfo->status = -1;
            world_load_state = arg ? 100 : 4;
        }
        break;
    case 4: {
        s32 model = load.base->info.model;

        load.base->info.whitetex = (s32)MBOX_FindTexture_Sub("AAAWHITE", 0, model, model, 1);
        world_load_state = 5;
    }
        /* fall through */
    case 5:
    default:
        return 1;
    }
    return 0;
}

/* BGLoadWorldFile: streamed-read progress callback.  status(+16)==2 -> done;
 * otherwise advance the running offset (+4) by the last chunk size (+8). */
void BGLoadWorldFile(s32* h) {
    if (h[4] == 2) {
        return;
    }
    h[1] = h[1] + h[2];
}

/* LoadWorldDone: finish a world load - alloc buffers, copy name, report mem. */
s32 LoadWorldDone(char* name) {
    s32* modelp;
    s32 freeBefore;
    s32 memBase;
    WorldNameRef load;
    s32 size;
    load.base = (WorldStaticsView*)sWorldNameAndInfo2;
    worldcol_mem_size = 0;
    worldanim_mem_size = 0;
    worldobj_mem_size = 0;
    if (name != 0 && FileExists(name, "worlds") != 0) {
        freeBefore = BytesFree();
        *(modelp = &load.base->info.model) = MBOX_AllocModel(name);
        worldobj_mem_size += freeBefore - BytesFree();
        memBase = mlmMemUsed;
        bulletproof_printf("----- WORLD %s, MEM: %d -> ", name, memBase);
        size = FileSize(name, "worlds");
        loaded_world = AllocMem(size);
        world_load_state = 0;
        worldcol_mem_size += size;
    } else {
        world_load_state = -1;
        return -1;
    }
    load.base->info.whitetex = 0;
    loaded_colworld = 0;
    strcpy(load.base->name, name);
    if (FileExists(name, "anim") != 0) {
        size = FileSize(name, "anim");
        load.base->info.atreelist = AllocMem(size);
        worldanim_mem_size += size;
    } else {
        load.base->info.atreelist = 0;
    }
    bulletproof_printf("%d  [WORLD=%dK]\n", mlmMemUsed,
                       (mlmMemUsed - memBase) >> 10);
    return *modelp;
}

/* sSetupWorldHeader: byte-swap the loaded world-file header in place.  Xbox is
 * little-endian so the file needs no fixup there (the Xbox build compiles this
 * to a 1-byte stub); on the big-endian GameCube the 0x78-byte header is 30
 * consecutive 32-bit words - a mix of counts/offsets, floats and two vec3s at
 * +0x24 and +0x30 - each of which is byte-reversed.  (The byte-swap helpers
 * sSwapU16/sSwapU32/sSwapF32 are defined above, before DoWorldAnimSub.) */
static void sSetupWorldHeader(u32* w) {
    f32* f = (f32*)w;
    s32 i;

    w[0] = sSwapU32(w[0]);
    w[1] = sSwapU32(w[1]);
    w[2] = sSwapU32(w[2]);
    w[3] = sSwapU32(w[3]);
    w[4] = sSwapU32(w[4]);
    w[5] = sSwapU32(w[5]);
    w[6] = sSwapU32(w[6]);
    w[7] = sSwapU32(w[7]);
    w[8] = sSwapU32(w[8]);
    f[15] = sSwapF32(f[15]);
    w[16] = sSwapU32(w[16]);
    w[17] = sSwapU32(w[17]);
    w[18] = sSwapU32(w[18]);
    w[19] = sSwapU32(w[19]);
    w[20] = sSwapU32(w[20]);
    w[21] = sSwapU32(w[21]);
    w[22] = sSwapU32(w[22]);
    w[23] = sSwapU32(w[23]);
    w[24] = sSwapU32(w[24]);
    w[25] = sSwapU32(w[25]);
    w[26] = sSwapU32(w[26]);
    w[27] = sSwapU32(w[27]);
    w[28] = sSwapU32(w[28]);
    w[29] = sSwapU32(w[29]);
    for (i = 0; i < 3; i++) {
        f[9 + i] = sSwapF32(f[9 + i]);
        f[12 + i] = sSwapF32(f[12 + i]);
    }
}

/* sFindWorldObj: by-name subtree walk shared by FindWORLDOBJ and
 * FindWorldObject; both call sites inline it. */
static inline WorldObj* sFindWorldObj(WorldObj* node, char* name) {
    s16 index;

    while (node != 0) {
        if (strcmp(name, node->desc) == 0) {
            return node;
        }
        index = node->childidx;
        if (index >= 0) {
            WorldObj* r = FindWorldObject(&world_objects[index], name);
            if (r != 0) {
                return r;
            }
        }
        index = node->nextidx;
        if (index >= 0) {
            node = &world_objects[index];
        } else {
            return 0;
        }
    }
    return 0;
}

/* FindWORLDOBJ: find an object by name from the current world root. */
WorldObj* FindWORLDOBJ(char* name) {
    return sFindWorldObj(world_objects, name);
}

/* FindWorldObject: recursive by-name subtree search. */
WorldObj* FindWorldObject(WorldObj* node, char* name) {
    while (node != 0) {
        if (strcmp(name, node->desc) == 0)
            return node;
        if (node->childidx >= 0) {
            WorldObj* r = FindWorldObject(&world_objects[node->childidx], name);
            if (r != 0)
                return r;
        }
        if (node->nextidx >= 0) {
            node = &world_objects[node->nextidx];
        } else {
            return 0;
        }
    }
    return 0;
}

/* ---- InitWorldInfo (0x800A9E1C) ------------------------------------------
 * Build one WorldInfo's runtime block from the loaded (little-endian) world
 * file image: fix up every table's endianness on the FIRST init only
 * (gWorldInfo.inited gates the swap; restores reuse the already-swapped
 * data), resolve the embedded offsets into pointers, derive the world
 * bounds/grid constants, allocate the coltri-checked and animdata arrays,
 * and arm the animation and particle-system tables.  Returns wobjs. */


WorldObj* InitWorldInfo(WorldInfo* wi, void* data) {
    s32* blob = (s32*)data;
    u8* base = (u8*)data;
    f32* fblob = (f32*)data;
    s32 memBase = mlmMemUsed;
    WorldStaticsView* wg = (WorldStaticsView*)sWorldNameAndInfo2;
    s32 i;
    s32 k;
    s32 n;
    s32 version;
    f64 inv;
    f32 gsz;

    wi->wobjs = (struct worldobj*)(base + blob[1]);
    wi->ctris = (struct coltri*)(base + blob[3]);
    wi->gridrow = (struct GRIDROW*)(base + blob[8]);
    wi->grid = (struct GRIDENTRY*)(base + blob[5]);
    wi->gridobjlist = (char*)(base + blob[7]);
    wi->iteminfo = (struct iteminfo*)(base + blob[0x13]);
    wi->iteminst = (struct iteminst*)(base + blob[0x15]);
    wi->locators = (struct locator*)(base + blob[0x17]);

    if (wg->info.inited == 0) {
        /* world objects */
        for (i = 0; i < blob[0]; i++) {
            WorldObj *wobj = &wi->wobjs[i];

            wobj->triggertype = sSwapU16(wobj->triggertype);
            wobj->nextidx = sSwapU16(wobj->nextidx);
            wobj->childidx = sSwapU16(wobj->childidx);
            wobj->nctris = sSwapU16(wobj->nctris);
            wobj->flags = sSwapU32(wobj->flags);
            wobj->rad = sSwapF32(wobj->rad);
            wobj->ctriidx = sSwapU32(wobj->ctriidx);
            *(u32 *)&wobj->parent = sSwapU32(*(u32 *)&wobj->parent);
            *(u32 *)&wobj->nodeptr = sSwapU32(*(u32 *)&wobj->nodeptr);
            for (k = 0; k < 3; k++) {
                wobj->pos[k] = sSwapF32(wobj->pos[k]);
            }
        }
        /* collision triangles */
        for (i = 0; i < blob[2]; i++) {
            coltri *tri = &wi->ctris[i];

            tri->miny = sSwapU16(tri->miny);
            tri->maxy = sSwapU16(tri->maxy);
            tri->v2x = sSwapU16(tri->v2x);
            tri->v2z = sSwapU16(tri->v2z);
            tri->v3x = sSwapU16(tri->v3x);
            tri->v3z = sSwapU16(tri->v3z);
            tri->scale = sSwapF32(tri->scale);
            for (k = 0; k < 3; k++) {
                tri->norm[k] = sSwapF32(tri->norm[k]);
                tri->V1[k] = sSwapF32(tri->V1[k]);
            }
        }
        /* grid rows */
        for (i = 0; i < blob[0x11]; i++) {
            GRIDROW *row = &wi->gridrow[i];

            row->first = sSwapU16(row->first);
            row->last = sSwapU16(row->last);
            row->offset = sSwapU32(row->offset);
        }
        /* grid object index list (halfwords) */
        n = (s32)((u32)(blob[5] - blob[7]) >> 1);
        for (i = 0; i < n; i++) {
            u16* hp = (u16*)wi->gridobjlist + i;
            *hp = sSwapU16(*hp);
        }
        /* grid entries (words) */
        n = (s32)((u32)(blob[8] - blob[5]) >> 2);
        for (i = 0; i < n; i++) {
            u32* wp = (u32*)wi->grid + i;
            *wp = sSwapU32(*wp);
        }
        /* item infos; type -1 is a generic list whose 16 halfwords start at
         * the same offset as item.coltype */
        for (i = 0; i < blob[0x12]; i++) {
            iteminfo *info = &wi->iteminfo[i];

            info->type = sSwapU32(info->type);
            if (info->type != -1) {
                info->item.coltype = sSwapU16(info->item.coltype);
                info->item.colflags = sSwapU16(info->item.colflags);
                info->item.value = sSwapU16(info->item.value);
                info->item.armor = sSwapU16(info->item.armor);
                info->item.hitpoints = sSwapU16(info->item.hitpoints);
                info->item.activetype = sSwapU16(info->item.activetype);
                info->item.activeoff = sSwapU16(info->item.activeoff);
                info->item.activeon = sSwapU16(info->item.activeon);
                info->item.radius = sSwapF32(info->item.radius);
                info->item.height = sSwapF32(info->item.height);
                info->item.xdim = sSwapF32(info->item.xdim);
                info->item.zdim = sSwapF32(info->item.zdim);
                info->item.mbflags = sSwapU32(info->item.mbflags);
                info->item.properties = sSwapU32(info->item.properties);
                info->item.subtype = sSwapU32(info->item.subtype);
                *(u32 *)&info->item.atreeheader = sSwapU32(*(u32 *)&info->item.atreeheader);
                for (k = 0; k < 3; k++) {
                    info->item.coloffset[k] = sSwapF32(info->item.coloffset[k]);
                }
            } else {
                info->item.subtype = sSwapU32(info->item.subtype);
                for (k = 0; k < 16; k++) {
                    (&info->item.coltype)[k] = sSwapU16((&info->item.coltype)[k]);
                }
            }
        }
        /* item instances; the layout of params depends on the item type */
        for (i = 0; i < blob[0x14]; i++) {
            iteminst *inst = &wi->iteminst[i];

            inst->index = sSwapU16(inst->index);
            inst->ctriidx = sSwapU16(inst->ctriidx);
            inst->nctris = sSwapU16(inst->nctris);
            switch (wi->iteminfo[inst->index].type) {
            case 2:
                *(u16 *)&inst->params[4] = sSwapU16(*(u16 *)&inst->params[4]);
                *(u32 *)&inst->params[0] = sSwapU32(*(u32 *)&inst->params[0]);
                break;
            case 5:
                *(u16 *)&inst->params[0] = sSwapU16(*(u16 *)&inst->params[0]);
                *(u16 *)&inst->params[2] = sSwapU16(*(u16 *)&inst->params[2]);
                *(u16 *)&inst->params[8] = sSwapU16(*(u16 *)&inst->params[8]);
                *(u16 *)&inst->params[10] = sSwapU16(*(u16 *)&inst->params[10]);
                break;
            case 4:
                *(u16 *)&inst->params[0] = sSwapU16(*(u16 *)&inst->params[0]);
                *(u16 *)&inst->params[2] = sSwapU16(*(u16 *)&inst->params[2]);
                *(u16 *)&inst->params[8] = sSwapU16(*(u16 *)&inst->params[8]);
                *(f32 *)&inst->params[4] = sSwapF32(*(f32 *)&inst->params[4]);
                break;
            case 3:
                *(u16 *)&inst->params[0] = sSwapU16(*(u16 *)&inst->params[0]);
                *(u16 *)&inst->params[2] = sSwapU16(*(u16 *)&inst->params[2]);
                *(u16 *)&inst->params[4] = sSwapU16(*(u16 *)&inst->params[4]);
                *(u16 *)&inst->params[6] = sSwapU16(*(u16 *)&inst->params[6]);
                break;
            case 9:
                *(u32 *)&inst->params[0] = sSwapU32(*(u32 *)&inst->params[0]);
                break;
            case 11:
                *(u32 *)&inst->params[0] = sSwapU32(*(u32 *)&inst->params[0]);
                *(u32 *)&inst->params[4] = sSwapU32(*(u32 *)&inst->params[4]);
                break;
            case 12:
                *(u32 *)&inst->params[0] = sSwapU32(*(u32 *)&inst->params[0]);
                *(f32 *)&inst->params[4] = sSwapF32(*(f32 *)&inst->params[4]);
                *(f32 *)&inst->params[8] = sSwapF32(*(f32 *)&inst->params[8]);
                break;
            case 13:
                *(u16 *)&inst->params[8] = sSwapU16(*(u16 *)&inst->params[8]);
                *(u16 *)&inst->params[10] = sSwapU16(*(u16 *)&inst->params[10]);
                *(f32 *)&inst->params[0] = sSwapF32(*(f32 *)&inst->params[0]);
                *(u32 *)&inst->params[4] = sSwapU32(*(u32 *)&inst->params[4]);
                break;
            case 10:
                *(u16 *)&inst->params[0] = sSwapU16(*(u16 *)&inst->params[0]);
                *(u16 *)&inst->params[2] = sSwapU16(*(u16 *)&inst->params[2]);
                break;
            case 1:
                *(u16 *)&inst->params[0] = sSwapU16(*(u16 *)&inst->params[0]);
                break;
            case 6:
                *(u16 *)&inst->params[0] = sSwapU16(*(u16 *)&inst->params[0]);
                *(u16 *)&inst->params[2] = sSwapU16(*(u16 *)&inst->params[2]);
                break;
            }
            for (k = 0; k < 3; k++) {
                inst->pos[k] = sSwapF32(inst->pos[k]);
                inst->pyr[k] = sSwapF32(inst->pyr[k]);
            }
        }
        /* locators */
        for (i = 0; i < blob[0x16]; i++) {
            locator *loc = &wi->locators[i];

            loc->index = sSwapU16(loc->index);
            for (k = 0; k < 3; k++) {
                loc->pos[k] = sSwapF32(loc->pos[k]);
                loc->pyr[k] = sSwapF32(loc->pyr[k]);
            }
        }
    }

    wi->nwobjs = blob[0];
    wi->nctris = blob[2];
    wi->niteminfos = blob[0x12];
    wi->niteminsts = blob[0x14];
    wi->nlocators = blob[0x16];
    wi->worldmin[0] = fblob[9];
    wi->worldmin[1] = fblob[10];
    wi->worldmin[2] = fblob[11];
    wi->worldmax[0] = fblob[12];
    wi->worldmax[1] = fblob[13];
    wi->worldmax[2] = fblob[14];
    wi->worldsize[0] = wi->worldmax[0] - wi->worldmin[0];
    wi->worldsize[1] = wi->worldmax[1] - wi->worldmin[1];
    wi->worldsize[2] = wi->worldmax[2] - wi->worldmin[2];
    for (i = 0; i < 3; i++) {
        wi->worldcenter[i] =
            (f32)(sWorldHalf * wi->worldsize[i] + wi->worldmin[i]);
    }
    wi->gridsize = fblob[0xF];
    gsz = fblob[0xF];
    if (!sWorldFloatEqual(gsz, sWorldZeroF)) {
        inv = sWorldOne / gsz;
    } else {
        inv = sWorldZero;
    }
    wi->invgridsize = (f32)inv;
    wi->gridnumx = blob[0x10];
    wi->gridnumz = blob[0x11];
    wi->checknum = 1;
    InitDynobjGrid();
    wi->coltrichecked = AllocMem(blob[2]);
    for (i = 0; i < blob[2]; i++) {
        wi->coltrichecked[i] = 0;
    }

    /* header magic: 0xF00BABvv, vv = format version */
    if (((u32)blob[0x18] & 0xF00BAB00) == 0xF00BAB00) {
        version = blob[0x18] & 0xFF;
    } else {
        version = 0;
    }

    if (version >= 1 && blob[0x19] != 0) {
        if (wg->info.inited == 0) {
            wi->animheader = (struct animheader *)SetupAnimHeader((int *)(base + blob[0x19]), 0);
        }
        wi->worldanims = (struct worldanim*)(base + blob[0x1B]);
        if (wg->info.inited == 0) {
            for (i = 0; i < blob[0x1A]; i++) {
                struct worldanim *wa = &wi->worldanims[i];

                wa->objidx = sSwapU16(wa->objidx);
                wa->nframes = sSwapU16(wa->nframes);
                wa->fixed = sSwapU16(wa->fixed);
                wa->state = sSwapU16(wa->state);
                wa->curframe = sSwapF32(wa->curframe);
                *(u32 *)&wa->data = sSwapU32(*(u32 *)&wa->data);
            }
        }
        wi->nworldanims = blob[0x1A];
        wi->animdata = AllocMem(blob[0x1A] * 0xA0);
        if (wg->info.inited == 0) {
            for (i = 0; i < blob[0x1A]; i++) {
                struct animdata *ad = &wi->animdata[i];

                ad->pidx = sSwapU16(ad->pidx);
                ad->nidx = sSwapU16(ad->nidx);
                ad->used = sSwapU32(ad->used);
                ad->keycount = sSwapU32(ad->keycount);
                *(u32 *)&ad->seq = sSwapU32(*(u32 *)&ad->seq);
                for (k = 0; k < 3; k++) {
                    ad->ppyr[k] = sSwapF32(ad->ppyr[k]);
                    ad->npyr[k] = sSwapF32(ad->npyr[k]);
                    ad->xpyr[k] = sSwapF32(ad->xpyr[k]);
                    ad->ppos[k] = sSwapF32(ad->ppos[k]);
                    ad->npos[k] = sSwapF32(ad->npos[k]);
                    ad->xpos[k] = sSwapF32(ad->xpos[k]);
                    ad->pscale[k] = sSwapF32(ad->pscale[k]);
                    ad->nscale[k] = sSwapF32(ad->nscale[k]);
                    ad->xscale[k] = sSwapF32(ad->xscale[k]);
                }
            }
        }
        for (i = 0; i < wi->nworldanims; i++) {
            if (!(wi->worldanims[i].fixed & 0x8000)) {
                wi->worldanims[i].data =
                    base + (s32)wi->worldanims[i].data;
                wi->worldanims[i].fixed |= 0x8000;
            }
            InitAnimData((AnimData*)&wi->animdata[i], (u32)wi->worldanims[i].data);
            wi->worldanims[i].state = 0x101;
            wi->wobjs[wi->worldanims[i].objidx].flags |=
                0x2000000;
        }
    } else {
        wi->animheader = 0;
        wi->worldanims = 0;
        wi->nworldanims = 0;
        wi->animdata = 0;
    }

    if (version >= 2 && blob[0x1D] != 0) {
        wi->worldpsys = (struct WORLDPSYS*)(base + blob[0x1D]);
        wi->nworldpsys = blob[0x1C];
        if (wg->info.inited == 0) {
            for (i = 0; i < blob[0x1C]; i++) {
                AtreeXlatPSys((WorldPsysDef *)((u8*)wi->worldpsys + i * 0x138));
            }
        }
    } else {
        wi->worldpsys = 0;
        wi->nworldpsys = 0;
    }

    wi->inited = 1;
    bulletproof_printf("---- ALLOC World Data [%dK]\n", (mlmMemUsed - memBase) >> 10);
    return wi->wobjs;
}

/* WorldObjGetAllFlags: OR the +0x10 flag word across the +0x18 parent list. */
u32 WorldObjGetAllFlags(WorldObj* o) {
    u32 acc = 0;
    while (o != 0) {
        acc |= o->flags;
        o = o->parent;
    }
    return acc;
}

/* CreateWorldNode: recursively build g3d display nodes for the object tree. */
void CreateWorldNode(WorldObj* base, WorldObj* obj, void* parent) {
    while (1) {
        if (obj->flags & 0x800) {
            obj->nodeptr = NewWorldObject(obj, parent);
            if (!(obj->flags & 0x10000000)) {
                WorldPsysActivate(obj);
            }
        } else if (obj->nodeptr == (struct mbnode*)1 ||
                   (obj->flags & 0x80000000)) {
            obj->nodeptr = NewWorldObject(obj, parent);
            MBOX_SetObject((mbnode *)obj->nodeptr, (const char *)obj);
            obj->flags |= 0x80000000;
        } else {
            obj->nodeptr = NewWorldObject(obj, parent);
        }
        if (obj->flags & 0x100) {
            obj->flags &= -59;
        }
        if (obj->childidx >= 0) {
            CreateWorldNode(base, &base[obj->childidx], obj);
        }
        if (obj->nextidx < 0) {
            return;
        }
        obj = &base[obj->nextidx];
    }
}

/* WorldPsysDeActivate: if the object's psys-active bit (0x00800000) is set,
 * free the particle system, clear that bit and set the "was-active" bit
 * (0x00400000). */
s32 WorldPsysDeActivate(WorldObj* o) {
    if (o->flags & 0x00800000) {
        MBRemovePsys((u8 *)o->nodeptr);
        o->flags &= ~0x00800000;
        o->flags |= 0x00400000;
    }
    return 1;
}

/* WorldPsysActivate: look up the "PSYS<id>" template in gWorldInfo.worldpsys
 * and spawn the particle system for this object (with GetWorldPsysIdx inlined
 * as the id search). */
/* GetWorldPsysIdx (Xbox local fn, inlined here): find template by id char. */
static inline s32 GetWorldPsysIdx(s8 id, WorldStaticsView* base, struct WORLDPSYS* tbl) {
    s32 i;

    i = 0;

    for (; i < base->info.nworldpsys; i++) {
        if (tbl[i].id == id) {
            return i;
        }
    }
    ErrorPrintf("Unable to find world psys '%c'", id);
    return -1;
}

s32 WorldPsysActivate(WorldObj* obj) {
    WorldStaticsView* base = (WorldStaticsView*)sWorldNameAndInfo2;
    char* tag;
    s32 i;
    f32 pos[3];
    f32* posp;
    struct WORLDPSYS** wpsp;

    if (obj->flags & 0x00800000) {
        goto done;
    }

    tag = strstr((char*)obj, "PSYS");
    if (tag == NULL) {
        ErrorPrintf("World psys: bad name: %s", obj);
        return 0;
    }

    i = GetWorldPsysIdx((s8)tag[4], base,
                        *(wpsp = &base->info.worldpsys));
    if (i < 0) {
        goto done;
    }

    posp = NULL;
    if (obj->nctris > 0) {
        f32* norm = base->info.ctris[obj->ctriidx].norm;

        pos[0] = (f32)(-1.0 * norm[0]);
        pos[1] = (f32)(-1.0 * norm[1]);
        pos[2] = (f32)(-1.0 * norm[2]);
        posp = pos;
    }
    MBNewWorldPsys(0, obj->nodeptr,
                   (PsysDescrip *)&(*wpsp)[i],
                   obj->flags & 0x1000, (char *)obj, posp);
    obj->flags &= ~0x00400000;
    obj->flags |= 0x00800000;

done:
    ((G3DNode*)obj->nodeptr)->dflags &= ~2;
    return 1;
}

/* NewWorldObject: create one object's g3d display node. */
void* NewWorldObject(WorldObj* obj, WorldObj* parent) {
    G3DNode* node;
    void* p;
    WorldObj* tmp;
    if (parent == 0)
        p = world_default_root;
    else
        p = parent->nodeptr;
    node = (void *)MBNewNode(p, 0, 1);
    node->x = obj->pos[0];
    node->y = obj->pos[1];
    node->z = obj->pos[2];
    if (parent != 0) {
        if (!(obj->flags & 0x01001000)) {
            if (parent->flags & 0x01001000) {
                ErrorPrintf("World obj with dynamic parent");
            }
            obj->pos[0] = parent->pos[0] + obj->pos[0];
            obj->pos[1] = parent->pos[1] + obj->pos[1];
            obj->pos[2] = parent->pos[2] + obj->pos[2];
        }
    }
    tmp = obj->parent;
    obj->parent = parent;
    MBTreeSetFlags((mbnode *)node, (u32)tmp, 0);
    if (parent != 0) {
        if (parent->flags & 0x02000000) {
            obj->flags |= 0x02000000;
        }
    }
    if ((obj->flags & 1) && !(obj->flags & 0x1000)) {
        MBTreeSetFlags((mbnode *)node, 4, 0);
    }
    if (obj->flags & 0x8000) {
        MBTreeSetFlags((mbnode *)node, 1, 0);
    }
    if (obj->flags & 0x400) {
        MBTreeSetZsortAdd((mbnode *)node, -2, 1);
    }
    return node;
}
