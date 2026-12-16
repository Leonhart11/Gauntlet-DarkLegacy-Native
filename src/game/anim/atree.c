/*
 * game/anim/atree.c -- animation tree (ATREE) construction and playback.
 *
 * 0x80010a4c-0x800137bc. Built with -O4,s -Cpp_exceptions on -inline auto,deferred
 * (deferred code generation emits the functions in reverse source order, so the
 * definitions below run from the highest address to the lowest).
 */
#include "types.h"
#include "game/atree.h"

/* ---- types ---- */

/* special texture-mod record (see g3d/auxanim.c) */
typedef struct TexMod {
    /* 0x00 */ s16 atree;
    /* 0x02 */ s16 seqidx;
    /* 0x04 */ char name[0x20];
    /* 0x24 */ char sourcename[0x20];
    /* 0x44 */ s32 texidx;
    /* 0x48 */ s32 sourceidx;
    /* 0x4C */ s16 nframes;
    /* 0x4E */ s16 startframe;
    /* 0x50 */ s32 rate;
    /* 0x54 */ s32 frame;
} TexMod; /* 0x58 */

/* per-model atree/texmod/psys table */
typedef struct atreelist {
    /* 0x00 */ s16 natrees;
    /* 0x02 */ s16 version;
    /* 0x04 */ struct atreeinfo *atreeinfo;
    /* 0x08 */ s32 ntexmods;
    /* 0x0C */ TexMod *texmods;
    /* 0x10 */ s32 npsys;
    /* 0x14 */ u8 *psys;        /* WORLDPSYS records (0x138 each) */
} atreelist; /* 0x18 */

/* animdata: playback record in the AnimData pool. Xbox: struct animdata (0xA0). */
typedef struct animdata {
    /* 0x00 */ void *seq;
    /* 0x04 */ s32 inuse;          /* Xbox: used */
    /* 0x08 */ s16 pidx;
    /* 0x0A */ s16 nidx;
    /* 0x0C */ s32 keycount;
    /* 0x10 */ f32 ppyr[4];
    /* 0x20 */ f32 npyr[4];
    /* 0x30 */ f32 xpyr[4];
    /* 0x40 */ f32 ppos[4];
    /* 0x50 */ f32 npos[4];
    /* 0x60 */ f32 xpos[4];
    /* 0x70 */ f32 pscale[4];
    /* 0x80 */ f32 nscale[4];
    /* 0x90 */ f32 xscale[4];
} animdata; /* 0xA0 */

/* anode.data when the node is a particle system: the mbnode itself. */
typedef struct AtreePsysNode {
    /* 0x00 */ u8 pad0[0x52];
    /* 0x52 */ char type;          /* mbnode.type (MB_PSYS_NODE = 0xE) */
    /* 0x53 */ u8 pad53[0x21];
    /* 0x74 */ void *parent;       /* mbnode.parent */
} AtreePsysNode;

/* one animation sequence, reached as animinfo.seqheader[n] */
typedef struct atreeseq {
    /* 0x00 */ char name[0x20];
    /* 0x20 */ s16 numframes;
    /* 0x22 */ s16 framerate;
    /* 0x24 */ s16 repeat;
    /* 0x26 */ s16 fixpos;
    /* 0x28 */ s16 ntexmods;
    /* 0x2A */ s16 flags;
    /* 0x2C */ TexMod *texmods;
} atreeseq; /* 0x30 */

/* one serialized node-description record */
typedef struct AtreeNodeDef {
    /* 0x00 */ char name[0x14];
    /* 0x14 */ u8 audioParams[0xC];
    /* 0x20 */ f32 x;
    /* 0x24 */ f32 y;
    /* 0x28 */ f32 z;
    /* 0x2C */ s16 type;
    /* 0x2E */ s16 flags;
    /* 0x30 */ s32 mbflags;
    /* 0x34 */ s32 offset;
    /* 0x38 */ s32 parentidx;
} AtreeNodeDef; /* 0x3C */

typedef struct AtreeVec {
    f32 x, y, z;
} AtreeVec;

/* scene object (mbobject) as far as this file reads it */
typedef struct AtreeObj {
    /* 0x00 */ u8 pad0[0x30];
    /* 0x30 */ AtreeVec pos;
    /* 0x3C */ u8 pad3C[0x30];
} AtreeObj;

#define NODE_OBJ(n) ((AtreeObj *)(n)->obj)

static inline u32 swap32(u32 value) {
    u32 result;
    u8 *src = (u8 *) &value;
    u8 *dst = (u8 *) &result;

    dst[0] = src[3];
    dst[1] = src[2];
    dst[2] = src[1];
    dst[3] = src[0];
    return result;
}

static inline u16 swap16(u16 value) {
    u8 *src = (u8 *) &value;

    return src[0] | (src[1] << 8);
}

static inline f32 swapF32(f32 value) {
    u32 result = swap32(*(u32 *) &value);

    return *(f32 *) &result;
}

typedef struct {
    u32 version;
    u16 preset;
    u8 pad06[2];
    u32 flags;
    u32 flag_enables;
    u32 enables;
    u32 maxp;
    u32 maxdir;
    u32 maxpos;
    u8 pad20[0x10];
    u32 reserved1;
    u32 reserved2;
    f32 e_angle;
    u32 p_texcnt;
    u8 pad40[0x48];
    f32 e_rate_rand;
    f32 p_gravity;
    f32 p_drag;
    f32 p_speed;
    u8 pad98[0x20];
    f32 e_delay;
    f32 p_reserved1b;
    f32 p_reserved1c;
    f32 p_reserved1d;
    u8 padC8[0x60];
    f32 p_reserved8a;
    f32 p_reserved8b;
    f32 p_reserved8c;
    u32 checksum;
} WorldPsysDef;

typedef struct atreeinfo {
    char name[0x20];
    s32 offset;
} atreeinfo; /* 0x24 */

/* ---- external functions ---- */
extern int strcmp(const char *, const char *);
extern int strncmp(const char *, const char *, unsigned long);
extern char *strncpy(char *, const char *, u32);
extern char *strncat(char *, const char *, u32);
extern u32 strlen(const char *);
extern void ErrorPrintf(const char *fmt, ...);
extern void FatalError(const char *, s32);
extern void *AllocMem(s32 size);
extern void DoTexModSub(TexMod *);
extern void InitTexMod(TexMod *, s32);
extern void *MBRemoveNode(void *, s32);
extern void MBNodeSetParent(void *, void *);
extern void MBTreeSetFlags(void *, u32, s32);
extern void MBTreeClearFlags(void *, u32, s32);
extern s32 MBOX_ReallyFindObject(char *, s32, s32, s32);
extern void InitAnimInfo(animinfo *, s32);
extern s32 AnimateTreeFrame(animinfo *, s32, s32, s32, f32);
extern s32 AnimateTree(animinfo *, s32, s32, s32, f32);
extern s32 DoAnimation(void *, animinfo *, s32, s32, void *);
extern void DoObjAnimation(void *, void *, s32, s32);
extern void DoTexModSeqSub(AtreeObj *, TexMod *, s32);
extern void WorldVector(AtreeVec *, AtreeVec *, AtreeObj *);

/* ---- external data ---- */
extern s32 gErrorCode;

/* ---- data ---- */
/* saved per-list state: natreelists[8], then AtreeNodeList[8], then AnimDataList[8] */
s32 atreelist_save[24] = {0};

/* bss is laid out in reverse order of definition, sbss likewise */

void *whichatree[24];
char atree_scroll[24][0x10];
s32 atree_handles[24];

s32 natreelists;
s32 AnimDataPeak;
s32 AtreeNodePeak;
s32 AnimDataMax;
animdata *AnimDataList;
s32 AnimDataFirstFree;
s32 AnimDataNum;
s32 AnodeMax;
anode *AtreeNodeList;
s32 AtreeNodeFirstFree;
s32 AtreeNumNodes;

/* ---- intra-TU functions ---- */
void AtreeSetEmpty(void);
anode *AtreeNodeLastSibling(anode *node);
anode *AtreeNodePrevNode(anode *node, anode *first);
void AtreeRemovePsysSub(anode *node);
void AtreeRemoveNodeChild(anode *node);
void AtreeRemoveNodeSub(anode *node);
anode *AtreeRemoveNode(anode *node, s32 freeChildren, anode *head);
anode *AtreeInitSub(AtreeDefinition *definition, atree *tree, char *objectPrefix, s32 treeFlags, s32 reportError);
void AtreeNodeInit(anode *inst, anode *parent, char *name, s32 *bases, AtreeNodeDef *def, s32 arg5);
void AtreeNodeInsert(anode *node, anode *parent, anode *sibling);
anode *AtreeNewNode(s32 count);
animdata *AnimDataNodeNew(void);
void AnimateNode(anode *node, animinfo *anim, s32 arg2);
s32 DoAnimateTree(atree *tree, s32 seq, s32 first, s32 last, s32 recurse, f32 time);

animdata *AnimDataNodeNew(void) {
    s32 i;

    for (i = AnimDataFirstFree; i < AnimDataNum; i++) {
        if (*(s32 *)((u8 *)AnimDataList + i * sizeof(animdata) + 4) == 0) {
            break;
        }
    }
    if (i >= AnimDataNum) {
        if (AnimDataNum >= AnimDataMax) {
            gErrorCode = 0xFFFF00;
            FatalError("Too Many AnimDataNodes", 0x804060);
        }
        AnimDataNum++;
        if (AnimDataNum > AnimDataPeak) {
            AnimDataPeak = AnimDataNum;
        }
    }
    AnimDataFirstFree = i + 1;
    AnimDataList[i].inuse = 1;
    return &AnimDataList[i];
}

extern void InitAnimData(void *, s32);
extern void *AudioSetListenerPos(void *, s32, void *);
extern void *MBOX_NewObject(s32, s32, s32, s32);
extern void *MBNewObject(s32, s32, s32, s32);

void AtreeNodeInit(anode *inst, anode *parent, char *name, s32 *bases, AtreeNodeDef *def, s32 arg5) {
    s32 off;
    s32 res;

    if ((def->flags & 1) || *name == '\0') {
        inst->obj = MBOX_NewObject(0, 0, parent != NULL ? (s32)parent->obj : 0, 0);
        if (def == NULL || def->type != 2) {
            MBTreeSetFlags(inst->obj, 1, 0);
        }
    } else {
        res = MBOX_ReallyFindObject(name, arg5, arg5, 1);
        inst->obj = MBNewObject(res, 0, parent != NULL ? (s32)parent->obj : 0, 0);
    }
    if (inst->obj == NULL) {
        gErrorCode = 0xFFFF00;
        FatalError("AtreeNodeInit: MBNewObject return 0 (too many nodes)", 0x804060);
    }
    MBTreeSetFlags(inst->obj, def->mbflags, 0);
    if (def != NULL) {
        inst->type = def->type;
        off = def->offset;
        switch (def->type) {
        case 1:
            if (off >= 0) {
                *(s32 *)&inst->frame = bases[1] + off;
                inst->anim = AnimDataNodeNew();
            } else {
                *(s32 *)&inst->frame = 0;
                inst->anim = 0;
            }
            InitAnimData(inst->anim, *(s32 *)&inst->frame);
            break;
        case 2:
            *(s32 *)&inst->frame = off >= 0 ? bases[2] + off : 0;
            inst->anim = (void *)*(s32 *)&inst->frame;
            break;
        case 3:
            *(s32 *)&inst->frame = bases[0] + off;
            inst->anim = (void *)*(s32 *)&inst->frame;
            break;
        case 4:
            *(s32 *)&inst->frame = bases[0] + off;
            inst->anim = AudioSetListenerPos(inst->obj, *(s32 *)&inst->frame, def->audioParams);
            break;
        default:
            *(s32 *)&inst->frame = 0;
            break;
        }
        inst->x = def->x;
        inst->y = def->y;
        inst->z = def->z;
    } else {
        inst->type = 0;
        *(s32 *)&inst->frame = 0;
        inst->x = 0.0f;
        inst->y = 0.0f;
        inst->z = 0.0f;
    }
    NODE_OBJ(inst)->pos.x = inst->x;
    NODE_OBJ(inst)->pos.y = inst->y;
    NODE_OBJ(inst)->pos.z = inst->z;
    inst->parent = parent;
    inst->child = NULL;
    inst->next = NULL;
}

anode *AtreeNewNode(s32 count) {
    s32 start;
    s32 end;
    anode *base;
    s32 found;
    s32 i;

    if (count < 1) {
        return NULL;
    }
    start = AtreeNodeFirstFree;
    end = AtreeNumNodes;
    base = AtreeNodeList;
    found = start;
    for (i = start; i < end; i++) {
        if (*(s32 *)((u8 *)base + i * sizeof(anode) + 0x20) != -1) {
            found = i + 1;
        } else if (i + 1 - found >= count) {
            break;
        }
    }
    if (found + count > AnodeMax) {
        ErrorPrintf("Attempt to add > %d Atree nodes", i + count);
        return NULL;
    }
    if (found + count >= end) {
        AtreeNumNodes = found + count;
        if (found + count > AtreeNodePeak) {
            AtreeNodePeak = found + count;
        }
    }
    if (found == start) {
        AtreeNodeFirstFree += count;
    }
    return &base[found];
}

anode *AtreeNodePrevNode(anode *node, anode *first) {
    anode *p;
    anode *next;

    if (node->parent == NULL) {
        for (p = first; p != NULL && p->next != NULL; p = p->next) {
            if (p->next == node) {
                return p;
            }
        }
        return NULL;
    }
    next = node->parent->child;
    p = next;
    if (next == node) {
        return NULL;
    }
    while ((next = p->next) != node) {
        p = next;
    }
    return p;
}

/* needs #pragma dont_inline on: stops AtreeNodeSetParent from inlining AtreeNodeLastSibling and AtreeInitSub from inlining AtreeNodeInsert (which would also emit an out-of-line lastSibling) ; no pragma-free source found */
#pragma dont_inline on
anode *AtreeNodeLastSibling(anode *node) {
    anode *last;
    anode *p;

    last = node;
    for (p = node->next; p != NULL && p != node; p = p->next) {
        last = p;
    }
    return last;
}

static inline anode *lastSibling(anode *node) {
    anode *last;
    anode *p;

    last = node;
    for (p = node->next; p != NULL && p != node; p = p->next) {
        last = p;
    }
    return last;
}

void AtreeNodeInsert(anode *node, anode *parent, anode *sibling) {
    anode *child;

    node->parent = parent;
    if (parent == NULL) {
        if (sibling != NULL) {
            lastSibling(sibling)->next = node;
        }
    } else {
        child = parent->child;
        if (child == NULL) {
            parent->child = node;
        } else {
            lastSibling(child)->next = node;
        }
    }
}
#pragma dont_inline reset

anode *AtreeInitSub(AtreeDefinition *definition, atree *tree, char *objectPrefix, s32 treeFlags, s32 reportError) {
    s32 rootIndex;
    anode *nodes;
    s32 i;
    anode *root;
    anode *node;
    anode *parent;
    AtreeNodeDef *nodeDefinition;
    s32 *bases;
    s32 objectIndex;
    s32 object;
    char name[16];

    rootIndex = -1;
    root = NULL;
    objectIndex = definition->objectIndex;

    if (definition->nodeCount > 0x200) {
        gErrorCode = 0xFFFF00;
        FatalError("> MAX NODES IN ATREE", 0x804060);
    }

    bases = (s32 *)&tree->animinfo;
    bases[1] = (s32)definition->animheader;
    bases[2] = (s32)definition->oanimheader;
    bases[0] = (s32)definition->seqheader;
    ((animinfo *)bases)->numseqs = (s16)definition->sequenceCount;
    InitAnimInfo(&tree->animinfo, 0);

    nodes = AtreeNewNode(definition->nodeCount);
    if (nodes == NULL) {
        if (reportError != 0) {
            gErrorCode = 0xFFFF00;
            FatalError("ERROR ADDING NEW ANODES", 0x804060);
        } else {
            return NULL;
        }
    }

    i = 0;
    while (i < definition->nodeCount) {
        node = &nodes[i];
        nodeDefinition = &definition->nodes[i];

        if (nodeDefinition->parentidx >= i) {
            FatalError("NODE HAS PARENT > NODE", 0x804060);
        }

        if (nodeDefinition->parentidx >= 0) {
            if (root == NULL) {
                FatalError("NODE HAS PARENT BEFORE ROOT", 0x804060);
            }
            parent = &nodes[nodeDefinition->parentidx];
        } else {
            parent = NULL;
        }

        if (nodeDefinition->name[0] != '\0') {
            object = -1;
            if (objectPrefix != NULL) {
                strncpy(name, objectPrefix, 15);
                strncat(name, nodeDefinition->name, 15 - strlen(objectPrefix));
                object = MBOX_ReallyFindObject(name, objectIndex, objectIndex, -1);
            }
            if (object < 0) {
                strncpy(name, definition->objectPrefix, 15);
                strncat(name, nodeDefinition->name, 15 - strlen(definition->objectPrefix));
            }
            name[15] = '\0';
        } else {
            name[0] = '\0';
        }

        if (node != NULL) {
            AtreeNodeInit(node, parent, name, bases, nodeDefinition, objectIndex);
            AtreeNodeInsert(node, parent, root);
        }

        if (strcmp(nodeDefinition->name, "DUMMY") == 0) {
            MBTreeSetFlags(node->obj, 1, 0);
        }
        MBTreeSetFlags(node->obj, treeFlags, 0);

        if (parent == NULL) {
            if (root == NULL) {
                rootIndex = i;
                root = node;
            } else {
                ErrorPrintf("ATREE: %s HAS MULTIPLE ROOTS: %d AND %d", name, i, rootIndex);
            }
        }

        i++;
    }

    tree->nanodes = definition->nodeCount;
    tree->anodeinfo = (struct anodeinfo *)definition->nodes;
    tree->firstanode = nodes;
    if (root == NULL) {
        FatalError("ATREE HAS NO ROOT", 0x804060);
    }
    return root;
}

anode *AtreeInit(AtreeDefinition *arg0, atree *arg1, char *arg2, s32 arg3) {
    return AtreeInitSub(arg0, arg1, arg2, arg3, 1);
}


typedef struct {
    u8 pad00[0x20];
    u16 numframes;
    u16 framerate;
    u16 repeat;
    u16 fixpos;
    u16 ntexmods;
    u16 flags;
    u32 texmods;
} atreeseq_file;

typedef struct {
    u32 oanims;
    u32 numoanims;
} objanimheader;

typedef struct {
    atreeseq_file *seq;
    u32 animheader;
    objanimheader *oanimheader;
    AtreeNodeDef *nodeinfo;
    s32 numnodes;
    s32 numseqs;
    u8 pad18[0x1E];
    u16 model;
} atreeheader;

static inline void LinkSub_8001267C(atreeheader *sub, TexMod *base, s16 id) {
    s32 i;
    s32 count = sub->numseqs;
    atreeseq_file *e = sub->seq;

    for (i = 0; i < count; i++) {
        e[i].texmods = (u32) &base[e[i].texmods];
    }
    sub->model = id;
}

void AtreeXlatPSys(WorldPsysDef *p);
u32 SetupAnimHeader(u32 base, void *dst);
void InitOAnimList(void *hdr, s32 arg1);

s32 SetupAtreeList(atreelist *hdr, s32 arg1, s32 slot) {
    s32 k;
    s32 off;
    s32 i;
    atreeheader *sub;
    s32 j;

    hdr->natrees = swap16(hdr->natrees);
    hdr->version = swap16(hdr->version);
    hdr->atreeinfo = (atreeinfo *) swap32((u32) hdr->atreeinfo);
    hdr->ntexmods = swap32(hdr->ntexmods);
    hdr->texmods = (TexMod *) swap32((u32) hdr->texmods);
    if (hdr->version >= 8) {
        hdr->npsys = swap32(hdr->npsys);
        hdr->psys = (u8 *) swap32((u32) hdr->psys);
    }
    if (hdr->version & 0x8000) {
        return hdr->version & 0x7FFF;
    }
    if (hdr->atreeinfo != NULL) {
        hdr->atreeinfo = (atreeinfo *) ((u8 *) hdr + (u32) hdr->atreeinfo);
        for (k = 0; k < hdr->natrees; k++) {
            atreeinfo *e = &hdr->atreeinfo[k];

            e->offset = swap32(e->offset);
        }
    }
    if (hdr->texmods != NULL) {
        hdr->texmods = (TexMod *) ((u8 *) hdr + (u32) hdr->texmods);
        for (k = 0; k < hdr->ntexmods; k++) {
            TexMod *e = &hdr->texmods[k];

            e->atree = swap16(e->atree);
            e->seqidx = swap16(e->seqidx);
            e->texidx = swap32(e->texidx);
            e->sourceidx = swap32(e->sourceidx);
            e->nframes = swap16(e->nframes);
            e->startframe = swap16(e->startframe);
            e->rate = swap32(e->rate);
            e->frame = swap32(e->frame);
        }
    }
    if (hdr->version >= 8 && hdr->psys != NULL) {
        hdr->psys = (u8 *) hdr + (u32) hdr->psys;
        for (k = 0; k < hdr->npsys; k++) {
            AtreeXlatPSys((WorldPsysDef *)(hdr->psys + k * 0x138));
        }
    }
    for (i = 0, off = 0; i < hdr->natrees; i++, off += sizeof(atreeinfo)) {
        sub = (atreeheader *) ((u8 *) hdr + ((atreeinfo *) ((u8 *) hdr->atreeinfo + off))->offset);
        sub->seq = (atreeseq_file *) swap32((u32) sub->seq);
        sub->animheader = swap32(sub->animheader);
        sub->oanimheader = (objanimheader *) swap32((u32) sub->oanimheader);
        sub->nodeinfo = (AtreeNodeDef *) swap32((u32) sub->nodeinfo);
        sub->numnodes = swap32(sub->numnodes);
        sub->numseqs = swap32(sub->numseqs);
        sub->model = swap16(sub->model);
        sub->seq = (atreeseq_file *) ((u8 *) sub + (u32) sub->seq);
        sub->nodeinfo = (AtreeNodeDef *) ((u8 *) sub + (u32) sub->nodeinfo);
        for (j = 0; j < sub->numseqs; j++) {
            atreeseq_file *e = &sub->seq[j];

            e->numframes = swap16(e->numframes);
            e->framerate = swap16(e->framerate);
            e->repeat = swap16(e->repeat);
            e->fixpos = swap16(e->fixpos);
            e->ntexmods = swap16(e->ntexmods);
            e->flags = swap16(e->flags);
            e->texmods = swap32(e->texmods);
        }
        for (j = 0; j < sub->numnodes; j++) {
            AtreeNodeDef *e = &sub->nodeinfo[j];

            e->x = swapF32(e->x);
            e->y = swapF32(e->y);
            e->z = swapF32(e->z);
            e->type = swap16(e->type);
            e->flags = swap16(e->flags);
            e->mbflags = swap32(e->mbflags);
            e->offset = swap32(e->offset);
            e->parentidx = swap32(e->parentidx);
        }
        if (sub->animheader != 0) {
            sub->animheader = SetupAnimHeader((u32) sub + sub->animheader, NULL);
        }
        if (sub->oanimheader != NULL) {
            sub->oanimheader = (objanimheader *) ((u8 *) sub + (u32) sub->oanimheader);
            sub->oanimheader->oanims = swap32(sub->oanimheader->oanims);
            sub->oanimheader->numoanims = swap32(sub->oanimheader->numoanims);
        }
        InitOAnimList(sub->oanimheader, arg1);
        LinkSub_8001267C(sub, hdr->texmods, arg1);
    }
    if (slot < 0) {
        if (natreelists < 24) {
            slot = natreelists++;
        } else {
            gErrorCode = 0xFFFF80;
            FatalError("Too many Atrees\n", 0x804060);
        }
    }
    whichatree[slot] = hdr;
    atree_scroll[slot][0] = 0;
    atree_handles[slot] = arg1;
    hdr->version = slot | 0x8000;
    return slot;
}

void AtreeXlatPSys(WorldPsysDef *p) {
    s32 i;
    u8 *b;

    p->version = swap32(p->version);
    p->preset = swap16(p->preset);
    p->flags = swap32(p->flags);
    p->flag_enables = swap32(p->flag_enables);
    p->enables = swap32(p->enables);
    p->maxp = swap32(p->maxp);
    p->maxdir = swap32(p->maxdir);
    p->maxpos = swap32(p->maxpos);
    p->reserved1 = swap32(p->reserved1);
    p->reserved2 = swap32(p->reserved2);
    p->e_angle = swapF32(p->e_angle);
    p->p_texcnt = swap32(p->p_texcnt);
    p->e_rate_rand = swapF32(p->e_rate_rand);
    p->p_gravity = swapF32(p->p_gravity);
    p->p_drag = swapF32(p->p_drag);
    p->p_speed = swapF32(p->p_speed);
    p->e_delay = swapF32(p->e_delay);
    p->p_reserved1b = swapF32(p->p_reserved1b);
    p->p_reserved1c = swapF32(p->p_reserved1c);
    p->p_reserved1d = swapF32(p->p_reserved1d);
    p->p_reserved8a = swapF32(p->p_reserved8a);
    p->p_reserved8b = swapF32(p->p_reserved8b);
    p->p_reserved8c = swapF32(p->p_reserved8c);
    p->checksum = swap32(p->checksum);
    b = (u8 *) p;
    for (i = 0; i < 2; i++) {
        *(f32 *) (b + i * 4 + 0x20) = swapF32(*(f32 *) (b + i * 4 + 0x20));
        *(f32 *) (b + i * 4 + 0x28) = swapF32(*(f32 *) (b + i * 4 + 0x28));
    }
    for (i = 0; i < 3; i++) {
        *(f32 *) (b + i * 4 + 0x60) = swapF32(*(f32 *) (b + i * 4 + 0x60));
        *(f32 *) (b + i * 4 + 0x6C) = swapF32(*(f32 *) (b + i * 4 + 0x6C));
    }
    for (i = 0; i < 4; i++) {
        *(f32 *) (b + i * 4 + 0xA8) = swapF32(*(f32 *) (b + i * 4 + 0xA8));
        *(u32 *) (b + i * 4 + 0x98) = swap32(*(u32 *) (b + i * 4 + 0x98));
        *(f32 *) (b + i * 4 + 0x78) = swapF32(*(f32 *) (b + i * 4 + 0x78));
        *(f32 *) (b + i * 4 + 0xC8) = swapF32(*(f32 *) (b + i * 4 + 0xC8));
        *(f32 *) (b + i * 4 + 0xD8) = swapF32(*(f32 *) (b + i * 4 + 0xD8));
        *(f32 *) (b + i * 4 + 0xE8) = swapF32(*(f32 *) (b + i * 4 + 0xE8));
        *(f32 *) (b + i * 4 + 0xF8) = swapF32(*(f32 *) (b + i * 4 + 0xF8));
        *(f32 *) (b + i * 4 + 0x108) = swapF32(*(f32 *) (b + i * 4 + 0x108));
        *(f32 *) (b + i * 4 + 0x118) = swapF32(*(f32 *) (b + i * 4 + 0x118));
    }
}

u8 *AtreeMatch(u8 *arg0, void *arg1, s32 arg2) {
    s32 i;
    atreeinfo *base;

    if (arg0 == NULL) {
        FatalError("AtreeMatch with NULL atree", 0x804060);
    }
    base = *(atreeinfo **)(arg0 + 4);
    for (i = 0; i < *(s16 *)arg0; i++) {
        if (strcmp(arg1, base[i].name) == 0) {
            return arg0 + base[i].offset;
        }
    }
    if (arg2 != 0) {
        ErrorPrintf("No AtreeMatch: %s", arg1);
    }
    return NULL;
}

static inline u8 *entry_at(u8 *arg0, s32 idx) {
    atreeinfo *base = *(atreeinfo **)(arg0 + 4);

    return arg0 + base[idx].offset;
}

static inline u8 *first_entry(u8 *arg0) {
    return entry_at(arg0, 0);
}

anode *AtreeListInit(u8 *arg0, void *arg1, atree *arg2, char *arg3, s32 arg4) {
    s32 i;
    u8 *p;

    for (i = 0; i < natreelists; i++) {
        if (whichatree[i] == arg0) {
            strncpy(atree_scroll[i], arg3, 0x10);
        }
    }
    if (arg1 != NULL) {
        p = AtreeMatch(arg0, arg1, 1);
        if (p == NULL) {
            return NULL;
        }
        return AtreeInitSub((AtreeDefinition *)p, arg2, arg3, arg4, 1);
    }
    return AtreeInitSub((AtreeDefinition *)first_entry(arg0), arg2, arg3, arg4, 1);
}

s32 AtreeModel(void *arg0) {
    s32 i;

    for (i = 0; i < natreelists; i++) {
        if (whichatree[i] == arg0) {
            return atree_handles[i];
        }
    }
    return -1;
}

void AtreeRemoveNodeSub(anode *arg0) {
    s32 idx;
    animdata *p;

    if (arg0->obj != NULL) {
        switch (arg0->type) {
        case 1:
            p = arg0->anim;
            p->inuse = 0;
            idx = p - AnimDataList;
            if (idx >= 0 && idx < AnimDataFirstFree) {
                AnimDataFirstFree = idx;
            }
            break;
        case 4:
            if (arg0->anim != NULL && ((AtreePsysNode *)arg0->anim)->parent == arg0->obj && ((AtreePsysNode *)arg0->anim)->type == 0xE) {
                MBRemoveNode(arg0->anim, 0);
            }
            break;
        }
        MBRemoveNode(arg0->obj, 0);
        arg0->obj = NULL;
    }
    arg0->type = -1;
    arg0->anim = NULL;
    idx = arg0 - AtreeNodeList;
    if (idx >= 0 && idx < AtreeNodeFirstFree) {
        AtreeNodeFirstFree = idx;
    }
}

void AtreeRemoveNodeChild(anode *node) {
    while (node != NULL) {
        if (node->child != NULL) {
            AtreeRemoveNodeChild(node->child);
        }
        AtreeRemoveNodeSub(node);
        node = node->next;
    }
}

static inline void anode_FreeList(anode *node) {
    while (node != NULL) {
        if (node->child != NULL) {
            AtreeRemoveNodeChild(node->child);
        }
        AtreeRemoveNodeSub(node);
        node = node->next;
    }
}

static inline void anode_FreeTree(anode *node) {
    while (node != NULL) {
        if (node->child != NULL) {
            anode_FreeList(node->child);
        }
        AtreeRemoveNodeSub(node);
        node = node->next;
    }
}

static inline anode *anode_LastSibling(anode *first) {
    anode *prev = first;
    anode *it = first->next;

    while (it != NULL && it != first) {
        prev = it;
        it = it->next;
    }
    return prev;
}

anode *AtreeRemoveNode(anode *node, s32 freeChildren, anode *head) {
    anode *p;
    anode *prev;

    if (node == NULL) {
        return head;
    }
    if (freeChildren != 0) {
        anode_FreeTree(node->child);
    }
    p = node->parent;
    if (p != NULL && p->child == node) {
        if (freeChildren != 0 || node->child == NULL) {
            p->child = node->next;
        } else {
            p->child = node->child;
            node->child->parent = p;
            anode_LastSibling(node->child)->next = node->next;
        }
    } else if (node == head) {
        if (freeChildren != 0 || node->child == NULL) {
            head = node->next;
        } else {
            head = node->child;
            head->parent = NULL;
            anode_LastSibling(node->child)->next = node->next;
        }
    } else {
        prev = AtreeNodePrevNode(node, head);
        if (prev != NULL) {
            if (freeChildren != 0 || node->child == NULL) {
                prev->next = node->next;
            } else {
                prev->next = node->child;
                node->child->parent = prev->parent;
                anode_LastSibling(node->child)->next = node->next;
            }
        }
    }
    AtreeRemoveNodeSub(node);
    return head;
}

void AtreeRemovePsysSub(anode *node) {
    for (; node != NULL; node = node->next) {
        AtreeRemovePsysSub(node->child);
        if (node->type == 4 && node->anim != NULL) {
            node->anim = MBRemoveNode(node->anim, 0);
        }
    }
}

void AtreeKillPsys(atree *arg0) {
    AtreeRemovePsysSub(arg0->root);
}

void AtreeNodeSetParent(anode *node, anode *parent, anode *first, s32 arg3) {
    anode *old = node->parent;
    anode *prev;

    if (old != NULL && old == parent) {
        return;
    }
    if (old != NULL && old->child == node) {
        old->child = node->next;
    } else {
        prev = AtreeNodePrevNode(node, first);
        prev->next = node->next;
    }
    node->next = NULL;
    node->parent = parent;
    if (parent != NULL) {
        if (parent->child == NULL) {
            parent->child = node;
        } else {
            AtreeNodeLastSibling(parent->child)->next = node;
        }
    }
    if (arg3 != 0 && node->obj != NULL) {
        MBNodeSetParent(node->obj, parent->obj);
    }
}

void AtreeDelete(anode **arg0) {
    anode *head;
    anode *next;
    anode *node;

    head = node = *arg0;
    while (node != NULL) {
        next = node->next;
        head = AtreeRemoveNode(node, 1, head);
        node = next;
    }
    *arg0 = NULL;
}

anode *AtreeFindMbidxNode(anode *node, u32 key) {
    anode *found;

    if (node == NULL) {
        return NULL;
    }
    while (node != NULL) {
        if (node->obj != NULL && *(u32 *)((u8 *)node->obj + 0x6C) == key) {
            return node;
        }
        if (node->child != NULL) {
            found = AtreeFindMbidxNode(node->child, key);
            if (found != NULL) {
                return found;
            }
        }
        node = node->next;
    }
    return NULL;
}

void AnimateNode(anode *node, animinfo *anim, s32 arg2) {
    s32 frame;
    s32 ret;

    if (*(s16 *)((u8 *)anim->seqheader + anim->animseq * 0x30 + 0x2A) & 1) {
        frame = anim->numframes - (s32)(0.5 + anim->frame) - 1;
    } else {
        frame = (s32)(0.5 + anim->frame);
    }
    while (node != NULL) {
        switch (node->type) {
        case 1:
            if (arg2 != 0) {
                ret = DoAnimation(node->anim, anim, (s32)node->obj, (s32)node->obj + 0x40, &node->x);
            } else {
                ret = DoAnimation(node->anim, anim, 0, 0, NULL);
            }
            if (ret & 0x700) {
                MBTreeSetFlags(node->obj, 8, 0);
            } else {
                MBTreeClearFlags(node->obj, 8, 0);
            }
            break;
        case 2:
            DoObjAnimation(node->anim, node->obj, anim->animseq, frame);
            break;
        case 3: {
            void *el = node->anim;
            DoTexModSeqSub(NODE_OBJ(node), el, frame);
            break;
        }
        case 4:
            if (anim->flags & 4) {
                if (anim->animseq == 0) {
                    MBTreeSetFlags(node->obj, 0x200000, 1);
                } else {
                    MBTreeClearFlags(node->obj, 0x200000, 1);
                }
            }
            break;
        }
        if (node->child != NULL) {
            AnimateNode(node->child, anim, arg2);
        }
        node = node->next;
    }
}

static inline void fn_80011134_applyRootMotion(anode *owner) {
    AtreeVec v;
    anode *node = owner->child;

    if (node != NULL) {
        WorldVector(&NODE_OBJ(node)->pos, &v, NODE_OBJ(owner));
        v.y = 0.0f;
        NODE_OBJ(owner)->pos.x = NODE_OBJ(owner)->pos.x + v.x;
        NODE_OBJ(owner)->pos.y = NODE_OBJ(owner)->pos.y + v.y;
        NODE_OBJ(owner)->pos.z = NODE_OBJ(owner)->pos.z + v.z;
        NODE_OBJ(node)->pos.x = 0.0f;
        NODE_OBJ(node)->pos.z = 0.0f;
        if (node->type == 1) {
            ((animdata *)node->anim)->ppos[0] = 0.0f;
            ((animdata *)node->anim)->ppos[2] = 0.0f;
            ((animdata *)node->anim)->xpos[0] = 0.0f;
            ((animdata *)node->anim)->xpos[2] = 0.0f;
        }
    }
}

static inline void fn_80011134_seqTexMods(AtreeObj *context, atreeseq *seq, s32 frame) {
    s32 i;
    TexMod *texmod;
    s32 period;

    for (i = 0; i < seq->ntexmods; i++) {
        texmod = &seq->texmods[i];
        period = texmod->nframes * texmod->rate;
        if (frame > period && seq->repeat != 0 && period > 1) {
            frame %= period;
        }
        DoTexModSeqSub(context, texmod, frame);
    }
}

s32 DoAnimateTree(atree *arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, f32 arg5) {
    atreeseq *entry;
    s32 result;
    animinfo *anim = &arg0->animinfo;
    anode *owner = arg0->root;
    s32 frame;

    if (arg0 == NULL || arg0->root == NULL || anim == NULL) {
        return 0;
    }
    result = AnimateTree(anim, arg1, arg2, arg3, arg5);
    if (result & 8) {
        fn_80011134_applyRootMotion(owner);
        anim->setpanim = 1;
    }
    if (arg4 > 0 && anim->seqheader != NULL) {
        entry = &anim->seqheader[anim->animseq];
        if (entry->flags & 1) {
            frame = anim->numframes - (s32)(0.5 + anim->frame) - 1;
        } else {
            frame = (s32)(0.5 + anim->frame);
        }
        fn_80011134_seqTexMods(NODE_OBJ(owner), entry, frame);
        AnimateNode(owner, anim, arg4);
    }
    return result;
}

void AnimateATree(atree *arg0, s32 arg1, s32 arg2) {
    DoAnimateTree(arg0, arg1, 0, arg2, 1, 0.0f);
}

static inline void applyEntry(AtreeObj *obj, atreeseq *e, s32 frame) {
    s32 i;
    for (i = 0; i < e->ntexmods; i++) {
        TexMod *el = &e->texmods[i];
        s32 n = el->nframes * el->rate;
        if (frame > n && e->repeat != 0 && n > 1) {
            frame %= n;
        }
        DoTexModSeqSub(obj, el, frame);
    }
}
s32 DoAnimateTreeFrame(atree *arg0, s32 arg1, s32 arg2, s32 arg3) {
    animinfo *anim = &arg0->animinfo;
    anode *owner = arg0->root;
    s32 ret = AnimateTreeFrame(anim, arg1, arg2, arg2, 0.0f);

    if (arg3 > 0) {
        if (anim->seqheader != NULL) {
            applyEntry(NODE_OBJ(owner), &anim->seqheader[arg1], arg2);
        }
        AnimateNode(owner, anim, arg3);
    }
    return ret;
}

/* needs #pragma dont_inline on: stops AtreeInitLists from inlining AtreeSetEmpty (49 -> 76 instructions) ; no pragma-free source found */
#pragma dont_inline on
void AtreeSetEmpty(void) {
    s32 i;

    if (AtreeNodeList != NULL) {
        for (i = 0; i < AnodeMax; i++) {
            *(s32 *)((u8 *)AtreeNodeList + i * sizeof(anode) + 0x20) = -1;
        }
    }
    if (AnimDataList != NULL) {
        for (i = 0; i < AnimDataMax; i++) {
            *(s32 *)((u8 *)AnimDataList + i * sizeof(animdata) + 4) = 0;
        }
    }
}
#pragma dont_inline reset

static inline void AtreeSetEmptyInline(void) {
    s32 i;

    if (AtreeNodeList != NULL) {
        for (i = 0; i < AnodeMax; i++) {
            *(s32 *)((u8 *)AtreeNodeList + i * sizeof(anode) + 0x20) = -1;
        }
    }
    if (AnimDataList != NULL) {
        for (i = 0; i < AnimDataMax; i++) {
            *(s32 *)((u8 *)AnimDataList + i * sizeof(animdata) + 4) = 0;
        }
    }
}

void AtreeAlloc(s32 arg0, s32 arg1) {
    if (AtreeNodeList == NULL) {
        if (arg0 < 0) {
            arg0 = 0xE00;
        }
        AnodeMax = arg0;
        AtreeNodeList = AllocMem(arg0 * sizeof(anode));
    }
    if (AnimDataList == NULL) {
        if (arg1 < 0) {
            arg1 = 0xC00;
        }
        AnimDataMax = arg1;
        AnimDataList = AllocMem(arg1 * sizeof(animdata));
    }
    AtreeSetEmptyInline();
}

void AtreeListLock(s32 idx) {
    s32 *p = atreelist_save;

    p[idx] = natreelists;
    p[idx + 8] = (s32)AtreeNodeList;
    p[idx + 16] = (s32)AnimDataList;
}

void AtreeInitLists(s32 arg0) {
    s32 i;

    natreelists = atreelist_save[arg0];
    for (i = natreelists; i < 24; i++) {
        whichatree[i] = 0;
    }
    AtreeNumNodes = 0;
    AtreeNodeFirstFree = 0;
    AtreeNodeList = (anode *)atreelist_save[arg0 + 8];
    AnimDataNum = 0;
    AnimDataFirstFree = 0;
    AnimDataList = (animdata *)atreelist_save[arg0 + 16];
    AtreeSetEmpty();
}

s32 AtreeFindSeq(u8 *arg0, void *arg1) {
    s32 off;
    s32 i;
    u8 *p;
    u8 *base;

    p = arg0 + 4;
    i = 0;
    off = 0;
    base = *(u8 **)p;
    for (; i < *(s16 *)(p + 0xC); i++, off += 0x30) {
        if (strcmp((char *)(base + off), (char *)arg1) == 0) {
            return i;
        }
    }
    return -1;
}

s32 AtreeHeaderFindSeq(s32 *arg0, void *arg1) {
    s32 off;
    s32 i;
    u8 *base;

    i = 0;
    off = 0;
    base = (u8 *)arg0[0];
    for (; i < arg0[5]; i++, off += 0x30) {
        if (strcmp((char *)(base + off), (char *)arg1) == 0) {
            return i;
        }
    }
    return -1;
}

s32 AtreeFindNodeIdx(char *arg0, s32 arg1, char *arg2, s32 arg3) {
    s32 off;
    s32 i;

    if (arg2 == NULL || *arg2 == 0) {
        return -1;
    }
    for (i = 0, off = 0; i < arg1; i++, off += 0x3C) {
        if (strncmp(arg0 + off, arg2, arg3 - 1) == 0) {
            return i;
        }
    }
    ErrorPrintf("AtreeFindNodeIdx can not find node %s", arg2);
    return -1;
}

static inline s32 findName(char *names, s32 count, char *name, s32 len) {
    s32 i;
    s32 off;

    if (name == NULL || *name == 0) {
        return -1;
    }
    for (i = 0, off = 0; i < count; i++, off += 0x3C) {
        if (strncmp(names + off, name, len - 1) == 0) {
            return i;
        }
    }
    ErrorPrintf("AtreeFindNodeIdx can not find node %s", name);
    return -1;
}

s32 AtreeFindNode(char *arg0, char *arg1, s32 arg2) {
    s32 idx = findName(*(char **)(arg0 + 0x44), *(s32 *)(arg0 + 0x3C), arg1, arg2);

    if (idx >= 0) {
        return *(s32 *)(*(char **)(arg0 + 0x40) + idx * 0x28);
    }
    return 0;
}

void InitTexMods(atreelist *arg0, s32 arg1) {
    s32 i;

    if (arg0 == NULL || arg1 < 0) {
        return;
    }
    for (i = 0; i < arg0->ntexmods; i++) {
        InitTexMod(&arg0->texmods[i], arg1);
    }
}

s32 FindTexMod(atreelist *table, const char *name, TexMod **out) {
    s32 off;
    s32 i;
    TexMod *entry;

    if (table != NULL) {
        for (i = 0, off = 0; i < table->ntexmods; i++, off += sizeof(TexMod)) {
            entry = (TexMod *)((u8 *)table->texmods + off);
            if (strncmp(entry->name, name, 0x20) == 0) {
                if (out != NULL) {
                    *out = entry;
                }
                return entry->sourceidx;
            }
        }
    }
    if (out != NULL) {
        *out = NULL;
    }
    return 0;
}

void DoTexMods(atreelist *arg0) {
    s32 i;
    TexMod *entry;

    if (arg0 != NULL) {
        for (i = 0; i < arg0->ntexmods; i++) {
            entry = &arg0->texmods[i];
            if (entry->atree == -1) {
                DoTexModSub(entry);
            }
        }
    }
}

