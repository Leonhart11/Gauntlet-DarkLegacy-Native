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

/* WorldDir and gWorldInfo as one block: the code addresses gWorldInfo
 * at +0xE4 from WorldDir's address (InitWorlds: stw r3,228(r4)). */
typedef struct WorldStaticsView {
    /* 0x00 */ char name[64];       /* world directory name (StartWorldLoad) */
    /* 0x40 */ WorldInfo colinfo;   /* WorldInfo of the "colworlds" file */
    /* 0xE4 */ WorldInfo info;      /* gWorldInfo  */
} WorldStaticsView;

/* .bss: the world name and the colworlds WorldInfo (0x8028C9A8, 0xE4 bytes),
 * then gWorldInfo. */
static char WorldDir[64 + sizeof(WorldInfo)]; /* name, then colinfo at 0x8028C9E8 */
WorldInfo gWorldInfo;                   /* 0x8028CA8C */

/* .sbss, laid out in reverse definition order (world_load_state lowest). */
/* The first three are not used here; their addresses lie in world.o's .sbss
 * (splits.txt). Users: pb_window.c; main.c and mb_main.c. */
s32    gWinPacketBase;
s32    gWinPacketEnd;
char   gDmaNullPacket[4];
void*  WorldHeader;     /* "worlds" file buffer                        */
void*  ColWorldHeader;  /* "colworlds" file buffer; StartWorldLoad sets it to 0 */
WorldObj* WorldBase; /* gWorldInfo.wobjs                            */
WorldObj* ColWorldBase;  /* colinfo.wobjs                           */
void*  WorldRoot;      /* scene root of the worlds tree               */
void*  ColWorldRoot;      /* scene root of the colworlds tree            */
void*  CurWorldRoot;  /* parent for objects without a parent (CreateWorldNode) */
s32    world_mem_size;   /* bytes: "worlds" buffer  */
s32    worldanim_mem_size;  /* bytes: "anim" buffer    */
s32    worldobj_mem_size;   /* bytes: world model slot */
MLFILE* world_finfo;     /* read of "worlds"/"colworlds"                */
float* WorldInitPos;     /* snapshot: x/y/z per object                */
s32*   WorldMBFlags;     /* snapshot: parent per object           */
s32    WorldDisplay;     /* bit 0 shows WorldRoot, bit 1 ColWorldRoot  */
MLFILE* atree_finfo;     /* read of "anim"                              */
s32    world_load_state; /* LoadWorldDone state: -1 none, 0..5, 100    */


/* MSL */
extern int   strcmp(const char*, const char*);
extern char* strstr(const char*, const char*);
extern char* strcpy(char*, const char*);

static void sSetupWorldHeader(u32* wheader);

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

/* DoWorldAnimSub: pose one animated world object at wanim->frame, then advance
 * frame by 30 * SPF (forward or reverse; loop, ping-pong or
 * one-shot). `animdata` is the object's animdata (its first word = its seq, the
 * little-endian animseqinfo); `blocks` is the animheader's key block that
 * animidx is an offset into (gauntworld.c passes hdr->blocks). Returns the
 * animseqinfo type word, or 0 when nothing was posed. */
s32 DoWorldAnimSub(struct worldanim* wanim, void** animdata, u8* blocks) {
    s32 type;
    WorldObj* obj;
    mbnode* node;
    void* data;
    animseqinfo* d;
    u8* sequence;
    u32 f;
    s32 m1;
    s32 hdr2;
    f32 curframe;
    f32 tdata[11]; /* CalcAnimData output: pyr [0..2], pos [4..6], scale [8..10] */

    obj = &gWorldInfo.wobjs[wanim->wobjidx];
    data = animdata[0];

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
        wanim->state &= ~1;
    } else if (m1) {
        wanim->state |= 1;
        wanim->state &= ~0x300;
        wanim->state |= 2;
    } else if (f & 0x00200000) {
        wanim->state |= 1;
        wanim->state &= ~0x300;
        wanim->state &= ~2;
    } else {
        wanim->state |= 1;
        wanim->state &= ~2;
        wanim->state |= 0x100;
    }

    if (!(wanim->state & 1)) {
        obj->flags &= ~0x08000000;
        return 0;
    }

    /* The animseqinfo is little-endian. */
    d = (animseqinfo*)data;
    sequence = blocks + sSwapU32(d->animidx);
    type = sSwapU16(d->type);
    hdr2 = sSwapU16(d->size);

    if ((type & 0xFFF) == 0) {
        /* No keyed channels: identity matrix, cleared anim data. */
        CopyMat4(unitmat, (f32 *)node);
        ZeroAnimData((struct animdata*)animdata);
    } else {
        curframe = wanim->frame;
        if (CalcAnimData(curframe, (struct animdata*)animdata, tdata, (u32*)sequence, type, hdr2, wanim->nframes) != 0) {
            /* Rotation. */
            if (type & 7) {
                if (type & 0x8000) {
                    CreatePYRMatrix((f32 *)node, tdata);
                } else {
                    CreateRYPMatrix((f32 *)node, tdata);
                }
            }
            /* Translation = object origin + sampled offset. */
            if (type & 0x70) {
                node->mat[3][0] = obj->pos[0] + tdata[4];
                node->mat[3][1] = obj->pos[1] + tdata[5];
                node->mat[3][2] = obj->pos[2] + tdata[6];
            }
            /* Scale. */
            if (type & 0x700) {
                node->flags |= 8;
                node->scale[0] = tdata[8];
                node->scale[1] = tdata[9];
                node->scale[2] = tdata[10];
            }
        }
    }

    /* No time step while time stop holds a looping track, or when the frame
     * step is not positive. */
    if ((StopTime != 0 && (wanim->state & 0x100)) || SPF <= 0.0) {
        return type;
    }

    obj->flags &= ~0x00C00000;
    obj->flags |= 0x08000000;

    if (wanim->state & 2) {
        /* Reverse. */
        wanim->frame = wanim->frame - 30.0 * SPF;
        if (wanim->frame < 0.0) {
            if (wanim->state & 0x200) {          /* ping-pong */
                wanim->frame = 0.0f;
                wanim->state ^= 2;
            } else if (wanim->state & 0x100) {   /* loop */
                wanim->frame = (f32)(wanim->nframes - 1);
                if ((obj->flags & 0x100F0000) == 0x00050000) {
                    f32 tmat[16];
                    GetWorldMat(obj->nodeptr, tmat, 0);
                    WorldObjectExplode(obj, tmat + 12);
                }
            } else {                          /* one-shot: stop at start */
                wanim->frame = 0.0f;
                obj->flags &= ~0x08000000;
            }
            obj->flags |= 0x00400000;
        } else if ((s16)wanim->frame >= wanim->nframes - 2) {
            if (obj->flags & 0x10000000) {
                obj->flags &= ~0x10000000;
                MBTreeClearFlags(obj->nodeptr, 2, 0);
            }
        }
    } else {
        /* Forward. */
        wanim->frame = wanim->frame + 30.0 * SPF;
        if ((s16)wanim->frame >= wanim->nframes - 1) {
            if (wanim->state & 0x200) {          /* ping-pong */
                wanim->frame = (f32)(wanim->nframes - 1);
                wanim->state ^= 2;
            } else if (wanim->state & 0x100) {   /* loop */
                wanim->frame = 0.0f;
                if ((obj->flags & 0x100F0000) == 0x00050000) {
                    f32 tmat[16];
                    GetWorldMat(obj->nodeptr, tmat, 0);
                    WorldObjectExplode(obj, tmat + 12);
                }
            } else {                          /* one-shot: clamp at end */
                wanim->frame = (f32)(wanim->nframes - 1);
                obj->flags &= ~0x08000000;
            }
            obj->flags |= 0x00800000;
        } else if ((s16)wanim->frame <= 1) {
            if (obj->flags & 0x10000000) {
                obj->flags &= ~0x10000000;
                MBTreeClearFlags(obj->nodeptr, 2, 0);
            }
        }
    }
    return type;
}

/* FindWorldAnimNode: return the node of the animated world object nearest to
 * `pos` and closer than `rad`, or NULL. The distance is the inlined
 * sqrt: frsqrte and four Newton steps. */
struct mbnode* FindWorldAnimNode(f32* pos, f32 rad) {
    WorldStaticsView* base = (WorldStaticsView*)WorldDir;
    WorldObj* obj;
    WorldObj* res = NULL;
    f32 mindist = rad;
    s32 i;

    /* nworldanims, worldanims and wobjs are re-read every iteration */
    for (i = 0; i < base->info.nworldanims; i++) {
        struct worldanim* wa =
            base->info.worldanims + i;
        f32 tmat[16]; /* node's world matrix; translation at tmat[12..14] */
        f32 d[4];
        volatile f32 tmp;
        f32 d2;

        if (wa->seqinfo == 0) {
            continue;
        }
        obj = base->info.wobjs + wa->wobjidx;
        GetWorldMat(obj->nodeptr, tmat, 0);
        d[0] = tmat[12] - pos[0];
        d[1] = tmat[13] - pos[1];
        d[2] = tmat[14] - pos[2];
        d2 = d[2] * d[2] + (d2 = d[0] * d[0] + d[1] * d[1]);
        if (d2 > sWorldZeroF) {
            f64 y = __frsqrte(d2);
            y = sWorldHalf * y * (sWorldThree - y * y * d2);
            y = sWorldHalf * y * (sWorldThree - y * y * d2);
            y = sWorldHalf * y * (sWorldThree - y * y * d2);
            tmp = (f32)(d2 * (sWorldHalf * y * (sWorldThree - y * y * d2)));
            d2 = tmp;
        }
        if (d2 < mindist) {
            res = obj;
            mindist = d2;
        }
    }
    if (res != NULL) {
        return (struct mbnode*)res->nodeptr;
    }
    return NULL;
}

/* InitWorlds: clear the scene roots, buffers and snapshot pointers; both
 * WorldInfos get model -1 and inited 0. (Name: see the top of the file.) */
void InitWorlds(void) {
    register s32 zero;
    register WorldStaticsView* statics;

    zero = 0;
    statics = (WorldStaticsView*)WorldDir;
    WorldRoot = (void*)zero;
    ColWorldRoot = (void*)zero;
    WorldHeader = (void*)zero;
    ColWorldHeader = (void*)zero;
    statics->info.model = -1;
    statics->colinfo.model = -1;
    statics->info.inited = zero;
    statics->colinfo.inited = zero;
    WorldMBFlags = (s32*)zero;
    WorldInitPos = (float*)zero;
}

/* ResetWorlds: create the two scene-root nodes under `parent` (default
 * MBObjectParentNode). */
void ResetWorlds(void* parent) {
    if (parent == 0) {
        parent = MBObjectParentNode;
    }
    WorldRoot = MBNewNode(parent, unitmat, 1);
    ColWorldRoot = MBNewNode(parent, unitmat, 1);
}

/* Snapshot of each object's parent and position, inlined into NewWorld.
 * Written directly in NewWorld (even in its own block) the code differs. */
static inline void WorldSaveInitState(void) {
    s32 i;
    s32 memBase;
    WorldStaticsView* base = (WorldStaticsView*)WorldDir;
    WorldObj** wobjsp;

    memBase = mem_count;
    WorldMBFlags = AllocMem(*(s32*)WorldHeader * 4);
    WorldInitPos = AllocMem(*(s32*)WorldHeader * 12);
    /* Through wobjsp: the code keeps &wobjs in a register and reloads the
     * array base for every store; base->info.wobjs[i] changes the loop. */
    wobjsp = &base->info.wobjs;
    for (i = 0; i < base->info.nwobjs; i++) {
        WorldMBFlags[i] =
            (s32)(*wobjsp)[i].parent;
        ((f32 (*)[3])WorldInitPos)[i][0] = (*wobjsp)[i].pos[0];
        ((f32 (*)[3])WorldInitPos)[i][1] = (*wobjsp)[i].pos[1];
        ((f32 (*)[3])WorldInitPos)[i][2] = (*wobjsp)[i].pos[2];
    }
    bulletproof_printf("---- ALLOC World Save State [%dK]\n", (mem_count - memBase) >> 10);
}

/* NewWorld: InitWorldInfo both loaded files, snapshot the worlds
 * objects' parents and positions, build both node trees and set the display
 * mode. */
void NewWorld(void) {
    WorldStaticsView* base;

    WorldDisplay = 0;
    base = (WorldStaticsView*)WorldDir;
    if (WorldHeader != 0) {
        WorldBase = InitWorldInfo(&base->info, WorldHeader);
        WorldSaveInitState();
        CurWorldRoot = WorldRoot;
        NewWorldObject(WorldBase, WorldBase, 0);
        MBTreeSetFlags(WorldRoot, 0x1000, 1);
        WorldDisplay = 1;
    } else {
        WorldBase = 0;
    }

    if (ColWorldHeader != 0) {
        ColWorldBase = InitWorldInfo(&base->colinfo, ColWorldHeader);
        CurWorldRoot = ColWorldRoot;
        NewWorldObject(ColWorldBase, ColWorldBase, 0);
        MBTreeSetAltTex(ColWorldRoot, -2,
                        base->info.whitetex, 1);
        WorldDisplay = 2;
    } else {
        ColWorldBase = 0;
    }

    WorldDisplay = WorldDisplay - 1;
    ToggleWorldDisplay();
}

/* WorldRestoreInitState: restore each object's snapshotted parent and position
 * (clearing flag bits 0x3CE00000), and rewind every animation track that has
 * a sequence to frame 0. */
void WorldRestoreInitState(void) {
    WorldStaticsView* base = (WorldStaticsView*)WorldDir;

    if ((WorldMBFlags == 0) || (WorldInitPos == 0)) {
        return;
    }
    {
        WorldObj** wobjsp = &base->info.wobjs;
        s32 i;
        for (i = 0; i < base->info.nwobjs; i++) {
            (*wobjsp)[i].flags &= 0xC31FFFFF;
            (*wobjsp)[i].parent = ((WorldObj**)WorldMBFlags)[i];
            (*wobjsp)[i].pos[0] =
                WorldInitPos[i * 3];
            (*wobjsp)[i].pos[1] =
                WorldInitPos[i * 3 + 1];
            (*wobjsp)[i].pos[2] =
                WorldInitPos[i * 3 + 2];
        }
        for (i = 0; i < base->info.nworldanims; i++) {
            if (base->info.animdata[i].seq != NULL) {
                base->info.worldanims[i].frame = sWorldZeroF;
            }
        }
    }
}

/* ToggleWorldDisplay: step WorldDisplay 1 -> 2 -> 3 -> 1 (always 1 without a
 * colworlds file) and show/hide the two scene roots by its low two bits. */
void ToggleWorldDisplay(void) {
    if (ColWorldHeader != 0) {
        switch (WorldDisplay) {
        default: WorldDisplay = 1; break;
        case 1:  WorldDisplay = 2; break;
        case 2:  WorldDisplay = 3; break;
        case 3:  WorldDisplay = 1; break;
        }
    } else {
        WorldDisplay = 1;
    }
    if (WorldRoot != 0) {
        if (WorldDisplay & 1) {
            MBTreeClearFlags(WorldRoot, 2, 0);
        } else {
            MBTreeSetFlags(WorldRoot, 2, 0);
        }
    }
    if (ColWorldRoot != 0) {
        if (WorldDisplay & 2) {
            MBTreeClearFlags(ColWorldRoot, 2, 0);
        } else {
            MBTreeSetFlags(ColWorldRoot, 2, 0);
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
void WorldLoadModelStart(const char *dir) {
    MBOX_BGLoadModelStart(dir, gWorldInfo.model);
}

/* The base pointer of LoadWorldDone and StartWorldLoad, wrapped in a struct
 * (not a recovered type). A plain WorldStaticsView* local changes both: an
 * extra register copy in StartWorldLoad, other scheduling in LoadWorldDone. */
typedef struct WorldNameRef {
    WorldStaticsView* base;
} WorldNameRef;

/* LoadWorldDone: per-call state machine that reads "worlds" (states 0, 1) and
 * "colworlds" (2, 3), swapping each header, then finds the AAAWHITE texture
 * (4). With `abort` set it stops after "worlds" (state 100) without swapping.
 * Returns 1 when done (state 5, 100 or -1). */
s32 LoadWorldDone(s32 abort) {
    WorldNameRef load;
    load.base = (WorldStaticsView*)WorldDir;

    if (world_load_state < 0)
        return 1;
    switch (world_load_state) {
    case 0:
        if (WorldHeader != 0) {
            s32 size = FileSize(load.base->name, "worlds");
            world_finfo = StartFileRead(load.base->name, "worlds", 0, size,
                                         WorldHeader, BGLoadWorldFile);
            world_load_state = 1;
        } else {
            world_load_state = 2;
        }
        break;
    case 1:
        if (world_finfo->done != FINFO_IN_USE) {
            if (abort == 0)
                sSetupWorldHeader(WorldHeader);
            world_finfo->done = FINFO_FREE;
            world_load_state = abort ? 100 : 2;
        }
        break;
    case 2:
        if (ColWorldHeader != 0) {
            s32 size = FileSize(load.base->name, "colworlds");
            world_finfo = StartFileRead(load.base->name, "colworlds", 0, size,
                                         ColWorldHeader, BGLoadWorldFile);
            world_load_state = 3;
        } else {
            world_load_state = 4;
        }
        break;
    case 3:
        if (world_finfo->done != FINFO_IN_USE) {
            if (abort == 0)
                sSetupWorldHeader(ColWorldHeader);
            world_finfo->done = FINFO_FREE;
            world_load_state = abort ? 100 : 4;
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
void BGLoadWorldFile(MLFILE* finfo) {
    if (finfo->done == FINFO_USER) {
        return;
    }
    finfo->destbuf = finfo->destbuf + finfo->destbufsize;
}

/* StartWorldLoad: set up the load of world `dir`: allocate its model slot and
 * the "worlds" and "anim" buffers, store the name, set world_load_state 0 (or
 * -1 and return -1 without a "worlds" file), print the memory used. Returns the
 * model index. */
s32 StartWorldLoad(char* dir) {
    s32* modelp;
    s32 freeBefore;
    s32 memBase;
    WorldNameRef load;
    s32 size;
    load.base = (WorldStaticsView*)WorldDir;
    world_mem_size = 0;
    worldanim_mem_size = 0;
    worldobj_mem_size = 0;
    if (dir != 0 && FileExists(dir, "worlds") != 0) {
        freeBefore = BytesFree();
        *(modelp = &load.base->info.model) = MBOX_AllocModel(dir);
        worldobj_mem_size += freeBefore - BytesFree();
        memBase = mem_count;
        bulletproof_printf("----- WORLD %s, MEM: %d -> ", dir, memBase);
        size = FileSize(dir, "worlds");
        WorldHeader = AllocMem(size);
        world_load_state = 0;
        world_mem_size += size;
    } else {
        world_load_state = -1;
        return -1;
    }
    load.base->info.whitetex = 0;
    ColWorldHeader = 0;
    strcpy(load.base->name, dir);
    if (FileExists(dir, "anim") != 0) {
        size = FileSize(dir, "anim");
        load.base->info.atreelist = AllocMem(size);
        worldanim_mem_size += size;
    } else {
        load.base->info.atreelist = 0;
    }
    bulletproof_printf("%d  [WORLD=%dK]\n", mem_count,
                       (mem_count - memBase) >> 10);
    return *modelp;
}

/* sSetupWorldHeader: byte-swap the 0x78-byte world-file header in place: 30
 * words, counts and offsets plus the floats gridsize (+0x3C), worldmin (+0x24)
 * and worldmax (+0x30). */
static void sSetupWorldHeader(u32* wheader) {
    f32* f = (f32*)wheader;
    s32 i;

    wheader[0] = sSwapU32(wheader[0]);
    wheader[1] = sSwapU32(wheader[1]);
    wheader[2] = sSwapU32(wheader[2]);
    wheader[3] = sSwapU32(wheader[3]);
    wheader[4] = sSwapU32(wheader[4]);
    wheader[5] = sSwapU32(wheader[5]);
    wheader[6] = sSwapU32(wheader[6]);
    wheader[7] = sSwapU32(wheader[7]);
    wheader[8] = sSwapU32(wheader[8]);
    f[15] = sSwapF32(f[15]);
    wheader[16] = sSwapU32(wheader[16]);
    wheader[17] = sSwapU32(wheader[17]);
    wheader[18] = sSwapU32(wheader[18]);
    wheader[19] = sSwapU32(wheader[19]);
    wheader[20] = sSwapU32(wheader[20]);
    wheader[21] = sSwapU32(wheader[21]);
    wheader[22] = sSwapU32(wheader[22]);
    wheader[23] = sSwapU32(wheader[23]);
    wheader[24] = sSwapU32(wheader[24]);
    wheader[25] = sSwapU32(wheader[25]);
    wheader[26] = sSwapU32(wheader[26]);
    wheader[27] = sSwapU32(wheader[27]);
    wheader[28] = sSwapU32(wheader[28]);
    wheader[29] = sSwapU32(wheader[29]);
    for (i = 0; i < 3; i++) {
        f[9 + i] = sSwapF32(f[9 + i]);
        f[12 + i] = sSwapF32(f[12 + i]);
    }
}

/* FindWORLDOBJCopy: FindWORLDOBJ's walk as an inline copy, used by
 * FindWorldObject. Calling FindWORLDOBJ there instead is not inlined and
 * changes the code; FindWORLDOBJ using this copy changes it too. */
static inline WorldObj* FindWORLDOBJCopy(WorldObj* wobj, char* desc) {
    s16 index;

    while (wobj != 0) {
        if (strcmp(desc, wobj->desc) == 0) {
            return wobj;
        }
        index = wobj->childidx;
        if (index >= 0) {
            WorldObj* r = FindWORLDOBJ(&WorldBase[index], desc);
            if (r != 0) {
                return r;
            }
        }
        index = wobj->nextidx;
        if (index >= 0) {
            wobj = &WorldBase[index];
        } else {
            return 0;
        }
    }
    return 0;
}

/* FindWorldObject: find an object by name in the worlds tree. */
WorldObj* FindWorldObject(char* desc) {
    return FindWORLDOBJCopy(WorldBase, desc);
}

/* FindWORLDOBJ: by-name search of `wobj`, its siblings and their subtrees
 * (Xbox/PS2 FindWORLDOBJ(wobj, desc) is this recursive walk, FindWorldObject(desc)
 * the wrapper; GC emits the pair in reverse order). */
WorldObj* FindWORLDOBJ(WorldObj* wobj, char* desc) {
    while (wobj != 0) {
        if (strcmp(desc, wobj->desc) == 0)
            return wobj;
        if (wobj->childidx >= 0) {
            WorldObj* r = FindWORLDOBJ(&WorldBase[wobj->childidx], desc);
            if (r != 0)
                return r;
        }
        if (wobj->nextidx >= 0) {
            wobj = &WorldBase[wobj->nextidx];
        } else {
            return 0;
        }
    }
    return 0;
}

/* InitWorldInfo: fill `winfo` from a loaded world file (header already swapped):
 * offsets become pointers; the tables are byte-swapped only while
 * gWorldInfo.inited is 0 (for both WorldInfos); bounds and grid constants are
 * derived; coltrichecked and animdata are allocated; animation tracks and
 * particle templates are set up. Returns winfo->wobjs. */


WorldObj* InitWorldInfo(WorldInfo* winfo, void* whdr) {
    s32* blob = (s32*)whdr;
    u8* base = (u8*)whdr;
    f32* fblob = (f32*)whdr;
    s32 memstart = mem_count;
    WorldStaticsView* wg = (WorldStaticsView*)WorldDir;
    s32 i;
    s32 k;
    s32 n;
    s32 format;
    f64 inv;
    f32 gsz;

    winfo->wobjs = (struct worldobj*)(base + blob[1]);
    winfo->ctris = (struct coltri*)(base + blob[3]);
    winfo->gridrow = (struct GRIDROW*)(base + blob[8]);
    winfo->grid = (struct GRIDENTRY*)(base + blob[5]);
    winfo->gridobjlist = (char*)(base + blob[7]);
    winfo->iteminfo = (struct iteminfo*)(base + blob[0x13]);
    winfo->iteminst = (struct iteminst*)(base + blob[0x15]);
    winfo->locators = (struct locator*)(base + blob[0x17]);

    if (wg->info.inited == 0) {
        /* world objects */
        for (i = 0; i < blob[0]; i++) {
            WorldObj *wobj = &winfo->wobjs[i];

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
            coltri *tri = &winfo->ctris[i];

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
            GRIDROW *row = &winfo->gridrow[i];

            row->first = sSwapU16(row->first);
            row->last = sSwapU16(row->last);
            row->offset = sSwapU32(row->offset);
        }
        /* grid object index list (halfwords) */
        n = (s32)((u32)(blob[5] - blob[7]) >> 1);
        for (i = 0; i < n; i++) {
            u16* hp = (u16*)winfo->gridobjlist + i;
            *hp = sSwapU16(*hp);
        }
        /* grid entries (words) */
        n = (s32)((u32)(blob[8] - blob[5]) >> 2);
        for (i = 0; i < n; i++) {
            u32* wp = (u32*)winfo->grid + i;
            *wp = sSwapU32(*wp);
        }
        /* item infos; for type -1 the subtype word and then 16 halfwords from
         * item.coltype's offset are swapped */
        for (i = 0; i < blob[0x12]; i++) {
            iteminfo *info = &winfo->iteminfo[i];

            info->type = sSwapU32(info->type);
            if (info->type != -1) {
                info->info.coltype = sSwapU16(info->info.coltype);
                info->info.colflags = sSwapU16(info->info.colflags);
                info->info.value = sSwapU16(info->info.value);
                info->info.armor = sSwapU16(info->info.armor);
                info->info.hitpoints = sSwapU16(info->info.hitpoints);
                info->info.activetype = sSwapU16(info->info.activetype);
                info->info.activeoff = sSwapU16(info->info.activeoff);
                info->info.activeon = sSwapU16(info->info.activeon);
                info->info.radius = sSwapF32(info->info.radius);
                info->info.height = sSwapF32(info->info.height);
                info->info.xdim = sSwapF32(info->info.xdim);
                info->info.zdim = sSwapF32(info->info.zdim);
                info->info.mbflags = sSwapU32(info->info.mbflags);
                info->info.properties = sSwapU32(info->info.properties);
                info->info.subtype = sSwapU32(info->info.subtype);
                *(u32 *)&info->info.atreeheader = sSwapU32(*(u32 *)&info->info.atreeheader);
                for (k = 0; k < 3; k++) {
                    info->info.coloffset[k] = sSwapF32(info->info.coloffset[k]);
                }
            } else {
                info->info.subtype = sSwapU32(info->info.subtype);
                for (k = 0; k < 16; k++) {
                    (&info->info.coltype)[k] = sSwapU16((&info->info.coltype)[k]);
                }
            }
        }
        /* item instances; the layout of params depends on the item type */
        for (i = 0; i < blob[0x14]; i++) {
            iteminst *inst = &winfo->iteminst[i];

            inst->index = sSwapU16(inst->index);
            inst->ctriidx = sSwapU16(inst->ctriidx);
            inst->nctris = sSwapU16(inst->nctris);
            switch (winfo->iteminfo[inst->index].type) {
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
            locator *loc = &winfo->locators[i];

            loc->next = sSwapU16(loc->next);
            for (k = 0; k < 3; k++) {
                loc->pos[k] = sSwapF32(loc->pos[k]);
                loc->pyr[k] = sSwapF32(loc->pyr[k]);
            }
        }
    }

    winfo->nwobjs = blob[0];
    winfo->nctris = blob[2];
    winfo->niteminfos = blob[0x12];
    winfo->niteminsts = blob[0x14];
    winfo->nlocators = blob[0x16];
    winfo->worldmin[0] = fblob[9];
    winfo->worldmin[1] = fblob[10];
    winfo->worldmin[2] = fblob[11];
    winfo->worldmax[0] = fblob[12];
    winfo->worldmax[1] = fblob[13];
    winfo->worldmax[2] = fblob[14];
    winfo->worldsize[0] = winfo->worldmax[0] - winfo->worldmin[0];
    winfo->worldsize[1] = winfo->worldmax[1] - winfo->worldmin[1];
    winfo->worldsize[2] = winfo->worldmax[2] - winfo->worldmin[2];
    for (i = 0; i < 3; i++) {
        winfo->worldcenter[i] =
            (f32)(sWorldHalf * winfo->worldsize[i] + winfo->worldmin[i]);
    }
    winfo->gridsize = fblob[0xF];
    gsz = fblob[0xF];
    if (!sWorldFloatEqual(gsz, sWorldZeroF)) {
        inv = sWorldOne / gsz;
    } else {
        inv = sWorldZero;
    }
    winfo->invgridsize = (f32)inv;
    winfo->gridnumx = blob[0x10];
    winfo->gridnumz = blob[0x11];
    winfo->checknum = 1;
    InitDynobjGrid();
    winfo->coltrichecked = AllocMem(blob[2]);
    for (i = 0; i < blob[2]; i++) {
        winfo->coltrichecked[i] = 0;
    }

    /* worldformat: with all bits of 0xF00BAB00 set, the low byte is the
     * format version; otherwise version 0 */
    if (((u32)blob[0x18] & 0xF00BAB00) == 0xF00BAB00) {
        format = blob[0x18] & 0xFF;
    } else {
        format = 0;
    }

    if (format >= 1 && blob[0x19] != 0) {
        if (wg->info.inited == 0) {
            winfo->animheader = (struct animheader *)SetupAnimHeader((int *)(base + blob[0x19]), 0);
        }
        winfo->worldanims = (struct worldanim*)(base + blob[0x1B]);
        if (wg->info.inited == 0) {
            for (i = 0; i < blob[0x1A]; i++) {
                struct worldanim *wa = &winfo->worldanims[i];

                wa->wobjidx = sSwapU16(wa->wobjidx);
                wa->nframes = sSwapU16(wa->nframes);
                wa->flags = sSwapU16(wa->flags);
                wa->state = sSwapU16(wa->state);
                wa->frame = sSwapF32(wa->frame);
                *(u32 *)&wa->seqinfo = sSwapU32(*(u32 *)&wa->seqinfo);
            }
        }
        winfo->nworldanims = blob[0x1A];
        winfo->animdata = AllocMem(blob[0x1A] * 0xA0);
        if (wg->info.inited == 0) {
            for (i = 0; i < blob[0x1A]; i++) {
                struct animdata *ad = &winfo->animdata[i];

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
        for (i = 0; i < winfo->nworldanims; i++) {
            if (!(winfo->worldanims[i].flags & 0x8000)) {
                winfo->worldanims[i].seqinfo =
                    base + (s32)winfo->worldanims[i].seqinfo;
                winfo->worldanims[i].flags |= 0x8000;
            }
            InitAnimData(&winfo->animdata[i], (u32)winfo->worldanims[i].seqinfo);
            winfo->worldanims[i].state = 0x101;
            winfo->wobjs[winfo->worldanims[i].wobjidx].flags |=
                0x2000000;
        }
    } else {
        winfo->animheader = 0;
        winfo->worldanims = 0;
        winfo->nworldanims = 0;
        winfo->animdata = 0;
    }

    if (format >= 2 && blob[0x1D] != 0) {
        winfo->worldpsys = (struct WORLDPSYS*)(base + blob[0x1D]);
        winfo->nworldpsys = blob[0x1C];
        if (wg->info.inited == 0) {
            for (i = 0; i < blob[0x1C]; i++) {
                AtreeXlatPSys((WORLDPSYS *)((u8*)winfo->worldpsys + i * 0x138));
            }
        }
    } else {
        winfo->worldpsys = 0;
        winfo->nworldpsys = 0;
    }

    winfo->inited = 1;
    bulletproof_printf("---- ALLOC World Data [%dK]\n", (mem_count - memstart) >> 10);
    return winfo->wobjs;
}

/* WorldObjGetAllFlags: the flags of `wobj` and all its parents, ORed. */
u32 WorldObjGetAllFlags(WorldObj* wobj) {
    u32 acc = 0;
    while (wobj != 0) {
        acc |= wobj->flags;
        wobj = wobj->parent;
    }
    return acc;
}

/* NewWorldObject: create the nodes of `wobj`, its siblings and their subtrees
 * (Xbox NewWorldObject(root, wobj, parent) is this walker and CreateWorldNode(wobj,
 * parent) the single-node creator; PS2 sizes 0x140/0x168 agree);
 * flag 0x800 starts the object's particle system; a file nodeptr of 1 or flag
 * 0x80000000 gives the node the model object named by desc. */
void NewWorldObject(WorldObj* root, WorldObj* wobj, void* parent) {
    while (1) {
        if (wobj->flags & 0x800) {
            wobj->nodeptr = CreateWorldNode(wobj, parent);
            if (!(wobj->flags & 0x10000000)) {
                WorldPsysActivate(wobj);
            }
        } else if (wobj->nodeptr == (struct mbnode*)1 ||
                   (wobj->flags & 0x80000000)) {
            wobj->nodeptr = CreateWorldNode(wobj, parent);
            MBOX_SetObject((mbnode *)wobj->nodeptr, (const char *)wobj);
            wobj->flags |= 0x80000000;
        } else {
            wobj->nodeptr = CreateWorldNode(wobj, parent);
        }
        if (wobj->flags & 0x100) {
            wobj->flags &= -59;
        }
        if (wobj->childidx >= 0) {
            NewWorldObject(root, &root[wobj->childidx], wobj);
        }
        if (wobj->nextidx < 0) {
            return;
        }
        wobj = &root[wobj->nextidx];
    }
}

/* WorldPsysDeActivate: if flag 0x00800000 (set by WorldPsysActivate) is set,
 * remove the particle system, clear it and set 0x00400000. */
s32 WorldPsysDeActivate(WorldObj* wobj) {
    if (wobj->flags & 0x00800000) {
        MBRemovePsys((u8 *)wobj->nodeptr);
        wobj->flags &= ~0x00800000;
        wobj->flags |= 0x00400000;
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
    Errorf("Unable to find world psys '%c'", id);
    return -1;
}

/* WorldPsysActivate: unless already active, find the "PSYS<id>" template and
 * start its particle system on the object's node (direction: the negated
 * normal of its first collision triangle, if any). Shows the node. */
s32 WorldPsysActivate(WorldObj* wobj) {
    WorldStaticsView* base = (WorldStaticsView*)WorldDir;
    char* tag;
    s32 i;
    f32 tvec[3];
    f32* posp;
    struct WORLDPSYS** wpsp;

    if (wobj->flags & 0x00800000) {
        goto done;
    }

    tag = strstr((char*)wobj, "PSYS");
    if (tag == NULL) {
        Errorf("World psys: bad name: %s", wobj);
        return 0;
    }

    i = GetWorldPsysIdx((s8)tag[4], base,
                        *(wpsp = &base->info.worldpsys));
    if (i < 0) {
        goto done;
    }

    posp = NULL;
    if (wobj->nctris > 0) {
        f32* norm = base->info.ctris[wobj->ctriidx].norm;

        tvec[0] = (f32)(-1.0 * norm[0]);
        tvec[1] = (f32)(-1.0 * norm[1]);
        tvec[2] = (f32)(-1.0 * norm[2]);
        posp = tvec;
    }
    MBNewWorldPsys(0, wobj->nodeptr,
                   (PsysDescrip *)&(*wpsp)[i],
                   wobj->flags & 0x1000, (char *)wobj, posp);
    wobj->flags &= ~0x00400000;
    wobj->flags |= 0x00800000;

done:
    ((mbnode*)wobj->nodeptr)->flags &= ~2;
    return 1;
}

/* CreateWorldNode: create one object's node at its position, make the position
 * absolute (parent's added) and link the parent. The parent word it replaces
 * (the file's value) is ORed into the node's flags. */
void* CreateWorldNode(WorldObj* wobj, WorldObj* parent) {
    mbnode* node;
    void* p;
    WorldObj* tmp;
    if (parent == 0)
        p = CurWorldRoot;
    else
        p = parent->nodeptr;
    node = (void *)MBNewNode(p, 0, 1);
    node->mat[3][0] = wobj->pos[0];
    node->mat[3][1] = wobj->pos[1];
    node->mat[3][2] = wobj->pos[2];
    if (parent != 0) {
        if (!(wobj->flags & 0x01001000)) {
            if (parent->flags & 0x01001000) {
                Errorf("World obj with dynamic parent");
            }
            wobj->pos[0] = parent->pos[0] + wobj->pos[0];
            wobj->pos[1] = parent->pos[1] + wobj->pos[1];
            wobj->pos[2] = parent->pos[2] + wobj->pos[2];
        }
    }
    tmp = wobj->parent;
    wobj->parent = parent;
    MBTreeSetFlags((mbnode *)node, (u32)tmp, 0);
    if (parent != 0) {
        if (parent->flags & 0x02000000) {
            wobj->flags |= 0x02000000;
        }
    }
    if ((wobj->flags & 1) && !(wobj->flags & 0x1000)) {
        MBTreeSetFlags((mbnode *)node, 4, 0);
    }
    if (wobj->flags & 0x8000) {
        MBTreeSetFlags((mbnode *)node, 1, 0);
    }
    if (wobj->flags & 0x400) {
        MBTreeSetZMod((mbnode *)node, -2, 1);
    }
    return node;
}
