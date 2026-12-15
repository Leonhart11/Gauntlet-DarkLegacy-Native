/* game/mb/mb_tree.c: 0x800BA084-0x800BB5F4. From sabishii-bit's Gauntlet decomp (game/mb/mb_tree.c), names mapped to this project's symbols. */
#include "types.h"
#include "game/mbnode.h"

/*
 * mb_tree.c - MB scene-graph node tree (MB_TREE.OBJ).
 *
 * The MB render tree: node alloc/insert/remove, per-node attribute setters
 * (ZMod/Alpha/Color/Flags/Scale/AltTex/AmbientAdd/UVIndex/UVScaleAdd/Texscroll),
 * fog, and the top-level MBTreeInit that also boots the object/blit/poly lists.
 * Node struct: +0x30 pos vec3, +0x60 flags, +0x74 child/next link.
 *
 * Range 0x800BA084..0x800BB5F4 (25 fns). Owns .sbss globals 0x80344EA8..0x80344EE0
 * and its own .sdata2 pool 0x80348CA0..0x80348CC4. Anchored names from the Xbox
 * shell3D PDB (MB_TREE.OBJ): MBTreeInit (biggest fn, inits subsystems),
 * MBTreeSetUVScaleAdd ('Too many UV Scale Add nodes active'). GC emits this module
 * in a scrambled (near-reverse) order; the remaining setter/alloc/remove helpers
 * are left fn_ pending per-field verification. cflags_demo, C++ exceptions on.
 *
 * Matching TU. MBNewNode uses documented, user-approved source compatibility
 * factoring below; its original header/inline provenance remains unproven.
 */


typedef struct MBUVScaleAdd {
    f32 uScale;
    f32 uAdd;
    f32 vScale;
    f32 vAdd;
} MBUVScaleAdd;

extern mbnode* gMBOverlayDistObjNode;
extern mbnode* gMBDistObjNode;
extern mbnode* gMBSortObjNode;
extern mbnode* gMBPostSceneRoot;
extern mbnode* gSceneRoot;
extern mbnode* gMBPreSceneRoot;
extern mbnode* defaultBlitList;
extern mbnode* gDiag_DE8;
extern mbnode* gDiag_DEC;
extern mbnode* gPolyCtx;

/* .sbss (emitted in reverse definition order) */
mbnode* gMBFreeNodes;
mbnode* gMBPsysRoot;
mbnode* gMBPsysDrawNode;
mbnode* gMBFontNode;
mbnode* parent_of_remove_node;
mbnode* gMBTreeRoot;
s32 gMBNodeCount;

/* .bss: per-texture UV scale/add table and texture-scroll table (the latter
 * is filled by g3d/auxanim.c) */
typedef struct MBTexScroll {
    f32 x0;
    f32 y0;
    f32 x1;
    f32 y1;
} MBTexScroll;
MBUVScaleAdd gMBUVScaleAdd[64];
MBTexScroll gMBTexScroll[64];
extern f32 gIdentityMatrix[16];
extern f32 gOneVector[4];
extern void* gWinGlobals;

const char sTooManyUVScaleAddStr[] = "Too many UV Scale Add nodes active\n";
const char sTooManyNodesStr[] = "Too many nodes";

static f32 MBTreePoolHugeFloat(void)
{
    return 1e37f;
}

void MBRemoveNodeChild(mbnode* node);
mbnode* MBNodeLastSibling(mbnode* node);
mbnode* MBNodePrevNode(mbnode* node);
void MBNodeInsert(mbnode* node, mbnode* parent);
extern void MBRemovePsys(mbnode* node);
extern void* AllocMem(u32 size);
extern void FatalError(const char* text, s32 errorCode);
extern void ErrorPrintf(const char* format, ...);
extern void CopyMat4(const f32* src, f32* dst);
extern void MBInitObjects(s32 enable);
extern void MBInitBlits(s32 makeNodes);
extern void MBInitPolys(s32 useHash);
extern void reset_timer_funcFYB(s32 layer);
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

typedef struct MBClearGlobals {
    u8 _pad0[0x30];
    MBClearRecord* records;
} MBClearGlobals;

void MBClearTexscroll(void)
{
    MBClearGlobals* globals = gWinGlobals;
    MBClearModel** model;
    s32 i;

    for (i = 0; i < globals->records[0].state; i++) {
        MBClearRecord* record = &globals->records[i];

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
void MBTreeClearUVScaleAdd(mbnode* node, s32 index, s32 recurse)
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
    if (recurse != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeClearUVScaleAdd(child, index, 2);
    }
    if (recurse != 2) {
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

/* 0x800BA1BC */
void MBTreeSetUVScaleAdd(f32 uScale, f32 uAdd, f32 vScale, f32 vAdd,
                         mbnode* node, s32 recurse)
{
    MBUVScaleAdd* entries;
    MBUVScaleAdd* entry;

    entries = gMBUVScaleAdd;
    if (1.0 == uScale && 0.0 == uAdd && 1.0 == vScale && 0.0 == vAdd) {
        if (node->flags & 0x10000000) {
            if (node->flags & 0x10000000) {
                entries[node->tex_shift_idx].uScale = 1e37f;
                MBTreeClearUVScaleAdd(node, -1, recurse);
            }
        }
        return;
    }

    if (node->flags & 0x10000000)
        entries[node->tex_shift_idx].uScale = 1e37f;

    entry = &entries[63];
    while (entry-- != entries) {
        if (entry->uScale > 1e36) {
            entry->uScale = uScale;
            entry->uAdd = uAdd;
            entry->vScale = vScale;
            entry->vAdd = vAdd;
            if (entry->uScale > 1e36)
                entry->uScale = 1e36f;
            MBTreeClearUVScaleAdd(node, entry - entries, recurse);
            return;
        }
    }

    ErrorPrintf(sTooManyUVScaleAddStr);
}

/* 0x800BA2C4 */
void MBTreeClearFlags(mbnode* node, u32 flags, s32 recurse)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->flags &= ~flags;
    if (recurse != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeClearFlags(child, flags, 2);
    }
    if (recurse != 2) {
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
void MBTreeSetFlags(mbnode* node, u32 flags, s32 recurse)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->flags |= flags;
    if (recurse != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetFlags(child, flags, 2);
    }
    if (recurse != 2) {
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
void MBTreeSetScale(mbnode* node, f32 r, f32 g, f32 b)
{
    if (node == 0) {
        return;
    }
    node->flags |= 8;
    node->scale[0] = r;
    node->scale[1] = g;
    node->scale[2] = b;
}

/* 0x800BA42C */
void MBTreeSetColor(mbnode* node, u32 color, s32 recurse)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->color = color;
    node->flags |= 0x100;
    if (recurse != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetColor(child, color, 2);
    }
    if (recurse != 2) {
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
void MBTreeSetAmbientAdd(mbnode* node, s32 value, s32 recurse)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->ambient_add = (s16)value;
    if (recurse != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetAmbientAdd(child, value, 2);
    }
    if (recurse != 2) {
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
void MBTreeSetAltTex(mbnode* node, s32 index, s32 texture, s32 recurse)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->texchangeidx = (s16)index;
    node->texaltidx = texture;
    if (recurse != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetAltTex(child, index, texture, 2);
    }
    if (recurse != 2) {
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
void MBTreeSetZMod(mbnode* node, f32 value, s32 recurse)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->zsort_add = value;
    if (recurse != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetZMod(child, value, 2);
    }
    if (recurse != 2) {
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
void MBTreeSetAlpha(mbnode* node, s32 alpha, s32 recurse)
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
    if (recurse != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetAlpha(child, alpha, 2);
    }
    if (recurse != 2) {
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
void MBTreeSetZsortAdd(mbnode* node, s32 index, s32 recurse)
{
    mbnode* child;

    goto outer_test;
outer_body:
    node->zmod = (s16)index;
    if (recurse != 0 && (child = node->child) != 0 &&
        (child->flags & 0x10) == 0) {
        MBTreeSetZsortAdd(child, index, 2);
    }
    if (recurse != 2) {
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
    const f32* matrix = gIdentityMatrix;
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

    gMBNodeCount = 0;
    gMBTreeRoot = 0;
    gMBFreeNodes = 0;
    MBInitObjects(1);
    MBInitBlits(1);
    MBInitPolys(1);

    node = MBTreeCreateInitializedNode(9);
    gMBPsysDrawNode = node;
    node->flags |= 4;

    node = MBTreeCreateInitializedNode(15);
    gMBFontNode = node;
    node->flags |= 4;

    node = MBTreeCreateInitializedNode(1);
    gMBPsysRoot = node;

    MBTreeMoveAfter(gDiag_DEC, gMBPreSceneRoot);
    MBTreeMoveAfter(gSceneRoot, gDiag_DEC);
    MBTreeMoveAfter(gMBPsysRoot, gSceneRoot);
    MBTreeMoveAfter(gMBPostSceneRoot, gMBPsysRoot);
    MBTreeMoveAfter(gMBSortObjNode, gMBPostSceneRoot);
    MBTreeMoveAfter(gPolyCtx, gMBSortObjNode);
    MBTreeMoveAfter(gMBDistObjNode, gPolyCtx);
    MBTreeMoveAfter(gPolyCtx, gMBPsysDrawNode);
    MBTreeMoveAfter(defaultBlitList, gMBDistObjNode);
    MBTreeMoveAfter(gMBFontNode, defaultBlitList);
    MBTreeMoveAfter(gDiag_DE8, gMBFontNode);
    MBTreeMoveAfter(gMBOverlayDistObjNode, gDiag_DE8);

    for (i = 0; i < 64; i++)
        gMBUVScaleAdd[i].uScale = 1e37f;

    reset_timer_funcFYB(3);
}

/* 0x800BACF8 - MBNodeOrder: move node immediately before sibling. */
void MBNodeOrder(mbnode* node, mbnode* sibling)
{
    mbnode* previous;
    mbnode* parent;

    if (node->parent != (parent = sibling->parent))
        return;

    if (parent == 0)
        previous = gMBTreeRoot;
    else
        previous = parent->child;

    if (previous == 0) {
        previous = 0;
    } else if (previous == sibling) {
        previous = 0;
    } else {
        while (previous != 0 && previous->next != sibling)
            previous = previous->next;
        if (previous == 0)
            previous = 0;
    }

    if (previous != 0)
        previous->next = sibling->next;
    else
        parent->child = sibling->next;
    sibling->next = node->next;
    node->next = sibling;
}

/* 0x800BAD90 */
void MBCompVertScaleAddUV(void) {}

/* 0x800BAD94 - MBNodeSetParent */
void MBNodeSetParent(mbnode* node, mbnode* new_parent)
{
    u8 unused[8];
    mbnode* old_parent;
    mbnode* previous;

    old_parent = node->parent;
    if (old_parent == 0 || old_parent != new_parent) {
        if (old_parent != 0 && old_parent->child == node) {
            old_parent->child = node->next;
        } else {
            mbnode* current;

            if (old_parent == 0)
                current = gMBTreeRoot;
            else
                current = old_parent->child;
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
            if (previous != 0)
                previous->next = node->next;
        }

        node->next = 0;
        node->parent = new_parent;
        if (new_parent == 0) {
            if (gMBTreeRoot == 0) {
                gMBTreeRoot = node;
            } else {
                previous = MBNodeLastSibling(gMBTreeRoot);
                previous->next = node;
            }
        } else if (new_parent->child == 0) {
            new_parent->child = node;
        } else {
            previous = MBNodeLastSibling(new_parent->child);
            previous->next = node;
        }
    }
}

static inline mbnode* MBNodePrevNodeInline(mbnode* node)
{
    mbnode* current;

    if (node->parent == 0) {
        current = gMBTreeRoot;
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

/* 0x800BAEAC - MBRemoveNode */
mbnode* MBRemoveNode(mbnode* node, s32 remove_children)
{
    u8 unused[8];
    mbnode* parent;
    mbnode* previous;
    mbnode* child;
    mbnode* tail;

    if (node == 0)
        return 0;
    if (node->type == 0)
        return 0;

    if (node->flags & 0x10000000) {
        if (node->flags & 0x10000000) {
            gMBUVScaleAdd[node->tex_shift_idx].uScale = 1e37f;
            MBTreeClearUVScaleAdd(node, -1, 0);
        }
    }

    parent = node->parent;
    parent_of_remove_node = parent;
    if (remove_children) {
        MBRemoveNodeChild(node->child);
        node->child = 0;
    }

    if (node->type == 14 && node->data != 0) {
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
        MBRemovePsys(node);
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
    } else if (node == gMBTreeRoot) {
        child = node->child;
        if (child == 0) {
            gMBTreeRoot = node->next;
        } else {
            gMBTreeRoot = child;
            child = node->child;
            while (child->next != 0) {
                child->parent = 0;
                child = child->next;
            }
            child->parent = 0;
            child->next = node->next;
        }
    } else {
        previous = MBNodePrevNodeInline(node);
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
    node->next = gMBFreeNodes;
    gMBFreeNodes = node;
    return 0;
}

/* 0x800BB164 */
void MBRemoveNodeChild(mbnode* node)
{
    u8 unused[8];
    mbnode* current = node;
    MBUVScaleAdd* entries = gMBUVScaleAdd;
    MBUVScaleAdd* entry;
    f32 default_scale = 1e37f;

    while (current != 0) {
        node = current;

        if (node->child != 0)
            MBRemoveNodeChild(node->child);
        if (node->flags & 0x10000000) {
            if (node->flags & 0x10000000) {
                (entry = &entries[node->tex_shift_idx])->uScale = default_scale;
                MBTreeClearUVScaleAdd(node, -1, 1);
            }
        }
        current = node->next;
        if (node->type == 14 && node->data != 0) {
            mbnode* psys_root = gMBPsysRoot;
            mbnode* old_parent = node->parent;

            if (old_parent == 0 || old_parent != psys_root) {
                if (old_parent != 0 && old_parent->child == node) {
                    old_parent->child = node->next;
                } else {
                    mbnode* previous = MBNodePrevNode(node);
                    if (previous != 0)
                        previous->next = node->next;
                }
                node->next = 0;
                MBNodeInsert(node, psys_root);
            }
            MBRemovePsys(node);
        } else {
            node->type = 0;
            node->child = 0;
            node->parent = 0;
            node->next = gMBFreeNodes;
            gMBFreeNodes = node;
        }
    }
}

/*
 * Source compatibility factoring, approved 2026-09-06. MWCC's inline-helper
 * boundaries reproduce MBNewNode's saved-register allocation without object
 * rewriting. These shared bodies also define the public entry points, so
 * allocation/insertion edits have one source of truth. The append argument
 * preserves the two existing call boundaries (last-sibling versus local walk).
 * This is not a claim that these macros appeared in the original source.
 */
#define MB_NODE_CREATE_BODY \
{ \
    mbnode* node; \
 \
    if (gMBFreeNodes != 0) { \
        node = gMBFreeNodes; \
        gMBFreeNodes = node->next; \
    } else { \
        node = AllocMem(0x80); \
        node->id = gMBNodeCount; \
        gMBNodeCount++; \
        if (gMBNodeCount >= 0x3000) \
            FatalError(sTooManyNodesStr, 0x804000); \
    } \
    return node; \
}

#define MB_NODE_INSERT_BODY(append_statement) \
{ \
    node->parent = parent; \
    if (parent == 0) { \
        mbnode* head; \
 \
        if ((head = gMBTreeRoot) == 0) { \
            gMBTreeRoot = node; \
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
mbnode* MBNewNode(mbnode* parent, const f32* matrix, s32 type)
{
    u8 unused[8];
    mbnode* node;

    if (matrix == 0)
        matrix = gIdentityMatrix;
    if (type == 0)
        type = 1;

    node = MBCreateNodeInline();

    if (node != 0) {
        MBNodeInit(node, type);
        CopyMat4(matrix, node->mat[0]);
        MBNodeInsertInline(node, parent);
    }
    return node;
}

/* 0x800BB3AC */
void MBNodeInit(mbnode* node, s32 type)
{
    node->type = type;
    CopyMat4(gIdentityMatrix, node->mat[0]);
    node->scale[0] = gOneVector[0];
    node->scale[1] = gOneVector[1];
    node->scale[2] = gOneVector[2];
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

/* 0x800BB4CC */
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
        current = gMBTreeRoot;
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
