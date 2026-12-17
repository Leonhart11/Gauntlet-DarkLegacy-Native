#ifndef GAME_SFX_PSFX_H
#define GAME_SFX_PSFX_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Player data: each of the 16 files in Gauntlet/PDATA (ARC DWF FAL HYE JAC JES
 * KNI MED MIN OGR SOR TIG UNI VAL WAR WIZ) is a WAD (`u32 dirOffset; u32
 * count; u32 0; u32 0;`, then the payloads, then `count` 16-byte entries
 * `char tag[4]` (stored reversed), `u32 offset; u32 count; u32 count`) with
 * three chunks: SFXX (plyr_sfx rows, 0x50 apart), DAMG (plyr_damage rows,
 * 0x58 apart) and PDAT (one 0x180-byte plyr_data). The data is little-endian;
 * LoadPlyrData byte-swaps every numeric field. All three structs are the
 * Xbox PDB records of the same names (misc.h), field for field.
 *
 * Shipped values (all 16 files): fight/speed/armor/magic min-max are pairs
 * within 100..999 with min < max; height 5.0, width 1.5, attny 4.4, coly 2.5. */
/* SFXX row. WAR's sfx[0] reads: fxdesc "DRAGKEY_PART", snddesc "R_WRIST",
 * nextfxidx -1, zmod 200, alphamod 150, offset {0,0,2}, maxlen 0.5, radius 5,
 * scale 2, color 0x7FFFFFFF; WIZ's sfx[0] has nextfxidx 1. */
typedef struct plyr_sfx {
    /* 0x00 */ u32 flags;
    /* 0x04 */ u32 nextfxidx;      /* next row in the chain, -1 = none */
    /* 0x08 */ s32 sfxidx;         /* PlayerSfxInit: texture or custom effect of fxdesc */
    /* 0x0C */ s32 sndidx;         /* PlayerSfxInit: sound, or node, of snddesc */
    /* 0x10 */ char fxdesc[16];
    /* 0x20 */ char snddesc[16];
    /* 0x30 */ s16 zmod;
    /* 0x32 */ s16 alphamod;
    /* 0x34 */ f32 offset[3];
    /* 0x40 */ f32 maxlen;
    /* 0x44 */ f32 radius;
    /* 0x48 */ f32 scale;
    /* 0x4C */ u32 color;
} plyr_sfx;                        /* 0x50 == the SFXX stride */

/* DAMG row. WAR's dmg[0] reads: type 4, dmgtype 33, hitrad 3, radius 5, minrad
 * 0, delay 0.25, amount -0.5, fxidx 1, hitfxidx/loopfxidx/next -1, startframe
 * 6. fxidx, hitfxidx and loopfxidx index plyr_data.sfx. */
typedef struct plyr_damage {
    /* 0x00 */ s16 type;
    /* 0x02 */ s16 flags;
    /* 0x04 */ u32 dmgtype;        /* PDB: enum DMG_TYPE */
    /* 0x08 */ f32 hitrad;
    /* 0x0C */ f32 radius;
    /* 0x10 */ f32 minrad;
    /* 0x14 */ f32 delay;
    /* 0x18 */ f32 mintime;
    /* 0x1C */ f32 maxtime;
    /* 0x20 */ f32 angle;
    /* 0x24 */ f32 arc;
    /* 0x28 */ f32 pitch;
    /* 0x2C */ f32 offset[3];
    /* 0x38 */ f32 amount;
    /* 0x3C */ f32 speed_min;
    /* 0x40 */ f32 speed_max;
    /* 0x44 */ f32 weight;
    /* 0x48 */ s16 fxidx;
    /* 0x4A */ s16 hitfxidx;
    /* 0x4C */ s16 loopfxidx;
    /* 0x4E */ s16 next;
    /* 0x50 */ s16 startframe;
    /* 0x52 */ s16 endframe;
    /* 0x54 */ s16 helpidx;
    /* 0x56 */ s16 dummy;
} plyr_damage;                     /* 0x58 == the DAMG stride */

typedef struct plyr_data {
    /* 0x000 */ s16 numsfx;        /* plyr_sfx row count                      */
    /* 0x002 */ s16 numdamage;     /* plyr_damage row count                   */
    /* 0x004 */ u8* sfx;           /* plyr_sfx[numsfx]; MBGetFromWad("SFXX")  */
    /* 0x008 */ u8* damage;        /* plyr_damage[numdamage]; "DAMG"          */
    /* 0x00C */ s16 turboAclose;
    /* 0x00E */ s16 turboAlow;
    /* 0x010 */ s16 turboAstep;
    /* 0x012 */ s16 turboA360;
    /* 0x014 */ s16 turboAthrow;
    /* 0x016 */ s16 turboB;
    /* 0x018 */ s16 turboC1;
    /* 0x01A */ s16 turboC2;
    /* 0x01C */ s16 combo1;
    /* 0x01E */ s16 combo2;
    /* 0x020 */ s16 combohit;
    /* 0x022 */ s16 victory;
    /* 0x024 */ s32 initflag;      /* 1 once the sfx rows are initialised     */
    /* 0x028 */ f32 fight_min;     /* PlayerUpdateAtts: min + 5 per level,   */
    /* 0x02C */ f32 fight_max;     /* capped at max (same for the others)    */
    /* 0x030 */ f32 speed_min;
    /* 0x034 */ f32 speed_max;
    /* 0x038 */ f32 armor_min;
    /* 0x03C */ f32 armor_max;
    /* 0x040 */ f32 magic_min;
    /* 0x044 */ f32 magic_max;
    /* 0x048 */ f32 height;        /* load_player_geo: Player.col_height = h*0.5 */
    /* 0x04C */ f32 width;         /* load_player_geo: Player.col_radius         */
    /* 0x050 */ f32 attny;         /* load_player_geo: Player.anchor_pos[1]      */
    /* 0x054 */ f32 coly;          /* load_player_geo: Player.anchor_fwd[1]      */
    /* 0x058 */ f32 powerup_time;  /* PlayerAddPowerup multiplies its scale by it */
    /* 0x05C */ f32 weapon_offset[3];  /* PlayerStartMissile mode 1 origin */
    /* 0x068 */ f32 weapon_fx_offset[10][3]; /* weapon-hold FX, by level / 10 */
    /* 0x0E0 */ f32 weapon_fx_scale[10][3];  /* weapon-hold FX, by level / 10 */
    /* 0x158 */ f32 turboa_offset[3];  /* PlayerStartMissile mode 2 origin */
    /* 0x164 */ f32 familiar_offset[3];      /* familiar node position       */
    /* 0x170 */ f32 fam_proj_offset[3];      /* PlayerMotion projectile      */
    /* 0x17C */ f32 streakfwdmul;      /* combat.c: SfxSetStreak's last arg */
} plyr_data;                       /* 0x180 == the shipped PDAT stride */

#ifdef __MWERKS__
/* offset-exact size guard against the shipped record */
typedef char _plyr_data_size_check[sizeof(plyr_data) == 0x180 ? 1 : -1];
typedef char _plyr_sfx_size_check[sizeof(plyr_sfx) == 0x50 ? 1 : -1];
typedef char _plyr_damage_size_check[sizeof(plyr_damage) == 0x58 ? 1 : -1];
#endif

/* psfx.c's own records for the same data (its views of plyr_sfx,
 * plyr_damage and the player), declared here only as pointer types. */
struct PlyrSfx;
struct PlyrDamage;
struct Player;
struct PsfxLightColors;

/* The loaded record for each active player. */
extern plyr_data *PlayerData[4];
extern u8 *partner_parent;
extern s32 weaptrail_dalpha;
extern struct PsfxLightColors plight_color;
extern void *plyr_data_mem[16];

void LoadPdataFile(void);
void LoadPlyrData(s32 index, s32 alttype, s32 doresolve);
void ClearPlyrData(s32 index);
void ClearAllPlyrData(void);
void PlayerSfxClearData(struct PlyrSfx *sfx, s32 num);
void PlayerSfxInitData(struct Player *pp, struct PlyrSfx *sfx, s32 num, void *atreelist);
void PlayerSfxInit(struct Player *pp, struct PlyrSfx *sfx, void *list);
void PlayerDoWeapTrail(struct Player *pp);
s32 PlyrSfxDoDamageSub(struct Player *pp, struct PlyrDamage *damage, s32 attatch, f32 *loc);
void PlyrSfxDoDamage(struct Player *pp, s32 dmgidx, f32 pframe, f32 frame,
                     struct Player *partner, f32 *loc);
s32 DoPlyrSfx(s32 *pp, s32 fxidx, f32 *fxpos, s32 attatch, s32 pfxidx);
s32 DoPlyrSfxSub(struct Player *pp, struct PlyrSfx *sfx, f32 *tpos, s32 attatch, u32 fxflags, s32 pfxidx);
void PsfxDoParticle(struct Player *pp, struct PlyrSfx *sfx, s32 pfxidx);

#ifdef __cplusplus
}
#endif

#endif
