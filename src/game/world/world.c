/* game/world/world.c: the world scene (Xbox WORLD.OBJ), .text 0x800A87C8..0x800AB8E0. */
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


/* Loads the "worlds" file of a level and manages its scene: a tree of WorldObj
 * records (0x3C each) with one mbnode each, their particle systems
 * ("PSYS"-tagged objects), keyframe animation, and a snapshot of each object's
 * parent and position for WorldRestoreInitState.
 *
 * Function names are the Xbox WORLD.OBJ names. WorldLoadModelStart (0x14
 * bytes on Xbox) starts the background model load; WorldLoadModelDone (a 5-byte
 * jmp on Xbox) polls it. The functions from InitWorlds to NewWorld and
 * from LoadWorldDone to StartWorldLoad run in reverse Xbox order (Xbox:
 * ToggleWorldDisplay, WorldSaveInitState, WorldRestoreInitState, NewWorld,
 * ResetWorlds, InitWorlds; StartWorldLoad, BGLoadWorldFile, LoadWorldDone).
 * Callers agree: gamemain.c calls InitWorlds next to InitEnemies/InitItems and
 * ResetWorlds next to ResetEnemies/ResetItems; StartWorldLoad sets up a load
 * and LoadWorldDone polls it, like WorldLoadModelStart/Done. WorldSaveInitState
 * (0xCC on Xbox: two AllocMem and the snapshot loop) is inlined into NewWorld
 * and has no GC symbol; Xbox LoadWorlds (0x22) was not linked.
 * sSetupWorldHeader is 1 byte on Xbox (a ret: little-endian data needs no
 * swap). GetWorldPsysIdx is an Xbox local function; here it is inlined into
 * WorldPsysActivate and has no symbol. */

#define WORLD_BSWAP16(v) \
    ((u16)((((u16)(v) & 0xFF) << 8) | (((u16)(v) >> 8) & 0xFF)))
#define WORLD_BSWAP32(v)                                                 \
    ((u32)((((u32)(v) & 0xFFu) << 24) | (((u32)(v) & 0xFF00u) << 8) |    \
           (((u32)(v) >> 8) & 0xFF00u) | (((u32)(v) >> 24) & 0xFFu)))

/* Xbox WORLDPSYS (0x138, forward-declared in worldinfo.h): a particle-system
 * template; id (+0x06) is matched against the character after "PSYS" in the
 * object name. */
struct WORLDPSYS {
    /* 0x00 */ u8 _pad0[6];
    /* 0x06 */ s8 id;
    /* 0x07 */ u8 _pad7[0x138 - 7];
};

/* sWorldNameAndInfo2 and gWorldInfo as one block: the code addresses gWorldInfo
 * at +0xE4 from sWorldNameAndInfo2's address (InitWorlds: stw r3,228(r4)). */
typedef struct WorldStaticsView {
    /* 0x00 */ char name[64];       /* world directory name (StartWorldLoad) */
    /* 0x40 */ WorldInfo colinfo;   /* WorldInfo of the "colworlds" file */
    /* 0xE4 */ WorldInfo info;      /* gWorldInfo  */
} WorldStaticsView;

/* .bss: the world name and the colworlds WorldInfo (0x8028C9A8, 0xE4 bytes),
 * then gWorldInfo. */
static char sWorldNameAndInfo2[64 + sizeof(WorldInfo)]; /* name, then colinfo at 0x8028C9E8 */
WorldInfo gWorldInfo;                   /* 0x8028CA8C */

/* .sbss, laid out in reverse definition order (world_load_state lowest). */
/* The first three are not used here; their addresses lie in world.o's .sbss
 * (splits.txt). Users: pb_window.c; main.c and mb_main.c. */
s32    gWinPacketBase;
s32    gWinPacketEnd;
char   gDmaNullPacket[4];
void*  loaded_world;     /* "worlds" file buffer                        */
void*  loaded_colworld;  /* "colworlds" file buffer; StartWorldLoad sets it to 0 */
WorldObj* world_objects; /* gWorldInfo.wobjs                            */
WorldObj* colworld_objects;  /* colinfo.wobjs                           */
void*  world_root0;      /* scene root of the worlds tree               */
void*  world_root1;      /* scene root of the colworlds tree            */
void*  world_default_root;  /* parent for objects without a parent (NewWorldObject) */
s32    worldcol_mem_size;   /* bytes: "worlds" buffer  */
s32    worldanim_mem_size;  /* bytes: "anim" buffer    */
s32    worldobj_mem_size;   /* bytes: world model slot */
MLFILE* world_finfo;     /* read of "worlds"/"colworlds"                */
float* world_init_pos;     /* snapshot: x/y/z per object                */
s32*   world_init_parents;     /* snapshot: parent per object           */
s32    WorldDisplay;     /* bit 0 shows world_root0, bit 1 world_root1  */
MLFILE* atree_finfo;     /* read of "anim"                              */
s32    world_load_state; /* LoadWorldDone state: -1 none, 0..5, 100    */


/* MSL */
extern int   strcmp(const char*, const char*);
extern char* strstr(const char*, const char*);
extern char* strcpy(char*, const char*);

static void sSetupWorldHeader(u32* w);

static const float sWorldZeroF = 0.0f;
static const double sWorldZero = 0.0;  /* invgridsize fallback   */
static const double sWorldHalf = 0.5;  /* Newton half / center weight */
static const double sWorldThree = 3.0;  /* Newton three            */
static const double sWorldOne = 1.0;  /* invgridsize numerator  */
extern f64 __frsqrte(f64 x);

/* Byte-swap helpers that go through memory (the value's stack slot), as the
 * original does; the shift form (WORLD_BSWAP16/32) changes the code. They must
 * be defined before DoWorldAnimSub: defined after it, they are not inlined. */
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

/* DoWorldAnimSub: pose one animated world object at wa->curframe, then advance
 * curframe by 30 * gClockFrameStep (forward or reverse; loop, ping-pong or
 * one-shot). `panim` is the object's animdata (panim[0] = its seq, the
 * little-endian animseqinfo); `animBase` is the animheader's key block that
 * animidx is an offset into (gauntworld.c passes hdr->blocks). Returns the
 * animseqinfo type word, or 0 when nothing was posed. */
s32 DoWorldAnimSub(struct worldanim* wa, void** panim, u8* animBase) {
    s32 mode;
    WorldObj* obj;
    mbnode* node;
    void* data;
    animseqinfo* d;
    u8* sequence;
    u32 f;
    s32 m1;
    s32 hdr2;
    f32 curframe;
    f32 xf[11]; /* CalcAnimData output: pyr [0..2], pos [4..6], scale [8..10] */

    obj = &gWorldInfo.wobjs[wa->objidx];
    data = panim[0];

    if (data == NULL) {
        return 0;
    }
    if ((node = (mbnode*)obj->nodeptr) == NULL) {
        return 0;
    }

    /* Object flags 0x00100000 / 0x00200000 pick reverse one-shot / forward
     * one-shot; neither is a forward loop; both disable the track. */
    f = obj->flags;
    m1 = f & 0x00100000;
    if (m1 && (f & 0x00200000)) {
        wa->state &= ~1;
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

    /* The animseqinfo is little-endian. */
    d = (animseqinfo*)data;
    sequence = animBase + sSwapU32(d->animidx);
    mode = sSwapU16(d->type);
    hdr2 = sSwapU16(d->size);

    if ((mode & 0xFFF) == 0) {
        /* No keyed channels: identity matrix, cleared anim data. */
        CopyMat4(gIdentityMatrix, (f32 *)node);
        ZeroAnimData((animdata*)panim);
    } else {
        curframe = wa->curframe;
        if (CalcAnimData(curframe, (animdata*)panim, xf, (u32*)sequence, mode, hdr2, wa->nframes) != 0) {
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
                node->mat[3][0] = obj->pos[0] + xf[4];
                node->mat[3][1] = obj->pos[1] + xf[5];
                node->mat[3][2] = obj->pos[2] + xf[6];
            }
            /* Scale. */
            if (mode & 0x700) {
                node->flags |= 8;
                node->scale[0] = xf[8];
                node->scale[1] = xf[9];
                node->scale[2] = xf[10];
            }
        }
    }

    /* No time step while time stop holds a looping track, or when the frame
     * step is not positive. */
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

/* FindWorldAnimNode: return the node of the animated world object nearest to
 * `point` and closer than `maxdist`, or NULL. The distance is the inlined
 * sqrt: frsqrte and four Newton steps. */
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
        f32 m[16]; /* node's world matrix; translation at m[12..14] */
        f32 d[4];
        volatile f32 tmp;
        f32 d2;

        if (wa->data == 0) {
            continue;
        }
        obj = base->info.wobjs + wa->objidx;
        GetWorldMat(obj->nodeptr, m, 0);
        d[0] = m[12] - point[0];
        d[1] = m[13] - point[1];
        d[2] = m[14] - point[2];
        d2 = d[2] * d[2] + (d2 = d[0] * d[0] + d[1] * d[1]);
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

/* InitWorlds: clear the scene roots, buffers and snapshot pointers; both
 * WorldInfos get model -1 and inited 0. (Name: see the top of the file.) */
void InitWorlds(void) {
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

/* ResetWorlds: create the two scene-root nodes under `parent` (default
 * gSceneRoot). */
void ResetWorlds(void* parent) {
    if (parent == 0) {
        parent = gSceneRoot;
    }
    world_root0 = MBNewNode(parent, gIdentityMatrix, 1);
    world_root1 = MBNewNode(parent, gIdentityMatrix, 1);
}

/* Snapshot of each object's parent and position, inlined into NewWorld.
 * Written directly in NewWorld (even in its own block) the code differs. */
static inline void WorldSaveInitState(void) {
    s32 i;
    s32 memBase;
    WorldStaticsView* base = (WorldStaticsView*)sWorldNameAndInfo2;
    WorldObj** wobjsp;

    memBase = mlmMemUsed;
    world_init_parents = AllocMem(*(s32*)loaded_world * 4);
    world_init_pos = AllocMem(*(s32*)loaded_world * 12);
    /* Through wobjsp: the code keeps &wobjs in a register and reloads the
     * array base for every store; base->info.wobjs[i] changes the loop. */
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

/* NewWorld: InitWorldInfo both loaded files, snapshot the worlds
 * objects' parents and positions, build both node trees and set the display
 * mode. */
void NewWorld(void) {
    WorldStaticsView* base;

    WorldDisplay = 0;
    base = (WorldStaticsView*)sWorldNameAndInfo2;
    if (loaded_world != 0) {
        world_objects = InitWorldInfo(&base->info, loaded_world);
        WorldSaveInitState();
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

/* WorldRestoreInitState: restore each object's snapshotted parent and position
 * (clearing flag bits 0x3CE00000), and rewind every animation track that has
 * a sequence to frame 0. */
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

/* ToggleWorldDisplay: step WorldDisplay 1 -> 2 -> 3 -> 1 (always 1 without a
 * colworlds file) and show/hide the two scene roots by its low two bits. */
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

/* FinishLoadWorldAnim: when the "anim" read is done, free its slot, set up the
 * atree list and return 1; else 0. */
s32 FinishLoadWorldAnim(void) {
    if (atree_finfo->done != FINFO_IN_USE) {
        atree_finfo->done = FINFO_FREE;
        SetupAtreeList(gWorldInfo.atreelist, gWorldInfo.model, -1);
        return 1;
    }
    return 0;
}

/* StartLoadWorldAnim: start reading "anim" into gWorldInfo.atreelist (if
 * StartWorldLoad allocated it); returns 1 if started. */
s32 StartLoadWorldAnim(void* dir) {
    if (gWorldInfo.atreelist != 0) {
        s32 size = FileSize(dir, "anim");
        atree_finfo = StartFileRead(dir, "anim", 0, size,
                                    gWorldInfo.atreelist, BGLoadWorldFile);
        return 1;
    }
    return 0;
}

/* WorldLoadModelDone: polls MBOX_BGLoadModelDone. */
s32 WorldLoadModelDone(void) {
    return MBOX_BGLoadModelDone();
}

/* WorldLoadModelStart: starts the world model load into gWorldInfo.model. */
void WorldLoadModelStart(const char *name) {
    MBOX_BGLoadModelStart(name, gWorldInfo.model);
}

/* The base pointer of LoadWorldDone and StartWorldLoad, wrapped in a struct
 * (not a recovered type). A plain WorldStaticsView* local changes both: an
 * extra register copy in StartWorldLoad, other scheduling in LoadWorldDone. */
typedef struct WorldNameRef {
    WorldStaticsView* base;
} WorldNameRef;

/* LoadWorldDone: per-call state machine that reads "worlds" (states 0, 1) and
 * "colworlds" (2, 3), swapping each header, then finds the AAAWHITE texture
 * (4). With `arg` set it stops after "worlds" (state 100) without swapping.
 * Returns 1 when done (state 5, 100 or -1). */
s32 LoadWorldDone(s32 arg) {
    WorldNameRef load;
    load.base = (WorldStaticsView*)sWorldNameAndInfo2;

    if (world_load_state < 0)
        return 1;
    switch (world_load_state) {
    case 0:
        if (loaded_world != 0) {
            s32 size = FileSize(load.base->name, "worlds");
            world_finfo = StartFileRead(load.base->name, "worlds", 0, size,
                                         loaded_world, BGLoadWorldFile);
            world_load_state = 1;
        } else {
            world_load_state = 2;
        }
        break;
    case 1:
        if (world_finfo->done != FINFO_IN_USE) {
            if (arg == 0)
                sSetupWorldHeader(loaded_world);
            world_finfo->done = FINFO_FREE;
            world_load_state = arg ? 100 : 2;
        }
        break;
    case 2:
        if (loaded_colworld != 0) {
            s32 size = FileSize(load.base->name, "colworlds");
            world_finfo = StartFileRead(load.base->name, "colworlds", 0, size,
                                         loaded_colworld, BGLoadWorldFile);
            world_load_state = 3;
        } else {
            world_load_state = 4;
        }
        break;
    case 3:
        if (world_finfo->done != FINFO_IN_USE) {
            if (arg == 0)
                sSetupWorldHeader(loaded_colworld);
            world_finfo->done = FINFO_FREE;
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

/* BGLoadWorldFile: the callback LoadWorldDone passes to StartFileRead, which
 * only stores it (ml_mem.c calls no callback on GC). Unless the read is
 * FINFO_USER, it advances destbuf by destbufsize. */
void BGLoadWorldFile(MLFILE* f) {
    if (f->done == FINFO_USER) {
        return;
    }
    f->destbuf = f->destbuf + f->destbufsize;
}

/* StartWorldLoad: set up the load of world `name`: allocate its model slot and
 * the "worlds" and "anim" buffers, store the name, set world_load_state 0 (or
 * -1 and return -1 without a "worlds" file), print the memory used. Returns the
 * model index. */
s32 StartWorldLoad(char* name) {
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

/* sSetupWorldHeader: byte-swap the 0x78-byte world-file header in place: 30
 * words, counts and offsets plus the floats gridsize (+0x3C), worldmin (+0x24)
 * and worldmax (+0x30). */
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

/* sFindWorldObj: FindWorldObject's walk as an inline copy, used by
 * FindWORLDOBJ. Calling FindWorldObject there instead is not inlined and
 * changes the code; FindWorldObject using this copy changes it too. */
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

/* FindWORLDOBJ: find an object by name in the worlds tree. */
WorldObj* FindWORLDOBJ(char* name) {
    return sFindWorldObj(world_objects, name);
}

/* FindWorldObject: by-name search of `node`, its siblings and their subtrees. */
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

/* InitWorldInfo: fill `wi` from a loaded world file (header already swapped):
 * offsets become pointers; the tables are byte-swapped only while
 * gWorldInfo.inited is 0 (for both WorldInfos); bounds and grid constants are
 * derived; coltrichecked and animdata are allocated; animation tracks and
 * particle templates are set up. Returns wi->wobjs. */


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
        /* grid rows (gridnumz of them) */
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
        /* item infos; for type -1 the subtype word and then 16 halfwords from
         * item.coltype's offset are swapped */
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

    /* worldformat: with all bits of 0xF00BAB00 set, the low byte is the
     * format version; otherwise version 0 */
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
            InitAnimData(&wi->animdata[i], (u32)wi->worldanims[i].data);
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

/* WorldObjGetAllFlags: the flags of `o` and all its parents, ORed. */
u32 WorldObjGetAllFlags(WorldObj* o) {
    u32 acc = 0;
    while (o != 0) {
        acc |= o->flags;
        o = o->parent;
    }
    return acc;
}

/* CreateWorldNode: create the nodes of `obj`, its siblings and their subtrees;
 * flag 0x800 starts the object's particle system; a file nodeptr of 1 or flag
 * 0x80000000 gives the node the model object named by desc. */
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

/* WorldPsysDeActivate: if flag 0x00800000 (set by WorldPsysActivate) is set,
 * remove the particle system, clear it and set 0x00400000. */
s32 WorldPsysDeActivate(WorldObj* o) {
    if (o->flags & 0x00800000) {
        MBRemovePsys((u8 *)o->nodeptr);
        o->flags &= ~0x00800000;
        o->flags |= 0x00400000;
    }
    return 1;
}

/* GetWorldPsysIdx (Xbox local function, inlined): index of the template with
 * this id, or -1. */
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

/* WorldPsysActivate: unless already active, find the "PSYS<id>" template and
 * start its particle system on the object's node (direction: the negated
 * normal of its first collision triangle, if any). Shows the node. */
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
    ((mbnode*)obj->nodeptr)->flags &= ~2;
    return 1;
}

/* NewWorldObject: create one object's node at its position, make the position
 * absolute (parent's added) and link the parent. The parent word it replaces
 * (the file's value) is ORed into the node's flags. */
void* NewWorldObject(WorldObj* obj, WorldObj* parent) {
    mbnode* node;
    void* p;
    WorldObj* tmp;
    if (parent == 0)
        p = world_default_root;
    else
        p = parent->nodeptr;
    node = (void *)MBNewNode(p, 0, 1);
    node->mat[3][0] = obj->pos[0];
    node->mat[3][1] = obj->pos[1];
    node->mat[3][2] = obj->pos[2];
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
