/*
 * code/game/atree.c -- animation tree (ATREE) construction and playback.
 *
 * .text 0x80010A4C..0x800137BC. Built with cflags_base plus -O4,s
 * -Cpp_exceptions on -str reuse,readonly -inline auto,deferred (configure.py).
 * Deferred code generation emits the functions in reverse source order, so the
 * definitions below run from the highest address to the lowest.
 */
#include "types.h"
#include "code/game/atree.h"
#include "game/atree.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/ml_mem.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "code/mb/pb_error.h"
#include "code/game/auxanim.h"
#include "code/game/anim_play.h"
#include "code/game/anim.h"
#include "code/game/audio.h"
#include "game/libc.h"
#ifdef PLATFORM_PC
#include "pc_seams.h"
#endif

/* ---- types ---- */

typedef struct AtreeVec {
    f32 x, y, z;
} AtreeVec;

/* anode.node is an mbnode (void * in anode; PDB: struct mbnode *). */
#define NODE_OBJ(n) ((mbnode *)(n)->node)

static inline u32 swap32(u32 value) {
#ifdef PLATFORM_PC /* the files are little-endian (PS2 tools), as the PC is: nothing to swap */
    return value;
#endif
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

/* ---- data ---- */
/* Per-lock-level saves of NumAtreeList, AtreeNodeList and AnimDataList: Xbox ATREE.OBJ
 * atree_count, AtreeNodeListLock, AtreeDataListLock (consecutive, 0x20 apart). static:
 * MWCC pools them and addresses all three from atree_count, as the original does. */
static s32 atree_count[8] = {0};
static sptr AtreeNodeListLock[8] = {0};
static sptr AtreeDataListLock[8] = {0};

/* .bss and .sbss are laid out in reverse order of definition */

void *AtreeListList[MAX_ATREE_LISTS];
char AtreeListPrefix[MAX_ATREE_LISTS][0x10];
s32 AtreeListModel[MAX_ATREE_LISTS];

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
anode *AtreeNodeLastSibling(struct anode *anode);
anode *AtreeNodePrevNode(struct anode *anode, struct anode *root);
void AtreeRemovePsysSub(struct anode *anode);
void AtreeRemoveNodeChild(anode *child);
void AtreeRemoveNodeSub(struct anode *anode);
anode *AtreeRemoveNode(struct anode *anode, s32 delchildren, struct anode *root);
anode *AtreeInitSub(struct atreeheader *atreeheader, struct atree *atree, char *prefix, s32 flags, s32 fatal);
void AtreeNodeInit(struct anode *anode, struct anode *parent, char *mbdesc, sptr *info, anodeinfo *nodeinfo, s32 model);
void AtreeNodeInsert(struct anode *anode, struct anode *parent, struct anode *root);
anode *AtreeCreateNodes(s32 num);
animdata *GetAnimData(void);
void AnimateNode(struct anode *anode, animinfo *info, s32 update);
s32 DoAnimateTree(struct atree *atree, s32 nextseq, s32 frame, s32 interrupt, s32 update, f32 time);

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


void AtreeNodeInit(struct anode *anode, struct anode *parent, char *mbdesc, sptr *info, anodeinfo *nodeinfo, s32 model) {
    s32 off;
    s32 res;

    if ((nodeinfo->flags & 1) || *mbdesc == '\0') {
        anode->node = MBOX_NewObject(0, 0, parent != NULL ? parent->node : 0, 0);
        if (nodeinfo == NULL || nodeinfo->type != 2) {
            MBTreeSetFlags(anode->node, 1, 0);
        }
    } else {
        res = MBOX_FindObject_Sub(mbdesc, model, model, 1);
        anode->node = MBNewObject(res, 0, parent != NULL ? parent->node : 0, 0);
    }
    if (anode->node == NULL) {
        bp_error_rgb = 0xFFFF00;
        FatalErrorC("AtreeNodeInit: MBNewObject return 0 (too many nodes)", 0x804060);
    }
    MBTreeSetFlags(anode->node, nodeinfo->mbflags, 0);
    if (nodeinfo != NULL) {
        anode->type = nodeinfo->type;
        off = nodeinfo->offset;
        switch (nodeinfo->type) {
        case 1:
            if (off >= 0) {
                anode->offset = info[1] + off;
                anode->data = GetAnimData();
            } else {
                anode->offset = 0;
                anode->data = 0;
            }
            InitAnimData(anode->data, anode->offset);
            break;
        case 2:
            anode->offset = off >= 0 ? info[2] + off : 0;
            anode->data = (void *)anode->offset;
            break;
        case 3:
            anode->offset = info[0] + off;
            anode->data = (void *)anode->offset;
            break;
        case 4:
            anode->offset = info[0] + off;
            anode->data = InitPsysData(anode->node, (struct WORLDPSYS *)anode->offset, (float *)nodeinfo->e_dir);
            break;
        default:
            anode->offset = 0;
            break;
        }
        anode->initpos[0] = nodeinfo->initpos[0];
        anode->initpos[1] = nodeinfo->initpos[1];
        anode->initpos[2] = nodeinfo->initpos[2];
    } else {
        anode->type = 0;
        anode->offset = 0;
        anode->initpos[0] = 0.0f;
        anode->initpos[1] = 0.0f;
        anode->initpos[2] = 0.0f;
    }
    NODE_OBJ(anode)->mat[3][0] = anode->initpos[0];
    NODE_OBJ(anode)->mat[3][1] = anode->initpos[1];
    NODE_OBJ(anode)->mat[3][2] = anode->initpos[2];
    anode->parent = parent;
    anode->child = NULL;
    anode->next = NULL;
#ifdef PLATFORM_PC
    pc_seams_find(anode);
#endif
}

anode *AtreeCreateNodes(s32 num) {
    s32 start;
    s32 end;
    anode *base;
    s32 found;
    s32 i;

    if (num < 1) {
        return NULL;
    }
    start = AtreeNodeFirstFree;
    end = AtreeNumNodes;
    base = AtreeNodeList;
    found = start;
    for (i = start; i < end; i++) {
        if (base[i].type != -1) {
            found = i + 1;
        } else if (i + 1 - found >= num) {
            break;
        }
    }
    if (found + num > AnodeMax) {
        Errorf("Attempt to add > %d Atree nodes", i + num);
        return NULL;
    }
    if (found + num >= end) {
        AtreeNumNodes = found + num;
        if (found + num > MaxNumAnodes) {
            MaxNumAnodes = found + num;
        }
    }
    if (found == start) {
        AtreeNodeFirstFree += num;
    }
    return &base[found];
}

struct anode *AtreeNodePrevNode(struct anode *anode, struct anode *root) {
    struct anode *p;
    struct anode *next;

    if (anode->parent == NULL) {
        for (p = root; p != NULL && p->next != NULL; p = p->next) {
            if (p->next == anode) {
                return p;
            }
        }
        return NULL;
    }
    next = anode->parent->child;
    p = next;
    if (next == anode) {
        return NULL;
    }
    while ((next = p->next) != anode) {
        p = next;
    }
    return p;
}

/* needs #pragma dont_inline on: stops AtreeNodeSetParent from inlining AtreeNodeLastSibling and AtreeInitSub from inlining AtreeNodeInsert (which would also emit an out-of-line AtreeNodeLastSiblingCopy) ; no pragma-free source found */
#pragma dont_inline on
struct anode *AtreeNodeLastSibling(struct anode *anode) {
    struct anode *last;
    struct anode *p;

    last = anode;
    for (p = anode->next; p != NULL && p != anode; p = p->next) {
        last = p;
    }
    return last;
}

static inline anode *AtreeNodeLastSiblingCopy(anode *node) {
    anode *last;
    anode *p;

    last = node;
    for (p = node->next; p != NULL && p != node; p = p->next) {
        last = p;
    }
    return last;
}

void AtreeNodeInsert(struct anode *anode, struct anode *parent, struct anode *root) {
    struct anode *child;

    anode->parent = parent;
    if (parent == NULL) {
        if (root != NULL) {
            AtreeNodeLastSiblingCopy(root)->next = anode;
        }
    } else {
        child = parent->child;
        if (child == NULL) {
            parent->child = anode;
        } else {
            AtreeNodeLastSiblingCopy(child)->next = anode;
        }
    }
}
#pragma dont_inline reset

struct anode *AtreeInitSub(struct atreeheader *atreeheader, struct atree *atree, char *prefix, s32 flags, s32 fatal) {
    s32 rootidx;
    struct anode *newnodes;
    s32 i;
    struct anode *root;
    struct anode *node;
    struct anode *parent;
    anodeinfo *nodeDefinition;
    sptr *bases;
    s32 model;
    s32 object;
    char namebuf[16];

    rootidx = -1;
    root = NULL;
    model = atreeheader->model;

    if (atreeheader->numnodes > 0x200) {
        bp_error_rgb = 0xFFFF00;
        FatalErrorC("> MAX NODES IN ATREE", 0x804060);
    }

    bases = (sptr *)&atree->animinfo;
    bases[1] = (sptr)atreeheader->animheader;
    bases[2] = (sptr)atreeheader->oanimheader;
    bases[0] = (sptr)atreeheader->seq;
    ((animinfo *)bases)->numseqs = (s16)atreeheader->numseqs;
    InitAnimInfo(&atree->animinfo, 0);

#ifdef PC_PTR8
    bases = (sptr *)atreeheader->file;
#endif

    newnodes = AtreeCreateNodes(atreeheader->numnodes);
    if (newnodes == NULL) {
        if (fatal != 0) {
            bp_error_rgb = 0xFFFF00;
            FatalErrorC("ERROR ADDING NEW ANODES", 0x804060);
        } else {
            return NULL;
        }
    }

    for (i = 0; i < atreeheader->numnodes; i++) {
        node = &newnodes[i];
        nodeDefinition = &atreeheader->nodeinfo[i];

        if (nodeDefinition->parentidx >= i) {
            FatalErrorC("NODE HAS PARENT > NODE", 0x804060);
        }

        if (nodeDefinition->parentidx >= 0) {
            if (root == NULL) {
                FatalErrorC("NODE HAS PARENT BEFORE ROOT", 0x804060);
            }
            parent = &newnodes[nodeDefinition->parentidx];
        } else {
            parent = NULL;
        }

        if (nodeDefinition->name[0] != '\0') {
            object = -1;
            if (prefix != NULL) {
                strncpy(namebuf, prefix, 15);
                strncat(namebuf, nodeDefinition->name, 15 - strlen(prefix));
                object = MBOX_FindObject_Sub(namebuf, model, model, -1);
            }
            if (object < 0) {
                strncpy(namebuf, atreeheader->prefix, 15);
                strncat(namebuf, nodeDefinition->name, 15 - strlen(atreeheader->prefix));
            }
            namebuf[15] = '\0';
        } else {
            namebuf[0] = '\0';
        }

        if (node != NULL) {
            AtreeNodeInit(node, parent, namebuf, bases, nodeDefinition, model);
            AtreeNodeInsert(node, parent, root);
        }

        if (strcmp(nodeDefinition->name, "DUMMY") == 0) {
            MBTreeSetFlags(node->node, 1, 0);
        }
        MBTreeSetFlags(node->node, flags, 0);

        if (parent == NULL) {
            if (root == NULL) {
                rootidx = i;
                root = node;
            } else {
                Errorf("ATREE: %s HAS MULTIPLE ROOTS: %d AND %d", namebuf, i, rootidx);
            }
        }
    }

    atree->nanodes = atreeheader->numnodes;
    atree->anodeinfo = atreeheader->nodeinfo;
    atree->firstanode = newnodes;
    if (root == NULL) {
        FatalErrorC("ATREE HAS NO ROOT", 0x804060);
    }
    return root;
}

struct anode *AtreeInit(struct atreeheader *atreeheader, struct atree *atree, char *prefix, s32 flags) {
    return AtreeInitSub(atreeheader, atree, prefix, flags, 1);
}



static inline void InitAtreeSeqs(atreeheader *sub, TEXMOD *texmods, s16 id) {
    s32 i;
    s32 count = sub->numseqs;
    atreeseq *e = sub->seq;

    for (i = 0; i < count; i++) {
        e[i].texmods = &texmods[(uptr) e[i].texmods];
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
#ifdef PC_PTR8
    atreelist *file = list;

    list = pc_native_find(file);
    if (list == NULL) {
        s32 num = *(s16 *)file; /* natrees */

        list = pc_native_new(file, sizeof(PcAtreeList) + num * sizeof(atreeheader));
        pc_unpack(list, sizeof(atreelist), file, 0x18, "4 p1 4 p1 4 p1", 1);
    }
#else
#define file list
#endif

    list->natrees = swap16(list->natrees);
    list->version = swap16(list->version);
    list->atreeinfo = (atreeinfo *) swap32((uptr) list->atreeinfo);
    list->ntexmods = swap32(list->ntexmods);
    list->texmods = (TEXMOD *) swap32((uptr) list->texmods);
    if (list->version >= 8) {
        list->npsys = swap32(list->npsys);
        list->psys = (WORLDPSYS *) swap32((uptr) list->psys);
    }
    if (list->version & 0x8000) {
        return list->version & 0x7FFF;
    }
    if (list->atreeinfo != NULL) {
        list->atreeinfo = (atreeinfo *) ((u8 *) file + (uptr) list->atreeinfo);
        for (k = 0; k < list->natrees; k++) {
            atreeinfo *e = &list->atreeinfo[k];

            e->offset = swap32(e->offset);
        }
    }
    if (list->texmods != NULL) {
        list->texmods = (TEXMOD *) ((u8 *) file + (uptr) list->texmods);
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
        list->psys = (WORLDPSYS *) ((u8 *) file + (uptr) list->psys);
        for (k = 0; k < list->npsys; k++) {
            AtreeXlatPSys(&list->psys[k]);
        }
    }
    for (i = 0, off = 0; i < list->natrees; i++, off += sizeof(atreeinfo)) {
#ifdef PC_PTR8
        const u8 *header = (u8 *) file + list->atreeinfo[i].offset;

        sub = ATREE_TREE(list, i);
        pc_unpack(sub, offsetof(atreeheader, file), header, 0x38, "p4 40", 1);
        for (j = 0; j < 3; j++) {
            sub->file[j] = ((u32 *) header)[j] != 0 ? (uptr) header + ((u32 *) header)[j] : 0;
        }
        sub->file[0] = (uptr) header + ((u32 *) header)[0];
#else
        const atreeheader *header = sub = (atreeheader *) ((u8 *) list + ((atreeinfo *) ((u8 *) list->atreeinfo + off))->offset);
#endif
        sub->seq = (atreeseq *) swap32((uptr) sub->seq);
        sub->animheader = (struct animheader *) swap32((uptr) sub->animheader);
        sub->oanimheader = (OANIMHDR *) swap32((uptr) sub->oanimheader);
        sub->nodeinfo = (anodeinfo *) swap32((uptr) sub->nodeinfo);
        sub->numnodes = swap32(sub->numnodes);
        sub->numseqs = swap32(sub->numseqs);
        sub->model = swap16(sub->model);
        sub->seq = (atreeseq *) ((u8 *) header + (uptr) sub->seq);
        sub->nodeinfo = (anodeinfo *) ((u8 *) header + (uptr) sub->nodeinfo);
#ifdef PC_PTR8
        sub->seq = pc_native_array(sub->seq, sub->numseqs, sizeof(atreeseq), 0x30, "44 p1");
#endif
        for (j = 0; j < sub->numseqs; j++) {
            atreeseq *e = &sub->seq[j];

            e->numframes = swap16(e->numframes);
            e->framerate = swap16(e->framerate);
            e->repeat = swap16(e->repeat);
            e->fixpos = swap16(e->fixpos);
            e->ntexmods = swap16(e->ntexmods);
            e->flags = swap16(e->flags);
            e->texmods = (TEXMOD *) swap32((uptr) e->texmods);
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
            sub->animheader = (struct animheader *)SetupAnimHeader((int *)((uptr) header + (uptr) sub->animheader), NULL);
        }
        if (sub->oanimheader != NULL) {
            sub->oanimheader = (OANIMHDR *) ((u8 *) header + (uptr) sub->oanimheader);
            sub->oanimheader->oanims = swap32(sub->oanimheader->oanims);
            sub->oanimheader->numoanims = swap32(sub->oanimheader->numoanims);
        }
        InitOAnimList(sub->oanimheader, model);
        InitAtreeSeqs(sub, list->texmods, model);
    }
    if (index < 0) {
        if (NumAtreeList < MAX_ATREE_LISTS) {
            index = NumAtreeList++;
        } else {
            bp_error_rgb = 0xFFFF80;
            FatalErrorC("Too many Atrees\n", 0x804060);
        }
    }
    AtreeListList[index] = file;
    AtreeListPrefix[index][0] = 0;
    AtreeListModel[index] = model;
    list->version = index | 0x8000;
    return index;
}
#undef file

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

#ifdef PC_PTR8
    if (list != NULL) {
        list = ATREE_LIST(list);
        if (list == NULL) {   /* a buffer no file was read into yet (activate_player looks a hero's effects up before
                                 its model is loaded): all zeros on the GameCube, a list without trees */
            return NULL;
        }
    }
#endif
    if (list == NULL) {
        FatalErrorC("AtreeMatch with NULL atree", 0x804060);
    }
    base = list->atreeinfo;
    for (i = 0; i < list->natrees; i++) {
        if (strcmp(desc, base[i].name) == 0) {
#ifdef PC_PTR8
            return ATREE_TREE(list, i);
#else
            return (atreeheader *)(((u8 *)list) + base[i].offset);
#endif
        }
    }
    if (warn != 0) {
        Errorf("No AtreeMatch: %s", desc);
    }
    return NULL;
}

static inline u8 *entry_at(atreelist *list, s32 idx) {
#ifdef PC_PTR8
    return (u8 *)ATREE_TREE(ATREE_LIST(list), idx);
#else
    atreeinfo *base = list->atreeinfo;

    return ((u8 *)list) + base[idx].offset;
#endif
}

static inline u8 *first_entry(u8 *list) {
    return entry_at((atreelist *)list, 0);
}

struct anode *AtreeListInit(u8 *atreelist, char *desc, struct atree *atree, char *prefix, s32 flags) {
    s32 i;
    struct atreeheader *p;

    for (i = 0; i < NumAtreeList; i++) {
        if (AtreeListList[i] == atreelist) {
            strncpy(AtreeListPrefix[i], prefix, 0x10);
        }
    }
    if (desc != NULL) {
        p = AtreeMatch((struct atreelist *)atreelist, desc, 1);
        if (p == NULL) {
            return NULL;
        }
        return AtreeInitSub(p, atree, prefix, flags, 1);
    }
    return AtreeInitSub((struct atreeheader *)first_entry(atreelist), atree, prefix, flags, 1);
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

void AtreeRemoveNodeSub(struct anode *anode) {
    s32 idx;
    animdata *p;

    if (anode->node != NULL) {
        switch (anode->type) {
        case 1:
            p = anode->data;
            p->used = 0;
            idx = p - AnimDataList;
            if (idx >= 0 && idx < AnimDataFirstFree) {
                AnimDataFirstFree = idx;
            }
            break;
        case 4:
            if (anode->data != NULL && ((mbnode *)anode->data)->parent == anode->node && ((mbnode *)anode->data)->type == 0xE) {
                MBRemoveNode(anode->data, 0);
            }
            break;
        }
        MBRemoveNode(anode->node, 0);
        anode->node = NULL;
    }
    anode->type = -1;
    anode->data = NULL;
    idx = anode - AtreeNodeList;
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

static inline void AtreeRemoveNodeChildCopy(anode *node) {
    while (node != NULL) {
        if (node->child != NULL) {
            AtreeRemoveNodeChild(node->child);
        }
        AtreeRemoveNodeSub(node);
        node = node->next;
    }
}

static inline void AtreeRemoveNodeChildCopy2(anode *node) {
    while (node != NULL) {
        if (node->child != NULL) {
            AtreeRemoveNodeChildCopy(node->child);
        }
        AtreeRemoveNodeSub(node);
        node = node->next;
    }
}

static inline anode *AtreeNodeLastSiblingCopy2(anode *first) {
    anode *prev = first;
    anode *it = first->next;

    while (it != NULL && it != first) {
        prev = it;
        it = it->next;
    }
    return prev;
}

struct anode *AtreeRemoveNode(struct anode *anode, s32 delchildren, struct anode *root) {
    struct anode *p;
    struct anode *prev;

    if (anode == NULL) {
        return root;
    }
    if (delchildren != 0) {
        AtreeRemoveNodeChildCopy2(anode->child);
    }
    p = anode->parent;
    if (p != NULL && p->child == anode) {
        if (delchildren != 0 || anode->child == NULL) {
            p->child = anode->next;
        } else {
            p->child = anode->child;
            anode->child->parent = p;
            AtreeNodeLastSiblingCopy2(anode->child)->next = anode->next;
        }
    } else if (anode == root) {
        if (delchildren != 0 || anode->child == NULL) {
            root = anode->next;
        } else {
            root = anode->child;
            root->parent = NULL;
            AtreeNodeLastSiblingCopy2(anode->child)->next = anode->next;
        }
    } else {
        prev = AtreeNodePrevNode(anode, root);
        if (prev != NULL) {
            if (delchildren != 0 || anode->child == NULL) {
                prev->next = anode->next;
            } else {
                prev->next = anode->child;
                anode->child->parent = prev->parent;
                AtreeNodeLastSiblingCopy2(anode->child)->next = anode->next;
            }
        }
    }
    AtreeRemoveNodeSub(anode);
    return root;
}

void AtreeRemovePsysSub(struct anode *anode) {
    for (; anode != NULL; anode = anode->next) {
        AtreeRemovePsysSub(anode->child);
        if (anode->type == 4 && anode->data != NULL) {
            anode->data = MBRemoveNode(anode->data, 0);
        }
    }
}

void AtreeKillPsys(struct atree *atree) {
    AtreeRemovePsysSub(atree->root);
}

void AtreeNodeSetParent(struct anode *anode, struct anode *newparent, struct anode *root, s32 setmb) {
    struct anode *old = anode->parent;
    struct anode *prev;

    if (old != NULL && old == newparent) {
        return;
    }
    if (old != NULL && old->child == anode) {
        old->child = anode->next;
    } else {
        prev = AtreeNodePrevNode(anode, root);
        prev->next = anode->next;
    }
    anode->next = NULL;
    anode->parent = newparent;
    if (newparent != NULL) {
        if (newparent->child == NULL) {
            newparent->child = anode;
        } else {
            AtreeNodeLastSibling(newparent->child)->next = anode;
        }
    }
    if (setmb != 0 && anode->node != NULL) {
        MBNodeSetParent(anode->node, newparent->node);
    }
}

void AtreeDelete(struct atree *atree) {
    struct anode *head;
    struct anode *next;
    struct anode *node;

    head = node = atree->root;
    while (node != NULL) {
        next = node->next;
        head = AtreeRemoveNode(node, 1, head);
        node = next;
    }
    atree->root = NULL;
}

struct anode *AtreeFindMbidxNode(struct anode *anode, u32 mbidx) {
    struct anode *found;

    if (anode == NULL) {
        return NULL;
    }
    while (anode != NULL) {
        if (anode->node != NULL && ((mbnode *)anode->node)->index == mbidx) {
            return anode;
        }
        if (anode->child != NULL) {
            found = AtreeFindMbidxNode(anode->child, mbidx);
            if (found != NULL) {
                return found;
            }
        }
        anode = anode->next;
    }
    return NULL;
}

void AnimateNode(struct anode *anode, animinfo *info, s32 update) {
    s32 frame;
    s32 ret;

    if (*(s16 *)((u8 *)info->seqheader + info->animseq * sizeof(atreeseq) + (sizeof(atreeseq) - sizeof(void *) - 2)) & 1) { /* atreeseq.flags; seqheader[animseq].flags gives add+lha instead of addi+lhax */
        frame = info->numframes - (s32)(0.5 + info->frame) - 1;
    } else {
        frame = (s32)(0.5 + info->frame);
    }
    while (anode != NULL) {
        switch (anode->type) {
        case 1:
            if (update != 0) {
                ret = DoAnimation(anode->data, info, anode->node, (s32 *)((sptr)anode->node + 0x40), anode->initpos);
            } else {
                ret = DoAnimation(anode->data, info, 0, 0, NULL);
            }
            if (ret & 0x700) {
                MBTreeSetFlags(anode->node, 8, 0);
            } else {
                MBTreeClearFlags(anode->node, 8, 0);
            }
            break;
        case 2:
            DoObjAnimation(anode->data, anode->node, info->animseq, frame);
            break;
        case 3: {
            void *el = anode->data;
            DoTexModSeqSub(NODE_OBJ(anode), el, frame);
            break;
        }
        case 4:
            if (info->flags & 4) {
                if (info->animseq == 0) {
                    MBTreeSetFlags(anode->node, 0x200000, 1);
                } else {
                    MBTreeClearFlags(anode->node, 0x200000, 1);
                }
            }
            break;
        }
        if (anode->child != NULL) {
            AnimateNode(anode->child, info, update);
        }
        anode = anode->next;
    }
}

static inline void AnimFixPos(anode *parent) {
    AtreeVec delta;
    anode *child = parent->child;

    if (child != NULL) {
        WorldVector(NODE_OBJ(child)->mat[3], (f32 *)&delta, (f32 *)NODE_OBJ(parent));
        delta.y = 0.0f;
        NODE_OBJ(parent)->mat[3][0] = NODE_OBJ(parent)->mat[3][0] + delta.x;
        NODE_OBJ(parent)->mat[3][1] = NODE_OBJ(parent)->mat[3][1] + delta.y;
        NODE_OBJ(parent)->mat[3][2] = NODE_OBJ(parent)->mat[3][2] + delta.z;
        NODE_OBJ(child)->mat[3][0] = 0.0f;
        NODE_OBJ(child)->mat[3][2] = 0.0f;
        if (child->type == 1) {
            ((animdata *)child->data)->ppos[0] = 0.0f;
            ((animdata *)child->data)->ppos[2] = 0.0f;
            ((animdata *)child->data)->xpos[0] = 0.0f;
            ((animdata *)child->data)->xpos[2] = 0.0f;
        }
    }
}

static inline void DoSeqTexMods(mbnode *node, atreeseq *seq, s32 frame) {
    s32 i;
    TEXMOD *texmod;
    s32 period;

    for (i = 0; i < seq->ntexmods; i++) {
        texmod = &seq->texmods[i];
        period = texmod->nframes * texmod->rate;
        if (frame > period && seq->repeat != 0 && period > 1) {
            frame %= period;
        }
        DoTexModSeqSub(node, texmod, frame);
    }
}

s32 DoAnimateTree(struct atree *atree, s32 nextseq, s32 frame, s32 interrupt, s32 update, f32 time) {
    atreeseq *entry;
    s32 didtrans;
    animinfo *anim = &atree->animinfo;
    struct anode *owner = atree->root;
    s32 texframe;

    if (atree == NULL || atree->root == NULL || anim == NULL) {
        return 0;
    }
    didtrans = AnimateTree(time, anim, nextseq, frame, interrupt);
    if (didtrans & 8) {
        AnimFixPos(owner);
        anim->setpanim = 1;
    }
    if (update > 0 && anim->seqheader != NULL) {
        entry = &anim->seqheader[anim->animseq];
        if (entry->flags & 1) {
            texframe = anim->numframes - (s32)(0.5 + anim->frame) - 1;
        } else {
            texframe = (s32)(0.5 + anim->frame);
        }
        DoSeqTexMods(NODE_OBJ(owner), entry, texframe);
        AnimateNode(owner, anim, update);
    }
    return didtrans;
}

s32 AnimateATree(struct atree *atree, s32 nextseq, s32 interrupt) {
    return DoAnimateTree(atree, nextseq, 0, interrupt, 1, 0.0f);
}

static inline void DoSeqTexModsCopy(mbnode *node, atreeseq *seq, s32 frame) {
    s32 i;
    for (i = 0; i < seq->ntexmods; i++) {
        TEXMOD *texmod = &seq->texmods[i];
        s32 period = texmod->nframes * texmod->rate;
        if (frame > period && seq->repeat != 0 && period > 1) {
            frame %= period;
        }
        DoTexModSeqSub(node, texmod, frame);
    }
}
s32 AnimateATreeFrame(struct atree *atree, s32 seq, s32 frame, s32 update) {
    animinfo *info = &atree->animinfo;
    struct anode *root = atree->root;
    s32 res = AnimateTreeFrameInterp(0.0f, info, seq, frame, frame);

    if (update > 0) {
        if (info->seqheader != NULL) {
            DoSeqTexModsCopy(NODE_OBJ(root), &info->seqheader[seq], frame);
        }
        AnimateNode(root, info, update);
    }
    return res;
}

#ifdef PLATFORM_PC
extern int pc_tree_generation;   /* mb_tree.c */
/* port/host/heroview.c: AnimateATreeFrame between two frames too, so that a move is smooth at any frame rate */
void pc_animate_tree(struct atree *atree, s32 seq, f32 at) {
    animinfo *info = &atree->animinfo;
    s32 frame = (s32)at;

    AnimateTreeFrameInterp(at - (f32)frame, info, seq, frame, frame + 1);
    if (info->seqheader != NULL) {
        DoSeqTexModsCopy(NODE_OBJ(atree->root), &info->seqheader[seq], frame);
    }
    AnimateNode(atree->root, info, 1);
}
#endif

/* needs #pragma dont_inline on: stops AtreeInitLists from inlining AtreeSetEmpty (36 -> 58 instructions) ; no pragma-free source found */
#pragma dont_inline on
void AtreeSetEmpty(void) {
    s32 i;

#ifdef PLATFORM_PC
    pc_tree_generation++;
#endif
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

static inline void AtreeSetEmptyCopy(void) {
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
#ifdef PLATFORM_PC
            anodemax = 0x8000; /* room for Veteran Mode's enemies, a split party's and everybody's effects */
#endif
        }
        AnodeMax = anodemax;
        AtreeNodeList = AllocMem(anodemax * sizeof(anode));
    }
    if (AnimDataList == NULL) {
        if (animmax < 0) {
            animmax = 0xC00;
#ifdef PLATFORM_PC
            animmax = 0x8000;
#endif
        }
        AnimDataMax = animmax;
        AnimDataList = AllocMem(animmax * sizeof(animdata));
    }
#ifdef PLATFORM_PC
    pc_tree_generation++;
#endif
    AtreeSetEmptyCopy();
}

void AtreeListLock(s32 level) {
    atree_count[level] = NumAtreeList;
    AtreeNodeListLock[level] = (sptr)AtreeNodeList;
    AtreeDataListLock[level] = (sptr)AnimDataList;
}

void AtreeInitLists(s32 level) {
    s32 i;

    NumAtreeList = atree_count[level];
    for (i = NumAtreeList; i < MAX_ATREE_LISTS; i++) {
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

s32 AtreeFindSeq(struct atree *atree, char *desc) {
    s32 off;
    s32 i;
    animinfo *p;
    u8 *base;

    p = (animinfo *)((u8 *)&atree->animinfo);
    i = 0;
    off = 0;
    base = (u8 *)p->seqheader;
    for (; i < p->numseqs; i++, off += sizeof(atreeseq)) {
        if (strcmp((char *)(base + off), desc) == 0) {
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

static inline s32 AtreeFindNodeIdxCopy(char *names, s32 count, char *name, s32 len) {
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

sptr AtreeFindNode(struct atree *atree, char *desc, s32 maxlen) {
    s32 idx = AtreeFindNodeIdxCopy((char *)atree->anodeinfo, atree->nanodes, desc, maxlen);

    if (idx >= 0) {
        return (sptr)atree->firstanode[idx].node;
    }
    return 0;
}

void InitTexMods(atreelist *list, s32 model) {
    s32 i;

#ifdef PC_PTR8
    list = ATREE_LIST(list);
#endif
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

#ifdef PC_PTR8
    list = ATREE_LIST(list);
#endif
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

#ifdef PC_PTR8
    list = ATREE_LIST(list);
#endif
    if (list != NULL) {
        for (i = 0; i < list->ntexmods; i++) {
            entry = &list->texmods[i];
            if (entry->atree == -1) {
                DoTexModSub(entry);
            }
        }
    }
}

