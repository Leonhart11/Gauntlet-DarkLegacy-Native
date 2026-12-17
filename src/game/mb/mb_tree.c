#include "types.h"
#include "game/mb/mb_tree.h"
#include "game/mbnode.h"
#include "game/ps2/ml_timer.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/ml_mem.h"
#include "game/mb/mb_poly.h"
#include "game/mb/mb_objects.h"
#include "game/mb/mb_particle.h"
#include "game/mb/mb_blit.h"
#include "game/pbwindow.h"

/*
 * mb_tree.c - MB scene-graph node tree (Xbox MB_TREE.OBJ).
 *
 * The MB render tree: node alloc/insert/remove, per-node attribute setters
 * (ZMod/Alpha/Color/Flags/Scale/AltTex/AmbientAdd/UVScaleAdd/Texscroll),
 * the empty fog hook, and MBTreeInit, which also inits the object/blit/poly
 * lists. Node: struct mbnode (game/mbnode.h; flags +0x60, parent +0x74,
 * child +0x78, next +0x7C).
 *
 * .text 0x800BA084..0x800BB5F4 (25 functions), .sbss 0x80344EC8..0x80344EE8,
 * .sdata2 0x80348CA0..0x80348CC8. Built with cflags_demo's flags written out
 * plus -lang=c (configure.py).
 *
 * MBTreeSetUVIndex (0x800BA0FC) is the recursive setter of tex_shift_idx,
 * shaped like the other MBTreeSet* (Xbox 0x63, like SetColor/SetAltTex).
 * Xbox MBTreeClearUVScaleAdd (0x2F) frees a node's slot and calls it with -1;
 * GC has no copy of its own (dead-stripped) but inlines it in MBRemoveNode,
 * MBRemoveNodeChild and, written out, MBTreeSetUVScaleAdd (its doubled
 * flags test). Restoring it as a function matches.
 */

/* .sbss (reverse definition order: MBNumNodes 0x80344EC8 .. MBEmptyNodes 0x80344EE0) */
mbnode* MBEmptyNodes;
mbnode* gMBPsysRoot;
mbnode* MBPsysDrawNode;
mbnode* MBFontNode;
mbnode* parent_of_remove_node;
mbnode* MBNodeHead;
s32 MBNumNodes;

/* .bss: UV scale/add slots (selected by a node's tex_shift_idx) and the
 * per-texture scroll table (filled by g3d/auxanim.c, read by pb_objregs.cpp) */
MBUVScaleAdd MB_tex_shift_node[64];
MBTexScroll MB_tex_shift_tex[64];

const char sTooManyUVScaleAddStr[] = "Too many UV Scale Add nodes active\n";
const char sTooManyNodesStr[] = "Too many nodes";

static f32 MBTreePoolHugeFloat(void)
{
    return 1e37f;
}

void MBRemoveNodeChild(mbnode* child);
mbnode* MBNodeLastSibling(mbnode* node);
mbnode* MBNodePrevNode(mbnode* node);
void MBNodeInsert(mbnode* node, mbnode* parent);
void MBNodeInit(mbnode* node, s32 type);
mbnode* MBCreateNode(void);

/* 0x800BA084 */
typedef struct MBClearVertex {
    u16 _pad0;
    u16 flags;
    u8 _pad4[12];
} MBClearVertex;

typedef struct MBClearModel {
    u8 _pad0[0x48];
    u32 vertexCount;
    u8 _pad4C[0x0C];
    MBClearVertex* vertices;
} MBClearModel;

typedef struct MBClearRecord {
    s32 state;
    MBClearModel* model;
    u8 _pad8[8];
} MBClearRecord;

void MBClearTexscroll(void)
{
    PBGLOBAL* globals = pbg;
    MBClearModel** model;
    s32 i;

    for (i = 0; i < ((MBClearRecord*)globals->model_p)[0].state; i++) {
        MBClearRecord* record = &((MBClearRecord*)globals->model_p)[i];

        model = &record->model;
        if (record[1].state == 0) {
            u32 j;

            for (j = 0; j < (*model)->vertexCount; j++) {
                (*model)->vertices[j].flags &= ~0x40;
            }
        }
    }
}


/* 0x800BA0FC */
void MBTreeSetUVIndex(mbnode* node, s32 index, s32 subtree)
{
    mbnode* child;

    goto outer_test;
outer_body:
    if (index == -1) {
        node->flags &= ~0x10000000;
    } else {
        node->tex_shift_idx = (u8)index;
        node->flags |= 0x10000000;
    }
    if (subtree != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetUVIndex(child, index, 2);
    }
    if (subtree != 2) {
        goto done;
    }
    goto sibling_test;
sibling_body:
    node = node->next;
    if (node == 0 || (node->flags & 0x10) == 0) {
        goto outer_test;
    }
sibling_test:
    if (node != 0) {
        goto sibling_body;
    }
outer_test:
    if (node != 0) {
        goto outer_body;
    }
done:
    return;
}

/* Inlined in its callers; the GC DOL has no copy (see the file comment). */
void MBTreeClearUVScaleAdd(mbnode* node, s32 subtree)
{
    if (node->flags & 0x10000000) {
        MB_tex_shift_node[node->tex_shift_idx].uScale = 1e37f;
        MBTreeSetUVIndex(node, -1, subtree);
    }
}

/* 0x800BA1BC */
void MBTreeSetUVScaleAdd(f32 uscale, f32 uadd, f32 vscale, f32 vadd,
                         mbnode* node, s32 subtree)
{
    MBUVScaleAdd* entries;
    MBUVScaleAdd* entry;

    entries = MB_tex_shift_node;
    if (1.0 == uscale && 0.0 == uadd && 1.0 == vscale && 0.0 == vadd) {
        if (node->flags & 0x10000000) {
            /* MBTreeClearUVScaleAdd written out: the call stores with add+stfs
             * instead of stfsx through `entries` */
            if (node->flags & 0x10000000) {
                entries[node->tex_shift_idx].uScale = 1e37f;
                MBTreeSetUVIndex(node, -1, subtree);
            }
        }
        return;
    }

    if (node->flags & 0x10000000)
        entries[node->tex_shift_idx].uScale = 1e37f;

    entry = &entries[63];
    while (entry-- != entries) {
        if (entry->uScale > 1e36) {
            entry->uScale = uscale;
            entry->uAdd = uadd;
            entry->vScale = vscale;
            entry->vAdd = vadd;
            if (entry->uScale > 1e36)
                entry->uScale = 1e36f;
            MBTreeSetUVIndex(node, entry - entries, subtree);
            return;
        }
    }

    Errorf(sTooManyUVScaleAddStr);
}

/* 0x800BA2C4 */
void MBTreeClearFlags(mbnode* node, u32 flags, s32 subtree)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->flags &= ~flags;
    if (subtree != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeClearFlags(child, flags, 2);
    }
    if (subtree != 2) {
        goto done;
    }
    goto sibling_test;
sibling_body:
    node = node->next;
    if (node == 0 || (node->flags & 0x10) == 0) {
        goto outer_test;
    }
sibling_test:
    if (node != 0) {
        goto sibling_body;
    }
outer_test:
    if (node != 0) {
        goto outer_body;
    }
done:
    return;
}

/* 0x800BA368 */
void MBTreeSetFlags(mbnode* node, u32 flags, s32 subtree)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->flags |= flags;
    if (subtree != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetFlags(child, flags, 2);
    }
    if (subtree != 2) {
        goto done;
    }
    goto sibling_test;
sibling_body:
    node = node->next;
    if (node == 0 || (node->flags & 0x10) == 0) {
        goto outer_test;
    }
sibling_test:
    if (node != 0) {
        goto sibling_body;
    }
outer_test:
    if (node != 0) {
        goto outer_body;
    }
done:
    return;
}

/* 0x800BA408 */
void MBTreeSetScale(mbnode* node, f32 scalex, f32 scaley, f32 scalez)
{
    if (node == 0) {
        return;
    }
    node->flags |= 8;
    node->scale[0] = scalex;
    node->scale[1] = scaley;
    node->scale[2] = scalez;
}

/* 0x800BA42C */
void MBTreeSetColor(mbnode* node, u32 color, s32 subtree)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->color = color;
    node->flags |= 0x100;
    if (subtree != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetColor(child, color, 2);
    }
    if (subtree != 2) {
        goto done;
    }
    goto sibling_test;
sibling_body:
    node = node->next;
    if (node == 0 || (node->flags & 0x10) == 0) {
        goto outer_test;
    }
sibling_test:
    if (node != 0) {
        goto sibling_body;
    }
outer_test:
    if (node != 0) {
        goto outer_body;
    }
done:
    return;
}

/* 0x800BA4D0 */
void MBTreeSetAmbientAdd(mbnode* node, s32 ambientadd, s32 subtree)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->ambient_add = (s16)ambientadd;
    if (subtree != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetAmbientAdd(child, ambientadd, 2);
    }
    if (subtree != 2) {
        goto done;
    }
    goto sibling_test;
sibling_body:
    node = node->next;
    if (node == 0 || (node->flags & 0x10) == 0) {
        goto outer_test;
    }
sibling_test:
    if (node != 0) {
        goto sibling_body;
    }
outer_test:
    if (node != 0) {
        goto outer_body;
    }
done:
    return;
}

/* 0x800BA56C */
void MBTreeSetAltTex(mbnode* node, s32 texchangeidx, s32 texaltidx, s32 subtree)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->texchangeidx = (s16)texchangeidx;
    node->texaltidx = texaltidx;
    if (subtree != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetAltTex(child, texchangeidx, texaltidx, 2);
    }
    if (subtree != 2) {
        goto done;
    }
    goto sibling_test;
sibling_body:
    node = node->next;
    if (node == 0 || (node->flags & 0x10) == 0) {
        goto outer_test;
    }
sibling_test:
    if (node != 0) {
        goto sibling_body;
    }
outer_test:
    if (node != 0) {
        goto outer_body;
    }
done:
    return;
}

/* 0x800BA614 */
void MBTreeSetZsortAdd(mbnode* node, f32 zsort_add, s32 subtree)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->zsort_add = zsort_add;
    if (subtree != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetZsortAdd(child, zsort_add, 2);
    }
    if (subtree != 2) {
        goto done;
    }
    goto sibling_test;
sibling_body:
    node = node->next;
    if (node == 0 || (node->flags & 0x10) == 0) {
        goto outer_test;
    }
sibling_test:
    if (node != 0) {
        goto sibling_body;
    }
outer_test:
    if (node != 0) {
        goto outer_body;
    }
done:
    return;
}

/* 0x800BA6B4 */
s32 MBTreeGetAlpha(mbnode* node)
{
    return 0xFF - node->alpha;
}

/* 0x800BA6C0 */
void MBTreeSetAlpha(mbnode* node, s32 alpha, s32 subtree)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->alpha = (u8)(0xFF - alpha);
    if (alpha > 0) {
        node->flags |= 0x200;
    } else {
        node->flags &= ~0x200;
    }
    if (subtree != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetAlpha(child, alpha, 2);
    }
    if (subtree != 2) {
        goto done;
    }
    goto sibling_test;
sibling_body:
    node = node->next;
    if (node == 0 || (node->flags & 0x10) == 0) {
        goto outer_test;
    }
sibling_test:
    if (node != 0) {
        goto sibling_body;
    }
outer_test:
    if (node != 0) {
        goto outer_body;
    }
done:
    return;
}

/* 0x800BA784 */
void MBTreeSetZMod(mbnode* node, s32 zmod, s32 subtree)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->zmod = (s16)zmod;
    if (subtree != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetZMod(child, zmod, 2);
    }
    if (subtree != 2) {
        goto done;
    }
    goto sibling_test;
sibling_body:
    node = node->next;
    if (node == 0 || (node->flags & 0x10) == 0) {
        goto outer_test;
    }
sibling_test:
    if (node != 0) {
        goto sibling_body;
    }
outer_test:
    if (node != 0) {
        goto outer_body;
    }
done:
    return;
}


static inline void MBTreeMoveAfter(mbnode* node, mbnode* after)
{
    mbnode* previous;

    if (after->parent == node->parent) {
        previous = MBNodePrevNode(node);
        if (previous != 0)
            previous->next = node->next;
        else
            node->parent->child = node->next;
        node->next = after->next;
        after->next = node;
    }
}

static inline mbnode* MBTreeCreateInitializedNode(s32 type)
{
    const f32* matrix = unitmat;
    mbnode* node = MBCreateNode();

    if (node != 0) {
        MBNodeInit(node, type);
        CopyMat4(matrix, node->mat[0]);
        MBNodeInsert(node, 0);
    }
    return node;
}

/* 0x800BA820 */
void MBTreeInit(void)
{
    mbnode* node;
    s32 i;

    MBNumNodes = 0;
    MBNodeHead = 0;
    MBEmptyNodes = 0;
    MBInitObjects(1);
    MBInitBlits(1);
    MBInitPolys(1);

    node = MBTreeCreateInitializedNode(9);
    MBPsysDrawNode = node;
    node->flags |= 4;

    node = MBTreeCreateInitializedNode(15);
    MBFontNode = node;
    node->flags |= 4;

    node = MBTreeCreateInitializedNode(1);
    gMBPsysRoot = node;

    MBTreeMoveAfter(MBBlitFirstNode, MBFirstParentNode);
    MBTreeMoveAfter(MBObjectParentNode, MBBlitFirstNode);
    MBTreeMoveAfter(gMBPsysRoot, MBObjectParentNode);
    MBTreeMoveAfter(MBPreSortParentNode, gMBPsysRoot);
    MBTreeMoveAfter(MBSortObjParentNode, MBPreSortParentNode);
    MBTreeMoveAfter((mbnode *)MBPolyDefaultNode.value, MBSortObjParentNode);
    MBTreeMoveAfter(MBDistObjParentNode, (mbnode *)MBPolyDefaultNode.value);
    MBTreeMoveAfter((mbnode *)MBPolyDefaultNode.value, MBPsysDrawNode);
    MBTreeMoveAfter(MBBlitDefaultNode, MBDistObjParentNode);
    MBTreeMoveAfter(MBFontNode, MBBlitDefaultNode);
    MBTreeMoveAfter(MBBlitLastNode, MBFontNode);
    MBTreeMoveAfter(MBLastObjParentNode, MBBlitLastNode);

    for (i = 0; i < 64; i++)
        MB_tex_shift_node[i].uScale = 1e37f;

    reset_timer_funcFYB(3);
}

/* 0x800BACF8 - MBNodeOrder: move `sibling` to just after `node` (both must
 * have the same parent). */
void MBNodeOrder(mbnode* first, mbnode* second)
{
    mbnode* previous;
    mbnode* parent;

    if (first->parent != (parent = second->parent))
        return;

    if (parent == 0)
        previous = MBNodeHead;
    else
        previous = parent->child;

    if (previous == 0) {
        previous = 0;
    } else if (previous == second) {
        previous = 0;
    } else {
        while (previous != 0 && previous->next != second)
            previous = previous->next;
        if (previous == 0)
            previous = 0;
    }

    if (previous != 0)
        previous->next = second->next;
    else
        parent->child = second->next;
    second->next = first->next;
    first->next = second;
}

/* 0x800BAD90 - empty on GC (also on Xbox: 1 byte); gauntworld.c and
 * gamemain.c still pass fog colour/type/range parameters. */
void MBCompVertScaleAddUV(s32 color, s32 type, f32 min, f32 max, f32 nearw, f32 farw, f32 density) {}

static inline mbnode* MBNodePrevSibling(mbnode* node)
{
    mbnode* current;
    mbnode* previous;

    if (node->parent == 0)
        current = MBNodeHead;
    else
        current = node->parent->child;
    if (current == 0) {
        previous = 0;
    } else if (current == node) {
        previous = 0;
    } else {
        while (current != 0 && current->next != node)
            current = current->next;
        if (current == 0)
            previous = 0;
        else
            previous = current;
    }
    return previous;
}

/* 0x800BAD94 - MBNodeSetParent */
void MBNodeSetParent(mbnode* node, mbnode* newparent)
{
    mbnode* old_parent;
    mbnode* previous;

    old_parent = node->parent;
    if (old_parent == 0 || old_parent != newparent) {
        if (old_parent != 0 && old_parent->child == node) {
            old_parent->child = node->next;
        } else {
            previous = MBNodePrevSibling(node);
            if (previous != 0)
                previous->next = node->next;
        }

        node->next = 0;
        node->parent = newparent;
        if (newparent == 0) {
            if (MBNodeHead == 0) {
                MBNodeHead = node;
            } else {
                previous = MBNodeLastSibling(MBNodeHead);
                previous->next = node;
            }
        } else if (newparent->child == 0) {
            newparent->child = node;
        } else {
            previous = MBNodeLastSibling(newparent->child);
            previous->next = node;
        }
    }
}

/* 0x800BAEAC - MBRemoveNode */
mbnode* MBRemoveNode(mbnode* node, s32 delchildren)
{
    mbnode* parent;
    mbnode* previous;
    mbnode* child;
    mbnode* tail;

    if (node == 0)
        return 0;
    if (node->type == 0)
        return 0;

    if (node->flags & 0x10000000) {
        MBTreeClearUVScaleAdd(node, 0);
    }

    parent = node->parent;
    parent_of_remove_node = parent;
    if (delchildren) {
        MBRemoveNodeChild(node->child);
        node->child = 0;
    }

    if (node->type == 14 && node->data.psys != 0) {
        mbnode* psys_root = gMBPsysRoot;

        parent = node->parent;
        if (parent == 0 || parent != psys_root) {
            if (parent != 0 && parent->child == node) {
                parent->child = node->next;
            } else {
                previous = MBNodePrevNode(node);
                if (previous != 0)
                    previous->next = node->next;
            }
            node->next = 0;
            MBNodeInsert(node, psys_root);
        }
        MBRemovePsys((u8 *)node);
        return 0;
    }

    if (parent != 0 && parent->child == node) {
        if (node->child == 0) {
            parent->child = node->next;
        } else {
            parent->child = node->child;
            child = node->child;
            while (child->next != 0) {
                child->parent = parent;
                child = child->next;
            }
            child->parent = parent;
            child->next = node->next;
        }
    } else if (node == MBNodeHead) {
        child = node->child;
        if (child == 0) {
            MBNodeHead = node->next;
        } else {
            MBNodeHead = child;
            child = node->child;
            while (child->next != 0) {
                child->parent = 0;
                child = child->next;
            }
            child->parent = 0;
            child->next = node->next;
        }
    } else {
        previous = MBNodePrevSibling(node);
        if (previous != 0) {
            if (node->child == 0) {
                previous->next = node->next;
            } else {
                previous->next = node->child;
                parent = previous->parent;
                tail = node->child;
                while (tail->next != 0) {
                    tail->parent = parent;
                    tail = tail->next;
                }
                tail->parent = parent;
                tail->next = node->next;
            }
        }
    }

    node->type = 0;
    node->child = 0;
    node->parent = 0;
    node->next = MBEmptyNodes;
    MBEmptyNodes = node;
    return 0;
}

/* 0x800BB164 */
void MBRemoveNodeChild(mbnode* child)
{
    u8 unused[8];
    mbnode* current = child;

    while (current != 0) {
        child = current;

        if (child->child != 0)
            MBRemoveNodeChild(child->child);
        if (child->flags & 0x10000000) {
            MBTreeClearUVScaleAdd(child, 1);
        }
        current = child->next;
        if (child->type == 14 && child->data.psys != 0) {
            mbnode* psys_root = gMBPsysRoot;
            mbnode* old_parent = child->parent;

            if (old_parent == 0 || old_parent != psys_root) {
                if (old_parent != 0 && old_parent->child == child) {
                    old_parent->child = child->next;
                } else {
                    mbnode* previous = MBNodePrevNode(child);
                    if (previous != 0)
                        previous->next = child->next;
                }
                child->next = 0;
                MBNodeInsert(child, psys_root);
            }
            MBRemovePsys((u8 *)child);
        } else {
            child->type = 0;
            child->child = 0;
            child->parent = 0;
            child->next = MBEmptyNodes;
            MBEmptyNodes = child;
        }
    }
}

/*
 * MBNewNode needs the create and insert bodies inlined: calling MBCreateNode/
 * MBNodeInsert instead fails the build (tested). The macros give the inline
 * copies and the out-of-line definitions one body. The append argument is
 * the one difference: MBNewNode's copy calls MBNodeLastSibling, MBNodeInsert
 * walks the list itself (MBNodeAppend, inlined); swapping them fails (tested).
 * Not a claim that the original source used macros.
 */
#define MB_NODE_CREATE_BODY \
{ \
    mbnode* node; \
 \
    if (MBEmptyNodes != 0) { \
        node = MBEmptyNodes; \
        MBEmptyNodes = node->next; \
    } else { \
        node = AllocMem(0x80); \
        node->id = MBNumNodes; \
        MBNumNodes++; \
        if (MBNumNodes >= 0x3000) \
            FatalErrorC(sTooManyNodesStr, 0x804000); \
    } \
    return node; \
}

#define MB_NODE_INSERT_BODY(append_statement) \
{ \
    node->parent = parent; \
    if (parent == 0) { \
        mbnode* head; \
 \
        if ((head = MBNodeHead) == 0) { \
            MBNodeHead = node; \
            return; \
        } \
        append_statement; \
        return; \
    } \
 \
    { \
        mbnode* head = parent->child; \
 \
        if (head == 0) { \
            parent->child = node; \
            return; \
        } \
        append_statement; \
    } \
}

static inline mbnode* MBCreateNodeInline(void)
MB_NODE_CREATE_BODY

static inline void MBNodeInsertInline(mbnode* node, mbnode* parent)
MB_NODE_INSERT_BODY(MBNodeLastSibling(head)->next = node)

/* 0x800BB29C */
mbnode* MBNewNode(mbnode* parent, const f32* mat, s32 type)
{
    u8 unused[8];
    mbnode* node;

    if (mat == 0)
        mat = unitmat;
    if (type == 0)
        type = 1;

    node = MBCreateNodeInline();

    if (node != 0) {
        MBNodeInit(node, type);
        CopyMat4(mat, node->mat[0]);
        MBNodeInsertInline(node, parent);
    }
    return node;
}

/* 0x800BB3AC */
void MBNodeInit(mbnode* node, s32 type)
{
    node->type = type;
    CopyMat4(unitmat, node->mat[0]);
    node->scale[0] = unitvector[0];
    node->scale[1] = unitvector[1];
    node->scale[2] = unitvector[2];
    node->flags = 0;
    node->color = 0;
    node->alpha = 0;
    node->zmod = 0;
    node->index = 0;
    node->parent = 0;
    node->child = 0;
    node->next = 0;
    node->zsort_add = 0.0f;
    node->ambient_add = 0;
    node->texchangeidx = -1;
    node->texaltidx = 0;
}

/* 0x800BB448 */
mbnode* MBCreateNode(void)
MB_NODE_CREATE_BODY

static void MBNodeAppend(mbnode* node, mbnode* head)
{
    mbnode* tail = head;
    mbnode* next = head->next;

    while (next != 0 && next != head) {
        tail = next;
        next = next->next;
    }
    tail->next = node;
}

/* 0x800BB4CC */
void MBNodeInsert(mbnode* node, mbnode* parent)
MB_NODE_INSERT_BODY(MBNodeAppend(node, head))

#undef MB_NODE_CREATE_BODY
#undef MB_NODE_INSERT_BODY

/* 0x800BB55C */
mbnode* MBNodeLastSibling(mbnode* node)
{
    mbnode* result = node;
    mbnode* next;

    for (next = node->next; next != 0 && next != node; next = next->next) {
        result = next;
    }
    return result;
}

/* 0x800BB588 */
mbnode* MBNodePrevNode(mbnode* node)
{
    mbnode* current;

    if (node->parent == 0) {
        current = MBNodeHead;
    } else {
        current = node->parent->child;
    }
    if (current == 0) {
        return 0;
    }
    if (current == node) {
        return 0;
    }
    while (current != 0 && current->next != node) {
        current = current->next;
    }
    if (current == 0) {
        return 0;
    }
    return current;
}
