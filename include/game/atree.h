#ifndef GAME_ATREE_H
#define GAME_ATREE_H

#include "types.h"

struct anodeinfo;     /* Xbox anodeinfo (0x3C) = AtreeNodeDef in
                       * game/anim/atree.h; never defined under this tag:
                       * atree.c stores an AtreeNodeDef* into it          */
struct atreeseq;      /* Xbox atreeseq (misc.h Id=3262, 0x30); defined in
                       * game/anim/atree.h; anim.c and pb_diag.c define
                       * their own copies                                  */

/*
 * atree.h -- the animation-tree instance record and the two sub-records every
 * animated game object embeds. All three match the Xbox PDB field for field:
 *
 *   struct atree     misc.h     Id=2219  Size=0x48
 *   struct anode     misc.h     Id=3255  Size=0x28
 *   struct animinfo  graphics.h Id=3256  Size=0x38
 */

/* -- anode (0x28): one node of a live animation tree. -- */
typedef struct anode {
    /* 0x00 */ void* obj;          /* scene node handle (PDB: struct mbnode*) */
    /* 0x04 */ struct anode* parent;
    /* 0x08 */ struct anode* child;
    /* 0x0C */ struct anode* next;
    /* 0x10 */ f32 x;              /* PDB: initpos[3]                        */
    /* 0x14 */ f32 y;
    /* 0x18 */ f32 z;
    /* 0x1C */ void* anim;         /* PDB: union data                        */
    /* 0x20 */ s32 type;
    /* 0x24 */ f32 frame;          /* PDB: int offset                        */
} anode;                           /* size 0x28 */

/* -- animinfo (0x38): atree playback state.  Embedded at atree+0x04, so an
 *    object that embeds an atree has its animinfo 4 bytes further in. -- */
typedef struct animinfo {
    /* 0x00 */ struct atreeseq* seqheader;
    /* 0x04 */ void* animheader;
    /* 0x08 */ void* oanimheader;
    /* 0x0C */ s16 numseqs;
    /* 0x0E */ s16 animseq;
    /* 0x10 */ s16 numframes;
    /* 0x12 */ s8  setpanim;
    /* 0x13 */ u8  flags;
    /* 0x14 */ f32 transfrac;
    /* 0x18 */ f32 frame;
    /* 0x1C */ s16 animseq0;
    /* 0x1E */ s16 active;
    /* 0x20 */ f32 starttime;
    /* 0x24 */ f32 transtime;
    /* 0x28 */ f32 animscale;
    /* 0x2C */ f32 seqscale;
    /* 0x30 */ f32 atime;
    /* 0x34 */ s16 repeat;
    /* 0x36 */ u16 stage;
} animinfo;                        /* size 0x38 */

/* -- atree (0x48): the instance an animated object embeds. -- */
typedef struct atree {
    /* 0x00 */ anode* root;
    /* 0x04 */ animinfo animinfo;
    /* 0x3C */ s32 nanodes;
    /* 0x40 */ anode* firstanode;
    /* 0x44 */ struct anodeinfo* anodeinfo;
} atree;                           /* size 0x48 */

/* One animation track of one sequence as stored in the file, little-endian
 * (Xbox animseqinfo). */
typedef struct animseqinfo {
    /* 0x00 */ u16 type;    /* which channels are keyed, and how */
    /* 0x02 */ u16 size;    /* key stride, the keysize argument of CalcAnimData */
    /* 0x04 */ u32 animidx; /* offset of the keys in the animation data */
} animseqinfo;

/* Xbox atreeheader (misc.h Id=3300, 0x38): the tree definition AtreeMatch
 * returns and AtreeInit takes. atree.c, critter.c and pb_diag.c also define
 * the same record locally as `atreeheader`. AtreeInitSub copies seqheader,
 * animheader and oanimheader into the new tree's animinfo. */
typedef struct AtreeDefinition {
    /* 0x00 */ struct atreeseq* seqheader;
    /* 0x04 */ void* animheader;
    /* 0x08 */ void* oanimheader;
    /* 0x0C */ struct AtreeNodeDef* nodes;
    /* 0x10 */ s32 nodeCount;
    /* 0x14 */ s32 sequenceCount;
    /* 0x18 */ char objectPrefix[0x1E];
    /* 0x36 */ s16 objectIndex;
} AtreeDefinition; /* 0x38 */

#endif /* GAME_ATREE_H */
