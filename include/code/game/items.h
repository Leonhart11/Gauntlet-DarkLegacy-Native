#ifndef CODE_GAME_ITEMS_H
#define CODE_GAME_ITEMS_H

#include "types.h"
#include "game/objgrp.h"
#include "game/atree.h"
#include "game/worldobj.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Gauntlet Dark Legacy item / world-object system (Xbox ITEMS.OBJ).
 *
 * Struct sizes and offsets are those of the Xbox PDB records
 * (research/xbox_symbols/misc.h, game.h, audio.h); the GC code agrees (items.o
 * indexes the item array with `mulli rX,idx,240`, sizeof(item) = 0xF0).
 */

struct iteminfo;
struct Critter;
struct mbnode;
struct Player;
struct item;
struct worldobj;

/* Camera/lookout waypoint record: Xbox struct LOOKOUT (misc.h, 0x6C) = {OBJGRP objgrp;
 * s16 next; s16 param}.  The OBJGRP members are spelled out here; AddLocatorInstList
 * fills worldmat through add_arrow's matrix argument.  An embedded `OBJGRP objgrp`
 * builds the same main.dol (tested), but also needs the field accesses in
 * enemy.c and critter.c changed. */
typedef struct LOOKOUT {
    /* 0x00 */ f32 worldmat[4][4]; /* == OBJGRP.worldmat; [3][0..2] = position */
    /* 0x40 */ f32 attn_pos[4];    /* == OBJGRP.attn_pos */
    /* 0x50 */ f32 coll_pos[4];    /* == OBJGRP.coll_pos */
    /* 0x60 */ struct mbnode* node;/* == OBJGRP.node */
    /* 0x64 */ s32 flags;          /* == OBJGRP.flags */
    /* 0x68 */ s16 next;
    /* 0x6A */ s16 param;
} LOOKOUT; /* 0x6C */

/* Per-type static item description (WORLDINFO iteminfo table, worlds.ps2). */
typedef struct iteminfodata {
    /* 0x00 */ s32 subtype;      /* enum item_subtype */
    /* 0x04 */ s16 coltype;
    /* 0x06 */ s16 colflags;
    /* 0x08 */ f32 radius;
    /* 0x0C */ f32 height;
    /* 0x10 */ f32 xdim;
    /* 0x14 */ f32 zdim;
    /* 0x18 */ f32 coloffset[3];
    /* 0x24 */ char desc[16];
    /* 0x34 */ u32 mbflags;
    /* 0x38 */ u32 properties;
    /* 0x3C */ s16 value;
    /* 0x3E */ s16 armor;
    /* 0x40 */ s16 hitpoints;
    /* 0x42 */ s16 activetype;
    /* 0x44 */ s16 activeoff;
    /* 0x46 */ s16 activeon;
    /* 0x48 */ struct atreeheader* atreeheader;
} iteminfodata; /* 0x4C */

typedef struct iteminfo {
    /* 0x00 */ s32 type;        /* enum item_type */
    /* 0x04 */ iteminfodata info;
} iteminfo; /* 0x50 */

/* A placed item record embedded in WORLDINFO before it is expanded into an
 * Item.  This is the Xbox PDB layout and matches the GC loader byte-for-byte. */
typedef struct iteminst {
    /* 0x00 */ s16 index;
    /* 0x02 */ s8  minplayers;
    /* 0x03 */ s8  flags;
    /* 0x04 */ s16 ctriidx;
    /* 0x06 */ s16 nctris;
    /* 0x08 */ char desc[16];
    /* 0x18 */ f32 pos[3];
    /* 0x24 */ f32 pyr[3];
    /* 0x30 */ u8  params[12];
} iteminst; /* 0x3C */

/* World locator record (Xbox locator), read by AddLocatorInstList: delay goes
 * to a transmitter's delay or a lookout's param; next is a lookout's next, or
 * the start-transmitter / player-start index. */
typedef struct locator {
    /* 0x00 */ u8  type;
    /* 0x01 */ u8  delay;
    /* 0x02 */ s16 next;
    /* 0x04 */ f32 pos[3];
    /* 0x10 */ f32 pyr[3];
} locator; /* 0x1C */


/* Item.data, the per-item-type union.  Xbox: `union __unnamed data` at item+0xDC,
 * size 0x14 (misc.h Id=3251), eleven variants at offset 0.  Item.info->type
 * selects the variant (Xbox enum item_type: ITEM_POWERUP=1 .. ITEM_SOUND=13);
 * ProcessItems switches on it (cases 1, 2, 3, 4, 5, 8, 9, 10, 12, 13).
 * A field is typed where a GC access shows its width and signedness (cited on
 * the member); the others stay raw arrays named after the PDB field.  Offsets
 * are relative to the union (Item+0xDC). */

/* ITEM_POWERUP (info->type 1).  PDB powerupdata, misc.h Id=3317. */
typedef struct powerupdata {
    /* 0x00 */ u32 properties;  /* GrabPowerup case 8/9: PlayerAddPowerup flags */
    /* 0x04 */ s32 value;       /* GrabPowerup: gold/key/health amount       */
    /* 0x08 */ f32 duration;    /* GrabPowerup case 8/9: PlayerAddPowerup's
                                 * last argument; boss.c StartSpewItem sets it */
    /* 0x0C */ struct item* container;  /* the chest it came from: DeleteItem
                                 * and DamageItem act on it when type == 1   */
    /* 0x10 */ s16 nograb;      /* ProcessItems case 1: `> 0` then
                                 * `-= vb_elapsed`, a s16 countdown         */
    /* 0x12 */ s16 dummy;       /* no GC access                              */
} powerupdata; /* 0x14 */

/* ITEM_CONTAINER (info->type 2).  PDB containerdata, misc.h Id=3327. */
typedef struct containerdata {
    /* 0x00 */ s16 index;       /* OpenChest: `>= 0`, then indexes
                                 * WorldInfo.iteminfo[]                     */
    /* 0x02 */ s16 timer;       /* ProcessItems case 2: `- vb_elapsed`,
                                 * clamped at 0, then tested `& 8`           */
    /* 0x04 */ f32 yaw;         /* ProcessItems case 2: loaded into the yaw
                                 * slot of the CreateYPRMatrix argument      */
    /* 0x08 */ struct mbnode* attatch;  /* OpenChest: passed to
                                 * MBNodeSetParent as the parent             */
    /* 0x0C */ struct item* contents;   /* OpenChest stores the item it just
                                 * created here; ProcessItems case 2 reads it */
    /* 0x10 */ s16 value;       /* items.c OpenChest: count/amount copied
                                 * into the dropped powerup's value          */
    /* 0x12 */ s16 temp;        /* no GC access                              */
} containerdata; /* 0x14 */

/* ITEM_GENERATOR (info->type 3).  PDB gendata, misc.h Id=3328.  Every field is
 * used by ProcessItems case 3 or the helpers it calls (generate_now,
 * place_logic12/13/14, the counter/genratio update). */
typedef struct gendata {
    /* 0x00 */ s16 etype;         /* `== -1` idle test; generate_enemy type  */
    /* 0x02 */ s8  numenemies;    /* compared against maxenemies, ++ per spawn*/
    /* 0x03 */ s8  maxenemies;
    /* 0x04 */ s8  num_generated; /* `& 1` alternation (ai 0x0E), `>= 3` (0x0C)*/
    /* 0x05 */ s8  tail;          /* previous spawn's enemies slot (ai 0x0D),
                                   * linked through Enemy.prev_enemy/next_enemy */
    /* 0x06 */ s8  strength;      /* generate_enemy argument 3, sign-extended*/
    /* 0x07 */ s8  ai;            /* generate_enemy argument 5; 0x0C..0x0F   */
    /* 0x08 */ s16 counter;       /* spawn delay: set to (s16)(6 * interval *
                                   * (1 + genratio)), counted down by
                                   * generate_now                            */
    /* 0x0A */ u8  flags;         /* byte store of 0 on the ai 0x0C path     */
    /* 0x0B */ u8  interval;      /* read zero-extended into counter         */
    /* 0x0C */ f32 genratio;      /* += 1 / (2 * maxenemies) per spawn, reset
                                   * to 0 once above 1                       */
    /* 0x10 */ f32 ang;           /* added to Enemy.genang_offset            */
} gendata; /* 0x14 */

/* ITEM_ENEMYINFO (info->type 4).  PDB enemydata, game.h Id=3325.  Read by
 * ProcessEnemyItem and its initEnt helper (items.c). */
typedef struct enemydata {
    /* 0x00 */ s16 etype;       /* switch selector and generate_enemy type   */
    /* 0x02 */ s8  strength;    /* generate_enemy argument 3, sign-extended  */
    /* 0x03 */ s8  ai;          /* generate_enemy argument 5, sign-extended  */
    /* 0x04 */ f32 ang;         /* SetItem writes an atan2 yaw here through
                                 * `raw`; nothing reads it                   */
    /* 0x08 */ u32 flags;       /* the `& 1` spawn gate                      */
    /* 0x0C */ f32 rad;         /* scaled by level_data->ene_visrad into
                                 * Enemy.sight and Critter.visrad            */
    /* 0x10 */ s16 interval;    /* 0.1 * interval -> Enemy.idle_time (1 -> 0) */
    /* 0x12 */ s16 pickup;      /* Items index -> Enemy/Critter.gotitem     */
} enemydata; /* 0x14 */

/* ITEM_TRIGGER (info->type 5).  PDB triggerdata, misc.h Id=3294. */
typedef struct triggerdata {
    /* 0x00 */ struct worldobj* target;  /* ActivateSpecialTrigger drives its
                                 * flags/triggerstate/ptriggerstate/nodeptr  */
    /* 0x04 */ s16 flags;       /* ProcessItems case 5 tests 0x40/0x100/0x400;
                                 * ItemCollSub tests 0x200/0x40              */
    /* 0x06 */ s8  id;          /* ActivateSpecialTrigger's `type` key; also
                                 * the tower level / garg argument           */
    /* 0x07 */ s8  nextid;      /* items.c LinkTriggers reads it as s8   */
    /* 0x08 */ struct item* next;       /* items.c LinkTriggers stores the
                                 * successor here; case 5 fans playermask    */
    /* 0x0C */ f32 rad;         /* ItemCollSub case 5: collision radius when
                                 * `> 0`                                     */
    /* 0x10 */ s16 idletime;    /* case 5: `> 0` then `-= vb_elapsed`       */
    /* 0x12 */ s16 camid;       /* case 5: `>= 0`, then indexes the camera
                                 * record array with stride 0x28             */
} triggerdata; /* 0x14 */

/* PDB trapdata, misc.h Id=3333, size 0x8 (the union member for ITEM_TRAP, 6).
 * The GC code reads it only for ITEM_DAMAGETILE (8) items. */
typedef struct trapdata {
    /* 0x00 */ f32 damage;      /* PlayerItemCollision case 8: passed to
                                 * damage_player; EnemyItemCollision case 8:
                                 * passed to damage_enemy                    */
    /* 0x04 */ s16 interval;    /* no GC access                              */
} trapdata; /* 0x8 */

/* ITEM_EXIT (info->type 9).  PDB exitdata, misc.h Id=3329, size 0x8. */
typedef struct exitdata {
    /* 0x00 */ s16 wave;        /* wave id (world << 8 | level): HideExits
                                 * splits it; ProcessItems case 9 narrows it
                                 * to u8 for skip_wave                 */
    /* 0x02 */ u8  __align0[2];
    /* 0x04 */ s32 onexit;      /* case 9: a player bitmask, compared against
                                 * pmask and cleared with 0                  */
} exitdata; /* 0x8 */

/* ITEM_OBSTICLE (info->type 10).  PDB obsticledata, misc.h Id=3332. */
typedef struct obsticledata {
    /* 0x00 */ s16 subtype;    /* SafeRockSetup, guarded by
                                * info->type == 10, compares it as an s16
                                * against 0x29                              */
    /* 0x02 */ s16 strength;    /* EnemyItemCollision case 10 gates on `> 0` */
    /* 0x04 */ s16 flash;       /* case 0xA: decremented, `== 1`, cleared    */
    /* 0x06 */ s16 timer;       /* case 0xA: `+= vb_elapsed`, wrapped 0x3C  */
    /* 0x08 */ f32 vel[3];      /* case 0xA: velocity, added to the position
                                 * scaled by SPF                 */
} obsticledata; /* 0x14 */

/* ITEM_TRANSPORTER (info->type 11).  PDB transdata, misc.h Id=3330, size 0xC.
 * MatchTransporters (guarded by `info->type == 0xB`) matches destid against
 * another transporter's id and stores it in dest; player_collis_trans reads
 * dest. */
typedef struct transdata {
    /* 0x00 */ s32 id;
    /* 0x04 */ s32 destid;
    /* 0x08 */ struct item* dest;
} transdata; /* 0xC */

/* ITEM_ROTATOR (info->type 12).  PDB rotdata, misc.h Id=3290, size 0x10.
 * All four fields are used by ProcessItems case 12. */
typedef struct rotdata {
    /* 0x00 */ struct worldobj* target;  /* YawMat3 is applied to its nodeptr*/
    /* 0x04 */ f32 speed;       /* multiplied by vb_elapsed into an angle   */
    /* 0x08 */ f32 delta;       /* the +/- limit curang is compared against  */
    /* 0x0C */ f32 curang;      /* accumulated by the per-frame angle        */
} rotdata; /* 0x10 */

/* ITEM_SOUND (info->type 13).  PDB sounddata, audio.h Id=3331. */
typedef struct sounddata {
    /* 0x00 */ f32 radius;      /* case 0xD: the attenuation range           */
    /* 0x04 */ s32 sound;       /* case 0xD: DoItemSound's sound argument*/
    /* 0x08 */ struct mbnode* parent;   /* case 0xD: GetWorldMat's node      */
    /* 0x0C */ s16 musicarea;   /* case 0xD: read as s16 into the sub select */
    /* 0x0E */ s16 active;      /* case 0xD: holds vmask / -vinst / 0 and is
                                 * tested both `< 0` and `> 0`               */
    /* 0x10 */ s16 fade;        /* case 0xD: DoItemSound's state argument*/
    /* 0x12 */ s16 flags;       /* PDB: short flags (no GC consumer)         */
} sounddata; /* 0x14 */

/* `raw` is not a PDB member: SetItem's DATA_* macros (items.c) and
 * LoadStage (recorder.c) still write through it. */
typedef union itemdata {
    powerupdata   powerup;
    containerdata container;
    gendata       gen;
    enemydata     enemy;
    triggerdata   trigger;
    trapdata      trap;
    exitdata      exit;
    obsticledata  obsticle;
    transdata     trans;
    rotdata       rot;
    sounddata     sound;
    u8            raw[0x14];
} itemdata; /* 0x14 */

/* A live placed item instance: Xbox struct item (0xF0). The typedef keeps */
/* the name Item: `item` names hundreds of locals and parameters.            */
typedef struct item {
    /* 0x00 */ iteminfo* info;
    /* 0x04 */ OBJGRP objgrp;
    /* 0x6C */ struct atree atree;
    /* 0xB4 */ f32 coll_offset[3];
    /* 0xC0 */ s16 ctriidx;
    /* 0xC2 */ s16 nctris;
    /* 0xC4 */ s16 active;
    /* 0xC6 */ s16 activetime;
    /* 0xC8 */ s8 action;
    /* 0xC9 */ s8 paction;
    /* 0xCA */ s8 daction;
    /* 0xCB */ s8 opener;
    /* 0xCC */ s8 minplayers;
    /* 0xCD */ s8 minoff;
    /* 0xCE */ u8 playermask;
    /* 0xCF */ s8 armor;
    /* 0xD0 */ s16 health;
    /* 0xD2 */ s16 gridnext;
    /* 0xD4 */ f32 visrad;
    /* 0xD8 */ f32 fxhittime;
    /* 0xDC */ itemdata data;   /* per-info->type union; see above */
} Item; /* 0xF0 */



extern iteminfo* chest_gold_info;
extern void* ItemRootNode;
/* per-player see-thru state (player.c do_see_thru, abort_player) */
extern struct atree seethru_atree[MAX_PLAYERS];
extern struct mbnode* seethru_node[MAX_PLAYERS];
extern sptr seethru_parent[MAX_PLAYERS];
extern Item* seethru_chest[MAX_PLAYERS];
extern s32 seethru_contents[MAX_PLAYERS];
extern void* seethru_frame[MAX_PLAYERS];
extern worldobj* item_wobjs[150];
extern f32 RunePos[3];
extern LOOKOUT Lookouts[20];
extern f32 PlayerInitStartPos[14][3];
extern s32 NumItems;
extern s32 FirstEmptyItem;
extern Item* RuneItem;
extern s32 weapon_model;
extern s32 powerup_model;
extern f32 debugcam_item_dist_sq;
extern s32 num_item_wobjs;
extern s32 attn_change_now;
extern s32 attn_area;
extern s32 NumLookouts;
extern s32 DidRockFly;
extern s32 DoRockFly;
extern s32 no_enemy_slot;
extern s32 OnRotator;
extern s32 MaxLevelCoins;
extern s32 MaxItems;
extern s32 NumMilestones;
extern s32 NumTransmitters;
extern s32 StartTransmitterMaxId;
extern s32 PlayerStartMaxId;
extern s32 cam_arrows_on;
extern s32 milestone_arrows_on;
extern s32 default_gen_count;
extern Item* QuestItem;
extern s32 trigger_special1;
extern const char sObjectsFile[];
extern char * arrow_coltab[4];
extern s32 gen_maxenemies[3];
extern s32 gen_mininterval[3];
extern s32 item_model2;
extern s32 item_model;
extern char * reason_tab[5];
extern f32 rand_rot[8];
extern char * potiondesc[4];
extern s32 max_playtime[8];
extern char * item_type_desc[14];
extern char * item_subtype_desc[17];
extern void* item_anim;
extern void* item_anim2;
extern void* weapon_anim;
extern void* powerup_anim;
extern Item * Items;
extern u32 RandomItemNum;
extern void * rand_chest_gold_atree;
extern void* death_icon_atree;
extern void* keys_icon_atree;
#define sItemFile0Buf item_anim

void ProcessItems(void);
void AddItemInstList(void);
void AddLocatorInstList(void);
void DoEnemyPickupItems(void);
void SetupWeaponPowerupTexMods(void);
void SetupItemTexMods(void);
void InitItemInfoData(void);
void ProcessItemWobjs(void);
void LinkTriggers(void);
void SetPlayerStartPos(s32 id);
void InitItems(void);
void ResetItems(void);
void LoadItems(void);
void UnloadWeaponsPowerups(void);
void LoadWeapons(void);
void LoadPowerups(char *desc);
s32 RandItemIdx(s32 idx, s32 max, s32 use);
LOOKOUT* FindClosestWaypoint(f32 mindist, f32* pos, s32 any);
LOOKOUT* NextWaypoint(LOOKOUT* lp);
s32 ShowCameras(s32 show);
s32 ShowMilestones(s32 show);
void LinkTriggerToCam(s32 tidx, s32 trigid);
void RuneCamActivate(s32 arg);
void WindowCamActivate(s32 arg);
void SumnerCamActivate(s32 idx, s32 wld);
void CrystalCamActivate(void);
s32 SafeRockSetup(s32 *itemidx, s32 max, s32 hide);
void SafeRockActivate(s32 idx);
BOOL SafeRockActive(s32 idx);
void DoWorldEffects(void);
BOOL IsGoldActive(void);
void ActivateSpecialTrigger(s32 id, s32 now);
s32 ItemLineCollide(f32 *startpos, f32 *endpos, f32 *tgtpos, s32 any, f32 rad);
Item *ItemCollide(f32 *startp, f32 *endp, f32 *colp, s32 all, f32 rad);
void GrabPowerup(struct Player * pp, Item* item);
s32 PlayerItemCollision(struct Player *pp, Item *item);
s32 CritterColItem(struct Critter *critter, Item *item);
s32 EnemyItemCollision(s32 num, Item *item);
s32 DoEnemyItemCollide(s32 num, f32 *startp, f32 *endp, s32 didmove);
void do_items(void);
s32 player_collis_exit(struct Player *p_ptr);
Item *player_collis_trans(struct Player *p_ptr);
void HideExits(void);
Item *FindExit(s32 wave);
f32 closest_generator(f32 *pos, f32 *lookdir, f32 *dir, Item **colitem, f32 maxdp, f32 maxdist);
void print_item_info(f32 *pos);
LOOKOUT* FindLookoutParam(s32 id);
Item *AddItemSub(void *info, void *mat);
void PlaceItem(Item *item);
#ifdef PLATFORM_PC
void pc_place_dropped(Item *item);
#endif
void SetSafeRock(Item *item);
struct atreeheader *AtreeMatchAnyHeader(char *desc, s32 checkene);
s32 ClosestStartPos(f32 *pos);
f32 DamageItem(Item *item, f32 damage, u32 dmgtype, s32 player);
void DeleteItem(Item *item, s32 delchest);
f32 DistanceToClosestPlayer(f32 *pos);
s32 EnemyPickupItem(s32 etype, f32 *pos);
void GetMilestonePos(s32 ms, f32 *mpos);
f32 ItemCollSub(Item *item, f32 *startp, f32 *endp, f32 *colp, f32 rad, f32 hht);
struct mbnode *ItemGetNode(s32 idx);
f32 ItemObjectCol(Item *item, f32 *startp, f32 *endp, f32 *colpos, f32 *coldir, f32 rad);
s32 show_item(Item *item);
void MatchTransporters(void);
Item *NewItemPtr(void);
void OpenChest(Item *item, s32 *pp);
Item *AddItem(s32 type, s32 subtype, char *desc, void *mat);
s32 AddItemWobj(worldobj *wobj, s16 triggertypeflags, s32 starty, s32 endy, s32 snd);
void SetItem(Item *item, iteminst *inst, iteminfo *info, f32 *mat);
void SetItemGeo(Item *item, void *header, char *name, u32 mbflags);
int WeaponCheckItemCollision(Item *item, int pidx);
void *add_arrow(int color, int on, int flip, f32 *pyr, f32 *pos, f32 *tmat);
s32 OnWobj(void *wobj, s32 check_enemies);
Item *find_closest_item(f32 *pos, f32 rad, s32 type, f32 *mindist, f32 *mindist2);
void generate_single(Item *item, s32 algorithm, s32 must);
void get_info_type(iteminfo *info, s32 *typep, s32 *subtypep, s32 *valuep, s32 *propertyp, char **desc);
void place_logic12(gendata *gen, s32 e);
f32 print_closest_item(f32 maxdist, f32 *pos, Item **colitem);
void update_player_milestone(struct Player *pp);

/* A trigger camera (Xbox struct TRANSMITTER, misc.h, 0x28). */
typedef struct TRANSMITTER {
    /* 0x00 */ u8 attract;
    /* 0x01 */ u8 delay;
    /* 0x02 */ s16 active;
    /* 0x04 */ f32 pos[4];
    /* 0x14 */ f32 pyr[4];
    /* 0x24 */ struct mbnode *node;
} TRANSMITTER; /* 0x28 */

/* A path milestone (Xbox MILESTONE, misc.h). */
typedef struct MILESTONE {
    OBJGRP objgrp;
} MILESTONE; /* 0x68 */

extern MILESTONE Milestones[128];
extern TRANSMITTER Transmitters[256];
extern TRANSMITTER *StartTransmitterList[14];
extern TRANSMITTER *RuneCam[3];
extern TRANSMITTER *SumnerCam[3][14];
extern TRANSMITTER *WindowCam[2];
extern TRANSMITTER *StartTransmitter;
extern TRANSMITTER *StartAttTransmitter;
extern TRANSMITTER *CrystalCam;

void HealItem(Item *item, struct Player *pp, f32 frac);
Item *WeaponItemCollide(f32 rad, f32 *startp, f32 *endp, f32 *colp, s32 all, s32 pidx);

/* Left out: ProcessEnemyItem and generate_now, which take a
 * Vec3f and have no callers outside items.c. */

#ifdef __cplusplus
}
#endif

#endif
