#ifndef GAME_OBJGRP_H
#define GAME_OBJGRP_H

#include "types.h"

struct mbnode;

/* -- OBJGRP (misc.h Id=2284, 0x68): world transform + collision block -- */
typedef struct OBJGRP {
    f32 worldmat[4][4];      /* 0x00 */
    f32 attn_pos[4];         /* 0x40 */
    f32 coll_pos[4];         /* 0x50 */
    struct mbnode *node;     /* 0x60 */
    s32 flags;               /* 0x64 */
} OBJGRP;                     /* size 0x68 */

#endif /* GAME_OBJGRP_H */
