#ifndef GAME_WORLDDATA_H
#define GAME_WORLDDATA_H

#include "types.h"

/*
 * Per-level records hanging off level_data (game/leveldata.h) and world_data:
 * the camera tuning record (level_data.camera / world_data.cameras) and the
 * boss-camera record (level_data.bosscam / world_data.bosscams).
 *
 * Field names and offsets: Xbox misc.h struct camera_data (Id=3269, 0x6C)
 * and struct bosscam_data (Id=3273, 0x54). The short fields (dir,
 * pitch_dir, attcam, enemax, special_radius) are s16 as on Xbox;
 * gauntworld.c byte-swaps them with SwapU16. world_data is in
 * game/world/gauntworld.h.
 */

typedef struct camera_data {
    /* 0x00 */ s16 dir;
    /* 0x02 */ s16 pitch_dir;
    /* 0x04 */ f32 dp;
    /* 0x08 */ f32 minpitch;
    /* 0x0C */ f32 min[3];         /* world-space camera bounds minimum */
    /* 0x18 */ f32 max[3];         /* world-space camera bounds maximum */
    /* 0x24 */ u8  limits_start_event[2]; /* Xbox: char limits; char start_event */
    /* 0x26 */ s16 attcam;
    /* 0x28 */ f32 att_data;
    /* 0x2C */ f32 minrad;         /* minimum follow distance */
    /* 0x30 */ f32 maxrad;         /* maximum follow distance */
    /* 0x34 */ s16 enemax;
    /* 0x36 */ s16 special_radius;
    /* 0x38 */ f32 maxpitch;
    /* 0x3C */ f32 pitchsub;
    /* 0x40 */ f32 pitchmul;
    /* 0x44 */ f32 pitchadd;
    /* 0x48 */ f32 distmuladd;
    /* 0x4C */ f32 distmulfac;
    /* 0x50 */ f32 distmulmin;
    /* 0x54 */ f32 distmulmax;
    /* 0x58 */ f32 smooth;
    /* 0x5C */ f32 minyaw;
    /* 0x60 */ f32 maxyaw;
    /* 0x64 */ f32 bossminrad;
    /* 0x68 */ f32 bossmaxrad;
} camera_data; /* 0x6C */

typedef struct bosscam_data {
    /* 0x00 */ u32 flags;          /* Xbox enum BOSSCAM_FLAGS bits (Xbox: int) */
    /* 0x04 */ f32 maxyaw;
    /* 0x08 */ f32 cosmaxyaw;
    /* 0x0C */ f32 mindist;
    /* 0x10 */ f32 minpdist;
    /* 0x14 */ f32 maxdist;
    /* 0x18 */ f32 maxpdist;
    /* 0x1C */ f32 minpitch;
    /* 0x20 */ f32 maxpitch;
    /* 0x24 */ f32 minattn[3];
    /* 0x30 */ f32 maxattn[3];
    /* 0x3C */ f32 keyattn[3];
    /* 0x48 */ f32 wizattn[3];
} bosscam_data; /* 0x54 */

#endif /* GAME_WORLDDATA_H */
