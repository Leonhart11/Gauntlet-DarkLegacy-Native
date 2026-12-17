#ifndef GAME_ANIM_ATREE_H
#define GAME_ANIM_ATREE_H

#include "types.h"
#include "game/atree.h"
#include "game/g3d/auxanim.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Xbox atreelist: per-model atree/texmod/psys table (head of anim.ps2) */
typedef struct atreelist {
    /* 0x00 */ s16 natrees;
    /* 0x02 */ s16 version;
    /* 0x04 */ struct atreeinfo *atreeinfo;
    /* 0x08 */ s32 ntexmods;
    /* 0x0C */ TEXMOD *texmods;
    /* 0x10 */ s32 npsys;
    /* 0x14 */ u8 *psys;        /* WORLDPSYS records (0x138 each) */
} atreelist; /* 0x18 */

/* animdata: per-node animation channel state: three channel groups (PYR,
 * position, scale), each with the previous/next keyframe values and the x
 * vector CalcAnimation blends from. Xbox: struct animdata (0xA0). */
typedef struct animdata {
    /* 0x00 */ void *seq;
    /* 0x04 */ s32 used;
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

/* Xbox atreeseq: one animation sequence, reached as animinfo.seqheader[n] */
typedef struct atreeseq {
    /* 0x00 */ char name[0x20];
    /* 0x20 */ s16 numframes;
    /* 0x22 */ s16 framerate;
    /* 0x24 */ s16 repeat;
    /* 0x26 */ s16 fixpos;
    /* 0x28 */ s16 ntexmods;
    /* 0x2A */ s16 flags;
    /* 0x2C */ TEXMOD *texmods;
} atreeseq; /* 0x30 */

/* Xbox anodeinfo: one serialized node-description record.  The Xbox has
 * char mbdesc[0x20] at 0x00; the GC code reads the node name from the first
 * 0x14 bytes and passes 0x14.. to AudioSetListenerPos for audio nodes. */
typedef struct anodeinfo {
    /* 0x00 */ char name[0x14];
    /* 0x14 */ u8 audioParams[0xC];
    /* 0x20 */ f32 initpos[3];
    /* 0x2C */ s16 type;
    /* 0x2E */ s16 flags;
    /* 0x30 */ s32 mbflags;
    /* 0x34 */ s32 offset;
    /* 0x38 */ s32 parentidx;
} anodeinfo; /* 0x3C */

struct animheader; /* Xbox animheader (0x1C); anim.c */

/* Xbox atreeheader (misc.h Id=3300, 0x38): one tree definition of an
 * atreelist, at atreeinfo[i].offset from the list. AtreeMatch returns it and
 * AtreeInit takes it; SetupAtreeList swaps and relocates it, and AtreeInitSub
 * copies seq, animheader and oanimheader into the new tree's animinfo. */
typedef struct atreeheader {
    /* 0x00 */ atreeseq *seq;
    /* 0x04 */ struct animheader *animheader;
    /* 0x08 */ OANIMHDR *oanimheader;
    /* 0x0C */ anodeinfo *nodeinfo;
    /* 0x10 */ s32 numnodes;
    /* 0x14 */ s32 numseqs;
    /* 0x18 */ char prefix[30];
    /* 0x36 */ s16 model;
} atreeheader; /* 0x38 */

/* Xbox WORLDPSYS particle-system record (0x138, Xbox field names;
 * mb_particle.c has it as WorldPsys).  world.c matches id against the
 * character after "PSYS" in a world object's name. */
typedef struct WORLDPSYS {
    u32 version;
    u16 preset;
    s8 id;
    s8 dummy;
    u32 flags;
    u32 flag_enables;
    u32 enables;
    u32 maxp;
    u32 maxdir;
    u32 maxpos;
    f32 e_lifefade[2];
    f32 p_lifefade[2];
    u32 reserved1;
    u32 reserved2;
    f32 e_angle;
    u32 p_texcnt;
    char p_texname[32];
    f32 e_dir[3];
    f32 e_vol[3];
    f32 e_rate[4];
    f32 e_rate_rand;
    f32 p_gravity;
    f32 p_drag;
    f32 p_speed;
    u32 p_rgba[4];
    f32 p_width[4];
    f32 e_delay;
    f32 p_reserved1b;
    f32 p_reserved1c;
    f32 p_reserved1d;
    f32 p_reserved2[4];
    f32 p_reserved3[4];
    f32 p_reserved4[4];
    f32 p_reserved5[4];
    f32 p_reserved6[4];
    f32 p_reserved7[4];
    f32 p_reserved8a;
    f32 p_reserved8b;
    f32 p_reserved8c;
    u32 checksum;
} WORLDPSYS;

typedef struct atreeinfo {
    char name[0x20];
    s32 offset;
} atreeinfo; /* 0x24 */

extern void* AtreeListList[24];
extern char AtreeListPrefix[24][0x10];
extern s32 AtreeListModel[24];
extern s32 NumAtreeList;
extern s32 MaxNumAnimData;
extern s32 MaxNumAnodes;
extern s32 AnimDataMax;
extern animdata * AnimDataList;
extern s32 AnimDataFirstFree;
extern s32 AnimDataNum;
extern s32 AnodeMax;
extern anode * AtreeNodeList;
extern s32 AtreeNodeFirstFree;
extern s32 AtreeNumNodes;

void AtreeSetEmpty(void);
anode *AtreeNodeLastSibling(struct anode *anode);
anode *AtreeNodePrevNode(struct anode *anode, struct anode *root);
void AtreeRemovePsysSub(struct anode *anode);
void AtreeRemoveNodeChild(anode *child);
void AtreeRemoveNodeSub(struct anode *anode);
anode *AtreeRemoveNode(struct anode *anode, s32 delchildren, struct anode *root);
anode *AtreeInitSub(struct atreeheader *atreeheader, struct atree *atree, char *prefix, s32 flags, s32 fatal);
void AtreeNodeInit(struct anode *anode, struct anode *parent, char *mbdesc, s32 *info, anodeinfo *nodeinfo, s32 model);
void AtreeNodeInsert(struct anode *anode, struct anode *parent, struct anode *root);
anode *AtreeCreateNodes(s32 num);
animdata *GetAnimData(void);
void AnimateNode(struct anode *anode, animinfo *info, s32 update);
anode *AtreeInit(struct atreeheader *atreeheader, struct atree *atree, char *prefix, s32 flags);
void AtreeXlatPSys(WORLDPSYS *PSys);
s32 SetupAtreeList(atreelist *list, s32 model, s32 index);
atreeheader *AtreeMatch(struct atreelist *list, char *desc, s32 warn);
anode *AtreeListInit(u8 *atreelist, char *desc, struct atree *atree, char *prefix, s32 flags);
s32 AtreeModel(void *list);
void AtreeKillPsys(struct atree *atree);
void AtreeNodeSetParent(struct anode *anode, struct anode *newparent, struct anode *root, s32 setmb);
void AtreeDelete(struct atree *atree);
anode *AtreeFindMbidxNode(struct anode *anode, u32 mbidx);
s32 DoAnimateTree(struct atree *atree, s32 nextseq, s32 frame, s32 interrupt, s32 update, f32 time);
s32 AnimateATree(struct atree *atree, s32 nextseq, s32 interrupt);
s32 AnimateATreeFrame(struct atree *atree, s32 seq, s32 frame, s32 update);
void AtreeAlloc(s32 anodemax, s32 animmax);
void AtreeListLock(s32 level);
void AtreeInitLists(s32 level);
s32 AtreeFindSeq(struct atree *atree, char *desc);
s32 AtreeHeaderFindSeq(atreeheader *atreehdr, char *desc);
s32 AtreeFindNodeIdx(char *anodeinfo, s32 nanodes, char *desc, s32 maxlen);
s32 AtreeFindNode(struct atree *atree, char *desc, s32 maxlen);
void InitTexMods(atreelist *list, s32 model);
s32 FindTexMod(atreelist *list, const char *name, TEXMOD **tmod);
void DoTexMods(atreelist *list);

#ifdef __cplusplus
}
#endif

#endif
