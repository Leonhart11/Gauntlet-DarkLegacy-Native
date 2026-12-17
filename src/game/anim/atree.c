/*
 * game/anim/atree.c -- animation tree (ATREE) construction and playback.
 *
 * .text 0x80010A4C..0x800137BC. Built with cflags_base plus -O4,s
 * -Cpp_exceptions on -str reuse,readonly -inline auto,deferred (configure.py).
 * Deferred code generation emits the functions in reverse source order, so the
 * definitions below run from the highest address to the lowest.
 */
#include "types.h"
#include "game/anim/atree.h"
#include "game/atree.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/ml_mem.h"
#include "game/mb/mb_objects.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/pb/pb_error.h"
#include "game/g3d/auxanim.h"
#include "game/anim/anim_play.h"
#include "game/anim/anim.h"
#include "game/audio/audio.h"

/* ---- types ---- */

/* View of the mbnode a particle-system anode points at (only type and parent). */
typedef struct AtreePsysNode {
    /* 0x00 */ u8 pad0[0x52];
    /* 0x52 */ char type;          /* mbnode.type (MB_PSYS_NODE = 0xE) */
    /* 0x53 */ u8 pad53[0x21];
    /* 0x74 */ void *parent;       /* mbnode.parent */
} AtreePsysNode;

typedef struct AtreeVec {
    f32 x, y, z;
} AtreeVec;

/* View of anode.obj (an mbnode): mat[3][0..2], the translation, at +0x30. */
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

/* ---- external functions ---- */
extern int strcmp(const char *, const char *);
extern int strncmp(const char *, const char *, unsigned long);
extern char *strncpy(char *, const char *, u32);
extern char *strncat(char *, const char *, u32);
extern u32 strlen(const char *);

/* ---- data ---- */
/* Per-lock-level saves of NumAtreeList, AtreeNodeList and AnimDataList: Xbox ATREE.OBJ
 * atree_count, AtreeNodeListLock, AtreeDataListLock (consecutive, 0x20 apart). static:
 * MWCC pools them and addresses all three from atree_count, as the original does. */
static s32 atree_count[8] = {0};
static s32 AtreeNodeListLock[8] = {0};
static s32 AtreeDataListLock[8] = {0};

/* .bss and .sbss are laid out in reverse order of definition */

void *AtreeListList[24];
char AtreeListPrefix[24][0x10];
s32 AtreeListModel[24];

s32 NumAtreeList;
s32 MaxNumAnimData;
s32 MaxNumAnodes;
s32 AnimDataMax;
animdata *AnimDataList;
s32 AnimDataFirstFree;
s32 AnimDataNum;
s32 AnodeMax;
anode *AtreeNodeList;
s32 AtreeNodeFirstFree;
s32 AtreeNumNodes;

/* ---- forward declarations ---- */
void AtreeSetEmpty(void);
anode *AtreeNodeLastSibling(anode *node);
anode *AtreeNodePrevNode(anode *node, anode *first);
void AtreeRemovePsysSub(anode *node);
void AtreeRemoveNodeChild(anode *child);
void AtreeRemoveNodeSub(anode *node);
anode *AtreeRemoveNode(anode *node, s32 freeChildren, anode *head);
anode *AtreeInitSub(atreeheader *definition, atree *tree, char *objectPrefix, s32 treeFlags, s32 reportError);
void AtreeNodeInit(anode *inst, anode *parent, char *name, s32 *bases, anodeinfo *def, s32 objectIndex);
void AtreeNodeInsert(anode *node, anode *parent, anode *sibling);
anode *AtreeNewNode(s32 count);
animdata *GetAnimData(void);
void AnimateNode(anode *node, animinfo *anim, s32 apply);
s32 DoAnimateTree(atree *tree, s32 seq, s32 startFrame, s32 mode, s32 apply, f32 time);

/* Xbox ATREE.OBJ GetAnimData (L 0x96): next before AtreeNodeInit in the Xbox
 * list as here (file emitted reversed); allocates from AnimDataList. */
animdata *GetAnimData(void) {
    s32 i;

    for (i = AnimDataFirstFree; i < AnimDataNum; i++) {
        if (AnimDataList[i].used == 0) {
            break;
        }
    }
    if (i >= AnimDataNum) {
        if (AnimDataNum >= AnimDataMax) {
            bp_error_rgb = 0xFFFF00;
            FatalErrorC("Too Many AnimDataNodes", 0x804060);
        }
        AnimDataNum++;
        if (AnimDataNum > MaxNumAnimData) {
            MaxNumAnimData = AnimDataNum;
        }
    }
    AnimDataFirstFree = i + 1;
    AnimDataList[i].used = 1;
    return &AnimDataList[i];
}
extern void *AudioSetListenerPos(mbnode *, s32, void *); /* as called: the audio/audio.c definition returns void; see game/audio/audio.h */


void AtreeNodeInit(anode *inst, anode *parent, char *name, s32 *bases, anodeinfo *def, s32 objectIndex) {
    s32 off;
    s32 res;

    if ((def->flags & 1) || *name == '\0') {
        inst->obj = MBOX_NewObject(0, 0, parent != NULL ? parent->obj : 0, 0);
        if (def == NULL || def->type != 2) {
            MBTreeSetFlags(inst->obj, 1, 0);
        }
    } else {
        res = MBOX_ReallyFindObject(name, objectIndex, objectIndex, 1);
        inst->obj = MBNewObject(res, 0, parent != NULL ? parent->obj : 0, 0);
    }
    if (inst->obj == NULL) {
        bp_error_rgb = 0xFFFF00;
        FatalErrorC("AtreeNodeInit: MBNewObject return 0 (too many nodes)", 0x804060);
    }
    MBTreeSetFlags(inst->obj, def->mbflags, 0);
    if (def != NULL) {
        inst->type = def->type;
        off = def->offset;
        switch (def->type) {
        case 1:
            if (off >= 0) {
                *(s32 *)&inst->frame = bases[1] + off;
                inst->anim = GetAnimData();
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
            inst->anim = AudioSetListenerPos((mbnode *)inst->obj, *(s32 *)&inst->frame, def->audioParams);
            break;
        default:
            *(s32 *)&inst->frame = 0;
            break;
        }
        inst->x = def->initpos[0];
        inst->y = def->initpos[1];
        inst->z = def->initpos[2];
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
        if (base[i].type != -1) {
            found = i + 1;
        } else if (i + 1 - found >= count) {
            break;
        }
    }
    if (found + count > AnodeMax) {
        Errorf("Attempt to add > %d Atree nodes", i + count);
        return NULL;
    }
    if (found + count >= end) {
        AtreeNumNodes = found + count;
        if (found + count > MaxNumAnodes) {
            MaxNumAnodes = found + count;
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

anode *AtreeInitSub(atreeheader *definition, atree *tree, char *objectPrefix, s32 treeFlags, s32 reportError) {
    s32 rootIndex;
    anode *nodes;
    s32 i;
    anode *root;
    anode *node;
    anode *parent;
    anodeinfo *nodeDefinition;
    s32 *bases;
    s32 objectIndex;
    s32 object;
    char name[16];

    rootIndex = -1;
    root = NULL;
    objectIndex = definition->model;

    if (definition->numnodes > 0x200) {
        bp_error_rgb = 0xFFFF00;
        FatalErrorC("> MAX NODES IN ATREE", 0x804060);
    }

    bases = (s32 *)&tree->animinfo;
    bases[1] = (s32)definition->animheader;
    bases[2] = (s32)definition->oanimheader;
    bases[0] = (s32)definition->seq;
    ((animinfo *)bases)->numseqs = (s16)definition->numseqs;
    InitAnimInfo(&tree->animinfo, 0);

    nodes = AtreeNewNode(definition->numnodes);
    if (nodes == NULL) {
        if (reportError != 0) {
            bp_error_rgb = 0xFFFF00;
            FatalErrorC("ERROR ADDING NEW ANODES", 0x804060);
        } else {
            return NULL;
        }
    }

    i = 0;
    while (i < definition->numnodes) {
        node = &nodes[i];
        nodeDefinition = &definition->nodeinfo[i];

        if (nodeDefinition->parentidx >= i) {
            FatalErrorC("NODE HAS PARENT > NODE", 0x804060);
        }

        if (nodeDefinition->parentidx >= 0) {
            if (root == NULL) {
                FatalErrorC("NODE HAS PARENT BEFORE ROOT", 0x804060);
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
                strncpy(name, definition->prefix, 15);
                strncat(name, nodeDefinition->name, 15 - strlen(definition->prefix));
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
                Errorf("ATREE: %s HAS MULTIPLE ROOTS: %d AND %d", name, i, rootIndex);
            }
        }

        i++;
    }

    tree->nanodes = definition->numnodes;
    tree->anodeinfo = definition->nodeinfo;
    tree->firstanode = nodes;
    if (root == NULL) {
        FatalErrorC("ATREE HAS NO ROOT", 0x804060);
    }
    return root;
}

anode *AtreeInit(atreeheader *definition, atree *tree, char *objectPrefix, s32 treeFlags) {
    return AtreeInitSub(definition, tree, objectPrefix, treeFlags, 1);
}



static inline void InitAtreeSeqs(atreeheader *sub, TEXMOD *base, s16 id) {
    s32 i;
    s32 count = sub->numseqs;
    atreeseq *e = sub->seq;

    for (i = 0; i < count; i++) {
        e[i].texmods = &base[(u32) e[i].texmods];
    }
    sub->model = id;
}

void AtreeXlatPSys(WORLDPSYS *PSys);

s32 SetupAtreeList(atreelist *list, s32 model, s32 index) {
    s32 k;
    s32 off;
    s32 i;
    atreeheader *sub;
    s32 j;

    list->natrees = swap16(list->natrees);
    list->version = swap16(list->version);
    list->atreeinfo = (atreeinfo *) swap32((u32) list->atreeinfo);
    list->ntexmods = swap32(list->ntexmods);
    list->texmods = (TEXMOD *) swap32((u32) list->texmods);
    if (list->version >= 8) {
        list->npsys = swap32(list->npsys);
        list->psys = (u8 *) swap32((u32) list->psys);
    }
    if (list->version & 0x8000) {
        return list->version & 0x7FFF;
    }
    if (list->atreeinfo != NULL) {
        list->atreeinfo = (atreeinfo *) ((u8 *) list + (u32) list->atreeinfo);
        for (k = 0; k < list->natrees; k++) {
            atreeinfo *e = &list->atreeinfo[k];

            e->offset = swap32(e->offset);
        }
    }
    if (list->texmods != NULL) {
        list->texmods = (TEXMOD *) ((u8 *) list + (u32) list->texmods);
        for (k = 0; k < list->ntexmods; k++) {
            TEXMOD *e = &list->texmods[k];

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
    if (list->version >= 8 && list->psys != NULL) {
        list->psys = (u8 *) list + (u32) list->psys;
        for (k = 0; k < list->npsys; k++) {
            AtreeXlatPSys((WORLDPSYS *)(list->psys + k * 0x138));
        }
    }
    for (i = 0, off = 0; i < list->natrees; i++, off += sizeof(atreeinfo)) {
        sub = (atreeheader *) ((u8 *) list + ((atreeinfo *) ((u8 *) list->atreeinfo + off))->offset);
        sub->seq = (atreeseq *) swap32((u32) sub->seq);
        sub->animheader = (struct animheader *) swap32((u32) sub->animheader);
        sub->oanimheader = (OANIMHDR *) swap32((u32) sub->oanimheader);
        sub->nodeinfo = (anodeinfo *) swap32((u32) sub->nodeinfo);
        sub->numnodes = swap32(sub->numnodes);
        sub->numseqs = swap32(sub->numseqs);
        sub->model = swap16(sub->model);
        sub->seq = (atreeseq *) ((u8 *) sub + (u32) sub->seq);
        sub->nodeinfo = (anodeinfo *) ((u8 *) sub + (u32) sub->nodeinfo);
        for (j = 0; j < sub->numseqs; j++) {
            atreeseq *e = &sub->seq[j];

            e->numframes = swap16(e->numframes);
            e->framerate = swap16(e->framerate);
            e->repeat = swap16(e->repeat);
            e->fixpos = swap16(e->fixpos);
            e->ntexmods = swap16(e->ntexmods);
            e->flags = swap16(e->flags);
            e->texmods = (TEXMOD *) swap32((u32) e->texmods);
        }
        for (j = 0; j < sub->numnodes; j++) {
            anodeinfo *e = &sub->nodeinfo[j];

            e->initpos[0] = swapF32(e->initpos[0]);
            e->initpos[1] = swapF32(e->initpos[1]);
            e->initpos[2] = swapF32(e->initpos[2]);
            e->type = swap16(e->type);
            e->flags = swap16(e->flags);
            e->mbflags = swap32(e->mbflags);
            e->offset = swap32(e->offset);
            e->parentidx = swap32(e->parentidx);
        }
        if (sub->animheader != NULL) {
            sub->animheader = (struct animheader *)SetupAnimHeader((int *)((u32) sub + (u32) sub->animheader), NULL);
        }
        if (sub->oanimheader != NULL) {
            sub->oanimheader = (OANIMHDR *) ((u8 *) sub + (u32) sub->oanimheader);
            sub->oanimheader->oanims = swap32(sub->oanimheader->oanims);
            sub->oanimheader->numoanims = swap32(sub->oanimheader->numoanims);
        }
        InitOAnimList(sub->oanimheader, model);
        InitAtreeSeqs(sub, list->texmods, model);
    }
    if (index < 0) {
        if (NumAtreeList < 24) {
            index = NumAtreeList++;
        } else {
            bp_error_rgb = 0xFFFF80;
            FatalErrorC("Too many Atrees\n", 0x804060);
        }
    }
    AtreeListList[index] = list;
    AtreeListPrefix[index][0] = 0;
    AtreeListModel[index] = model;
    list->version = index | 0x8000;
    return index;
}

void AtreeXlatPSys(WORLDPSYS *PSys) {
    s32 i;

    PSys->version = swap32(PSys->version);
    PSys->preset = swap16(PSys->preset);
    PSys->flags = swap32(PSys->flags);
    PSys->flag_enables = swap32(PSys->flag_enables);
    PSys->enables = swap32(PSys->enables);
    PSys->maxp = swap32(PSys->maxp);
    PSys->maxdir = swap32(PSys->maxdir);
    PSys->maxpos = swap32(PSys->maxpos);
    PSys->reserved1 = swap32(PSys->reserved1);
    PSys->reserved2 = swap32(PSys->reserved2);
    PSys->e_angle = swapF32(PSys->e_angle);
    PSys->p_texcnt = swap32(PSys->p_texcnt);
    PSys->e_rate_rand = swapF32(PSys->e_rate_rand);
    PSys->p_gravity = swapF32(PSys->p_gravity);
    PSys->p_drag = swapF32(PSys->p_drag);
    PSys->p_speed = swapF32(PSys->p_speed);
    PSys->e_delay = swapF32(PSys->e_delay);
    PSys->p_reserved1b = swapF32(PSys->p_reserved1b);
    PSys->p_reserved1c = swapF32(PSys->p_reserved1c);
    PSys->p_reserved1d = swapF32(PSys->p_reserved1d);
    PSys->p_reserved8a = swapF32(PSys->p_reserved8a);
    PSys->p_reserved8b = swapF32(PSys->p_reserved8b);
    PSys->p_reserved8c = swapF32(PSys->p_reserved8c);
    PSys->checksum = swap32(PSys->checksum);
    for (i = 0; i < 2; i++) {
        PSys->e_lifefade[i] = swapF32(PSys->e_lifefade[i]);
        PSys->p_lifefade[i] = swapF32(PSys->p_lifefade[i]);
    }
    for (i = 0; i < 3; i++) {
        PSys->e_dir[i] = swapF32(PSys->e_dir[i]);
        PSys->e_vol[i] = swapF32(PSys->e_vol[i]);
    }
    for (i = 0; i < 4; i++) {
        PSys->p_width[i] = swapF32(PSys->p_width[i]);
        PSys->p_rgba[i] = swap32(PSys->p_rgba[i]);
        PSys->e_rate[i] = swapF32(PSys->e_rate[i]);
        PSys->p_reserved2[i] = swapF32(PSys->p_reserved2[i]);
        PSys->p_reserved3[i] = swapF32(PSys->p_reserved3[i]);
        PSys->p_reserved4[i] = swapF32(PSys->p_reserved4[i]);
        PSys->p_reserved5[i] = swapF32(PSys->p_reserved5[i]);
        PSys->p_reserved6[i] = swapF32(PSys->p_reserved6[i]);
        PSys->p_reserved7[i] = swapF32(PSys->p_reserved7[i]);
    }
}

atreeheader *AtreeMatch(atreelist *list, char *desc, s32 warn) {
    s32 i;
    atreeinfo *base;

    if (list == NULL) {
        FatalErrorC("AtreeMatch with NULL atree", 0x804060);
    }
    base = list->atreeinfo;
    for (i = 0; i < list->natrees; i++) {
        if (strcmp(desc, base[i].name) == 0) {
            return (atreeheader *)(((u8 *)list) + base[i].offset);
        }
    }
    if (warn != 0) {
        Errorf("No AtreeMatch: %s", desc);
    }
    return NULL;
}

static inline u8 *entry_at(atreelist *list, s32 idx) {
    atreeinfo *base = list->atreeinfo;

    return ((u8 *)list) + base[idx].offset;
}

static inline u8 *first_entry(u8 *list) {
    return entry_at((atreelist *)list, 0);
}

anode *AtreeListInit(u8 *list, char *name, atree *tree, char *objectPrefix, s32 treeFlags) {
    s32 i;
    atreeheader *p;

    for (i = 0; i < NumAtreeList; i++) {
        if (AtreeListList[i] == list) {
            strncpy(AtreeListPrefix[i], objectPrefix, 0x10);
        }
    }
    if (name != NULL) {
        p = AtreeMatch((atreelist *)list, name, 1);
        if (p == NULL) {
            return NULL;
        }
        return AtreeInitSub(p, tree, objectPrefix, treeFlags, 1);
    }
    return AtreeInitSub((atreeheader *)first_entry(list), tree, objectPrefix, treeFlags, 1);
}

s32 AtreeModel(void *list) {
    s32 i;

    for (i = 0; i < NumAtreeList; i++) {
        if (AtreeListList[i] == list) {
            return AtreeListModel[i];
        }
    }
    return -1;
}

void AtreeRemoveNodeSub(anode *node) {
    s32 idx;
    animdata *p;

    if (node->obj != NULL) {
        switch (node->type) {
        case 1:
            p = node->anim;
            p->used = 0;
            idx = p - AnimDataList;
            if (idx >= 0 && idx < AnimDataFirstFree) {
                AnimDataFirstFree = idx;
            }
            break;
        case 4:
            if (node->anim != NULL && ((AtreePsysNode *)node->anim)->parent == node->obj && ((AtreePsysNode *)node->anim)->type == 0xE) {
                MBRemoveNode(node->anim, 0);
            }
            break;
        }
        MBRemoveNode(node->obj, 0);
        node->obj = NULL;
    }
    node->type = -1;
    node->anim = NULL;
    idx = node - AtreeNodeList;
    if (idx >= 0 && idx < AtreeNodeFirstFree) {
        AtreeNodeFirstFree = idx;
    }
}

void AtreeRemoveNodeChild(anode *child) {
    while (child != NULL) {
        if (child->child != NULL) {
            AtreeRemoveNodeChild(child->child);
        }
        AtreeRemoveNodeSub(child);
        child = child->next;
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

void AtreeKillPsys(atree *tree) {
    AtreeRemovePsysSub(tree->root);
}

void AtreeNodeSetParent(anode *node, anode *parent, anode *first, s32 reparentObj) {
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
    if (reparentObj != 0 && node->obj != NULL) {
        MBNodeSetParent(node->obj, parent->obj);
    }
}

void AtreeDelete(atree *tree) {
    anode *head;
    anode *next;
    anode *node;

    head = node = tree->root;
    while (node != NULL) {
        next = node->next;
        head = AtreeRemoveNode(node, 1, head);
        node = next;
    }
    tree->root = NULL;
}

anode *AtreeFindMbidxNode(anode *node, u32 key) {
    anode *found;

    if (node == NULL) {
        return NULL;
    }
    while (node != NULL) {
        if (node->obj != NULL && ((mbnode *)node->obj)->index == key) {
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

void AnimateNode(anode *node, animinfo *anim, s32 apply) {
    s32 frame;
    s32 ret;

    if (*(s16 *)((u8 *)anim->seqheader + anim->animseq * 0x30 + 0x2A) & 1) { /* atreeseq.flags; seqheader[animseq].flags gives add+lha instead of addi+lhax */
        frame = anim->numframes - (s32)(0.5 + anim->frame) - 1;
    } else {
        frame = (s32)(0.5 + anim->frame);
    }
    while (node != NULL) {
        switch (node->type) {
        case 1:
            if (apply != 0) {
                ret = DoAnimation((int *)node->anim, anim, (f32 *)node->obj, (s32 *)((s32)node->obj + 0x40), &node->x);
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
            DoTexModSeqSub((mbnode *)NODE_OBJ(node), el, frame);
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
            AnimateNode(node->child, anim, apply);
        }
        node = node->next;
    }
}

static inline void AnimFixPos(anode *owner) {
    AtreeVec v;
    anode *node = owner->child;

    if (node != NULL) {
        WorldVector((f32 *)&NODE_OBJ(node)->pos, (f32 *)&v, (f32 *)NODE_OBJ(owner));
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

static inline void DoSeqTexMods(AtreeObj *node, atreeseq *seq, s32 frame) {
    s32 i;
    TEXMOD *texmod;
    s32 period;

    for (i = 0; i < seq->ntexmods; i++) {
        texmod = &seq->texmods[i];
        period = texmod->nframes * texmod->rate;
        if (frame > period && seq->repeat != 0 && period > 1) {
            frame %= period;
        }
        DoTexModSeqSub((mbnode *)node, texmod, frame);
    }
}

s32 DoAnimateTree(atree *tree, s32 seq, s32 startFrame, s32 mode, s32 apply, f32 time) {
    atreeseq *entry;
    s32 result;
    animinfo *anim = &tree->animinfo;
    anode *owner = tree->root;
    s32 frame;

    if (tree == NULL || tree->root == NULL || anim == NULL) {
        return 0;
    }
    result = AnimateTree(time, anim, seq, startFrame, mode);
    if (result & 8) {
        AnimFixPos(owner);
        anim->setpanim = 1;
    }
    if (apply > 0 && anim->seqheader != NULL) {
        entry = &anim->seqheader[anim->animseq];
        if (entry->flags & 1) {
            frame = anim->numframes - (s32)(0.5 + anim->frame) - 1;
        } else {
            frame = (s32)(0.5 + anim->frame);
        }
        DoSeqTexMods(NODE_OBJ(owner), entry, frame);
        AnimateNode(owner, anim, apply);
    }
    return result;
}

s32 AnimateATree(atree *tree, s32 seq, s32 mode) {
    return DoAnimateTree(tree, seq, 0, mode, 1, 0.0f);
}

static inline void applyEntry(AtreeObj *obj, atreeseq *e, s32 frame) {
    s32 i;
    for (i = 0; i < e->ntexmods; i++) {
        TEXMOD *el = &e->texmods[i];
        s32 n = el->nframes * el->rate;
        if (frame > n && e->repeat != 0 && n > 1) {
            frame %= n;
        }
        DoTexModSeqSub((mbnode *)obj, el, frame);
    }
}
s32 DoAnimateTreeFrame(atree *tree, s32 seq, s32 frame, s32 apply) {
    animinfo *anim = &tree->animinfo;
    anode *owner = tree->root;
    s32 ret = AnimateTreeFrame(0.0f, anim, seq, frame, frame);

    if (apply > 0) {
        if (anim->seqheader != NULL) {
            applyEntry(NODE_OBJ(owner), &anim->seqheader[seq], frame);
        }
        AnimateNode(owner, anim, apply);
    }
    return ret;
}

/* needs #pragma dont_inline on: stops AtreeInitLists from inlining AtreeSetEmpty (36 -> 58 instructions) ; no pragma-free source found */
#pragma dont_inline on
void AtreeSetEmpty(void) {
    s32 i;

    if (AtreeNodeList != NULL) {
        for (i = 0; i < AnodeMax; i++) {
            AtreeNodeList[i].type = -1;
        }
    }
    if (AnimDataList != NULL) {
        for (i = 0; i < AnimDataMax; i++) {
            AnimDataList[i].used = 0;
        }
    }
}
#pragma dont_inline reset

static inline void AtreeSetEmptyInline(void) {
    s32 i;

    if (AtreeNodeList != NULL) {
        for (i = 0; i < AnodeMax; i++) {
            AtreeNodeList[i].type = -1;
        }
    }
    if (AnimDataList != NULL) {
        for (i = 0; i < AnimDataMax; i++) {
            AnimDataList[i].used = 0;
        }
    }
}

void AtreeAlloc(s32 anodemax, s32 animmax) {
    if (AtreeNodeList == NULL) {
        if (anodemax < 0) {
            anodemax = 0xE00;
        }
        AnodeMax = anodemax;
        AtreeNodeList = AllocMem(anodemax * sizeof(anode));
    }
    if (AnimDataList == NULL) {
        if (animmax < 0) {
            animmax = 0xC00;
        }
        AnimDataMax = animmax;
        AnimDataList = AllocMem(animmax * sizeof(animdata));
    }
    AtreeSetEmptyInline();
}

void AtreeListLock(s32 level) {
    atree_count[level] = NumAtreeList;
    AtreeNodeListLock[level] = (s32)AtreeNodeList;
    AtreeDataListLock[level] = (s32)AnimDataList;
}

void AtreeInitLists(s32 level) {
    s32 i;

    NumAtreeList = atree_count[level];
    for (i = NumAtreeList; i < 24; i++) {
        AtreeListList[i] = 0;
    }
    AtreeNumNodes = 0;
    AtreeNodeFirstFree = 0;
    AtreeNodeList = (anode *)AtreeNodeListLock[level];
    AnimDataNum = 0;
    AnimDataFirstFree = 0;
    AnimDataList = (animdata *)AtreeDataListLock[level];
    AtreeSetEmpty();
}

s32 AtreeFindSeq(atree *tree, char *name) {
    s32 off;
    s32 i;
    animinfo *p;
    u8 *base;

    p = (animinfo *)((u8 *)&tree->animinfo);
    i = 0;
    off = 0;
    base = (u8 *)p->seqheader;
    for (; i < p->numseqs; i++, off += 0x30) {
        if (strcmp((char *)(base + off), (char *)name) == 0) {
            return i;
        }
    }
    return -1;
}

s32 AtreeHeaderFindSeq(atreeheader *atreehdr, char *desc) {
    s32 off;
    s32 i;
    u8 *base;

    i = 0;
    off = 0;
    base = (u8 *)atreehdr->seq;
    for (; i < atreehdr->numseqs; i++, off += sizeof(atreeseq)) {
        if (strcmp((char *)(base + off), desc) == 0) {
            return i;
        }
    }
    return -1;
}

s32 AtreeFindNodeIdx(char *anodeinfo, s32 nanodes, char *desc, s32 maxlen) {
    s32 off;
    s32 i;

    if (desc == NULL || *desc == 0) {
        return -1;
    }
    for (i = 0, off = 0; i < nanodes; i++, off += 0x3C) {
        if (strncmp(anodeinfo + off, desc, maxlen - 1) == 0) {
            return i;
        }
    }
    Errorf("AtreeFindNodeIdx can not find node %s", desc);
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
    Errorf("AtreeFindNodeIdx can not find node %s", name);
    return -1;
}

s32 AtreeFindNode(atree *tree, char *name, s32 len) {
    s32 idx = findName((char *)tree->anodeinfo, tree->nanodes, name, len);

    if (idx >= 0) {
        return (s32)tree->firstanode[idx].obj;
    }
    return 0;
}

void InitTexMods(atreelist *list, s32 model) {
    s32 i;

    if (list == NULL || model < 0) {
        return;
    }
    for (i = 0; i < list->ntexmods; i++) {
        InitTexMod(&list->texmods[i], model);
    }
}

s32 FindTexMod(atreelist *list, const char *name, TEXMOD **tmod) {
    s32 off;
    s32 i;
    TEXMOD *entry;

    if (list != NULL) {
        for (i = 0, off = 0; i < list->ntexmods; i++, off += sizeof(TEXMOD)) {
            entry = (TEXMOD *)((u8 *)list->texmods + off);
            if (strncmp(entry->name, name, 0x20) == 0) {
                if (tmod != NULL) {
                    *tmod = entry;
                }
                return entry->sourceidx;
            }
        }
    }
    if (tmod != NULL) {
        *tmod = NULL;
    }
    return 0;
}

void DoTexMods(atreelist *list) {
    s32 i;
    TEXMOD *entry;

    if (list != NULL) {
        for (i = 0; i < list->ntexmods; i++) {
            entry = &list->texmods[i];
            if (entry->atree == -1) {
                DoTexModSub(entry);
            }
        }
    }
}

