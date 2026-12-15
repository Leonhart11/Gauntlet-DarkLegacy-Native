/* game/world/items.c: 0x8005ace0-0x80067904, merged from 80 single-function units. */
#include "types.h"
#include "game/options.h"
#include "game/item.h"
#include "game/enemy.h"
#include "game/gamemode.h"
#include "game/worldinfo.h"
#include "game/worldobj.h"
#include "game/worldcol.h"
#include "game/player.h"
#include "game/camera.h"
#include "game/leveldata.h"
#include "game/critter.h"
#include "game/effect.h"
#include "game/mbnode.h"
#include "game/mbobject.h"
typedef struct Vec3f {
    f32 x, y, z;
} Vec3f;

/* ---- unified declarations ---- */
void AddBoss(void *);
void AddItemSub(Item *);
void AddItemWobj(Item *);
void* AllocMem(u32);
s32 AnimateATree(void*, s32, s32);
void* AtreeInit(void*, void*, const char*, u32);
void* AtreeMatch(void*, void *, s32);
u8 * AtreeMatchAnyHeader(char *, s32);
void AudioBridgeClose(void *);
void AudioBridgeOpen(void *);
void AudioDamageTile(void *, s32);
s32 AudioSecretProc(f32, s32, f32*, u32, s32*, s32*);
void AudioStopAll(s32);
void AudioWorldObjectMotion(void *, s32);
f32 CTriListCollide(f32, s32, s32, void *, void *, f32*, s32, s32, s32);
void CopyMat3(void *, void *);
void CopyMat4(void *, void *);
void CreateYPRMatrix(void *, void *);
void * CritterNewInst(s32, s32, void *);
void DeleteItem(Item *, s32);
f32 DistanceToClosestPlayer(f32 *);
void DoPlayerTexMods(int);
void DrawText(s32, s32, s32, u32, const char*, ...);
s32 EnemyDescType(void *);
int ErrorPrintf(const char *, ...);
void ExtractYPR(void *, void *);
void FatalError(void *, s32);
int FileExists(char *, char *);
void * FindWORLDOBJ(void *);
s16* FindWobjWanim(void *);
f32 FixAngle(f64);
f32 FloorPos(f32, f32, f32*, s32);
void GetPlayerPos(s32, void *);
int GetWorldMat(void*, void *, f32*);
void InitTexMods(void*, int);
s32 ItemVisible(Item *);
char* LevelItemDesc(void);
s32 LineCylinderCollide(f32*, f32, f32, f32*, f32*, f32*, s32);
void* MBNewNode(void*, void *, s32);
void* MBNewObject(s32, void *, void*, u32);
void MBNodeSetParent(void*, void*);
void* MBOX_NewObject(const char*, void*, void*, u32);
void MBRemoveNode(void*, s32);
void MBSetObject(void*, s32);
s32 MBTreeClearFlags(void*, s32, s32);
s32 MBTreeGetAlpha(void *);
void MBTreeSetAlpha(void*, s32, s32);
void MBTreeSetAltTex(void *, s32, s32, s32);
void MBTreeSetFlags(void*, s32, s32);
void MBTreeSetZsortAdd(void*, s32, s32);
s32 MBWorldSphereVisible3(void *, f32);
void MulBodyVecMat4(void *, f32*, void *);
void MulVecMat4(void *, void *, void *);
void NormalVector2D(void *);
u32 RandInt(u32);
s32 RegisterItemWobj(WorldObj *, s16, s32, s32, s32);
void SaveAllRecords(s32, s32, f32*, u32);
void SetItemGeo(Item *, void *, char *, u32);
void ShakeCamera(s32, s32, s32, f32, s32);
void StartEnemyGrid(f32*, f32);
s32 StartExplosion(void *, s32, f32);
void StartFXMat(s32, void *);
s32 StartFXNoLoop(s32, void *);
void StartGenHitFx(void *, s32, s32);
void TriggerCameraActivate(s32, void *, void *, s32, s32, s32);
void UpdateObjWorldMat(void *);
void WPitchMat3(f32, f32*);
void WRollMat3(f32, f32*);
void WYawMat3(f32, f32*);
char* WorldItemDesc(void);
void WorldPsysActivate(void *);
void WorldPsysDeActivate(void *);
void WorldVector(void *, void *, void *);
void YawMat3(void *, f32);
void * add_arrow(int, int, int, f32 *, f32 *, f32 *);
s32 check_vacancy(s32, void *);
s32 damage_enemy(void *, f32, s32, s32, s32, s32, s32);
s32 damage_player(s32, f32, s32, u32, f32*);
s32 did_generate(void *, s32);
s32 find_enemy_slot(s32, s32);
int LoadModel(void *, void *, int, int);
void get_info_type(iteminfo *, s32 *, s32 *, s32 *, s32 *, char **);
f32 print_closest_item(f32, f32 *, Item **);
f32 DamageItem(Item *, f32, u32, s32);
s32 EnemyPickupItem(s32, f32 *);
void OpenChest(Item *, s32 *);
int WeaponCheckItemCollision(Item *, int);
f32 ItemCollSub(Item *, f32*, f32*, f32*, f32, f32);
f32 ItemObjectCol(Item *, f32 *, f32 *, f32 *, f32 *, f32);
void ProcessEnemyItem(Item *, Vec3f *, Vec3f *);
Item *find_closest_item(f32 *, f32, s32, f32 *, f32 *);
s32 AddItemHitCol(f32*, u32, s32);
void AudioOpenChest(void *);
void AudioDoor(void *, s32);
s32 AudioElevator(s32, void *, s32);
void AudioRotator(s32, void *);
void AudioRockFall(void *);
void AudioBarrelExplode(void *);
int sprintf(char *, const char *, ...);
s32 generate_enemy(void *, s32, s32, void *, s32, void *, s32, f32);
s32 generate_now(Item *, Vec3f *, s32, s32);
void generate_single(Item *, s32, s32);
void* memset(void*, s32, u32);
int msgPost(s32, s32, void *);
void place_logic12(gendata *, s32);
void start_magic(f32, s32, f32*, s32, s32);
char* strcat(char*, void *);
int strcmp(void *, void *);
s32 stricmp(void *, void *);
/* call-site casts for pointer parameters: the old units passed ints / differently typed pointers */
#define AtreeInit(a,b,c,d) AtreeInit((void*)(a), (void*)(b), (const char*)(c), d)
#define MBOX_NewObject(a,b,c,d) MBOX_NewObject((const char*)(a), (void*)(b), (void*)(c), d)
#define RegisterItemWobj(a,b,c,d,e) RegisterItemWobj((void *)(a), b, c, d, e)
#define SetItem(a,b,c,d) SetItem((Item *)(a), (iteminst *)(b), (iteminfo *)(c), (f32 *)(d))
#define add_arrow(a,b,c,d,e,f) add_arrow(a, b, c, (f32 *)(d), (f32 *)(e), (f32 *)(f))

typedef struct Transmitter {
    /* 0x00 */ u8  attract;
    /* 0x01 */ u8  delay;
    /* 0x02 */ s16 active;
    /* 0x04 */ f32 pos[4];
    /* 0x14 */ f32 pyr[3];
    /* 0x20 */ u8  _pad20[4];
    /* 0x24 */ void* node;
} Transmitter; /* 0x28 */

typedef struct RuneCameraVariants {
    s32 value[3];
} RuneCameraVariants;

extern Effect Effects[];
extern FloorCollisionResult gFloorCollisionResult;
extern Player gPlayers[];
extern RuneCameraVariants sRuneCameraVariants;
extern Transmitter* gStartTransmitter;
extern Transmitter* sCrystalCamera;
extern Transmitter* sSpecialTransmitter;
extern Transmitter* sWindowCameras[2];
extern char col_stamp;
extern f32 gDefaultPlayerPosition[3];
extern f32 gIdentityMatrix[16];
extern f32 gZeroVector[4];
extern f32 col_end_local[3];
extern f32 col_start_local[3];
extern iteminfo* sDeathItemInfo;
extern level_data* gCurLevel;
extern s32 crystal_order[14];
extern s64 gControllerButtons;
extern u32 pbLoad;
extern Item *sItems; /* the item array, gMaxItems entries */
extern void* gSceneRoot;
extern void* gWadAtreeHeaders[45];
extern void* sItemsRootNode;
/* ---- end unified declarations ---- */

typedef struct MILESTONE {
    OBJGRP objgrp;
} MILESTONE; /* 0x68 */

/* ---- .bss (0x802577F0): statics first, in definition order; then globals, in first-use order ---- */
static f32 item_wobj_y[150];
static f32 item_wobj_inity[150];
static f32 item_wobj_starty[150];
static f32 item_wobj_endy[150];
static f32 item_wobj_snd[150];
static char tbuf[32];
static f32 sPlayerStartYaw[14];
/* see-thru state (used by the player see-thru code) */
typedef struct SeeThruSlot {
    s32 active;
    u8 pad4[0x44];
} SeeThruSlot; /* 0x48 */
/* globals are laid out in reverse definition order */
f32 lbl_8025EDD8[3];
SeeThruSlot gSeeThruAtree[4];
struct mbnode* gSeeThruSavedNode[4];
s32 gSeeThruItemParent[4];
Item* gSeeThruItem[4];
s32 gSeeThruAnim[4];
void* gSeeThruObj[4];
WorldObj* sItemWobjTargets[150];
f32 gThermometerPos[3];
MILESTONE sMilestones[128];
Transmitter sTriggerCameras[256];
Transmitter* sStartCameras[14];
Transmitter* sRuneCameras[3];
Transmitter* sSumnerCameras[3][14];
LookoutParam sLookoutParams[20];
f32 sPlayerStartPositions[14][3];

/* ---- per-function declarations (hoisted) ---- */
void get_screen_pos(s32 arg0, s32 *arg1, s32 *arg2, void *arg3);
s32 NextGridEnemy(void);
f32 NormalVector(f32* v);
s32 NextGridEnemy(void);
f32 fqdist(f32, f32);
f32 NormalVector(f32 *v);
extern s32 sNumItems;
extern s32 sNumItems;
extern s32 gDemoMode;
extern s32 towerGetLevelFlag(void *, s32);
extern s32 WorldOpen(s32);
extern s32 PlayerHasShard(s32, s32);
extern void AtreeDelete(void *);
extern s32 gGameMode;
extern s32 level_exit_code;
extern s32 gGameBusy;
extern s32 gGameplayPauseTimer;
void DoTexMods(void *);
void DoSpecialTexmods(void);
void ProcessItems(void);
void SetupPlayerTexMods(s32);
extern s32 gNextItemIdx;
extern void AtreeDelete(void *);
extern void StartHealFx(void *, s32);
extern s32 gNextItemIdx;
char *EnemyTypePrefix(s32);
void AudioGeneratorDamaged(f32 *, s32);
void AudioGeneratorDies(f32 *, s32);
void AudioExplodeWall(f32 *, s32);
void AudioPoisonBarrel(f32 *);
void AudioWeaponHitBarrel(f32 *);
s32 MBOX_ReallyFindObject(char *, s32, s32, s32);
void AtreeDelete(void *);
void AudioWoodBarrel(f32 *);
void AudioPlayEvt101(f32 *);
s32 Round(f32);
extern s32 sNumItems;
s32 NextGridEnemy(void);
f32 fqdist(f32 x, f32 z);
extern s32 gFrameTicks;
s32 EnemyItemCollision(s32, Item *);
extern s32 gCurWorldIdx;
extern s32 num_joined_players;
extern f32 gGameTime;
void PlayerGiveGold(s32, s32);
void AudioPickup(s32);
void add_got_it(s32, s32, s32);
f32 fqdist(f32, f32);
void AudioLeafFall(f32 *);
s32 SumnerAnimate(s32);
extern s32 sSpecialItem10;
extern s32 gNumType7Items;
extern s32 gCurWorldIdx;
extern s32 PlayerHasShard(s32 player, s32 shard);
extern s32 gItemBodyHiMax;
extern s32 gItemBodyLoMax;
extern void add_got_it(s32 player, s32 subtype, s32 count);
extern void PlayerGiveGold(s32 player, s32 amount);
extern void AudioPickup(s32 player);
extern void AudioPickupGold(s32 player, s32 amount);
extern s32 towerAwardWorldRunes(void);
extern s32 AudioSecretChar(void);
extern s32 FindStringMessageListSub_8001FC4C(s32 a, char* name);
extern void ControllerMessageBox(s32 a, s32 b, s32 c, s32 d);
extern void AudioKey(s32 player);
extern void AudioPlayerStolen(s32 player, s32 sourcePlayer);
extern s32 heal_player(Player* p, f32 amount);
extern void AudioPlayerSeverePain(s32 player);
extern void AudioPlayerEatFood(s32 player, s32 kind);
extern void PlayerAddPowerup(f32 duration, f32 strength, void* p, s32 type,
                             u32 mask);
extern void AudioPickupSpecial(s32 player, s32 subtype, s32 flags);
extern void PlayerGiveShard(s32 player, s32 shard);
extern void AudioPickupRune(s32 player);
extern void StartGemFX(f32* pos, s32 kind);
extern void AudioNumRunesFound(s32 count);
extern void towerSetRuneNear(s32 player, s32 value);
extern void towerAdvanceBossRecord(s32 a, s32 b);
extern void towerAdvanceLevelRecord(s32 a, s32 b);
extern s32 wave_timer_muted;
extern f32 wave_time_left;
extern s32 welcome_timer;
extern void *sChestAtree;
extern s32 sEnemyDefaultAlgorithm[];
void AtreeDelete(void *);
void AudioTimeBomb(void);
s32 NextGridEnemy(void);
void fn_8005EE18_unused(void);
s32 NextGridEnemy(void);
extern s32            sNumLookoutParams;
extern s32            sWindowCameraVariant0;
extern s32            sWindowCameraVariant1;
extern s32            gBossType;
extern s32            sNumItems;
extern s32            gMaxItems;
extern s32            gNextItemIdx;
extern s32            sNumItemWobjs;
extern s32            sVisibleSumCoinCount;
extern s32            sUnusedItemState;
extern s32            sUnusedResetState;
extern s32            sSpecialItem10;
extern s32            sSpecialItem13;
extern s32            sSafeRockCount;
extern s32            sPreviousSafeRockCount;
extern void*           sKeyringAtree;
extern void*           sDeathIconAtree;
extern void*           sChestAtree;
extern s32            gNumPlayers;
extern s32            gGameMode;
extern s32            gNumType7Items;
extern s32            gDemoMode;
extern s32            gSumnerReady;
extern s32            sEnemyDefaultAlgorithm[];
extern s32            gGameBusy;
extern s32            gScriptedCameraState;
extern s32            gFrameTicks;
extern s32            default_gen_count;
extern void  SetPlayerVars(void);
extern void  ProcessItemWobjs(void);
extern void  LinkItemTriggers(void);
extern s32   GetEnemyType(s32 type, s32 level);
extern char* EnemyTypePrefix(s32 type);
extern void* CritterTypeLoaded(s32 type, s32 load);
extern u32   FindWave(const s8* name);
extern s32   towerGetLevelFlag(void* player, s32 flag);
extern s32   towerAllPlayersMetBossReq(s32 flag);
extern s32   AudioFindSound(char* name, s32 length, s32 load);
extern s32   FindWorldAnimNode(f32* point, f32 maxdist);
extern void* AtreeFindMbidxNode(void* tree, s32 mbidx);
extern u32   strlen(const char* text);
extern s32   toupper(s32 c);
extern char* strcpy(char* dst, const char* src);
extern char* strncpy(char* dst, const char* src, u32 count);
extern f32   atan2(f32 y, f32 x);
extern void  AtreeDelete(void* p);
extern s32   PlayerSelecting(s32 idx);
extern s32   WorldOpen(s32 handle);
extern s32   gCurWorldIdx;
extern f32   fqdist(f32 x, f32 y);
extern s32     sLastPlayerStart;
extern f32 gGameTime;
extern f64   __frsqrte(f64 value);
extern void  CurTransmitterBlink(s32 idx);
extern s32   MBOX_ReallyFindObject(char* name, s32 a, s32 b, s32 c);
extern void  MBTreeSetZMod(void* node, f32 value, s32 recurse);
extern s32   sShownMilestones;
extern s32   game_frame_count;
extern s32   sShownCameras;
extern s32   sNumMilestones;
extern s32   sNumTriggerCameras;
extern s32   gNumTransmitters;
extern s32   sLastTransmitter;
extern f32     gPlayerStartYaw;
extern void  DoTexMods(void* data);
extern void  DoSpecialTexmods(void);
extern void  SetupPlayerTexMods(s32 player);
extern void  ProcessItems(void);
extern f32   NormalVector(f32* vector);
extern s32   level_exit_code;
extern s32   gGameplayPauseTimer;
extern void  AtreeDelete(void* atree);
extern s32   WorldOpen(s32 world);
extern s32   PlayerHasShard(s32 player, s32 shard);
extern s32   gItemBodyHiMax;
extern s32   gItemBodyLoMax;
extern s32   toupper(s32 c);
extern void  LoadItems(void);
extern void  InitItems(void);
extern void  LoadWeapons(void);
extern s32   num_live_players;
extern s32   level_intro_state;
extern char* enemy_type_names[];
extern void  AudioGeneratorDies(f32* pos, s32 gen);
extern void  add_got_it(s32 player, s32 subtype, s32 count);
extern void  TowerNeedGargItemsMsg(s32 who, s32 slot);
u32   FindWave(const s8* s);
extern f32  gWorldFloorMinY;
extern s32  gEnemiesEnabled;
extern char* strcpy(char* dst, const char* src);
extern f32  Random(f32 range);
extern void AddItemInstList(void);
extern void AddLocatorInstList(void);
extern void DoEnemyPickupItems(void);
extern void SetupWeaponPowerupTexMods(void);
extern void SetupItemTexMods(void);
extern void InitItemInfoData(void);
extern s32  wave_end_state;
extern f64 __fabs(f64 value);
extern void get_screen_pos(s32 camera, s32* x, s32* y, void* position);
extern f32 fqdist(f32 x, f32 y);
extern f32 fqdist(f32 x, f32 y);
extern void AudioTimeBomb(void);
extern void  AtreeDelete(void* atree);
extern s32  towerAllPlayersMetBossReq(s32 level);
static inline f32 wfabsf_(f32 x)
{
    *(u32*)&x &= 0x7FFFFFFF;
    return x;
}
extern s32   MBOX_ReallyFindObject(char* name, s32 a, s32 b, s32 c);
extern char* EnemyTypePrefix(s32 type);
extern void  AudioPlayEvt101(f32* pos);
extern void  AudioExplodeWall(f32* pos, s32 health);
extern void  AudioWoodBarrel(f32* pos);
extern void  AudioPoisonBarrel(f32* pos);
extern void  AudioWeaponHitBarrel(f32* pos);
extern void  AudioGeneratorDies(f32* pos, s32 gen);
extern void  AudioGeneratorDamaged(f32* pos, s32 gen);
extern s32   Round(f32 value);
extern void PlayerGiveGold(s32 player, s32 amount);
extern void add_got_it(s32 player, s32 subtype, s32 count);
extern void AudioPickup(s32 player);
extern void AudioLeafFall(f32* position);
extern s32 SumnerAnimate(s32 player);
extern s32 num_joined_players;
extern void PlayerGiveGold(s32 player, s32 amount);
extern void AudioPickupGold(s32 player, s32 amount);
extern void add_got_it(s32 player, s32 subtype, s32 count);
extern s32  towerAwardWorldRunes(void);
extern s32  AudioSecretChar(void);
extern s32  FindStringMessageListSub_8001FC4C(s32 a, char* name);
extern void ControllerMessageBox(s32 a, s32 b, s32 c, s32 d);
extern void AudioKey(s32 player);
extern void AudioPlayerStolen(s32 player, s32 sourcePlayer);
extern void AudioPickup(s32 player);
extern s32  heal_player(Player* p, f32 amount);
extern void AudioPlayerSeverePain(s32 player);
extern void AudioPlayerEatFood(s32 player, s32 kind);
extern void PlayerAddPowerup(f32 duration, f32 strength, void* p, s32 type,
                             u32 mask);
extern void AudioPickupSpecial(s32 player, s32 subtype, s32 flags);
extern void PlayerGiveShard(s32 player, s32 shard);
extern void AudioPickupRune(s32 player);
extern void StartGemFX(f32* pos, s32 kind);
extern void AudioNumRunesFound(s32 count);
extern void towerSetRuneNear(s32 player, s32 value);
extern void towerAdvanceBossRecord(s32 a, s32 b);
extern void towerAdvanceLevelRecord(s32 a, s32 b);
extern s32   wave_timer_muted;
extern f32   wave_time_left;
extern s32   welcome_timer;
extern void  SetPlayerVars(void);
extern f32   Random(f32 scale);
extern void ProcessItemWobjs(void);
extern void  add_target(void* id);
extern void  del_target(void* id);
extern s32   towerAllPlayersMetLevelReq(s32 level);
extern void  TowerNeedGargItemsMsg(s32 who, s32 slot);
extern void  TowerNeedCrystalsMsg(s32 who, s32 slot);
extern void  init_got_it(void);
extern void  AudioTentacle(f32* pos);
extern f64   __frsqrte(f64 x);
extern f32   gClockFrameStep;
extern s32   gTriggerCameraState;
extern s32   exit_progress;
extern s32   time_stop_active;
extern s32   playing_player_mask;
extern s32   camreset_mode;
extern s32   gCamTargetItemIdx;
extern u32   debugcam_mode;
extern s32   sMusicSubIndex;
extern s32   sMusicSubState;
/* this file's .sdata (0x80343C48..0x80343C58) */
s32 sWeaponsHandle = -1;
s32 sPowerupsHandle = -1;
f32 debugcam_item_dist_sq = 2500.0f;
extern f32   sumner_appear_time;
extern char* strcpy(char* d, const char* s);
extern s32 col_flags;
extern f32 col_max_ny;
extern f32 col_min_ny;
extern f32 shrink_scale;
extern void MBTreeSetScale(void* node, f32 x, f32 y, f32 z);
extern f32 atan2(f32 y, f32 x);
extern s32 lbl_80344A28;
static inline s32 FindInfoIndex(s32 type, s32 level, char* name)
{
    iteminfo* def;
    s32 i;

    def = gWorldInfo.iteminfo;

    for (i = 0; i < gWorldInfo.niteminfos; i++, def++) {
        iteminfodata* body = &def->item;
        if (strcmp(name, body->desc) != 0) {
            continue;
        }
        if (type != def->type) {
            continue;
        }
        if (level <= 0 || level == body->subtype) {
            return i;
        }
    }
    return -1;
}
extern s32 sNumItems;
f32 fqdist(f32, f32);
extern s32 col_flags;
extern f32 col_max_ny;
extern f32 col_min_ny;
typedef struct WorldAnimView_8005FF60 {
    u8 _pad00[0x2];
    s16 nframes;
    u8 _pad04[0x4];
    f32 frame;
} WorldAnimView_8005FF60;
extern s32 sNumItemWobjs;
extern s32 sNumItems;
extern s32 gNumPlayers;
extern s32 gGameMode;
extern f32 shrink_scale;
extern s32 gEnemiesEnabled;
extern s32 gNextItemIdx;
extern char *enemy_type_names[];
void MBTreeSetScale(void *, f32, f32, f32);
void AtreeDelete(void *);
f32 atan2(f32, f32);
static inline f32 sqrtf(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}
static inline f32 wrapAngle(f64 a) {
    if (a > 3.141592654) {
        a -= 6.283185308;
    } else {
        a = a <= -3.141592654 ? 6.283185308 + a : a;
    }
    return a;
}
typedef struct {
    u8 _pad00[0xA4];
    f32 attn[3];
} NewCamView_800606FC;
extern f32 debugcam_item_dist_sq;
extern s32 gTriggerCameraState;
extern s32 camreset_mode;
extern s32 gFrameTicks;
extern f32 gClockFrameStep;
extern f32 gGameTime;
extern s32 wave_end_state;
extern s32 num_live_players;
extern s32 gGameMode;
extern s32 level_intro_state;
extern s32 exit_progress;
extern s32 time_stop_active;
extern s32 playing_player_mask;
extern s32 level_exit_code;
extern f32 gWorldFloorMinY;
extern s32 sMusicSubState;
extern s32 sMusicSubIndex;
extern s32 sNumLookoutParams;
extern s32 gNextItemIdx;
extern s32 sNumItems;
extern s32 sPreviousSafeRockCount;
extern s32 sSafeRockCount;
extern s32 default_gen_count;
extern s32 gCamTargetItemIdx;
extern NewCamView_800606FC *StdCam;
extern u32 debugcam_mode;
extern f32 sumner_appear_time;
void del_target(void *);
void add_target(void *);
void SetPlayerVars(void);
void GetObjWorldMat(void *, f32 *, f32 *);
void ProcessItemWobjs(void);
void init_got_it(void);
void AudioTentacle(f32 *);
s32 towerAllPlayersMetLevelReq(s32);
s32 towerAllPlayersMetBossReq(s32);
void TowerNeedGargItemsMsg(s32, s32);
void TowerNeedCrystalsMsg(s32, s32);
f32 fqdist(f32, f32);
f32 Random(f32);
void AtreeDelete(void *);
extern s32 sNumItems;
extern s32 gFrameTicks;
extern f32 gClockFrameStep;
extern s32 level_intro_state;
extern s32 sNumItemWobjs;
extern s32 lbl_80344A28;
s32 NextGridEnemy(void);
f32 fqdist(f32, f32);
extern s32 gGameBusy;
extern s32 gFrameTicks;
extern s32 gGameMode;
extern s32 gScriptedCameraState;
extern s32 default_gen_count;
extern s32 gGameMode;
s32 PlayerSelecting(s32);
extern s32 gNextItemIdx;
void AtreeDelete(void *);
extern s32 gBossType;
extern s32 sSafeRockCount;
s32 MBOX_ReallyFindObject(char *, s32, s32, s32);
extern s32 sNumItems;
extern s32 sVisibleSumCoinCount;
extern s32 gMaxItems;
extern s32 sNumItems;
void SetPlayerVars(void);
void ProcessItemWobjs(void);
void LinkItemTriggers(void);
void MatchTransporters(void);
extern s32 gNextItemIdx;
extern s32 gMaxItems;
extern s32 sNumItems;
extern s32 sNumItems;
extern s32 sNumItems;
extern s32            sNumLookoutParams;
extern s32            sWindowCameraVariant0;
extern s32            sWindowCameraVariant1;
extern s32            gBossType;
extern s32            sNumItems;
extern s32            gMaxItems;
extern s32            gNextItemIdx;
extern s32            sNumItemWobjs;
extern s32            sVisibleSumCoinCount;
extern s32            sUnusedItemState;
extern s32            sUnusedResetState;
extern s32            sSpecialItem10;
extern s32            sSpecialItem13;
extern s32            sSafeRockCount;
extern s32            sPreviousSafeRockCount;
extern void*           sKeyringAtree;
extern void*           sDeathIconAtree;
extern void*           sChestAtree;
extern s32            gNumPlayers;
extern s32            gGameMode;
extern s32            gNumType7Items;
extern s32            gDemoMode;
extern s32            gSumnerReady;
extern s32            sEnemyDefaultAlgorithm[];
extern s32            gGameBusy;
extern s32            gScriptedCameraState;
extern s32            gFrameTicks;
extern s32            default_gen_count;
extern void  SetPlayerVars(void);
extern void  ProcessItemWobjs(void);
extern void  LinkItemTriggers(void);
extern s32   GetEnemyType(s32 type, s32 level);
extern char* EnemyTypePrefix(s32 type);
extern void* CritterTypeLoaded(s32 type, s32 load);
extern u32   FindWave(const s8* name);
extern s32   towerGetLevelFlag(void* player, s32 flag);
extern s32   towerAllPlayersMetBossReq(s32 flag);
extern s32   AudioFindSound(char* name, s32 length, s32 load);
extern s32   FindWorldAnimNode(f32* point, f32 maxdist);
extern void* AtreeFindMbidxNode(void* tree, s32 mbidx);
extern u32   strlen(const char* text);
extern s32   toupper(s32 c);
extern char* strcpy(char* dst, const char* src);
extern char* strncpy(char* dst, const char* src, u32 count);
extern f32   atan2(f32 y, f32 x);
extern void  AtreeDelete(void* p);
extern s32   PlayerSelecting(s32 idx);
extern s32   WorldOpen(s32 handle);
extern s32   gCurWorldIdx;
extern f32   fqdist(f32 x, f32 y);
extern s32     sLastPlayerStart;
extern f32 gGameTime;
extern f64   __frsqrte(f64 value);
extern void  CurTransmitterBlink(s32 idx);
extern s32   MBOX_ReallyFindObject(char* name, s32 a, s32 b, s32 c);
extern void  MBTreeSetZMod(void* node, f32 value, s32 recurse);
extern s32   sShownMilestones;
extern s32   game_frame_count;
extern s32   sShownCameras;
extern s32   sNumMilestones;
extern s32   sNumTriggerCameras;
extern s32   gNumTransmitters;
extern s32   sLastTransmitter;
extern f32     gPlayerStartYaw;
extern void  DoTexMods(void* data);
extern void  DoSpecialTexmods(void);
extern void  SetupPlayerTexMods(s32 player);
extern void  ProcessItems(void);
extern f32   NormalVector(f32* vector);
extern s32   level_exit_code;
extern s32   gGameplayPauseTimer;
extern void  AtreeDelete(void* atree);
extern s32   WorldOpen(s32 world);
extern s32   PlayerHasShard(s32 player, s32 shard);
extern s32   gItemBodyHiMax;
extern s32   gItemBodyLoMax;
extern s32   toupper(s32 c);
extern void  LoadItems(void);
extern void  InitItems(void);
extern void  LoadWeapons(void);
extern s32   num_live_players;
extern s32   level_intro_state;
extern char* enemy_type_names[];
extern void  AudioGeneratorDies(f32* pos, s32 gen);
extern void  add_got_it(s32 player, s32 subtype, s32 count);
extern void  TowerNeedGargItemsMsg(s32 who, s32 slot);
u32   FindWave(const s8* s);
extern f32  gWorldFloorMinY;
extern s32  gEnemiesEnabled;
extern char* strcpy(char* dst, const char* src);
extern f32  Random(f32 range);
extern void AddItemInstList(void);
extern void AddLocatorInstList(void);
extern void DoEnemyPickupItems(void);
extern void SetupWeaponPowerupTexMods(void);
extern void SetupItemTexMods(void);
extern void InitItemInfoData(void);
extern s32  wave_end_state;
extern f64 __fabs(f64 value);
extern void get_screen_pos(s32 camera, s32* x, s32* y, void* position);
extern f32 fqdist(f32 x, f32 y);
extern f32 fqdist(f32 x, f32 y);
extern void AudioTimeBomb(void);
extern void  AtreeDelete(void* atree);
extern s32  towerAllPlayersMetBossReq(s32 level);
extern s32   MBOX_ReallyFindObject(char* name, s32 a, s32 b, s32 c);
extern char* EnemyTypePrefix(s32 type);
extern void  AudioPlayEvt101(f32* pos);
extern void  AudioExplodeWall(f32* pos, s32 health);
extern void  AudioWoodBarrel(f32* pos);
extern void  AudioPoisonBarrel(f32* pos);
extern void  AudioWeaponHitBarrel(f32* pos);
extern void  AudioGeneratorDies(f32* pos, s32 gen);
extern void  AudioGeneratorDamaged(f32* pos, s32 gen);
extern s32   Round(f32 value);
extern void PlayerGiveGold(s32 player, s32 amount);
extern void add_got_it(s32 player, s32 subtype, s32 count);
extern void AudioPickup(s32 player);
extern void AudioLeafFall(f32* position);
extern s32 SumnerAnimate(s32 player);
extern s32 num_joined_players;
extern void PlayerGiveGold(s32 player, s32 amount);
extern void AudioPickupGold(s32 player, s32 amount);
extern void add_got_it(s32 player, s32 subtype, s32 count);
extern s32  towerAwardWorldRunes(void);
extern s32  AudioSecretChar(void);
extern s32  FindStringMessageListSub_8001FC4C(s32 a, char* name);
extern void ControllerMessageBox(s32 a, s32 b, s32 c, s32 d);
extern void AudioKey(s32 player);
extern void AudioPlayerStolen(s32 player, s32 sourcePlayer);
extern void AudioPickup(s32 player);
extern s32  heal_player(Player* p, f32 amount);
extern void AudioPlayerSeverePain(s32 player);
extern void AudioPlayerEatFood(s32 player, s32 kind);
extern void PlayerAddPowerup(f32 duration, f32 strength, void* p, s32 type,
                             u32 mask);
extern void AudioPickupSpecial(s32 player, s32 subtype, s32 flags);
extern void PlayerGiveShard(s32 player, s32 shard);
extern void AudioPickupRune(s32 player);
extern void StartGemFX(f32* pos, s32 kind);
extern void AudioNumRunesFound(s32 count);
extern void towerSetRuneNear(s32 player, s32 value);
extern void towerAdvanceBossRecord(s32 a, s32 b);
extern void towerAdvanceLevelRecord(s32 a, s32 b);
extern s32   wave_timer_muted;
extern f32   wave_time_left;
extern s32   welcome_timer;
extern void  SetPlayerVars(void);
extern f32   Random(f32 scale);
extern void ProcessItemWobjs(void);
extern void  add_target(void* id);
extern void  del_target(void* id);
extern s32   towerAllPlayersMetLevelReq(s32 level);
extern void  TowerNeedGargItemsMsg(s32 who, s32 slot);
extern void  TowerNeedCrystalsMsg(s32 who, s32 slot);
extern void  init_got_it(void);
extern void  AudioTentacle(f32* pos);
extern f64   __frsqrte(f64 x);
extern f32   gClockFrameStep;
extern s32   gTriggerCameraState;
extern s32   exit_progress;
extern s32   time_stop_active;
extern s32   playing_player_mask;
extern s32   camreset_mode;
extern s32   gCamTargetItemIdx;
extern u32   debugcam_mode;
extern s32   sMusicSubIndex;
extern s32   sMusicSubState;
extern f32   debugcam_item_dist_sq;
extern f32   sumner_appear_time;
extern char* strcpy(char* d, const char* s);
extern s32 col_flags;
extern f32 col_max_ny;
extern f32 col_min_ny;
extern f32 shrink_scale;
extern void MBTreeSetScale(void* node, f32 x, f32 y, f32 z);
extern f32 atan2(f32 y, f32 x);
extern s32 lbl_80344A28;
s32 MBOX_ReallyFindObject(char *, s32, s32, s32);
extern s32 gNumPlayers;
extern s32 gGameMode;
extern s32 sNumItemWobjs;
extern s32 ShowMilestones(s32);
extern f32 fqdist(f32, f32);
extern s32 sNumMilestones;
extern s32 sNumTriggerCameras;
extern s32 sLastTransmitter;
extern s32 sNumLookoutParams;
extern s32 sLastPlayerStart;
extern s32 sShownCameras;
extern s32 sShownMilestones;
extern s32 gCurWorldIdx;
extern s32 gGameMode;
extern s32 gNumTransmitters;
extern f32 gPlayerStartYaw;
void LinkTriggerToCam(s32, s32);
s32 ShowCameras(s32);
void SetPlayerStartPos(s32 idx);
s32 WorldOpen(s32);
extern s32 sLastPlayerStart;
extern f32 gPlayerStartYaw;
s32 WorldOpen(s32);
extern s32 gCurWorldIdx;
extern s32 sNumItems;
extern s32 sShownMilestones;
extern s32 sNumMilestones;
extern s32 sShownCameras;
extern s32 sNumTriggerCameras;
void CurTransmitterBlink(s32);
extern s32 sNumLookoutParams;
extern s32 sNumLookoutParams;
extern void *sKeyringAtree;
extern void *sDeathIconAtree;
extern void *sChestAtree;
extern s32 gBossType;
extern s32 sUnusedResetState;
extern s32 sSpecialItem13;
extern s32 sSpecialItem10;
extern s32 sUnusedItemState;
extern s32 sNumItemWobjs;
extern s32 gNextItemIdx;
extern s32 gMaxItems;
extern s32 sNumItems;
extern s32 sPreviousSafeRockCount;
extern s32 sSafeRockCount;

/* ---- file-scope data (.rodata/.data) ---- */
const char sObjectsFile[] = "objects.ngc";
char *sArrowObjectNames[4] = { "RED_ARROWL1", "BLU_ARROWL1", "YEL_ARROWL1", "GRE_ARROWL1" };
s32 lbl_8011C8B8[8] = { 4, 2, 6, 5, 1, 7, 8, 3 };
s32 lbl_8011C8D8[3] = { 10, 5, 2 };  /* generator max by level */
s32 lbl_8011C8E4[3] = { 5, 10, 15 }; /* generator rate by level */

/* ===== auto/text_800678E8.c ===== */
#pragma push
void InitItems(void) {
    extern s32 sItemFile1Handle;
    extern s32 sItemFile0Handle;
    sGoodWizObj = 0;
    sItemFile0Handle = -1;
    sItemFile1Buf = 0;
    sItemFile1Handle = -1;
}
#pragma pop
/* ===== auto/text_8006784C.c ===== */
#pragma push

void ResetItems(void) {
    sItemsRootNode = MBNewNode(gSceneRoot, gIdentityMatrix, 1);
    MBTreeSetFlags(sItemsRootNode, 4, 0);
    sItems = 0;
    sNumItems = 0;
    gMaxItems = 0;
    gNextItemIdx = 0;
    sNumItemWobjs = 0;
    sUnusedItemState = 0;
    sUnusedResetState = 0;
    gThermometerPos[0] = 0.0f;
    gThermometerPos[1] = 0.0f;
    gThermometerPos[2] = 0.0f;
    sSpecialItem10 = 0;
    sSpecialItem13 = 0;
    sItemRandSeed = pbLoad;
    sSafeRockCount = 0;
    sPreviousSafeRockCount = 0;
}
#pragma pop

/* ===== auto/text_80067780.c ===== */
#pragma push

void LoadItems(void) {
    if (sItemFile0Handle < 0 && gBossType < 0) {
        sprintf(tbuf, "items/%s", WorldItemDesc());
        sItemFile0Handle = LoadModel(tbuf, &sGoodWizObj, 0, -1);
    }
    if (sItemFile1Handle < 0) {
        sprintf(tbuf, "items/level%s", LevelItemDesc());
        if (FileExists(tbuf, (char *)sObjectsFile) != 0) {
            sItemFile1Handle = LoadModel(tbuf, &sItemFile1Buf, 0, -1);
        }
    }
}
#pragma pop

/* ===== auto/text_8006773C.c ===== */
#pragma push
void SetupItemTexMods(void) {
    if (sGoodWizObj != NULL) {
        InitTexMods(sGoodWizObj, sItemFile0Handle);
    }
    if (sItemFile1Buf != NULL) {
        InitTexMods(sItemFile1Buf, (s32)sItemFile1Handle);
    }
}
#pragma pop

/* ===== auto/text_8006772C.c ===== */
#pragma push
void UnloadWeaponsPowerups(void) {
    extern s32 sWeaponsHandle;
    extern s32 sPowerupsHandle;
    sWeaponsHandle = -1;
    sPowerupsHandle = -1;
}
#pragma pop

/* ===== auto/text_800676EC.c ===== */
#pragma push

void LoadWeapons(void) {
    if (sWeaponsHandle < 0) {
        sWeaponsHandle = LoadModel("weapons", &sWeaponsBuf, 0, -1);
    }
}
#pragma pop

/* ===== auto/text_800676A0.c ===== */
#pragma push
void LoadPowerups(char *arg0) {
    if (arg0 == NULL) {
        arg0 = "powerups";
    }
    if (sPowerupsHandle < 0) {
        sPowerupsHandle = LoadModel(arg0, &sPowerupsBuf, 0, -1);
    }
}
#pragma pop

/* ===== auto/text_8006763C.c ===== */
#pragma push
void SetupWeaponPowerupTexMods(void) {
    s32 i;

    if (sWeaponsBuf != NULL) {
        InitTexMods(sWeaponsBuf, sWeaponsHandle);
    }
    if (sPowerupsBuf != NULL) {
        InitTexMods(sPowerupsBuf, sPowerupsHandle);
    }
    for (i = 0; i < 4; i++) {
        DoPlayerTexMods(i);
    }
}
#pragma pop

/* ===== auto/text_800675F8.c ===== */
#pragma push
s32 RandItemIdx(s32 n, s32 mod, s32 advance) {
    s32 r = mod != 0 ? ((sItemRandSeed >> 5) + n) % mod : 0;

    if (advance != 0) {
        sItemRandSeed += 0x1B7;
    }
    return r;
}
#pragma pop

/* ===== auto/text_800674F4.c ===== */
#pragma push

u8 * (AtreeMatchAnyHeader)(char *name, s32 searchAll) {
    u8 *res = NULL;
    s32 i;

    if (name == NULL || *name == 0) {
        return NULL;
    }
    if (sGoodWizObj != NULL) {
        res = AtreeMatch(sGoodWizObj, name, 0);
    }
    if (res == NULL && sPowerupsBuf != NULL) {
        res = AtreeMatch(sPowerupsBuf, name, 0);
    }
    if (res == NULL && sItemFile1Buf != NULL) {
        res = AtreeMatch(sItemFile1Buf, name, 0);
    }
    if (res == NULL && searchAll != 0) {
        for (i = 0; i < 45; i++) {
            if (gWadAtreeHeaders[i] != 0) {
                res = AtreeMatch((void *)gWadAtreeHeaders[i], name, 0);
                if (res != NULL) {
                    break;
                }
            }
        }
    }
    return res;
}
#pragma pop

/* ===== auto/text_8006734C.c ===== */
#pragma push

void InitItemInfoData(void) {
    iteminfo *ents = gWorldInfo.iteminfo;
    s32 i;
    s32 n = gWorldInfo.niteminfos;
    s32 flag;

    sDeathItemInfo = NULL;
    sChestAtree = NULL;
    sDeathIconAtree = NULL;
    sKeyringAtree = NULL;
    if (sGoodWizObj != NULL || sItemFile1Buf != NULL || sPowerupsBuf != NULL) {
        for (i = 0; i < n; i++) {
            flag = ents[i].type == 3 ? 1 : 0;
            ents[i].item.atreeheader = AtreeMatchAnyHeader(ents[i].item.desc, flag);
            if (ents[i].type == 2 && ents[i].item.subtype == 0x2F) {
                sDeathItemInfo = &ents[i];
            }
        }
        if (sGoodWizObj != NULL) {
            sChestAtree = AtreeMatch(sGoodWizObj, "CHESTSG", 0);
            sDeathIconAtree = AtreeMatch(sPowerupsBuf, "DEATH_ICON", 0);
            sKeyringAtree = AtreeMatch(sPowerupsBuf, "KEYRING", 0);
        }
    }
    for (i = 0; i < 4; i++) {
        gSeeThruSavedNode[i] = MBNewNode(sItemsRootNode, NULL, 4);
        gSeeThruItemParent[i] = 0;
        gSeeThruAtree[i].active = 0;
        gSeeThruObj[i] = MBOX_NewObject("SEETHRU", 0, sItemsRootNode, 0x4200000);
        MBTreeSetFlags(gSeeThruObj[i], 1, 0);
        ((s16 *)gSeeThruObj[i])[0x34] = -800;
        gSeeThruItem[i] = NULL;
        gSeeThruAnim[i] = 0;
    }
}
#pragma pop

/* ===== auto/text_80067210.c ===== */
#pragma push

LookoutParam* FindClosestWaypoint(f32 maxDist, f32* pos, s32 all) {
    s32 i;
    LookoutParam* p;
    LookoutParam* best;
    f32 d;
    f32 v[5];

    p = sLookoutParams;
    best = NULL;
    for (i = 0; i < sNumLookoutParams; i++, p++) {
        if (all == 0 && (p->next < 0 || p->next == i)) {
            continue;
        }
        v[0] = p->worldmat[3][0] - pos[0];
        v[1] = p->worldmat[3][1] - pos[1];
        v[2] = p->worldmat[3][2] - pos[2];
        d = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (d < maxDist) {
            maxDist = d;
            best = p;
        }
    }
    return best;
}

LookoutParam* NextWaypoint(LookoutParam* lp) {
    LookoutParam* p;

    if (lp->next < 0) {
        p = NULL;
    } else {
        p = &sLookoutParams[lp->next];
    }
    if (p == lp) {
        p = NULL;
    }
    return p;
}
#pragma pop

/* ===== auto/text_800671A8.c ===== */
#pragma push

LookoutParam* (FindLookoutParam)(s32 arg0) {
    LookoutParam *p = sLookoutParams;
    s32 i;

    for (i = 0; i < sNumLookoutParams; i++) {
        if (p->param == arg0) {
            return p;
        }
        p++;
    }
    ErrorPrintf("CAN'T FIND LOOKPUT PARAM:%d", arg0);
    return NULL;
}
#pragma pop

/* ===== auto/text_80067050.c ===== */
#pragma push

void * (add_arrow)(int a0, int a1, int a2, f32 *a3, f32 *a4, f32 *m) {
    f32 v[3];
    char buf[0x40];
    void *r = 0;
    if (m == 0) {
        m = (f32 *)buf;
    }
    if (a3 != 0) {
        if (a2 != 0) {
            v[0] = a3[0];
            v[1] = a3[1];
            v[2] = a3[2];
            v[1] += 3.141592654;
            v[1] = FixAngle(v[1]);
            v[0] = -v[0];
            v[0] = FixAngle(v[0]);
            CreateYPRMatrix(m, v);
            a3 = v;
        }
        CreateYPRMatrix(m, a3);
        m[12] = a4[0];
        m[13] = a4[1];
        m[14] = a4[2];
    }
    if (a0 == 0) {
        m[13] = 0.5 + FloorPos(m[13], 0.2f, &m[12], 0);
    }
    if (a1 != 0) {
        r = MBOX_NewObject(sArrowObjectNames[a0], m, 0, 0);
        MBTreeSetAlpha(r, 0x64, 0);
        if (a1 == 2) {
            MBTreeSetFlags(r, 2, 0);
        }
    }
    return r;
}
#pragma pop

/* ===== auto/text_80066F48.c ===== */
#pragma push

s32 ShowCameras(s32 arg0) {
    s32 i;
    Transmitter *p;
    s32 type;
    s32 flag;
    u8 buf[0x40];
    s32 old = sShownCameras;

    if (arg0 < 0) {
        return old;
    }
    sShownCameras = arg0;
    if (arg0 != old) {
        for (i = 0; i < sNumTriggerCameras; i++) {
            p = &sTriggerCameras[i];
            flag = 0;
            type = 1;
            if (p->attract == 1) {
                flag = 1;
                type = 3;
            } else if (p->attract == 2) {
                type = 2;
            }
            if (sShownCameras != 0) {
                if (p->node == NULL) {
                    p->node = add_arrow(type, 1, flag, p->pyr, p->pos, (f32 *)buf);
                }
                MBTreeClearFlags(p->node, 2, 0);
            } else if (p->node != NULL) {
                MBRemoveNode(p->node, 1);
                p->node = NULL;
            }
        }
        CurTransmitterBlink(sShownCameras);
    }
    return sShownCameras;
}
#pragma pop

/* ===== auto/text_80066E6C.c ===== */
#pragma push

s32 ShowMilestones(s32 arg0) {
    s32 i;
    MILESTONE *p;
    s32 old = sShownMilestones;

    if (arg0 < 0) {
        return old;
    }
    sShownMilestones = arg0;
    if (arg0 != old) {
        for (i = 0; i < sNumMilestones; i++) {
            p = &sMilestones[i];
            if (sShownMilestones != 0) {
                if (p->objgrp.node == NULL) {
                    p->objgrp.node = add_arrow(1, 1, 1, NULL, NULL, p->objgrp.worldmat[0]);
                }
                MBTreeClearFlags(p->objgrp.node, 2, 0);
            } else if (p->objgrp.node != NULL) {
                MBRemoveNode(p->objgrp.node, 1);
                p->objgrp.node = NULL;
            }
        }
    }
    return sShownMilestones;
}
#pragma pop

/* ===== auto/text_80066C90.c ===== */
#pragma push

void LinkTriggerToCam(s32 cam, s32 id) {
    s32 i;
    Item *p;

    if (gCurWorldIdx == 0xD) {
        if (id > 0xC8) {
            if (id == 0xC9) {
                sRuneCameras[0] = &sTriggerCameras[cam];
            }
            if (id == 0xCA) {
                sWindowCameras[0] = &sTriggerCameras[cam];
            }
            if (id == 0xCB) {
                sRuneCameras[1] = &sTriggerCameras[cam];
            }
            if (id == 0xCC) {
                sWindowCameras[1] = &sTriggerCameras[cam];
            }
            if (id == 0xCD) {
                sRuneCameras[2] = &sTriggerCameras[cam];
            }
            if (id >= 0xF0 && id < 0xFE) {
                sSumnerCameras[0][id - 0xF0] = &sTriggerCameras[cam];
            }
            if (id >= 0xDC && id < 0xEA) {
                sSumnerCameras[1][id - 0xDC] = &sTriggerCameras[cam];
            }
            return;
        }
        if (id == 0xC6) {
            sCrystalCamera = &sTriggerCameras[cam];
            return;
        }
        if (id >= 0xAA && id < 0xB8) {
            sSumnerCameras[2][id - 0xAA] = &sTriggerCameras[cam];
            return;
        }
    }
    p = sItems;
    for (i = 0; i < sNumItems; i++, p++) {
        if (p->active != -1 && p->info->type == 5 && p->data.trigger.id == id) {
            if (p->data.trigger.camid >= 0) {
                ErrorPrintf("Two cameras link to trigger %d: %d and %d", i, p->data.trigger.camid, cam);
            }
            p->data.trigger.camid = cam;
        }
    }
}
#pragma pop

/* ===== auto/text_80066BF0.c ===== */
#pragma push
void RuneCamActivate(s32 a) {
    Transmitter *p = sRuneCameras[a];
    s32 colors[3] = {300, 300, 300};

    while (p == NULL && a > 0) {
        p = sRuneCameras[--a];
    }
    if (p != NULL) {
        TriggerCameraActivate(0, p->pos, p->pyr, 0, 0, colors[a]);
    }
}
#pragma pop

/* ===== auto/text_80066B80.c ===== */
#pragma push
void WindowCamActivate(s32 idx) {
    Transmitter *p = sWindowCameras[idx];
    s32 colors[2] = {300, 300};
    Transmitter *q;

    q = p;
    if (p == NULL) {
        q = sWindowCameras[0];
    }
    if (q != NULL) {
        TriggerCameraActivate(0, q->pos, q->pyr, 0, 0, colors[idx]);
    }
}
#pragma pop

char *reason_tab[5] = { "ATTRACT MODE", "ENEMY SLOT FULL", "NO SPACE AROUND", "STOP TIME", "NOT LOADED" };
f32 rand_rot[8] = { -4.0f, -3.0f, -2.0f, -1.0f, 1.0f, 2.0f, 3.0f, 4.0f };
char *lbl_8011C924[4] = { "POT_RED", "POT_BLU", "POT_YEL", "POT_GRE" };
s32 lbl_8011C934[8] = { 36000, 28800, 25200, 21600, 18000, 16200, 14400, 12600 };
char *sItemTypeNames[14] = {
    "RANDOM", "POWERUP", "CONTAINER", "GENERATOR", "ENEMYINFO", "TRIGGER", "TRAP",
    "DOOR", "DAMAGE", "EXIT", "OBSTICLE", "TRANSPORT", "ROTATOR", "SOUND"
};
char *sItemSubtypeNames[17] = {
    "RANDOM", "GOLD", "KEY", "FOOD", "POTION", "WEAPON", "ARMOR", "SPEED", "MAGIC",
    "SPECIAL", "RUNESTONE", "BOSSKEY", "OBELISK", "QUEST", "SCROLL", "GEMSTONE", "FEATHER"
};

/* ===== auto/text_80066B00.c ===== */
#pragma push
void SumnerCamActivate(s32 a, s32 b) {
    Transmitter *p = sSumnerCameras[a][b];

    while (p == NULL && a > 0) {
        p = sSumnerCameras[--a][b];
    }
    if (p != NULL) {
        TriggerCameraActivate(0, p->pos, p->pyr, -1, 0, 0);
    }
}
#pragma pop

/* ===== auto/text_80066AC4.c ===== */
#pragma push
void CrystalCamActivate(void) {
    TriggerCameraActivate(0, sCrystalCamera->pos, sCrystalCamera->pyr, 0x32, 0, 0);
}
#pragma pop

/* ===== auto/text_800669E8.c ===== */
#pragma push

void SetPlayerStartPos(s32 idx) {
    if (idx > sLastPlayerStart) {
        idx = 0;
    }
    if (sPlayerStartPositions[idx][1] <= -100000.0) {
        idx = 0;
    }
    if (WorldOpen(crystal_order[idx]) == 0) {
        idx = 0;
    }
    gDefaultPlayerPosition[0] = sPlayerStartPositions[idx][0];
    gDefaultPlayerPosition[1] = sPlayerStartPositions[idx][1];
    gDefaultPlayerPosition[2] = sPlayerStartPositions[idx][2];
    gPlayerStartYaw = sPlayerStartYaw[idx];
    if (sStartCameras[idx] == NULL) {
        idx = 0;
    }
    gStartTransmitter = sStartCameras[idx];
}
#pragma pop

/* ===== auto/text_800668F8.c ===== */
#pragma push

static inline f32 fn_800668F8_distSq(f32 *a, f32 *b) {
    f32 dx = a[0] - b[0];
    f32 dy = a[1] - b[1];
    f32 dz = a[2] - b[2];
    return dx * dx + dy * dy + dz * dz;
}
s32 (ClosestStartPos)(f32 *pos) {
    f32 best;
    f32 d;
    s32 i;
    s32 found;

    best = -1.0f;
    found = 0;
    for (i = 0; i < 14; i++) {
        if (sPlayerStartPositions[i][1] <= -100000.0) {
            continue;
        }
        if (WorldOpen(crystal_order[i]) == 0) {
            continue;
        }
        d = fn_800668F8_distSq(sPlayerStartPositions[i], pos);
        if (best < 0.0 || d < best) {
            best = d;
            found = i;
        }
    }
    return found;
}
#pragma pop

/* ===== auto/text_8006626C.c ===== */
#pragma push

static inline Transmitter *AddTransmitter(locator *loc) {
    Transmitter *cam;

    if (++sNumTriggerCameras > 0x100) {
        FatalError("> MAX TRANSMITTERS", 0x800000);
    }
    cam = &sTriggerCameras[sNumTriggerCameras - 1];
    cam->pos[0] = loc->pos[0];
    cam->pos[1] = loc->pos[1];
    cam->pos[2] = loc->pos[2];
    cam->pyr[0] = loc->pyr[0];
    cam->pyr[1] = loc->pyr[1];
    cam->pyr[2] = loc->pyr[2];
    return cam;
}

void AddLocatorInstList(void) {
    Transmitter *cam;
    locator *loc;
    s32 i;
    locator *locs = gWorldInfo.locators;
    s32 count = gWorldInfo.nlocators;
    s32 flag;

    sNumMilestones = 0;
    sNumTriggerCameras = 0;
    gStartTransmitter = NULL;
    sSpecialTransmitter = NULL;
    sLastTransmitter = 0;
    gNumTransmitters = 0;
    sNumLookoutParams = 0;
    for (i = 0; i < 20; i++) {
        sLookoutParams[i].next = -1;
        sLookoutParams[i].param = -1;
    }
    sLastPlayerStart = 0;
    for (i = 0; i < 14; i++) {
        sPlayerStartPositions[i][1] = -100000.0f;
        sStartCameras[i] = NULL;
    }
    sRuneCameras[0] = NULL;
    sRuneCameras[1] = NULL;
    sRuneCameras[2] = NULL;
    sWindowCameras[0] = NULL;
    sWindowCameras[1] = NULL;
    sShownCameras = 0;
    sShownMilestones = 0;
    for (i = 0; i < count; i++) {
        loc = &locs[i];
        flag = 0;
        switch (loc->type) {
        case 1:
            flag = 1;
        case 2:
            cam = AddTransmitter(loc);
            cam->pyr[1] += 3.141592654;
            cam->pyr[1] = FixAngle(cam->pyr[1]);
            cam->active = 1;
            cam->attract = 0;
            cam->delay = loc->subtype;
            gNumTransmitters++;
            if (flag) {
                if (gCurWorldIdx != 0xD) {
                    loc->index = 0;
                }
                if (loc->index > sLastTransmitter) {
                    sLastTransmitter = loc->index;
                }
                sStartCameras[loc->index] = cam;
                cam->attract = 3;
            }
            cam->node = add_arrow(1, 0, 0, loc->pyr, loc->pos, NULL);
            break;
        case 3:
            flag = 1;
        case 4:
            cam = AddTransmitter(loc);
            cam->pyr[0] = -cam->pyr[0];
            cam->active = 1;
            cam->attract = 1;
            cam->delay = loc->subtype;
            if (flag) {
                sSpecialTransmitter = cam;
            }
            cam->node = add_arrow(1, 0, 1, loc->pyr, loc->pos, NULL);
            break;
        case 9:
            cam = AddTransmitter(loc);
            cam->pyr[1] += 3.141592654;
            cam->pyr[1] = FixAngle(cam->pyr[1]);
            cam->active = 1;
            cam->attract = 2;
            cam->delay = loc->subtype;
            LinkTriggerToCam(cam - sTriggerCameras, loc->index);
            cam->node = add_arrow(2, 0, 0, loc->pyr, loc->pos, NULL);
            break;
        case 5: {
            MILESTONE *ms;

            if (++sNumMilestones > 0x80) {
                FatalError("> MAX MILESTONES", 0x800000);
            }
            ms = &sMilestones[sNumMilestones - 1];
            ms->objgrp.node = add_arrow(0, 0, 1, loc->pyr, loc->pos, ms);
            ms->objgrp.attn_pos[0] = ms->objgrp.worldmat[3][0];
            ms->objgrp.attn_pos[1] = ms->objgrp.worldmat[3][1];
            ms->objgrp.attn_pos[2] = ms->objgrp.worldmat[3][2];
            ms->objgrp.coll_pos[0] = ms->objgrp.worldmat[3][0];
            ms->objgrp.coll_pos[1] = ms->objgrp.worldmat[3][1];
            ms->objgrp.coll_pos[2] = ms->objgrp.worldmat[3][2];
            ms->objgrp.flags = 1;
            break;
        }
        case 6:
            if (gGameMode != 0x400B) {
                f32 mtx[4][4];

                CreateYPRMatrix(mtx, loc->pyr);
                mtx[3][0] = loc->pos[0];
                mtx[3][1] = loc->pos[1];
                mtx[3][2] = loc->pos[2];
                AddBoss(mtx);
            }
            break;
        case 7:
            if (gCurWorldIdx != 0xD) {
                loc->index = 0;
            }
            if (loc->index > sLastPlayerStart) {
                sLastPlayerStart = loc->index;
            }
            sPlayerStartPositions[loc->index][0] = loc->pos[0];
            sPlayerStartPositions[loc->index][1] = loc->pos[1];
            sPlayerStartPositions[loc->index][2] = loc->pos[2];
            sPlayerStartYaw[loc->index] = loc->pyr[1];
            gPlayerStartYaw = loc->pyr[1];
            break;
        case 8:
        case 10:
            if (sNumLookoutParams >= 20) {
                ErrorPrintf("> %d LOOKOUTS", 20);
            } else {
                LookoutParam *lp;

                sNumLookoutParams++;
                lp = &sLookoutParams[sNumLookoutParams - 1];
                lp->node = add_arrow(2, 0, 1, loc->pyr, loc->pos, lp);
                lp->attn_pos[0] = lp->worldmat[3][0];
                lp->attn_pos[1] = lp->worldmat[3][1];
                lp->attn_pos[2] = lp->worldmat[3][2];
                lp->coll_pos[0] = lp->worldmat[3][0];
                lp->coll_pos[1] = lp->worldmat[3][1];
                lp->coll_pos[2] = lp->worldmat[3][2];
                lp->flags = 1;
                lp->next = loc->index;
                lp->param = loc->subtype;
            }
            break;
        default:
            ErrorPrintf("Bad Locator (%d)", loc->type);
            break;
        }
    }
    ShowCameras(gGameOptions.showcam);
    SetPlayerStartPos(0);
}
#pragma pop

/* ===== auto/text_80066080.c ===== */
#pragma push

static inline MILESTONE *GetMilestone(MILESTONE *table, s32 idx) {
    return &table[idx];
}

void (update_player_milestone)(struct Player* obj) {
    extern s32 game_frame_count;
    extern s32 sNumMilestones;
    f32 pos[3];
    f32 d[3];
    f32 ady;
    s32 i;
    s32 j;
    s32 idx;

    GetPlayerPos(obj->index, pos);
    for (i = 0; i < sNumMilestones; i++) {
        d[0] = pos[0] - sMilestones[i].objgrp.worldmat[3][0];
        d[1] = pos[1] - sMilestones[i].objgrp.worldmat[3][1];
        d[2] = pos[2] - sMilestones[i].objgrp.worldmat[3][2];
        ady = d[1];
        *(u32 *)&ady &= 0x7FFFFFFF;
        if (ady < 3.5 && fqdist(d[0], d[2]) < 4.5) {
            if (obj->milestone[0] < 0 || (obj->milestone[0] >= 0 && obj->milestone[0] != i)) {
                if (ShowMilestones(-1) != 0 && obj->index == 0) {
                    for (j = 0; j < 5; j++) {
                        idx = obj->milestone[j];
                        if (idx >= 0) {
                            if (GetMilestone(sMilestones, idx)->objgrp.node != NULL) {
                                MBTreeClearFlags(sMilestones[idx].objgrp.node, 2, 0);
                            }
                        }
                    }
                }
                for (j = 4; j > 0; j--) {
                    obj->milestone[j] = obj->milestone[j - 1];
                }
                obj->milestone[0] = i;
            }
        }
    }
    if (ShowMilestones(-1) != 0 && obj->index == 0) {
        for (j = 0; j < 5; j++) {
            idx = obj->milestone[j];
            if (idx >= 0) {
                if (GetMilestone(sMilestones, idx)->objgrp.node != NULL) {
                    if (game_frame_count & (1 << j)) {
                        MBTreeClearFlags(sMilestones[idx].objgrp.node, 2, 0);
                    } else {
                        MBTreeSetFlags(sMilestones[idx].objgrp.node, 2, 0);
                    }
                }
            }
        }
    }
}
#pragma pop

/* ===== auto/text_80066054.c ===== */
#pragma push
void (GetMilestonePos)(s32 idx, f32* pos) {
    pos[0] = sMilestones[idx].objgrp.worldmat[3][0];
    pos[1] = sMilestones[idx].objgrp.worldmat[3][1];
    pos[2] = sMilestones[idx].objgrp.worldmat[3][2];
}
#pragma pop

/* ===== auto/text_80065E28.c ===== */
#pragma push

s32 (RegisterItemWobj)(WorldObj* obj, s16 type, s32 x, s32 y, s32 z) {
    s32 i;
    f32 fx = 0.1 * (f32)x;
    f32 fy = 0.1 * (f32)y;
    s32 t = type & 0xFF;

    if (obj->nodeptr == NULL) {
        ErrorPrintf("TARGET WOBJ %s HAS NO NODE", obj);
        return -1;
    }
    for (i = 0; i < sNumItemWobjs; i++) {
        if (sItemWobjTargets[i] == obj) {
            s32 cur = obj->triggertype & 0xFF;
            if (cur != t) {
                if (cur >= 0x1B && cur <= 0x1D && t >= 0x1B && t <= 0x1D) {
                    obj->triggertype &= ~0xFF;
                    obj->triggertype |= 0x1B;
                } else {
                    ErrorPrintf("ITEM WOBJ %s TRIGGER TYPES DIFFER: 0x%x != 0x%x", obj, cur, t);
                }
            }
            if (item_wobj_starty[i] == 0.0) {
                item_wobj_starty[i] = fx;
                item_wobj_y[i] = fx;
            }
            if (item_wobj_endy[i] == 0.0) {
                item_wobj_endy[i] = fy;
            }
            if (item_wobj_snd[i] <= 0.0f) {
                item_wobj_snd[i] = z;
            }
            return -1;
        }
    }
    if (++sNumItemWobjs >= 150) {
        FatalError("TOO MANY ITEM WOBJS", 0x800000);
    }
    sItemWobjTargets[i] = obj;
    item_wobj_inity[i] = obj->nodeptr->mat[3][1];
    item_wobj_y[i] = fx;
    item_wobj_starty[i] = fx;
    item_wobj_endy[i] = fy;
    item_wobj_snd[i] = z;
    obj->triggertype = type;
    return i;
}
#pragma pop

/* ===== auto/text_80065D98.c ===== */
#pragma push
s32 (ItemVisible)(Item *arg0) {
    s32 cur;
    s32 level;
    s32 exact;
    s32 val;
    s32 result;

    exact = 0;
    val = arg0->minplayers;
    cur = gNumPlayers;
    level = val;
    if (gGameMode & 0x8000) {
        cur = 2;
    }
    if (val > 10) {
        exact = 1;
        level -= 10;
    }
    if (gGameOptions.items > 0) {
        cur = gGameOptions.items;
        exact = 1;
    }
    if (exact) {
        result = (cur == level) ? 1 : 0;
    } else {
        result = (cur >= level) ? 1 : 0;
    }
    return result;
}
#pragma pop

/* ===== auto/text_80065B60.c ===== */
#pragma push

static inline void InitSnd(Item *obj, s32 mode) {
    if (obj->objgrp.node == NULL) {
        obj->objgrp.node = MBNewNode(sItemsRootNode, gIdentityMatrix, mode);
    } else {
        obj->objgrp.node->type = 1;
    }
}

static inline int FindSound(char *name) {
    s32 handle;

    if ((handle = MBOX_ReallyFindObject(name, -1, -1, -1)) < 0) {
        strcat(name, "L1");
        handle = MBOX_ReallyFindObject(name, -1, -1, -1);
    }
    if (handle < 0) {
        strcat(name, "ROOT");
        handle = MBOX_ReallyFindObject(name, -1, -1, -1);
    }
    return handle;
}

static inline void LoadItemModel(Item *obj, void *model, char *name, u32 flags, s32 mode) {
    obj->action = 0;
    ((atree *)obj->atree)->root = AtreeInit(model, obj->atree, name, flags);
    ((atree *)obj->atree)->animinfo.repeat = 1;
    InitSnd(obj, mode);
    MBNodeSetParent(((atree *)obj->atree)->root->obj, obj->objgrp.node);
    if (obj->active & 1) {
        obj->daction = (obj->active & 4) ? 0 : 1;
    }
    AnimateATree(obj->atree, obj->daction, 2);
}

static inline void LoadSound(Item *obj, s32 handle, char *name, u32 allFlags) {
    if (handle < 0) {
        ErrorPrintf("SetItem: %s failed", name);
        InitSnd(obj, 1);
    } else if (obj->objgrp.node == NULL) {
        obj->objgrp.node = MBNewObject(handle, gIdentityMatrix, 0, 0);
        MBTreeSetFlags(obj->objgrp.node, allFlags, 0);
    } else {
        MBSetObject(obj->objgrp.node, handle);
        obj->objgrp.node->type = 2;
        MBTreeSetFlags(obj->objgrp.node, allFlags, 0);
    }
    ((atree *)obj->atree)->root = NULL;
}

void (SetItemGeo)(Item *obj, void *model, char *name, u32 flags) {
    s32 mode = 1;
    u32 allFlags;

    if (name == NULL) {
        name = obj->info->item.desc;
    }
    if (model == NULL) {
        model = obj->info->item.atreeheader;
    }
    allFlags = flags | 0x800;
    allFlags |= obj->info->item.mbflags;
    if (obj->info->type != 2) {
        mode = 3;
    }
    if (model != NULL) {
        LoadItemModel(obj, model, name, allFlags, mode);
    } else {
        s32 result = FindSound(name);
        s32 handle = result;

        if (result < 0) {
            ErrorPrintf("SetItem: %s failed", name);
            InitSnd(obj, 1);
        } else if (obj->objgrp.node == NULL) {
            obj->objgrp.node = MBNewObject(handle, gIdentityMatrix, 0, 0);
            MBTreeSetFlags(obj->objgrp.node, allFlags, 0);
        } else {
            MBSetObject(obj->objgrp.node, handle);
            obj->objgrp.node->type = 2;
            MBTreeSetFlags(obj->objgrp.node, allFlags, 0);
        }
        ((atree *)obj->atree)->root = NULL;
    }
}
#pragma pop

/* ===== auto/text_800646F8.c ===== */
#pragma push
/* auto/text_800646F8.c: SetItem from sabishii-bit's draft of SetItem (game/world/items.c): their file with the other functions removed, names mapped to this project's symbols. */

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/*
 * dtk makes TU-local functions globally addressable in the extracted object
 * by appending their retail address.  Keep the recovered source names readable
 * while emitting symbols that objdiff can pair with those target functions.
 */
/* Gauntlet item / world-object system (Xbox ITEMS.OBJ), region
 * 0x8005ACE0-0x80067904 -- followed by the separate LIGHTS.OBJ module.
 *
 * This is the GameCube retail slice of ITEMS.OBJ.  The Xbox shell3D.pdb debug
 * build lists 103 functions in this module; the current GC target has 81.
 * The loader / init / camera / waypoint / milestone tail (0x80065B60-end)
 * links in the *reverse* of the Xbox source order, so those names below are
 * anchored 1:1 to the PDB.  The front half (the item-spawn / collision block)
 * was re-ordered in the GC source and is named behaviourally / by string.
 *
 * The TU owns its .rodata, .data, .bss and .sdata2 ranges in splits.txt; the
 * initialized tables and string pools are defined in this file.  Its .sdata
 * and .sbss variables are still declared extern (their boundaries with the
 * neighbouring TUs are not pinned down yet).
 *
 * NAMED (real Xbox-PDB names; string / call-graph / struct anchored):
 *   front (behavioural):  PlaceItem, AddItem, NewItemPtr, MatchTransporters,
 *                         SetItem, SetItemGeo, AddItemWobj, ItemGetNode
 *   tail (reverse-order): AddLocatorInstList, LinkTriggerToCam, FindLookoutParam,
 *                         Crystal/Sumner/Window/RuneCamActivate, ShowCameras,
 *                         ShowMilestones, add_arrow, NextWaypoint,
 *                         FindClosestWaypoint, InitItemInfoData,
 *                         AtreeMatchAnyHeader, GetMilestonePos,
 *                         update_player_milestone, Closest/SetPlayerStartPos,
 *                         SetupItemTexMods, SetupWeaponPowerupTexMods,
 *                         RandItemIdx, LoadItems, ResetItems, InitItems,
 *                         Load/UnloadWeapons/Powerups
 */

/* ------------------------------------------------------------------ */
/* cross-file externs                                                 */
/* ------------------------------------------------------------------ */

                        /* newcam hook */

/* items.c data tables, reached through one base symbol:
 * order = { 4, 2, 6, 5, 1, 7, 8, 3 }, genmax = { 10, 5, 2 }, genrate = { 5, 10, 15 }. */

/* items.c string pool */

     /* pi (rounded) */

     /* 0.5 */
   /* milestone shown idx */
       /* free-running frame counter (gamemain.c) */
   /* cameras shown idx */
   /* milestone count */
   /* camera count */

/* ------------------------------------------------------------------ */
/* item pool                                                          */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* ITEMS.OBJ head, 0x8005ACE0..0x800631AC (previously carried by gauntworld.c). */
/* ------------------------------------------------------------------ */

/* Item.data's per-info->type variants (powerupdata / containerdata /
 * gendata / enemydata / triggerdata / trapdata / exitdata / obsticledata /
 * transdata / rotdata / sounddata, Xbox misc.h union Id=3251) now live in
 * include/game/item.h as the real `itemdata` union, with each member typed
 * only where a GameCube access proves its width and signedness.  Accesses
 * this TU has not yet converted go through the union's `raw` byte view. */

/* LoadValidWave (world-registry hook) is defined in this TU below; its
 * prototype sits with the 0x80055CB8 block's declarations. */

       /* category name-string table */

/* gWorldInfo: game/worldinfo.h (WorldInfo, 0x8028CA8C, size 0xA4) */

/* forward decls for later-defined callees */

/* gWorldInfo: game/worldinfo.h (WorldInfo, 0x8028CA8C, size 0xA4) */
   /* "%s_D", sdata2 size 0x5     */
     /* scratch name buffer          */

/* 0x8005F0F4 - collision/visibility probe of one item against the segment
 * from -> pos.  Returns the 2D distance to the item (negative = no hit); when
 * `out` is given it receives the pushed-out target position. */

/* 0x8005C1DC - apply a hit of `power` to one world item (item/object damage
 * dispatcher).  Returns the remaining health as a float (-1 none, -2 heavy). */

/* --------------------------------------------------------------------------
 * PlayerItemCollision  0x8005D730  size 0x0720 - resolve a player's collision with a
 * live world item.  The outer switch selects the broad item class; individual
 * cases queue pickups, activate generators, apply hazards, or update the
 * per-player mask carried by linked trigger items.
 * ------------------------------------------------------------------------ */

/* --------------------------------------------------------------------------
 * GrabPowerup  0x8005DE50  size 0x0ABC - item-pickup effect state machine
 * Called once per frame from do_players (player.c) for the item a player is
 * currently touching:  GrabPowerup(player, player->special_collision_item).
 * Dispatches on the item info subtype (b->info->item.subtype) and applies the
 * pickup effect (gold / count / potion / milestone / powerup / shard / rune /
 * boss / level), then reparents + re-shows the item's scene node.
 * ------------------------------------------------------------------------ */

      /* .rodata string (absolute)  */
      /* .rodata string (absolute)  */
/* .sdata2 string (sda21)     */
        /* .sdata2 float              */
        /* .sbss                      */
        /* .sbss float                */
       

/* ---- ProcessItems externs ------------------------------------------------- */

/* world_update's original source wrote these as raw literal constants, not
 * named globals: MWCC pooled them in .sdata2 and cached them in callee-saved
 * FPRs across the two item loops (target world_update saves f14-f31), which
 * extern references can never reproduce because calls may clobber globals.
 * Shadow the names with their exact pool values for this function only. */

/* delete a live item and recycle its pool slot */
#define KILL_ITEM(itm)                                                       \
    do {                                                                     \
        if (*(void**)(itm)->atree != NULL) {                                 \
            AtreeDelete((itm)->atree);                                       \
            *(void**)(itm)->atree = NULL;                                    \
        }                                                                    \
        if ((itm)->objgrp.node != NULL) {                                    \
            MBRemoveNode((itm)->objgrp.node, 0);                             \
            (itm)->objgrp.node = NULL;                                       \
        }                                                                    \
        (itm)->active = -1;                                                  \
        {                                                                    \
            s32 slot_ = ((s32)((u8*)(itm) - (u8*)sItems)) / 0xF0;            \
            if (slot_ < gNextItemIdx) {                                      \
                gNextItemIdx = slot_;                                        \
            }                                                                \
        }                                                                    \
    } while (0)

#define WRAP_ANGLE(dst)                                                          do {                                                                             f64 wa_ = (dst);                                                             if (wa_ > 3.141592654) {                                                                 wa_ = wa_ - 6.283185308;                                                      } else if (wa_ <= -3.141592654) {                                                 wa_ = 6.283185308 + wa_;                                                      }                                                                            (dst) = (f32)wa_;                                                        } while (0)

/* gWorldInfo: game/worldinfo.h (WorldInfo, 0x8028CA8C, size 0xA4) */

static inline f32 wfmaxf_(f32 a, f32 b)
{
    return b > a ? b : a;
}

/* max(a, b); the third parameter is unused (it only fixes the inline expansion's stack temporaries) */
static inline f32 wfmax3_(f32 a, f32 b, f32 c)
{
    return b > a ? b : a;
}

static inline s32 TrapTime(s32 time)
{
    if (time == 0) {
        return 0;
    }
    if (time < 0) {
        time = -time;
        return (time >> 1) + (s32)RandInt((u32)time);
    }
    return time;
}

static inline s32 GeneratorLevel(s32 level)
{
    if (level < 0) {
        return 0;
    }
    if (level > 2) {
        level = 2;
    }
    return level;
}

static inline s32 GeneratorMax(s32 level)
{
    return lbl_8011C8D8[level];
}

static inline s32 GeneratorRate(s32 level)
{
    return lbl_8011C8E4[level];
}

/*
 * Construct one live item from a serialized placement and its static
 * descriptor.  The Item.data union is interpreted by info->type below.
 */
void (SetItem)(Item* item, iteminst* instance, iteminfo* info, f32* matrix)
{
    char name[36];
    char child_name[32];
    void* atree_header;
    s32 attach_geometry = 1;
    s32 type;
    s32 subtype;
    s32 i;
    s32 found;
    s32 vis;
    s32 pad;

    /* Random descriptors contain a count and an array of s16 info indices. */
    while (info->type == -1) {
        s32 count = *(s32*)((u8*)info + 4);
        s32 choice;

        if (count != 0) {
            u32 seed = (sItemRandSeed >> 5) + (s32)(item - sItems);
            choice = seed % (u32)count;
        } else {
            choice = 0;
        }
        sItemRandSeed += 439;
        info = &gWorldInfo.iteminfo[
            *(s16*)((u8*)info + 8 + choice * sizeof(s16))];
    }

    type = info->type;
    subtype = info->item.subtype;

    if (info->type == 1) {
        switch (subtype) {
        case 2:
            if (instance != NULL && *(s16*)&instance->params[0] > 1) {
                info = &gWorldInfo.iteminfo[
                    FindInfoIndex(type, subtype, "KEYRING")];
                type = info->type;
                subtype = info->item.subtype;
            }
            break;
        case 12:
            ErrorPrintf("Obelisk at %.2f %.2f %.2f", matrix[12], matrix[13], matrix[14]);
            item->active = -1;
            return;
        case 15:
            if (gCurWorldIdx == 13 &&
                (gDemoMode != 0 ||
                 towerAllPlayersMetBossReq(1) != 0)) {
                item->active = -1;
                return;
            }
            break;
        }
    }

    item->info = info;
    item->coll_offset[0] = info->item.coloffset[0];
    item->coll_offset[1] = info->item.coloffset[1];
    item->coll_offset[2] = info->item.coloffset[2];
    item->coll_offset[1] += 1.0;
    item->visrad =
        (f32)(2.0 * wfmax3_(info->item.height, info->item.radius, matrix[0]));
    item->objgrp.flags = 0;
    if (wfabsf_(item->coll_offset[0]) + wfabsf_(item->coll_offset[2]) < 0.01) {
        item->objgrp.flags = 2;
    }
    item->ctriidx = instance != NULL ? instance->ctriidx : -1;
    item->nctris = instance != NULL ? instance->nctris : 0;
    item->active = info->item.activetype;
    item->activetime = 0;
    item->action = 0;
    item->paction = 0;
    item->daction = 0;
    item->minplayers = instance != NULL ? instance->minplayers : 0;
    if (instance != NULL && (instance->flags & 1)) {
        item->active |= 0x40;
    }
    item->playermask = 0;
    item->opener = -1;
    item->minoff = ItemVisible((Item*)&item->info) ? 0 : 1;

    atree_header = info->item.atreeheader;
    if (instance != NULL && instance->desc[0] != '\0') {
        strncpy(name, instance->desc, sizeof(instance->desc));
    } else {
        strcpy(name, info->item.desc);
    }
    item->armor = (s8)info->item.armor;
    item->health = info->item.hitpoints;

#define DATA_S16(off) (*(s16*)&item->data.raw[(off)])
#define DATA_U16(off) (*(u16*)&item->data.raw[(off)])
#define DATA_S32(off) (*(s32*)&item->data.raw[(off)])
#define DATA_U32(off) (*(u32*)&item->data.raw[(off)])
#define DATA_F32(off) (*(f32*)&item->data.raw[(off)])
#define DATA_S8(off)  (*(s8*)&item->data.raw[(off)])
#define DATA_U8(off)  (*(u8*)&item->data.raw[(off)])
#define params (instance->params)
#define PARAM_S16(off, fallback) \
    (instance != NULL ? *(s16*)&params[(off)] : (fallback))
#define PARAM_S32(off, fallback) \
    (instance != NULL ? *(s32*)&params[(off)] : (fallback))

    switch (type) {
    case 4:
    {
        void* loaded = NULL;
        DATA_S8(2) = (s8)PARAM_S16(0, 1);
        DATA_S8(3) = (s8)PARAM_S16(2, -1);
        DATA_S16(0) = (s16)EnemyDescType(info->item.desc);
        {
            f32 z = matrix[10];
            DATA_F32(4) = atan2(matrix[8], z);
        }
        DATA_S32(8) = 0;
        DATA_F32(12) =
            instance != NULL ? *(f32*)&params[4] : 0.0;
        DATA_S16(16) = PARAM_S16(8, 0);
        if (gGameOptions.testai != 0 || DATA_S8(3) < 0) {
            DATA_S8(3) = (s8)sEnemyDefaultAlgorithm[DATA_S16(0)];
        }
        attach_geometry = 0;
        DATA_S16(0) =
            (s16)GetEnemyType(DATA_S16(0), DATA_S8(2));

        if (DATA_S16(0) == 32) {
            if (CritterTypeLoaded(7, 0) != NULL) {
                void* header;
                item->active &= ~1;
                attach_geometry = 1;
                loaded = CritterTypeLoaded(7, 0);
                header = *(void**)((u8*)loaded + 0x120);
                atree_header = (void*)AtreeMatch(
                    *(void**)((u8*)header + 0x28),
                    "GAR_STATUE", 1);
            }
            DATA_U8(2) = 1;
        } else if (DATA_S16(0) == 29) {
            void** hdr = &gWadAtreeHeaders[29];
            if (*hdr != NULL) {
                item->active &= ~1;
                attach_geometry = 1;
                atree_header =
                    (void*)AtreeMatch(*hdr, "GOL_STATUE", 1);
            } else if (CritterTypeLoaded(3, 0) != NULL) {
                void* header;

                item->active &= ~1;
                attach_geometry = 1;
                loaded = CritterTypeLoaded(3, 0);
                header = *(void**)((u8*)loaded + 0x120);
                atree_header = (void*)AtreeMatch(
                    *(void**)((u8*)header + 0x28),
                    "GOL_STATUE", 1);
            }
            DATA_U8(2) = 1;
        } else if (DATA_S16(0) == 30) {
            void** hdr = &gWadAtreeHeaders[30];
            if (*hdr != NULL) {
                item->active &= ~1;
                attach_geometry = 1;
                switch (DATA_S8(2)) {
                case 1:
                    DATA_U32(8) |= 1;
                    /* fallthrough */
                case 0:
                    atree_header = (void*)AtreeMatch(
                        *hdr, "DEATHSTATUE1", 1);
                    DATA_U8(2) = 1;
                    break;
                case 3:
                    DATA_U32(8) |= 1;
                    /* fallthrough */
                case 2:
                    atree_header = (void*)AtreeMatch(
                        *hdr, "DEATHSTATUE2", 1);
                    DATA_U8(2) = 2;
                    break;
                }
            }
        }
        break;
    }

    case 2:
        DATA_S16(0) = (s16)PARAM_S32(0, -1);
        DATA_S16(2) = 0;
        DATA_S32(8) = 0;
        DATA_S32(12) = 0;
        {
            f32 z = matrix[10];
            DATA_F32(4) = atan2(matrix[8], z);
        }
        DATA_S16(16) = PARAM_S16(4, 0);
        break;

    case 5:
    {
        s32 trigger_flags;
        u8* wobj = NULL;
        s16 wobj_index;

        if (instance != NULL) {
            switch (subtype) {
            case 22: trigger_flags = 0x12; break;
            case 20: trigger_flags = 0x10; break;
            case 23: trigger_flags = 10; break;
            case 21: trigger_flags = 8; break;
            case 25: trigger_flags = 0x804; break;
            case 26: trigger_flags = 2; break;
            case 27: trigger_flags = 0x80C; break;
            case 28: trigger_flags = 9; break;
            case 29: trigger_flags = 10; break;
            case 24:
            case 30:
            case 31:
            default:
                trigger_flags = *(s16*)&params[2];
                trigger_flags |= 8;
                break;
            }
            subtype |= (trigger_flags << 8) & 0xFF00;
            wobj_index = *(s16*)&params[0];
            if (wobj_index >= 0) {
                if (wobj_index >= gWorldInfo.nwobjs) {
                    ErrorPrintf("Item has wobjidx > max: %d",
                                gWorldInfo.nwobjs, wobj_index);
                } else {
                    u8* w = (u8*)gWorldInfo.wobjs + wobj_index * 0x3C;
                    wobj = w;
                    if (*(void**)(w + 0x28) == NULL) {
                        ErrorPrintf("ITEM TARGET WOBJ %s: OBJECT NOT FOUND", wobj);
                        wobj = NULL;
                    }
                }
            }
            DATA_S32(0) = (s32)wobj;
            if (wobj != NULL) {
                if (((WorldObj*)wobj)->flags & 0x800) {
                    *(u32*)(wobj + offsetof(WorldObj, flags)) |= 0x10000000;
                }
                RegisterItemWobj(
                    wobj, (s16)subtype,
                    *(s16*)&params[8], *(s16*)&params[10],
                    *(s8*)&params[5]);
                wobj[0x17] = 0;
                wobj[0x16] = 0;
                *(u32*)(wobj + 0x10) |= 0x100000;
            }
            trigger_flags |= *(s16*)&params[2] & ~0xFF;
            DATA_S16(4) = (s16)trigger_flags;
            if (params[4] == 0xFF) {
                DATA_F32(12) = 0.01f;
            } else {
                DATA_F32(12) = (f32)(0.5 * (f64)params[4]);
            }
            DATA_U8(6) = params[6];
            DATA_U8(7) = params[7];
        } else {
            DATA_S32(0) = 0;
            DATA_U16(4) = 0;
            DATA_F32(12) = 0.0f;
            DATA_U8(6) = 0;
            DATA_U8(7) = 0;
        }
        DATA_S32(8) = 0;
        DATA_S16(16) = 0;
        DATA_S16(18) = -1;

        if (wobj != NULL && gCurWorldIdx == 13) {
            s32 player;
            u32 flags = 0;
            u32 player_flags = 0;
            s32 activate = 0;

            switch (DATA_U8(6)) {
            case 104:
            case 199:
                for (player = 0; player < 4; player++) {
                    u8* q = (u8*)gPlayers + player * 13148;
                    if (((Player*)q)->state != 0) {
                        u8* p = q;
                        s32 player_index;
                        flags |= towerGetLevelFlag(p, 8);
                        player_index = ((Player*)p)->character;
                        player_flags |=
                            *(u16*)(p + player_index * 240 + 8738);
                    }
                }
                if (flags & 1) {
                    activate = 1;
                }
                break;
            }

            if (activate != 0) {
                s16* anim = FindWobjWanim(wobj);
                wobj[0x17] = '/';
                wobj[0x16] = '/';
                ((WorldObj*)wobj)->flags |= 0xA00000;
                if (anim != NULL) {
                    *((f32*)anim + 2) = (f32)(anim[1] - 1);
                }
            }
        }
        break;
    }

    case 12:
        if (instance != NULL && *(s32*)&params[0] >= 0) {
            DATA_S32(0) =
                (s32)((u8*)gWorldInfo.wobjs +
                      *(s32*)&params[0] * 0x3C);
            DATA_F32(4) = *(f32*)&params[4];
        } else {
            DATA_S32(0) = 0;
            DATA_F32(4) = 0.0f;
        }
        DATA_F32(8) =
            instance != NULL ? *(f32*)&params[8] : 0.0;
        DATA_F32(12) = 0.0f;
        if (item->info->item.subtype != 2) {
            attach_geometry = 0;
        }
        break;

    case 3:
    {
        s32 enemy_type;
        s32 count_index;

        item->visrad *= 4.0;
        DATA_U8(2) = 0;
        DATA_S8(3) = (s8)PARAM_S16(4, 0);
        DATA_U8(11) = (u8)PARAM_S16(6, 0);
        DATA_U8(4) = 0;
        DATA_S8(7) = (s8)PARAM_S16(2, 0);
        enemy_type = EnemyDescType(info->item.desc);
        DATA_S16(0) = (s16)enemy_type;

        if (DATA_S16(0) == 3) {
            found = FindInfoIndex(type, subtype, "LOW");
            if (found >= 0) {
                item->info = &gWorldInfo.iteminfo[found];
            }
        }
        if (gGameOptions.testai != 0 || DATA_S8(7) < 0) {
            DATA_S8(7) = (s8)sEnemyDefaultAlgorithm[DATA_S16(0)];
        }
        DATA_S8(6) = (s8)PARAM_S16(0, 1);
        {
            s8 n = DATA_S8(6);
            if (n < 1) {
                char* fmt = "Generator at %.1f %.1f %.1f has strength %d";
                ErrorPrintf(fmt, n,
                            matrix[12], matrix[13], matrix[14]);
                DATA_S8(6) = 1;
            }
        }
        DATA_S8(5) = -1;
        DATA_F32(12) = 0.0f;
        DATA_S16(8) = 0;
        DATA_U8(10) = 0;
        {
            f32 z = matrix[10];
            DATA_F32(16) = atan2(matrix[8], z);
        }
        item->activetime = 40;
        item->health *= DATA_S8(6);

        count_index = GeneratorLevel(DATA_S8(6) - 1);
        if (DATA_S8(3) == 0) {
            DATA_S8(3) = (s8)lbl_8011C8D8[count_index];
        }
        if (DATA_U8(11) == 0) {
            DATA_U8(11) = (u8)lbl_8011C8E4[count_index];
        }
        DATA_S8(3) = (s8)(DATA_S8(3) *
                           gCurLevel->gen_max);
        DATA_U8(11) = (u8)(DATA_U8(11) *
                            gCurLevel->gen_rate);
        item->health = (s16)(item->health *
                              gCurLevel->gen_health);
        if (gCurWorldIdx == 5) {
            strcpy(item->info->item.desc, "CAT");
            DATA_S16(0) = -2;
            DATA_S8(6) = 2;
        } else if (gCurWorldIdx == 6) {
            strcpy(item->info->item.desc, "HEL");
            DATA_S16(0) = -3;
            DATA_S8(6) = 3;
        }
        DATA_S16(0) =
            (s16)GetEnemyType(DATA_S16(0), DATA_S8(2));
        if (stricmp(name, "BOSSGEN") != 0) {
            if (DATA_S16(0) < -1) {
                sprintf(name, "GEN_SPECIAL%d", DATA_S8(6));
            } else {
                sprintf(name, "GEN_%s%d",
                        EnemyTypePrefix(DATA_S16(0)), DATA_S8(6));
            }
        }
        atree_header = AtreeMatchAnyHeader(name, 1);
        break;
    }

    case 8:
    {
        s32 scaled;
        DATA_F32(0) = instance != NULL ?
                      (f32)*(s16*)&params[0] : 0.0f;
        if (!DATA_F32(0)) {
            DATA_F32(0) = (f32)item->info->item.value;
        }
        DATA_S16(4) = PARAM_S16(2, 0);
        scaled = DATA_S16(4);
        if ((s16)scaled != 0) {
            scaled = -scaled;
            item->info->item.activeoff = (s16)(scaled * 3);
        }
        DATA_F32(0) *= gCurLevel->trap_damage;
        item->health = (s16)(item->health *
                              gCurLevel->gen_health);
        scaled = TrapTime(info->item.activeoff * 2);
        item->activetime =
            (s16)(gCurLevel->trap_rate * scaled);
        break;
    }

    case 9:
        if (*(s32*)&params[0] != 0) {
            DATA_S16(0) = -1;
        } else {
            DATA_S16(0) = (s16)FindWave((const s8*)&params[4]);
        }
        DATA_S32(4) = 0;
        item->active &= ~1;
        item->active |= 0x40;
        break;

    case 11:
        DATA_S32(0) = PARAM_S32(0, 0);
        DATA_S32(4) = PARAM_S32(4, 0);
        DATA_S32(8) = 0;
        break;

    case 13:
        DATA_F32(0) =
            instance != NULL ? *(f32*)&params[0] : 0.0f;
        DATA_S16(12) = (s16)PARAM_S32(4, 0);
        if (instance != NULL && DATA_S16(12) == 0) {
            for (i = 0; i < strlen(instance->desc); i++) {
                instance->desc[i] = (char)toupper(instance->desc[i]);
            }
            DATA_S32(4) =
                AudioFindSound(instance->desc,
                               sizeof(instance->desc), 1);
        } else {
            DATA_S32(4) = -1;
        }
        DATA_S16(14) = 0;
        DATA_S16(16) = PARAM_S16(8, 0);
        DATA_S16(18) = PARAM_S16(10, 0);
        strncpy(item->info->item.desc, instance->desc, 16);
        DATA_S32(8) = FindWorldAnimNode(&matrix[12], 10.0f);
        attach_geometry = 0;
        item->active |= 0x40;
        break;

    case 10:
        DATA_S16(0) = PARAM_S16(0, 0);
        DATA_S16(2) = PARAM_S16(2, 1);
        if (DATA_S16(0) <= 0) {
            DATA_S16(0) = (s16)item->info->item.subtype;
        }
        switch (DATA_S16(0)) {
        case 40:
        case 49:
        case 51:
        case 52:
        case 53:
            item->active |= 0x40;
            break;
        }
        if (DATA_S16(0) == 41) {
            item->health *= DATA_S16(2);
            sprintf(name, "%s%d",
                    item->info->item.desc, DATA_S16(2));
        }
        DATA_S16(4) = 0;
        DATA_S16(6) = 0;
        DATA_F32(8) = 0.0f;
        DATA_F32(12) = 0.0f;
        DATA_F32(16) = 0.0f;
        break;

    case 1:
        DATA_S32(0) = (s32)item->info->item.properties;
        DATA_S32(4) = item->info->item.value;
        DATA_F32(8) = (f32)item->info->item.activeon;
        DATA_S32(12) = 0;
        DATA_S16(16) = 0;
        {
        s32 st = item->info->item.subtype;
        subtype = st;
        switch (st) {
        case 10:
            gThermometerPos[0] = matrix[12];
            gThermometerPos[1] = matrix[13];
            gThermometerPos[2] = matrix[14];
            sSpecialItem10 = (s32)item;
            break;
        case 14:
            if (instance != NULL) {
                DATA_S32(4) = *(s16*)&params[0];
            }
            break;
        case 2:
            if (instance != NULL) {
                DATA_S32(4) = *(s16*)&params[0];
            }
            if (DATA_S32(4) < 1) {
                DATA_S32(4) = 1;
            }
            break;
        case 15:
            DATA_S32(4) = lbl_8011C8B8[DATA_S32(4)];
            break;
        case 13:
            sSpecialItem13 = (s32)item;
            break;
        }
        }
        break;

    case 7:
        gNumType7Items++;
        break;
    }

    if (*(void**)item->atree != NULL) {
        AtreeDelete(item->atree);
        *(void**)item->atree = NULL;
    }

    if (attach_geometry &&
        (instance == NULL || (instance->flags & 2) == 0)) {
        u32 flags = 0;
        if (instance != NULL && (instance->flags & 4)) {
            flags |= 0x80000;
        }
        SetItemGeo(item, atree_header, name, flags);
    } else if (item->objgrp.node == NULL) {
        item->objgrp.node =
            MBNewNode(sItemsRootNode, gIdentityMatrix, 1);
    } else {
        *((u8*)item->objgrp.node + 0x52) = 1;
    }

    CopyMat4(matrix, (f32*)item->objgrp.node);
    CopyMat4(matrix, &item->objgrp.worldmat[0][0]);
    if (item->minoff) {
        MBTreeSetFlags(item->objgrp.node, 2, 0);
    }
    UpdateObjWorldMat(&item->objgrp);
    UpdateObjOffsets(&item->objgrp.worldmat[0][0],
                item->coll_offset, item->coll_offset);
    MBTreeSetZMod(item->objgrp.node, 20.0f, 1);

    switch (type) {
    case 2:
        if (*(void**)item->atree != NULL) {
            s32 mbidx;
            sprintf(child_name, "%sNULL1", name);
            if ((mbidx = MBOX_ReallyFindObject(child_name, sItemFile0Handle,
                                               sItemFile0Handle, -1)) >= 0) {
                void* node = AtreeFindMbidxNode(*(void**)item->atree, mbidx);
                if (node != NULL) {
                    DATA_S32(8) = *(s32*)node;
                    MBTreeSetFlags(*(void**)node, 1, 0);
                }
            }
        }
        break;
    case 8:
        *((u8*)item + 0x83) |= 4;
        break;
    case 1:
        switch (subtype) {
        case 15:
            if (gCurWorldIdx == 13 && gSumnerReady != 0) {
                item->active |= 0x800;
                MBTreeSetAlpha(item->objgrp.node, 255, 1);
            }
            break;
        }
        break;
    }

#undef strings
#undef DATA_S16
#undef DATA_U16
#undef DATA_S32
#undef DATA_U32
#undef DATA_F32
#undef DATA_S8
#undef DATA_U8
#undef params
#undef PARAM_S16
#undef PARAM_S32
}

#define ADD_TRANSMITTER(camera, loc)                                      \
    do {                                                                  \
        if (++sNumTriggerCameras > 256) {                                 \
            FatalError(strings + 1220, 0x800000);                         \
        }                                                                 \
        (camera) =                                                        \
            &(runtime)->triggerCameras[sNumTriggerCameras - 1];           \
        (camera)->eye[0] = (loc)->pos[0];                                 \
        (camera)->eye[1] = (loc)->pos[1];                                 \
        (camera)->eye[2] = (loc)->pos[2];                                 \
        (camera)->target[0] = (loc)->pyr[0];                              \
        (camera)->target[1] = (loc)->pyr[1];                              \
        (camera)->target[2] = (loc)->pyr[2];                              \
    } while (0)
#undef params
#pragma pop

/* ===== auto/text_80064614.c ===== */
#pragma push
void MatchTransporters(void) {
    s32 i;
    s32 j;
    Item *p;
    Item *q;

    for (i = 0, p = sItems; i < sNumItems; i++, p++) {
        if (p->active != -1 && p->info->type == 0xB) {
            for (j = 0, q = sItems; j < sNumItems; j++, q++) {
                if (j != i && q->active != -1 && q->info->type == 0xB && p->data.trans.destid == q->data.trans.id) {
                    p->data.trans.dest = q;
                    break;
                }
            }
            if (j >= sNumItems) {
                ErrorPrintf("Transporter id %d: no dest %d", p->data.trans.id, p->data.trans.destid);
            }
        }
    }
}
#pragma pop

/* ===== auto/text_80064390.c ===== */
#pragma push

void LinkItemTriggers(void) {
    s32 j;
    s32 n;
    Item *q;
    s32 i;
    Item *p;
    s32 found;
    Item *r;

    for (i = 0, p = sItems; i < sNumItems; i++, p++) {
        if (p->active != -1 && p->info->type == 5) {
            n = 0;
            for (j = 0, q = sItems; j < sNumItems; j++, q++) {
                if (j != i && q->active != -1 && q->info->type == 5 &&
                    (q->data.trigger.flags & 0x40) == (p->data.trigger.flags & 0x40) && p->data.trigger.id > 0) {
                    if (q->data.trigger.id == p->data.trigger.id) {
                        q->data.trigger.id = 0;
                        n++;
                    }
                    if (q->data.trigger.nextid == p->data.trigger.id) {
                        /* no effect, but the original still makes the comparison */
                        q->data.trigger.nextid = q->data.trigger.nextid;
                    }
                }
            }
            if (n > 0) {
                if (p->data.trigger.flags & 0x40) {
                    ErrorPrintf("%d special triggers with id = %d", n + 1, p->data.trigger.id);
                } else {
                    ErrorPrintf("%d triggers with id = %d", n + 1, p->data.trigger.id);
                }
            }
        }
    }

    for (i = 0, p = sItems; i < sNumItems; i++, p++) {
        if (p->active != -1 && p->info->type == 5 && p->data.trigger.nextid != 0) {
            for (j = 0, q = sItems; j < sNumItems; j++, q++) {
                if (j != i && q->active != -1 && q->info->type == 5 && !(q->data.trigger.flags & 0x40) &&
                    p->data.trigger.nextid == q->data.trigger.id) {
                    found = 0;
                    for (r = q; r != NULL; r = r->data.trigger.next) {
                        if (r->data.trigger.next == p) {
                            ErrorPrintf("Linked Triggers loop, id=%d->id=%d", p->data.trigger.nextid, q->data.trigger.nextid);
                            found = 1;
                            break;
                        }
                    }
                    if (!found) {
                        p->data.trigger.next = q;
                        q->data.trigger.flags |= 0x200;
                    }
                    break;
                }
            }
            if (j >= sNumItems) {
                ErrorPrintf("Trigger id %d: no next %d", p->data.trigger.id, p->data.trigger.nextid);
            }
        }
    }
}
#pragma pop

/* ===== auto/text_800642C8.c ===== */
#pragma push
Item* (NewItemPtr)(void) {
    s32 i;
    s16 save;
    Item *p;

    for (i = gNextItemIdx; i < sNumItems; i++) {
        if (sItems[i].active == -1) {
            break;
        }
    }
    if (i >= gMaxItems) {
        FatalError("> MAX ITEMS", 0x800000);
    }
    if (i == sNumItems) {
        sNumItems++;
    }
    gNextItemIdx = i + 1;
    p = &sItems[i];
    save = p->gridnext;
    memset(p, 0, sizeof(Item));
    p->ctriidx = -1;
    p->gridnext = save;
    return p;
}
#pragma pop

/* ===== auto/text_80064154.c ===== */
#pragma push
static inline s32 fn_80064154_type(Item *obj) {
    s32 type = obj->info->type;
    return type;
}

void (AddItemSub)(Item *obj) {
    f32 pos[3];
    WorldObj **hitp;
    WorldObj *t;
    WorldObj *hit;
    struct mbnode *m;

    if (obj != NULL && obj->objgrp.node != NULL && !(obj->info->item.colflags & 1)) {
        pos[0] = obj->objgrp.worldmat[3][0];
        pos[1] = obj->objgrp.worldmat[3][1];
        pos[2] = obj->objgrp.worldmat[3][2];
        obj->objgrp.worldmat[3][1] = 0.1 + FloorPos(pos[1], 1.0f, pos, 0);
        hitp = &gFloorCollisionResult.obj;
        if (*hitp == NULL && (gControllerButtons & 0x10)) {
            ErrorPrintf("Bad Item floor pos: '%s'  POS: %.0f %.0f %.0f", obj->info->item.desc, pos[0], pos[1], pos[2]);
        }
        if (*hitp != NULL && (m = (*hitp)->nodeptr) != NULL && ((*hitp)->flags & 0x1000)) {
            MBNodeSetParent(obj->objgrp.node, m);
        }
        UpdateObjWorldMat(&obj->objgrp);
        switch (fn_80064154_type(obj)) {
        case 5:
            if (obj->data.trigger.flags & 0x400) {
                t = obj->data.trigger.target;
                if (t != NULL) {
                    hit = *hitp;
                    if (hit != NULL && (t == hit || t == hit->parent)) {
                        obj->data.trigger.flags |= 0x100;
                    }
                }
            }
            break;
        }
    }
}
#pragma pop

/* ===== auto/text_80063FC4.c ===== */
#pragma push
static inline iteminst *GetItemInst(iteminst *ents, s32 i) {
    return &ents[i];
}

static inline void FetchItemInst(iteminst *ents, s32 i, iteminst **out) {
    *out = GetItemInst(ents, i);
}

static inline Item *NewItem(iteminst *ents, s32 i) {
    Item *obj;
    iteminst *e;
    f32 m[4][4];

    obj = NewItemPtr();
    FetchItemInst(ents, i, &e);
    if (e->index < 0) {
        FatalError("NewItem: bad index", 0x800000);
    }
    CopyMat3(gIdentityMatrix, m);
    WPitchMat3(e->pyr[0], m[0]);
    WYawMat3(e->pyr[1], m[0]);
    WRollMat3(e->pyr[2], m[0]);
    m[3][0] = e->pos[0];
    m[3][1] = e->pos[1];
    m[3][2] = e->pos[2];
    SetItem(obj, e, &gWorldInfo.iteminfo[e->index], m);
    return obj;
}

void AddItemInstList(void) {
    iteminst *ents;
    s32 i;
    s32 n;
    s32 count;
    Item *obj;
    s32 j;
    s32 off; /* unused; the original frame keeps a slot for it */

    count = 0;
    ents = gWorldInfo.iteminst;
    n = gWorldInfo.niteminsts;
    sItemRandSeed = pbLoad;
    SetPlayerVars();
    gMaxItems = n + 500;
    sItems = AllocMem(gMaxItems * sizeof(Item));
    for (i = 0; i < n; i++) {
        obj = NewItem(ents, i);
        if (obj != NULL && obj->info != NULL && obj->info->type == 1 && obj->info->item.subtype == 1 &&
            ItemVisible(obj) != 0) {
            count++;
        }
    }
    sVisibleSumCoinCount = count;
    ProcessItemWobjs();
    for (j = 0; j < sNumItems; j++) {
        AddItemSub(&sItems[j]);
    }
    MatchTransporters();
    LinkItemTriggers();
}
#pragma pop

/* ===== auto/text_80063F10.c ===== */
#pragma push
s32 CollectSafeRocks(s32 *out, s32 max, s32 flag) {
    s32 i;
    s32 n = 0;
    Item *p;

    for (i = 0; i < sNumItems; i++) {
        p = &sItems[i];
        if (p->info->type == 10 && p->data.obsticle.subtype == 0x29) {
            out[n] = i;
            if (flag) {
                MBTreeSetFlags(p->objgrp.node, 1, 1);
                p->data.obsticle.strength = -1;
            }
            n++;
            if (n >= max) {
                break;
            }
        }
    }
    return n;
}
#pragma pop

/* ===== auto/text_80063DB0.c ===== */
#pragma push

static inline s32 fn_80063DB0_level(Item *arg0) {
    s32 cur = arg0->health;
    s32 max = arg0->info->item.hitpoints;

    if (cur == 0) {
        return 0;
    } else if (cur <= max) {
        return 1;
    } else if (cur <= max * 2) {
        return 2;
    }
    return 3;
}

static inline s32 fn_80063DB0_find(char *buf) {
    s32 id;

    id = MBOX_ReallyFindObject(buf, -1, -1, -1);
    if (id < 0) {
        strcat(buf, "L1");
        id = MBOX_ReallyFindObject(buf, -1, -1, -1);
    }
    if (id < 0) {
        strcat(buf, "ROOT");
        id = MBOX_ReallyFindObject(buf, -1, -1, -1);
    }
    return id;
}

void (AddItemWobj)(Item *arg0) {
    char buf[0x20];
    s32 level;
    int id;

    level = fn_80063DB0_level(arg0);
    if (level != arg0->data.obsticle.strength) {
        arg0->data.obsticle.strength = level;
        sprintf(buf, "%s%d", arg0->info->item.desc, arg0->data.obsticle.strength);
        id = fn_80063DB0_find(buf);
        if (id < 0) {
            MBTreeSetFlags(arg0->objgrp.node, 1, 1);
            arg0->data.obsticle.strength = -1;
        } else {
            MBSetObject(arg0->objgrp.node, id);
            if (level == 0) {
                arg0->active &= ~1;
                arg0->armor = -1;
            }
        }
        if (level == 0) {
            StartFXNoLoop(0x1E, arg0->objgrp.worldmat[3]);
        }
    }
}
#pragma pop

/* ===== auto/text_80063D40.c ===== */
#pragma push
void SafeRockActivate(s32 idx) {
    Item *p = &sItems[idx];

    MBTreeClearFlags(p->objgrp.node, 1, 1);
    p->health = p->info->item.hitpoints * 3;
    p->data.obsticle.strength = 0;
    p->armor = p->info->item.armor;
    AddItemWobj(p);
}
#pragma pop

/* ===== auto/text_80063D0C.c ===== */
#pragma push
BOOL SafeRockActive(s32 arg0) {
    Item *p = &sItems[arg0];

    if (p->health > 0 && p->data.obsticle.strength > 0) {
        return TRUE;
    }
    return FALSE;
}
#pragma pop

/* ===== auto/text_80063C58.c ===== */
#pragma push

void SafeRockSetup(void) {
    void *obj;

    switch (gBossType) {
    case 42:
        sSafeRockCount++;
        break;
    case 41:
        obj = FindWORLDOBJ("G5BIGDIRT");
        if (obj != NULL && *(void **)((u8 *)obj + 0x28) != NULL) {
            MBTreeSetFlags(*(void **)((u8 *)obj + 0x28), 1, 0);
        }
        break;
    case 44:
        obj = FindWORLDOBJ("H4NSFFXL_PURPLE");
        if (obj != NULL && *(void **)((u8 *)obj + 0x28) != NULL) {
            MBTreeSetFlags(*(void **)((u8 *)obj + 0x28), 1, 0);
        }
        break;
    case 43:
        break;
    }
}
#pragma pop

/* ===== auto/text_80063C44.c ===== */
#pragma push
struct mbnode* (ItemGetNode)(s32 arg0) {
    return sItems[arg0].objgrp.node;
}
#pragma pop

/* ===== auto/text_80063ABC.c ===== */
#pragma push
static inline void fn_80063ABC_free(Item *p) {
    s32 idx;

    if (((atree *)p->atree)->root != NULL) {
        AtreeDelete(p->atree);
        ((atree *)p->atree)->root = NULL;
    }
    if (p->objgrp.node != NULL) {
        MBRemoveNode(p->objgrp.node, 0);
        p->objgrp.node = NULL;
    }
    p->active = -1;
    idx = p - sItems;
    if (idx < gNextItemIdx) {
        gNextItemIdx = idx;
    }
}

void (DeleteItem)(Item *arg0, s32 arg1) {
    if (arg1 != 0) {
        if (arg0->info->type == 1 && arg0->data.powerup.container != NULL) {
            fn_80063ABC_free(arg0->data.powerup.container);
        }
        if (arg0->info->type == 2 && arg0->data.container.contents != NULL) {
            fn_80063ABC_free(arg0->data.container.contents);
        }
    }
    fn_80063ABC_free(arg0);
}
#pragma pop

/* ===== auto/text_80063A44.c ===== */
#pragma push
#pragma push
Item* (AddItem)(void* arg0, void *arg1) {
    void *ret;

    ret = NewItemPtr();
    if (arg1 != NULL) {
        SetItem(ret, 0, arg0, arg1);
        AddItemSub(ret);
    } else {
        SetItem(ret, 0, arg0, gIdentityMatrix);
    }
    return (Item*)(ret);
}
#pragma pop
#pragma pop

/* ===== auto/text_80063928.c ===== */
#pragma push
static inline s32 fn_80063928_find(s32 type, s32 id, char *name) {
    iteminfo *e;
    s32 i;

    e = gWorldInfo.iteminfo;
    for (i = 0; i < gWorldInfo.niteminfos; i++, e++) {
        iteminfodata *sub = &e->item;
        if (strcmp(name, sub->desc) == 0 && type == e->type) {
            if (id <= 0 || id == sub->subtype) {
                return i;
            }
        }
    }
    return -1;
}

static inline Item *fn_80063928_make(iteminfo *entry, f32 *arg1) {
    Item *ret;

    ret = NewItemPtr();
    if (arg1 != NULL) {
        SetItem(ret, 0, entry, arg1);
        AddItemSub(ret);
    } else {
        SetItem(ret, 0, entry, gIdentityMatrix);
    }
    return ret;
}

Item* (PlaceItem)(s32 type, s32 id, char *name, void *arg3) {
    s32 i;
    Item *ret;

    i = fn_80063928_find(type, id, name);
    if (i < 0) {
        ErrorPrintf("Unable to AddItem '%s'", name);
        return NULL;
    }
    ret = fn_80063928_make(&gWorldInfo.iteminfo[i], arg3);
    return ret;
}
#pragma pop

/* ===== auto/text_80063854.c ===== */
#pragma push
s32 (did_generate)(void *arg0, s32 arg1) {
    Player *p;
    Enemy *q;
    s32 i;

    p = gPlayers;
    q = gEnemies;
    for (i = 0; i < 4; i++, p++) {
        if (p->state == 1 || p->state == 8 || PlayerSelecting(i)) {
            if ((void *)p->floor_wobj == arg0) {
                return 2;
            }
        }
    }
    if (arg1) {
        for (i = 0; i < gNumEnemies; i++, q++) {
            if (q->state == 1 && (void *)q->floor_wobj == arg0) {
                return 1;
            }
        }
    }
    return 0;
}
#pragma pop

/* ===== auto/text_8006366C.c ===== */
#pragma push
f32 (DistanceToClosestPlayer)(f32 *pos) {
    Player *p;
    s32 i;
    f32 best;
    f32 v[9];
    f32 dx, dy, dz;

    best = 1000.0f;
    if (gGameMode == 0x8008) {
        v[0] = pos[0];
        v[1] = pos[1];
        v[2] = pos[2];
        v[3] = 0.0f;
        dx = gCameras[0].mat[3][0] - v[0];
        dy = gCameras[0].mat[3][1] - v[1];
        dz = gCameras[0].mat[3][2] - v[2];
        if (sqrtf(dx * dx + dy * dy + dz * dz) < 100.0 && MBWorldSphereVisible3(v, 2.0f) != 0) {
            best = 10.0f;
        }
    } else {
        for (i = 0, p = gPlayers; i < 4; i++, p++) {
            if (p->state == 1) {
                dx = p->pos[0] - pos[0];
                dy = p->pos[1] - pos[1];
                dz = p->pos[2] - pos[2];
                dx = sqrtf(dx * dx + dy * dy + dz * dz);
                if (dx < best) {
                    best = dx;
                }
            }
        }
    }
    return best;
}
#pragma pop

/* ===== auto/text_800635B4.c ===== */
#pragma push
s32 (generate_now)(Item *arg0, Vec3f *arg1, s32 arg2, s32 arg3) {
    gendata *p = &arg0->data.gen;

    if ((gGameBusy | gScriptedCameraState) != 0) {
        return 0;
    }
    if (p->counter > 0) {
        p->counter -= gFrameTicks;
        return 0;
    }
    if (arg2 <= 0) {
        return 0;
    }
    if (default_gen_count != 0 && arg3 == 0) {
        return 0;
    }
    if (gGameMode == 0x400C) {
        return 0;
    }
    if (DistanceToClosestPlayer(&arg1->x) > 1000.0) {
        return 0;
    }
    return 1;
}
#pragma pop

/* ===== auto/text_80063444.c ===== */
#pragma push
void (generate_single)(Item *arg0, s32 arg1, s32 arg2) {
    gendata *sub = &arg0->data.gen;
    Vec3f pos;
    Vec3f vel;
    s32 idx;
    Enemy *q;
    f64 a;
    f32 scale;

    if (arg0->data.gen.numenemies != 0) {
        return;
    }
    scale = arg0->info->item.radius;
    pos.x = arg0->objgrp.coll_pos[0];
    pos.y = arg0->objgrp.coll_pos[1];
    pos.z = arg0->objgrp.coll_pos[2];
    vel.x = arg0->objgrp.worldmat[2][0];
    vel.y = arg0->objgrp.worldmat[2][1];
    vel.z = arg0->objgrp.worldmat[2][2];
    idx = generate_enemy(&pos, sub->etype, sub->strength, &vel, sub->ai, arg0, arg2, scale);
    if (idx < 0) {
        return;
    }
    q = &gEnemies[idx];
    q->birth_style = (arg1 == 0xF) ? 2 : 0;
    q->algorithm = arg1;
    if (arg1 == 0xB) {
        q->state = 7;
    }
    q->ang = sub->ang + q->genang_offset;
    a = q->ang;
    if (a > 3.141592654) {
        a -= 6.283185308;
    } else if (a <= -3.141592654) {
        a = 6.283185308 + a;
    }
    q->ang = a;
    q->angbak = q->ang;
    q->pyr[0] = 0.0f;
    q->pyr[1] = q->ang;
    q->pyr[2] = 0.0f;
    q->birth_pos[0] = q->objgrp.worldmat[3][0];
    q->birth_pos[1] = q->objgrp.worldmat[3][1];
    q->birth_pos[2] = q->objgrp.worldmat[3][2];
    sub->numenemies++;
}
#pragma pop

/* ===== auto/text_800631AC.c ===== */
#pragma push

static inline f32 fn_800631AC_wrap(f64 a) {
    if (a > 3.141592654) {
        a -= 6.283185308;
    } else if (a <= -3.141592654) {
        a = 6.283185308 + a;
    }
    return a;
}

void (place_logic12)(gendata *act, s32 idx) {
    Enemy *p;
    f32 m[4][4];
    f32 pos[3];
    f32 out[3];
    f32 rot[3];
    f32 in[3];
    f32 unused;
    f64 a;

    p = &gEnemies[idx];
    p->flag1 = 0;
    switch (act->num_generated) {
    case 0: {
        {
            f32 x, y, z;
            a = 1.570796327;
            a += act->ang;
            x = p->objgrp.worldmat[3][0];
            y = p->objgrp.worldmat[3][1];
            z = p->objgrp.worldmat[3][2];
            if (a > 3.141592654) {
                a -= 6.283185308;
            } else if (a <= -3.141592654) {
                a = 6.283185308 + a;
            }
            rot[0] = 0.0f;
            rot[1] = a;
            rot[2] = 0.0f;
            CreateYPRMatrix(&m[0][0], rot);
            in[0] = 0.0f;
            in[1] = 0.0f;
            in[2] = 3.5f;
            WorldVector(in, out, m);
            p->dest[0] = x + out[0];
            p->dest[1] = y + out[1];
            p->dest[2] = z + out[2];
        }
        if (check_vacancy(idx, p->dest) != 0) {
            p->flag1 = 1;
        }
        break;
    }
    case 1: {
        {
            f32 x, y, z;
            a = act->ang;
            a -= 1.570796327;
            x = p->objgrp.worldmat[3][0];
            y = p->objgrp.worldmat[3][1];
            z = p->objgrp.worldmat[3][2];
            if (a > 3.141592654) {
                a -= 6.283185308;
            } else if (a <= -3.141592654) {
                a = 6.283185308 + a;
            }
            rot[0] = 0.0f;
            rot[1] = a;
            rot[2] = 0.0f;
            CreateYPRMatrix(&m[0][0], rot);
            in[0] = 0.0f;
            in[1] = 0.0f;
            in[2] = 3.5f;
            WorldVector(in, out, m);
            p->dest[0] = x + out[0];
            p->dest[1] = y + out[1];
            p->dest[2] = z + out[2];
        }
        if (check_vacancy(idx, p->dest) != 0) {
            p->flag1 = 2;
        }
        break;
    }
    default:
        p->dest[0] = p->objgrp.worldmat[3][0];
        p->dest[1] = p->objgrp.worldmat[3][1];
        p->dest[2] = p->objgrp.worldmat[3][2];
        p->flag1 = 4;
        break;
    }
    if (p->flag1 != 0) {
        act->numenemies++;
        act->num_generated++;
        p->birth_pos[0] = p->objgrp.worldmat[3][0];
        p->birth_pos[1] = p->objgrp.worldmat[3][1];
        p->birth_pos[2] = p->objgrp.worldmat[3][2];
        if (act->numenemies >= act->maxenemies) {
            act->flags = 7;
            act->num_generated = 3;
        }
    }
}
#pragma pop

/* ===== auto/text_80062FF0.c ===== */
#pragma push

Item *(find_closest_item)(f32 *pos, f32 radius, s32 type, f32 *outNear, f32 *outMin) {
    f32 nearest;
    f32 minDist;
    f32 d;
    Item *p;
    Item *best;
    s32 i;
    s32 skip;
    s32 kind;
    s32 unused[10];

    minDist = nearest = 100000.0f;
    best = NULL;
    StartEnemyGrid(pos, radius);
    while ((i = NextGridEnemy()) >= 0) {
        p = &sItems[i];
        if (p->active == -1 || (p->active & 0x8100)) {
            continue;
        }
        if (p->info->item.coltype == 0) {
            continue;
        }
        if (type != 0) {
            if (p->info->type != type) {
                continue;
            }
            if (type == 4 && (p->data.enemy.flags & 1)) {
                continue;
            }
        }
        kind = p->info->type;
        if (kind == -1 || p->minoff != 0) {
            continue;
        }
        skip = 0;
        switch (kind) {
        case 13:
            skip = 1;
            break;
        case 1:
            if (p->data.powerup.container != NULL) {
                skip = 1;
            }
            break;
        case 8:
            if ((p->action != 2 && p->action != 4) || !(p->active & 1)) {
                skip = 1;
            }
            break;
        }
        if (skip) {
            continue;
        }
        d = fqdist(p->objgrp.coll_pos[0] - pos[0], p->objgrp.coll_pos[2] - pos[2]) - p->info->item.radius;
        if (d < minDist) {
            minDist = d;
        }
        if (((p->active & 0x40) || (p->active & 0x4000)) && d < nearest) {
            nearest = d;
            best = p;
        }
    }
    if (outNear != NULL) {
        *outNear = nearest;
    }
    if (outMin != NULL) {
        *outMin = minDist;
    }
    return best;
}
#pragma pop

/* ===== auto/text_80062A00.c ===== */
#pragma push

void ProcessItemWobjs(void) {
    s32 n;
    s32 i;
    s32 mode;
    s32 played;
    s32 moved;
    WorldObj *act;
    s32 state;
    s32 prev;
    s32 open;
    s32 alpha;
    f32 t;
    f32 d;
    f32 step;
    s32 type;
    u32 flags;
    s32 info;
    f32 pos[3];
    f32 unused;

    played = 0;
    for (i = 0; i < sNumItemWobjs; i++) {
        act = sItemWobjTargets[i];
        state = act->triggerstate;
        prev = act->ptriggerstate;
        n = did_generate(act, 1);
        pos[0] = act->nodeptr->mat[3][0];
        pos[1] = act->nodeptr->mat[3][1];
        pos[2] = act->nodeptr->mat[3][2];
        t = item_wobj_snd[i];
        info = act->triggertype;
        type = info & 0xFF;
        mode = (info >> 8) & 0xFF;
        if (t >= 0.0f && lbl_80344A28 == 0 && level_intro_state == 0) {
            if (type == 0x14 || type == 0x16) {
                if ((state ^ prev) & 0x20) {
                    if (state & 0x20) {
                        AudioBridgeClose(pos);
                    } else {
                        AudioBridgeOpen(pos);
                    }
                }
            } else if (t >= 10.0f) {
                if (11.0f == t) {
                    if ((state & 0x20) && !(prev & 0x20) && (act->flags & 0xC00000)) {
                        AudioWorldObjectMotion(pos, t - 10.0f);
                    }
                } else if ((state ^ prev) & 0x10) {
                    AudioWorldObjectMotion(pos, t - 10.0f);
                }
            } else if (state & 0x10) {
                if (played == 0) {
                    played = AudioElevator(0, pos, t);
                }
            } else if (prev & 0x10) {
                AudioElevator(2, pos, t);
            }
        }
        act->ptriggerstate = state;
        moved = 0;
        act->nocol = moved;
        flags = act->flags;
        if (flags & 0x800) {
            moved = 0;
            if (state & 0x20) {
                WorldPsysActivate(act);
            } else {
                WorldPsysDeActivate(act);
            }
        } else if (mode & 0x10) {
            if (mode & 0x20) {
                open = (state & 0x2F) ? TRUE : FALSE;
            } else {
                open = (state & 0xF) ? FALSE : TRUE;
            }
            act->nocol = open ? 0xFF : 0;
            moved = 0;
            if (act->nodeptr != NULL) {
                if (act->nodeptr->flags & 0x200) {
                    alpha = 0xFF - act->nodeptr->alpha;
                } else {
                    alpha = 0;
                }
                if (open) {
                    if (alpha < 0xFF) {
                        if (level_intro_state != 0) {
                            alpha = 0xFF;
                        } else {
                            alpha += gFrameTicks * 8;
                        }
                        if (alpha >= 0xF8) {
                            MBTreeSetFlags(act->nodeptr, 2, 0);
                            MBTreeSetAlpha(act->nodeptr, 0xFF, 1);
                        } else {
                            MBTreeClearFlags(act->nodeptr, 2, 0);
                            MBTreeSetAlpha(act->nodeptr, alpha, 1);
                            moved = 1;
                        }
                    }
                } else {
                    MBTreeClearFlags(act->nodeptr, 2, 0);
                    if (alpha != 0) {
                        if (level_intro_state != 0) {
                            alpha = 0;
                        } else {
                            alpha -= gFrameTicks * 8;
                        }
                        moved = 1;
                        if (alpha < 0) {
                            alpha = 0;
                        } else {
                            moved = 1;
                        }
                        MBTreeSetAlpha(act->nodeptr, alpha, 1);
                    }
                }
            }
        } else if (flags & 0x02000000) {
            if (!(mode & 8) && n >= 2) {
                act->flags = flags | 0x300000;
                act->triggerstate &= ~0x10;
                continue;
            }
            moved = 1;
            if (mode & 0x20) {
                if (state & 0xF) {
                    state |= 0x30;
                    act->flags &= ~0x300000;
                } else if (flags & 0x800000) {
                    state &= ~0x30;
                    moved = 0;
                    act->flags |= 0x300000;
                }
            } else {
                if (state & 0x20) {
                    act->flags |= 0x200000;
                    act->flags &= ~0x100000;
                } else {
                    act->flags |= 0x100000;
                    act->flags &= ~0x200000;
                }
                if (((act->flags & 0x100000) && (act->flags & 0x400000)) ||
                    ((act->flags & 0x200000) && (act->flags & 0x800000))) {
                    moved = 0;
                }
            }
        } else {
            if (!(mode & 8) && n >= 2) {
                act->nodeptr->mat[3][1] = item_wobj_inity[i] + item_wobj_y[i];
                continue;
            }
            if (state & 0x20) {
                d = item_wobj_endy[i] - item_wobj_y[i];
            } else {
                d = item_wobj_starty[i] - item_wobj_y[i];
            }
            moved = 1;
            step = 4.0 * gClockFrameStep;
            if (d > 0.001) {
                if (d > step) {
                    d = step;
                }
            } else if (d < -0.001) {
                step = -step;
                if (d < step) {
                    d = step;
                }
            } else if (mode & 0x20) {
                state ^= 0x20;
            } else {
                moved = 0;
            }
            if (moved) {
                item_wobj_y[i] += d;
                act->flags |= 0x08000000;
            } else {
                act->flags &= ~0x08000000;
            }
            act->nodeptr->mat[3][1] = item_wobj_inity[i] + item_wobj_y[i];
        }
        if (moved) {
            if (!(mode & 8)) {
                act->nocol = 1;
            }
            if (!(state & 0x10)) {
                state |= 0x10;
            }
            act->flags |= 0x20000000;
        } else {
            state &= ~0x10;
            act->flags &= ~0x20000000;
        }
        if (!(mode & 0x47)) {
            if (mode & 0x10) {
                if (!n) {
                    state = 0;
                }
            } else {
                state = 0;
            }
        }
        act->triggerstate = state;
    }
    if (played == 0) {
        AudioElevator(-1, NULL, 0);
    }
}
#pragma pop

/* ===== auto/text_800629B0.c ===== */
#pragma push
BOOL IsGoldActive(void) {
    s32 i;
    BOOL result = FALSE;
    Item *p = sItems;

    for (i = 0; i < sNumItems; i++, p++) {
        if (p->active != -1 && p->info->type == 1 && p->info->item.subtype == 1) {
            result = TRUE;
        }
    }
    return result;
}
#pragma pop

/* ===== auto/text_800606FC.c ===== */
#pragma push






static inline s32 isGate800606FC(Item *o, s32 type) {
    s32 r = FALSE;

    if (type == 1 && o->info->item.subtype == 2) {
        r = TRUE;
    }
    return r;
}

static inline s32 isForced800606FC(Item *o, s32 type) {
    if (isGate800606FC(o, type)) {
        return TRUE;
    }
    return FALSE;
}

static inline s32 GetActiveTime(Item *o, s8 state) {
    s32 t;

    if (state != 0) {
        t = o->info->item.activeon << 1;
    } else {
        t = o->info->item.activeoff << 1;
        if (o->info->type == 8) {
            t = t * gCurLevel->trap_rate;
        }
    }
    return t;
}

static inline void ActivateNearestEnemy(Item *o) {
    f32 d;
    Item *p = find_closest_item(o->objgrp.worldmat[3], 10.0f, 4, &d, 0);

    if (p != NULL && d < 10.0) {
        p->data.enemy.flags |= 1;
    }
}

static inline void genTick800606FC(Item *o, s32 cnt) {
    gendata *g = &o->data.gen;

    g->counter = (s16)(s32)(6.0f * g->interval * (1.0f + g->genratio));
    g->genratio += 1.0f / (2.0f * cnt);
    if (g->genratio > 1.0f) {
        g->genratio = 0.0f;
    }
}

static inline void wrapP(f32 *a) {
    *a = wrapAngle(*a);
}

static inline void place_logic13(gendata *s, s32 idx) {
    Enemy *e = &gEnemies[idx];

    if (s->tail < 0) {
        e->prev_enemy = -1;
    } else {
        gEnemies[s->tail].next_enemy = idx;
        e->prev_enemy = s->tail;
    }
    e->next_enemy = -1;
    s->tail = idx;
    s->numenemies++;
    s->num_generated++;
}

static inline void place_logic14(gendata *s, s32 idx) {
    Enemy *e = &gEnemies[idx];

    if (s->num_generated & 1) {
        e->ang -= 0.7853981635;
        e->flag1 = -1;
    } else {
        e->ang += 0.7853981635;
        e->flag1 = 1;
    }
    e->ang = wrapAngle(e->ang);
    e->angbak = e->ang;
    s->numenemies++;
    s->num_generated++;
}

static inline void setmin_(f32 *a, f32 b) {
    if (b < *a) {
        *a = b;
    }
}

static inline f32 distance_to_closest_player(f32 *pos) {
    Player *p;
    s32 k;
    f32 d, dz, dy, dx;
    f32 best;

    best = 100000.0f;
    for (k = 0, p = gPlayers; k < 4; k++, p++) {
        if (p->state == 1) {
            dx = pos[0] - p->pos[0];
            dy = pos[1] - p->pos[1];
            dz = pos[2] - p->pos[2];
            d = sqrtf(dx * dx + dy * dy + dz * dz);
            setmin_(&best, d);
        }
    }
    return best;
}

void ProcessItems(void) {
    Item *o;
    s32 i;
    s32 mode;
    s32 bestTime;
    s32 bestId;
    s32 n;
    s32 tt;
    f32 fw;
    s32 unusedD0[4];
    Vec3f pos;
    s32 unusedC0;
    Vec3f dir;
    s32 unused8C[9];

    if (gGameMode == 0x8008) {
        mode = 0;
    } else if (gGameMode == 0x4010) {
        mode = level_intro_state;
    } else {
        mode = 1;
    }
    default_gen_count = 0;
    sItemRandSeed++;
    find_enemy_slot(0, -1);
    bestTime = -1;
    bestId = 0;
    if (wave_end_state == 0) {
        exit_progress = 0;
    }
    if (num_live_players == 0) {
        SetPlayerVars();
    }

    for (i = 0, o = sItems; i < sNumItems; i++, o++) {
        s32 type;
        s32 vis;
        s32 force;

        if (o->active == -1) {
            continue;
        }
        type = o->info->type;
        if (type == -1) {
            continue;
        }
        vis = MBWorldSphereVisible3(o->objgrp.attn_pos, o->visrad);
        if (vis != 0 && StdCam != NULL && debugcam_mode - 1 <= 1) {
            f32 dx = StdCam->attn[0] - o->objgrp.attn_pos[0];
            f32 dy = StdCam->attn[1] - o->objgrp.attn_pos[1];
            f32 dz = StdCam->attn[2] - o->objgrp.attn_pos[2];

            if (dx * dx + dy * dy + dz * dz > debugcam_item_dist_sq) {
                vis = 0;
            }
        }
        if (mode == 0 || o->info->type == 10) {
            if (vis != 0) {
                o->active |= 0x4000;
            } else {
                o->active &= ~0x4000;
            }
        }
        force = isForced800606FC(o, type);

        if (o->minoff == 1 || (o->minoff == 2 && (force || gGameOptions.items || gGameOptions.players))) {
            if (!vis || force || gGameOptions.items || gGameOptions.players) {
                if (!ItemVisible(o)) {
                    continue;
                }
                o->minoff = 0;
                MBTreeClearFlags(o->objgrp.node, 2, 0);
            } else {
                if (mode == 0) {
                    o->minoff = 2;
                }
                continue;
            }
        } else if (o->minoff == 0) {
            if (!ItemVisible(o) && (!vis || gGameOptions.items || gGameOptions.players)) {
                o->minoff = 1;
                MBTreeSetFlags(o->objgrp.node, 2, 0);
                continue;
            }
        } else {
            continue;
        }

        if (!(o->active & 0x40) && !vis && !((o->active & 4) && o->action > 0) &&
            !(o->info->type == 2 && o->action > 0)) {
            continue;
        }
        if (o->activetime > 0) {
            o->activetime -= gFrameTicks;
        }
        if ((o->active & 0x100) && o->activetime <= 0) {
            fn_80063ABC_free(o);
        } else if (!(o->active & 1)) {
            if (((atree *)o->atree)->root != NULL) {
                s32 mode;
                s32 act;
                s32 dact;

                mode = o->action == o->daction ? 0 : 2;
                act = o->action;
                dact = o->daction;
                if (o->info->type == 5) {
                    if (act == 0 && dact == 2) {
                        dact = 1;
                    } else if (act == 2 && dact == 0) {
                        dact = 3;
                    }
                    mode = 1;
                }
                if (AnimateATree(o->atree, dact, mode) & 3) {
                    o->action = o->daction;
                }
            }
        } else if (((atree *)o->atree)->root != NULL) {
            animinfo *a = &((atree *)o->atree)->animinfo;
            s32 m = 2;

            if (o->activetime <= 0) {
                if (o->active & 4) {
                    if (++o->daction >= a->numseqs) {
                        if (o->active & 2) {
                            o->daction--;
                        } else {
                            o->daction = 0;
                        }
                    }
                }
                if (o->active & 0x80) {
                    o->active &= ~1;
                }
            }
            if (o->action == o->daction) {
                m = 0;
            }
            if (AnimateATree(o->atree, o->daction, m) & 3) {
                if (!(o->active & 0x400)) {
                    s32 t;
                    s32 d;
                    s32 r;

                    if (o->daction != 0) {
                        t = o->info->item.activeon << 1;
                    } else {
                        t = o->info->item.activeoff << 1;
                        if (o->info->type == 8) {
                            t = t * gCurLevel->trap_rate;
                        }
                    }
                    d = (s32)(0.5 + a->numframes * a->seqscale) << 1;

                    if (o->info->type == 8 && a->numseqs > 4 && t < 0) {
                        t = 0;
                        d = 0;
                    }
                    r = t;
                    if (t == 0) {
                        r = d;
                    } else if (r < 0) {
                        r = (-r >> 1) + RandInt(-r);
                    }
                    o->activetime = r;
                }
                o->action = o->daction;
            }
        } else if (o->activetime <= 0) {
            if ((o->active & 4) && (o->action == 0 || !(o->active & 2))) {
                o->action = (s8)(o->action ? 0 : 1);
                tt = GetActiveTime(o, o->action);
                if (tt < 0) {
                    n = -tt;
                    tt = (n >> 1) + RandInt(n);
                }
                o->activetime = tt;
            }
            if (o->active & 0x80) {
                o->active &= ~1;
            }
        }
    }

    gCamTargetItemIdx = -1;
    for (i = 0, o = sItems; i < sNumItems; i++, o++) {
        s32 type;

        n = 1;
        if (o->active == -1) {
            continue;
        }
        if (o->active & 0x8100) {
            continue;
        }
        GetObjWorldMat(o->objgrp.worldmat[0], o->coll_offset, o->coll_offset);
        type = o->info->type;
        if (type == -n) {
            continue;
        }
        if (o->minoff != 0) {
            continue;
        }
        if (!(type == 3 && o->data.gen.ai == 15) && !(type == 12 && o->info->item.subtype == 2) &&
            !(o->active & 0x40) && !(o->active & 0x4000)) {
            continue;
        }

        switch (type) {
        case 1:
            if (o->data.powerup.nograb > 0) {
                o->data.powerup.nograb -= gFrameTicks;
            }
            switch (o->info->item.subtype) {
            case 4:
                break;
            case 15:
                if (o->active & 0x800) {
                    s32 n;

                    if (sumner_appear_time == 0.0) {
                        break;
                    }
                    if (sumner_appear_time > 0.0) {
                        if (FindLookoutParam(0) != NULL) {
                            f32 h = 1.75 + (gGameTime - sumner_appear_time);

                            if (fqdist(o->objgrp.worldmat[3][0] - gZeroVector[0], o->objgrp.worldmat[3][2] - gZeroVector[2]) > 15.0 * h) {
                                break;
                            }
                        }
                    }
                    n = MBTreeGetAlpha(o->objgrp.node) - 8;
                    if (n <= 0) {
                        o->active &= ~0x800;
                        n = 0;
                    }
                    MBTreeSetAlpha(o->objgrp.node, n, 1);
                }
                break;
            }
            break;

        case 3: {
            gendata *s = &o->data.gen;
            f32 ic;
            s32 imp;
            s32 f = o->active & 0x4000;
            s32 cnt;
            s32 idx;
            Enemy *e;

            if (gGameOptions.gen_active <= 1 || gGameOptions.gen_active == 2) {
                break;
            }
            if (s->strength <= 0 || s->etype == -1) {
                break;
            }
            cnt = s->maxenemies;
            if (s->ai == 15) {
                generate_single(o, 15, 0);
                break;
            }
            if (s->numenemies >= cnt) {
                break;
            }
            pos.x = o->objgrp.coll_pos[0];
            pos.y = o->objgrp.coll_pos[1];
            pos.z = o->objgrp.coll_pos[2];
            if (!generate_now(o, &pos, cnt, f)) {
                break;
            }
            ic = o->info->item.radius;
            dir.x = o->objgrp.worldmat[2][0];
            dir.y = o->objgrp.worldmat[2][1];
            dir.z = o->objgrp.worldmat[2][2];
            if (s->ai == 12 && s->num_generated >= 3) {
                s->num_generated -= 3;
                s->flags = 0;
            }
            imp = f ? 0 : -1;
            idx = generate_enemy(&pos, s->etype, s->strength, &dir, s->ai, o, imp, ic);
            if (idx < 0) {
                break;
            }
            e = &gEnemies[idx];
            genTick800606FC(o, cnt);
            e->birth_style = 0;
            e->ang = s->ang + e->genang_offset;
            e->ang = wrapAngle(e->ang);
            e->angbak = e->ang;
            e->birth_pos[0] = e->objgrp.worldmat[3][0];
            e->birth_pos[1] = e->objgrp.worldmat[3][1];
            e->birth_pos[2] = e->objgrp.worldmat[3][2];
            e->pyr[0] = 0.0f;
            e->pyr[1] = e->ang;
            e->pyr[2] = 0.0f;
            if (s->ai == 12) {
                place_logic12(s, idx);
            } else if (s->ai == 13) {
                place_logic13(s, idx);
            } else if (s->ai == 14) {
                place_logic14(s, idx);
            } else {
                s->numenemies++;
                s->num_generated++;
            }
            break;
        }

        case 8:
            if (time_stop_active != 0) {
                o->action = 0;
                o->daction = 0;
                ((atree *)o->atree)->animinfo.animseq = 0;
                o->activetime = 30;
            } else if (o->paction == 0 && o->action == 1 && o->info->item.subtype == 4) {
                f32 dx = gCameras[0].attn[0] - o->objgrp.worldmat[3][0];
                f32 dy = gCameras[0].attn[1] - o->objgrp.worldmat[3][1];
                f32 dz = gCameras[0].attn[2] - o->objgrp.worldmat[3][2];

                if (sqrtf(dx * dx + dy * dy + dz * dz) < 40.0) {
                    AudioTentacle(o->objgrp.worldmat[3]);
                }
            }
            o->paction = o->action;
            break;

        case 2: {
            Item *c;

            if (o->action == 0 && o->data.container.timer > 0) {
                Vec3f rot;
                s32 unusedR[1];

                rot.x = 0.0f;
                rot.y = o->data.container.yaw;
                rot.z = 0.0f;
                if ((o->data.container.timer -= gFrameTicks) <= 0) {
                    o->data.container.timer = 0;
                } else {
                    rot.x += ((o->data.container.timer + 4) & 8 ? -3.141592654 / 60 : 3.141592654 / 60);
                    wrapP(&rot.x);
                    rot.y += (o->data.container.timer & 8 ? 3.141592654 / 45 : -3.141592654 / 45);
                    wrapP(&rot.y);
                }
                CreateYPRMatrix(o->objgrp.worldmat[0], &rot);
                UpdateObjWorldMat(&o->objgrp);
            }
            c = o->data.container.contents;
            if (c != NULL && ((atree *)o->atree)->root != NULL && o->info->item.subtype != 0x2C) {
                struct mbnode *m = c->objgrp.node;

                if (o->action < 2) {
                    animinfo *a = &((atree *)o->atree)->animinfo;
                    f32 sc;

                    if (o->action == 0) {
                        sc = 0.2f;
                    } else if (a->numframes > 1) {
                        sc = 0.8 * ((1.0 + a->frame) / a->numframes) + 0.2;
                    } else {
                        sc = 1.0f;
                    }
                    MBTreeSetFlags(m, 8, 0);
                    m->scale[0] = sc;
                    m->scale[1] = sc;
                    m->scale[2] = sc;
                } else {
                    MBTreeClearFlags(m, 8, 0);
                }
            }
            if (o->action == 2) {
                s32 k;
                s32 sub = o->info->item.subtype;

                if (sub == 0x2C) {
                    f32 amt = 50.0 * gCurLevel->trap_damage;

                    pos.x = o->objgrp.coll_pos[0];
                    pos.y = o->objgrp.coll_pos[1];
                    pos.z = o->objgrp.coll_pos[2];
                    StartExplosion(o->objgrp.worldmat[0], 0x1D, amt);
                    AudioBarrelExplode(&pos);
                    fn_80063ABC_free(o);
                    msgPost(0x89, -1, 0);
                } else if (o->data.container.contents == NULL && sub != 0x2B && sub != 0x2F) {
                    fn_80063ABC_free(o);
                }
                for (k = 0; k < 25; k++) {
                    Enemy *e = &gEnemies[k];
                    s32 *p = &e->guard_closest;

                    if (k == *p) {
                        e->guard_mode = 0;
                        *p = -1;
                        e->guard_dist = 100000.0f;
                    }
                }
            }
            break;
        }

        case 4:
            ProcessEnemyItem(o, &pos, &dir);
            break;

        case 5: {
            s32 mask = 0;
            s32 next = o->daction;
            s32 sub = o->info->item.subtype;
            WorldObj *t;
            s32 fl;

            if (o->active & 0x400) {
                break;
            }
            if (o->data.trigger.idletime > 0) {
                o->data.trigger.idletime -= gFrameTicks;
            }
            t = o->data.trigger.target;
            if (o->data.trigger.flags & 0x40) {
                s32 v = o->data.trigger.id;
                Item *p;

                if (o->data.trigger.id < 100) {
                    if (o->playermask != 0 && towerAllPlayersMetBossReq(o->data.trigger.id) == 0) {
                        TowerNeedCrystalsMsg(o->playermask, o->data.trigger.id);
                        o->playermask = 0;
                    }
                } else {
                    s32 w = v - 101;

                    if (o->playermask != 0 && towerAllPlayersMetLevelReq(w) == 0) {
                        if (w < 3) {
                            TowerNeedGargItemsMsg(o->playermask, w);
                        }
                        o->playermask = 0;
                    }
                }
                for (p = o; p != NULL; p = p->data.trigger.next) {
                    p->playermask = o->playermask;
                }
            }
            if (o->playermask != 0) {
                if (o->data.trigger.flags & 0x100) {
                    s32 bits = -16;
                    s32 k;

                    for (k = 0; k < 4; k++) {
                        if (gPlayers[k].state == 1 &&
                            (gPlayers[k].floor_wobj == (WorldObj *)t ||
                             (gPlayers[k].floor_wobj != NULL && gPlayers[k].floor_wobj->parent == (WorldObj *)t))) {
                            bits |= 1 << k;
                        }
                    }
                    o->playermask &= bits;
                }
                mask = o->playermask;
            }
            fl = o->data.trigger.flags;
            if (fl & 0x400) {
                if (mask != playing_player_mask) {
                    o->playermask = 0;
                    mask = 0;
                    if (t != NULL) {
                        t->flags &= ~0x04000000;
                    }
                } else if (t != NULL) {
                    t->flags |= 0x04000000;
                }
            }
            if (t != NULL) {
                if (fl & 1) {
                    if (mask != 0) {
                        if (((s8)t->triggerstate & ~0xF) == 0x20) {
                            t->triggerstate &= 0xF;
                        }
                        o->daction = 2;
                    } else {
                        o->daction = (s8)((t->triggerstate & 0x20) ? 0 : 2);
                    }
                } else if (fl & 2) {
                    if (mask != 0) {
                        if (!((s8)t->triggerstate & ~0xF)) {
                            t->triggerstate &= 0xF;
                            t->triggerstate |= 0x20;
                        }
                        o->daction = 2;
                    } else {
                        o->daction = (s8)((t->triggerstate & 0x20) ? 2 : 0);
                    }
                    if (sub == 0x17 && !(gGameMode & 0x8000)) {
                        msgPost(5, -1, o->objgrp.attn_pos);
                    }
                } else if (fl & 4) {
                    if (mask != 0) {
                        s32 b = (s8)t->triggerstate;
                        s32 ok = TRUE;
                        s32 lo = b & 0xF;

                        if (!(b & 0x10)) {
                            if (lo < (lo | mask)) {
                                t->triggerstate &= ~0xF;
                                t->triggerstate |= mask;
                            }
                            if (o->data.trigger.idletime <= 0) {
                                t->triggerstate ^= 0x20;
                                t->triggerstate &= ~0xF;
                                t->triggerstate |= mask;
                            } else {
                                ok = FALSE;
                            }
                            if (ok) {
                                o->data.trigger.idletime = 120;
                            }
                        } else {
                            o->data.trigger.idletime = 120;
                        }
                        o->daction = 2;
                    } else {
                        o->daction = 0;
                        if (fl & 0x800) {
                            o->data.trigger.idletime = (num_live_players - 1) * 60;
                        }
                    }
                } else {
                    if (mask != 0) {
                        t->triggerstate = (s8)mask;
                        t->triggerstate |= 0x20;
                        o->daction = 2;
                    } else {
                        o->daction = (s8)((t->triggerstate & 0x20) ? 2 : 0);
                    }
                }
            } else {
                if (fl & 4) {
                    o->daction = (s8)(mask ? 2 : 0);
                } else if (mask != 0) {
                    o->daction = 2;
                }
            }
            if (o->daction != 0 && next == 0) {
                if (fl & 0x1000) {
                    ShakeCamera(0, 0, 0xB4, 0.1f, 0x64);
                }
                if (fl & 0x2000) {
                    ActivateNearestEnemy(o);
                }
                if (o->data.trigger.camid >= 0 && mask != 0) {
                    Transmitter *p = &sTriggerCameras[o->data.trigger.camid];

                    s32 pc = p->delay;

                    TriggerCameraActivate((s32)t, p->pos, p->pyr, pc, 30, 0);
                }
            }
            ((atree *)o->atree)->animinfo.repeat = 0;
            if (gTriggerCameraState != 0) {
                break;
            }
            if (o->data.trigger.flags & 0xC0) {
                break;
            }
            if (o->playermask & 0xF) {
                o->playermask &= ~0xF;
            } else {
                o->playermask = 0;
            }
            break;
        }

        case 12: {
            WorldObj *t = o->data.rot.target;

            if (o->info->item.subtype == 0) {
                if (t != NULL) {
                    if (camreset_mode != 0 && (t->flags & 4)) {
                        break;
                    }
                    fw = o->data.rot.speed * (u32)gFrameTicks;
                    o->daction = 2;
                    if (t->nodeptr != NULL) {
                        t->flags &= ~1;
                        YawMat3(t->nodeptr, fw);
                    }
                }
            } else if (o->info->item.subtype == 2) {
                if (t != NULL && (o->active & 1) && !(o->active & 0x1000)) {
                    if ((o->data.rot.speed >= 0.0f && o->data.rot.curang >= o->data.rot.delta) ||
                        (o->data.rot.speed < 0.0f && o->data.rot.curang <= -o->data.rot.delta)) {
                        AudioRotator(2, t->nodeptr->mat[3]);
                        o->active |= 0x1000;
                        o->daction = 2;
                    } else {
                        AudioRotator(0, t->nodeptr->mat[3]);
                        fw = o->data.rot.speed * (u32)gFrameTicks;
                        o->data.rot.curang += fw;
                        o->daction = 2;
                        if (t->nodeptr != NULL) {
                            t->flags &= ~1;
                            YawMat3(t->nodeptr, fw);
                        }
                    }
                }
            } else if (o->info->item.subtype == 1) {
                if (t != NULL) {
                    if (num_live_players > 1 && did_generate(t, 0)) {
                        add_target(o->objgrp.worldmat[0]);
                        gCamTargetItemIdx = i;
                    } else {
                        del_target(o->objgrp.worldmat[0]);
                    }
                }
            }
            break;
        }

        case 9: {
            s32 bits = 0;
            s32 n = 0;
            s32 k;

            if (o->info->item.subtype == 0x32) {
                s32 v = o->data.exit.onexit;

                if (v != 0 && level_exit_code < 3 && !(o->active & 1)) {
                    s32 w;

                    for (k = 0; k < 4; k++) {
                        if (v & (1 << k)) {
                            break;
                        }
                    }
                    o->active |= 1;
                    w = (u8)o->data.exit.wave;
                    level_exit_code = w + 3;
                    SaveAllRecords(i, k, gPlayers[k].pos, w);
                    init_got_it();
                }
            } else {
                for (k = 0; k < 4; k++) {
                    s32 st = gPlayers[k].state;

                    if (st == 1 || (u32)(gPlayers[k].state - 4) <= 1) {
                        bits |= 1 << k;
                    }
                }
                o->active |= 1;
                o->active &= ~0x400;
                for (k = 0; k < 4; k++) {
                    if (gPlayers[k].state == 5) {
                        n++;
                    }
                }
                if (n != 0) {
                    exit_progress = 15;
                } else if (bits != 0 && o->data.exit.onexit == bits) {
                    if (o->daction == 0) {
                        o->activetime = 0;
                    }
                    if (o->activetime <= 0 && o->daction < 4) {
                        o->daction++;
                    }
                    if (o->action < 4) {
                        o->data.exit.onexit = 0;
                    }
                    if (o->action == 4 && o->activetime <= 0) {
                        for (k = 0; k < 4; k++) {
                            if (gPlayers[k].state == 4) {
                                break;
                            }
                        }
                        if (k >= 4) {
                            exit_progress = 15;
                        } else {
                            exit_progress = 14;
                        }
                    } else {
                        exit_progress = o->action + 10;
                    }
                } else if (o->data.exit.onexit != 0) {
                    if (o->activetime <= 0) {
                        if (o->daction < 3) {
                            o->daction++;
                        } else if (o->daction > 3) {
                            o->daction = 0;
                        }
                    }
                    o->data.exit.onexit = 0;
                    if (o->action > exit_progress) {
                        exit_progress = o->action;
                    }
                    o->paction = 2;
                } else {
                    if (o->action > 0) {
                        if (o->activetime <= 0) {
                            if (o->daction < 4) {
                                o->daction++;
                            } else {
                                o->daction = 0;
                            }
                        } else if (o->action == 3) {
                            o->activetime = 0;
                            o->daction = 4;
                            o->action = 4;
                        }
                    }
                    o->data.exit.onexit = 0;
                    if (o->action > exit_progress) {
                        exit_progress = o->action;
                    }
                    o->paction = 0;
                }
                if (o->action == 3) {
                    if (o->paction == 2) {
                        o->activetime = 45;
                    }
                    o->active |= 0x400;
                }
                if (o->daction == 3 || o->daction <= 1) {
                    ((atree *)o->atree)->animinfo.repeat = 1;
                } else {
                    ((atree *)o->atree)->animinfo.repeat = 0;
                }
                o->paction = o->action;
            }
            break;
        }

        case 13: {
            f32 range = o->data.sound.radius;
            f32 d;

            if (o->data.sound.parent != NULL) {
                GetWorldMat(o->data.sound.parent, o->objgrp.worldmat[0], 0);
            }
            d = DistanceToClosestPlayer(o->objgrp.worldmat[3]);
            if (o->data.sound.musicarea > 0) {
                if (d < range && o->data.sound.musicarea - 1 > bestTime) {
                    bestId = o->data.sound.fade;
                    bestTime = o->data.sound.musicarea - 1;
                }
            } else {
                f32 v;

                if (d < range || range <= 2.0) {
                    v = 1.0f;
                } else {
                    v = 2.0 * (1.5 * range - d) / range;
                }
                if (v > 0.0f || o->data.sound.active < 0) {
                    s32 off = 0;
                    s32 on = 0;
                    s32 ea = o->data.sound.active;

                    if (ea < 0) {
                        off = -ea;
                    } else if (ea != 0) {
                        on = ea;
                    }
                    AudioSecretProc(v, o->data.sound.sound, (f32 *)o->objgrp.worldmat[3], o->data.sound.fade, &off, &on);
                    if (on != 0) {
                        o->data.sound.active = on;
                    } else if (off != 0) {
                        o->data.sound.active = -off;
                    } else {
                        o->data.sound.active = 0;
                    }
                } else if (o->data.sound.active > 0) {
                    AudioStopAll(o->data.sound.active);
                    o->data.sound.active = 0;
                }
            }
            break;
        }

        case 10:
            if (o->data.obsticle.flash > 1) {
                if (o->data.obsticle.timer < 30) {
                    MBTreeSetAltTex(o->objgrp.node, -2, gWorldInfo.whitetex, 0);
                    MBTreeSetFlags(o->objgrp.node, 0x4000, 1);
                } else {
                    MBTreeSetAltTex(o->objgrp.node, -1, 0, 0);
                    MBTreeClearFlags(o->objgrp.node, 0x4000, 1);
                }
                o->data.obsticle.timer += gFrameTicks;
                if (o->data.obsticle.timer > 60) {
                    o->data.obsticle.timer = 0;
                    o->data.obsticle.flash--;
                    if (o->data.obsticle.flash == 1) {
                        o->data.obsticle.flash = 0;
                    }
                }
            } else if (o->data.obsticle.flash == 1) {
                MBTreeSetAltTex(o->objgrp.node, -2, gWorldInfo.whitetex, 0);
                MBTreeSetFlags(o->objgrp.node, 0x4000, 1);
                o->data.obsticle.flash = 0;
                o->data.obsticle.timer = 0;
            } else {
                MBTreeSetAltTex(o->objgrp.node, -1, 0, 0);
                MBTreeClearFlags(o->objgrp.node, 0x4000, 1);
            }
            switch (o->info->item.subtype) {
            case 0x2C:
            case 0x2D:
                if (o->action == 1) {
                    if (o->activetime < 0x68) {
                        s32 a = 0x100 - (s32)(2.83 * (o->activetime - 16));

                        if (a > 255) {
                            a = 255;
                        }
                        MBTreeSetAlpha(o->objgrp.node, a, 1);
                    }
                } else if (o->action == 2) {
                    f32 best = distance_to_closest_player(o->objgrp.coll_pos);

                    if (best <= 9.0) {
                        msgPost(o->info->item.subtype == 0x2C ? 0x2C : 0x2D, -1, o->objgrp.attn_pos);
                    }
                    fn_80063ABC_free(o);
                }
                break;
            case 0x33:
                if (sSafeRockCount != sPreviousSafeRockCount) {
                    switch (sSafeRockCount) {
                    case 1:
                        o->data.obsticle.vel[1] = 20.0 + Random(10.0f);
                        break;
                    case 2:
                        o->data.obsticle.vel[1] = 30.0 + Random(15.0f);
                        break;
                    case 3: {
                        Vec3f v;

                        v.x = o->objgrp.worldmat[3][0] - lbl_8025EDD8[0];
                        v.y = o->objgrp.worldmat[3][1] - lbl_8025EDD8[1];
                        v.z = o->objgrp.worldmat[3][2] - lbl_8025EDD8[2];
                        NormalVector2D(&v);
                        o->data.obsticle.vel[0] = 10.0 * v.x;
                        o->data.obsticle.vel[1] = 10.0 * v.y;
                        o->data.obsticle.vel[2] = 10.0 * v.z;
                        o->data.obsticle.vel[1] = 50.0 + Random(100.0f);
                        break;
                    }
                    }
                    o->active |= 1;
                }
            case 0x28:
            case 0x31:
            case 0x34:
            case 0x35: {
                f32 sx = rand_rot[i & 7];
                f32 sz = rand_rot[~i & 7];

                if (o->active & 1) {
                    Vec3f v;
                    s32 unused44[6];

                    ExtractYPR(o->objgrp.worldmat[0], &v);
                    if (o->info->item.subtype == 0x31) {
                        o->data.obsticle.vel[1] -= 1.0;
                        /* 10 and 20 degrees in radians; the stored doubles are one ulp above PI / 18 and PI / 9 */
                        v.x += 0.17453292522222225 * sx * gClockFrameStep;
                        v.z += 0.17453292522222225 * sz * gClockFrameStep;
                    } else if (o->info->item.subtype == 0x35) {
                        o->data.obsticle.vel[1] -= 2.0;
                        v.x += 3.141592654 / 180 * sx * gClockFrameStep;
                        v.z += 3.141592654 / 180 * sz * gClockFrameStep;
                    } else {
                        o->data.obsticle.vel[1] -= 2.0;
                        v.x += 0.3490658504444445 * sx * gClockFrameStep;
                        v.z += 0.3490658504444445 * sz * gClockFrameStep;
                    }
                    CreateYPRMatrix(o->objgrp.worldmat[0], &v);
                    o->objgrp.worldmat[3][0] += o->data.obsticle.vel[0] * gClockFrameStep;
                    o->objgrp.worldmat[3][1] += o->data.obsticle.vel[1] * gClockFrameStep;
                    o->objgrp.worldmat[3][2] += o->data.obsticle.vel[2] * gClockFrameStep;
                    UpdateObjWorldMat(&o->objgrp);
                    if (o->objgrp.worldmat[3][1] < gWorldFloorMinY - 200.0) {
                        fn_80063ABC_free(o);
                    }
                }
                break;
            }
            }
            break;
        }
    }

    if (bestTime >= 0 && bestTime != sMusicSubIndex) {
        sMusicSubIndex = bestTime;
        sMusicSubState = bestId;
    }
    ProcessItemWobjs();
    sPreviousSafeRockCount = sSafeRockCount;
}
#pragma pop

/* ===== auto/text_80060114.c ===== */
#pragma push




static inline void initEnt(s32 idx, f32 *dir, enemydata *sub, f32 (*m)[4]) {
    Enemy *ent = &gEnemies[idx];
    f32 x, z;

    ent->endurance = ent->birth_style = 1;
    z = dir[8];
    x = dir[0];
    ent->ang = atan2(x, z);
    ent->ang = wrapAngle(ent->ang);
    ent->pyr[1] = ent->angbak = ent->ang;
    CreateYPRMatrix(&m[0][0], ent->pyr);
    CopyMat3(&m[0][0], ent->objgrp.worldmat[0]);
    UpdateObjWorldMat(&ent->objgrp);
    ent->birth_pos[0] = ent->objgrp.worldmat[3][0];
    ent->birth_pos[1] = ent->objgrp.worldmat[3][1];
    ent->birth_pos[2] = ent->objgrp.worldmat[3][2];
    if (ent->type != 0x1F && ent->type != 0x1E && sub->strength == 0) {
        ent->state = 6;
    } else if (sub->strength < 4) {
        ent->stun_timer = 0x1E;
    }
    if (ent->type == 0x1E) {
        ent->sight = 1000.0f;
    } else if (sub->rad > 0.0) {
        ent->sight = sub->rad * gCurLevel->ene_visrad;
    }
    if (sub->interval > 0) {
        if (sub->interval == 1) {
            ent->idle_time = 0.0f;
        } else {
            ent->idle_time = 0.1 * sub->interval;
        }
    }
    if (sub->pickup >= 0) {
        ent->gotitem = &sItems[sub->pickup];
    }
}

static inline void freeItem(Item *p) {
    s32 idx;
    if (((atree *)p->atree)->root != NULL) {
        AtreeDelete(p->atree);
        ((atree *)p->atree)->root = NULL;
    }
    if (p->objgrp.node != NULL) {
        MBRemoveNode(p->objgrp.node, 0);
        p->objgrp.node = NULL;
    }
    p->active = -1;
    idx = p - sItems;
    if (idx < gNextItemIdx) {
        gNextItemIdx = idx;
    }
}

void (ProcessEnemyItem)(Item *item, Vec3f *pos, Vec3f *dir) {
    enemydata *sub = &item->data.enemy;
    s32 type;
    f32 delta[4];
    f32 m[4][4];
    f32 dx, dy, dz;
    Critter *obj;
    s32 idx;

    type = idx = sub->etype;
    if (idx < 0) {
        return;
    }
    if ((gGameMode & 0x8000) && gGameMode != 0x8006 && gGameMode != 0x8003) {
        return;
    }
    if (gEnemiesEnabled == 0) {
        return;
    }
    if (gGameOptions.gen_active == 0) {
        return;
    }
    if (MBWorldSphereVisible3(item->objgrp.worldmat[3], 4.0f * item->visrad) == 0) {
        return;
    }
    if (item->data.enemy.etype == 0x1F && gNumPlayers <= 1) {
        return;
    }
    dx = gCameras[0].attn[0] - item->objgrp.worldmat[3][0];
    dy = gCameras[0].attn[1] - item->objgrp.worldmat[3][1];
    dz = gCameras[0].attn[2] - item->objgrp.worldmat[3][2];
    if (sqrtf(dx * dx + dy * dy + dz * dz) > 50.0) {
        return;
    }
    if (type == 0x1D || type == 0x1E || type == 0x20) {
        if (1.0 != shrink_scale && item->objgrp.node != NULL) {
            MBTreeSetScale(item->objgrp.node, shrink_scale, shrink_scale, shrink_scale);
        }
        if (!(item->data.enemy.flags & 1)) {
            return;
        }
        if (!(item->active & 1)) {
            item->active |= 1;
            item->daction = 1;
            return;
        }
        if (item->activetime > 0) {
            return;
        }
    }
    obj = NULL;
    pos->x = item->objgrp.coll_pos[0];
    pos->y = item->objgrp.coll_pos[1];
    pos->z = item->objgrp.coll_pos[2];
    dir->x = item->objgrp.worldmat[2][0];
    dir->y = item->objgrp.worldmat[2][1];
    dir->z = item->objgrp.worldmat[2][2];
    switch (type) {
    case 0x1D:
        obj = CritterNewInst(3, 0, &item->objgrp);
        break;
    case 0x21:
        obj = CritterNewInst(8, 0, &item->objgrp);
        break;
    case 0x20:
        obj = CritterNewInst(7, 0, &item->objgrp);
        break;
    }
    if (obj != NULL) {
        freeItem(item);
        if (sub->rad > 0.0) {
            obj->visrad = sub->rad * gCurLevel->ene_visrad;
        }
        if (sub->pickup >= 0) {
            obj->gotitem = &sItems[sub->pickup];
        }
        return;
    }
    idx = generate_enemy(pos, type, sub->strength, dir, sub->ai, NULL, 1, 1.0f);
    if (idx >= 0) {
        initEnt(idx, (f32 *)dir, sub, m);
    } else if (idx > -0x63) {
        if (sub->strength >= 4 || gGameOptions.gen_active > 1) {
            if (idx == -5) {
                ErrorPrintf("Bad EnemyInfo: type %s subtype %d not loaded", enemy_type_names[type], sub->strength);
            } else {
                ErrorPrintf("EnemyInfo didn't generate %s(ai=%d, reason=%s)", enemy_type_names[type], sub->ai, reason_tab[-(idx + 1)]);
            }
        }
    }
    freeItem(item);
}
#pragma pop

/* ===== auto/text_8005FF60.c ===== */
#pragma push

void ActivateSpecialTrigger(s32 arg0, s32 arg1) {
    s32 i;
    Item *p;
    Item *q;
    WorldObj *act;
    WorldAnimView_8005FF60 *sub;
    s32 n;
    s32 j;
    s32 unused;

    for (i = 0, p = sItems; i < sNumItems; i++, p++) {
        if (p->active == -1 || (p->active & 0x8100) || p->info->type != 5 || (u8)p->data.trigger.id != arg0) {
            continue;
        }
        for (q = p; q != NULL; q = q->data.trigger.next) {
            q->active |= 0x400;
            q->action = 2;
            q->daction = 2;
            act = q->data.trigger.target;
            if (act != NULL) {
                act->triggerstate = 0x2F;
                if (act->flags & 0x02000000) {
                    sub = (WorldAnimView_8005FF60 *)FindWobjWanim(act);
                    act->ptriggerstate = 0x2F;
                    act->triggerstate = 0x2F;
                    act->flags |= 0x200000;
                    if (arg1 != 0) {
                        act->flags |= 0x800000;
                        if (sub != NULL) {
                            sub->frame = sub->nframes - 1;
                        }
                    }
                } else if (arg1 != 0) {
                    n = sNumItemWobjs;
                    for (j = 0; j < n; j++) {
                        if (sItemWobjTargets[j] == act) {
                            break;
                        }
                    }
                    if (j < n) {
                        act->nodeptr->mat[3][1] = item_wobj_y[j] = item_wobj_endy[j];
                    }
                }
            } else {
                ErrorPrintf("Special trigger has no target");
            }
        }
    }
}
#pragma pop

/* ===== auto/text_8005FDA8.c ===== */
#pragma push

static inline void fn_8005FDA8_newMark(s32 *mark, s32 flags) {
    (*mark)++;
    if (*mark > 0xFF) {
        *mark = 1;
    }
    col_stamp = *mark;
    col_flags = flags;
}

static inline void fn_8005FDA8_setBounds(f32 min, f32 max) {
    col_min_ny = min;
    col_max_ny = max;
}

f32 (ItemObjectCol)(Item *item, f32 *arg1, f32 *arg2, f32 *arg3, f32 *arg4, f32 radius) {
    f32 sp24[5];
    s32 sp20;
    f32 lo;
    f32 hi;
    f32 result;
    f32 *m;
    s16 ylo;
    s16 yhi;

    m = item->objgrp.node->mat[0];
    if (item->ctriidx < 0) {
        FatalError("COL_OBJECT Item: idx < 0", 0x800000);
    }
    if (arg1[1] < arg2[1]) {
        lo = arg1[1] - radius;
        hi = arg2[1] + radius;
    } else {
        lo = arg2[1] - radius;
        hi = arg1[1] + radius;
    }
    fn_8005FDA8_newMark(&gWorldInfo.checknum, 0);
    MulBodyVecMat4(arg1, col_start_local, (u8 *)m);
    MulBodyVecMat4(arg2, col_end_local, (u8 *)m);
    ylo = 64.0 * (m[5] * (lo - m[13]));
    yhi = 64.0 * (m[5] * (hi - m[13]));
    fn_8005FDA8_setBounds(-0.5f, 2.0f);
    result = CTriListCollide(radius, item->ctriidx, item->nctris, &sp20, 0, sp24, ylo, yhi, 0);
    if (result >= 0.0) {
        if (arg4 != NULL) {
            WorldVector((void *)(sp20 + 8), arg4, m);
        }
        if (arg3 != NULL) {
            MulVecMat4(sp24, arg3, m);
        }
    }
    return result;
}
#pragma pop

/* ===== auto/text_8005FB48.c ===== */
#pragma push

static inline void fn_8005FB48_flat(f32 *v, f32 *to, f32 *from) {
    v[0] = to[0] - from[0];
    v[1] = 0.0f;
    v[2] = to[2] - from[2];
}

static inline f32 fn_8005FB48_len(f32 *v) {
    return fqdist(v[0], v[2]);
}

static inline s32 fn_8005FB48_hit(Item *p, f32 *pos, f32 *arg1, f32 *out, f32 radius) {
    if (p->info->item.coltype == 4) {
        if ((s32)ItemObjectCol(p, pos, arg1, 0, 0, radius) >= 0.0) {
            return 1;
        } else {
            return 0;
        }
    }
    return LineCylinderCollide(p->objgrp.coll_pos, p->info->item.radius + radius, p->info->item.height + radius, pos, arg1, out, 0);
}

s32 ItemLineCollide(f32 *pos, f32 *arg1, f32 *target, s32 first, f32 radius) {
    f32 v[3];
    Item *p;
    s32 i;
    s32 result = -1;
    f32 maxDist;
    s32 sub;
    f32 d;

    if (target != NULL) {
        fn_8005FB48_flat(v, target, pos);
        maxDist = fn_8005FB48_len(v);
    } else {
        maxDist = 1000000000000000000000.0f;
    }
    for (i = 0; i < sNumItems; i++) {
        p = &sItems[i];
        if (p->active == -1) {
            continue;
        }
        sub = p->info->item.subtype;
        switch (p->info->type) {
        case 2:
            switch (sub) {
            case 0x2B:
                switch (p->action) {
                case 2:
                    continue;
                }
                break;
            default:
                continue;
            }
            break;
        case 10:
            switch (sub) {
            case 0x28:
            case 0x31:
            case 0x33:
            case 0x34:
            case 0x35:
                continue;
            case 0x29:
                if (p->health <= 0 || p->data.obsticle.strength <= 0) {
                    continue;
                }
                break;
            }
            break;
        default:
            continue;
        }
        if (fn_8005FB48_hit(p, pos, arg1, v, radius)) {
            fn_8005FB48_flat(v, p->objgrp.coll_pos, pos);
            d = fn_8005FB48_len(v);
            if (result >= 0 && d >= 0.0f) {
                continue;
            }
            if (maxDist < d) {
                continue;
            }
            result = i;
        }
        if (result >= 0 && first != 0) {
            break;
        }
    }
    return result;
}
#pragma pop

/* ===== auto/text_8005F0F4.c ===== */
#pragma push
/* auto/text_8005F0F4.c: ItemCollSub from sabishii-bit's draft of ItemCollSub (game/world/items.c): their file with the other functions removed, names mapped to this project's symbols. */

/* ------------------------------------------------------------------ */
/* cross-file externs                                                 */
/* ------------------------------------------------------------------ */

                        /* newcam hook */

     /* pi (rounded) */

     /* 0.5 */
   /* milestone shown idx */
       /* free-running frame counter (gamemain.c) */
   /* cameras shown idx */
   /* milestone count */
   /* camera count */

/* ------------------------------------------------------------------ */
/* item pool                                                          */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* ITEMS.OBJ head, 0x8005ACE0..0x800631AC (previously carried by gauntworld.c). */
/* ------------------------------------------------------------------ */

/* Item.data's per-info->type variants (powerupdata / containerdata /
 * gendata / enemydata / triggerdata / trapdata / exitdata / obsticledata /
 * transdata / rotdata / sounddata, Xbox misc.h union Id=3251) now live in
 * include/game/item.h as the real `itemdata` union, with each member typed
 * only where a GameCube access proves its width and signedness.  Accesses
 * this TU has not yet converted go through the union's `raw` byte view. */

/* LoadValidWave (world-registry hook) is defined in this TU below; its
 * prototype sits with the 0x80055CB8 block's declarations. */

       /* category name-string table */

/* gWorldInfo: game/worldinfo.h (WorldInfo, 0x8028CA8C, size 0xA4) */

static inline u8* world_record_at(u8** records, s16 index)
{
    return *records + index * 80;
}

/* forward decls for later-defined callees */

/* 0x8005E90C - resolve an item's world-record binding: reroll random slots,
 * spawn the linked pickup/chest contents, seed timers and child algorithm. */
/* Index of the keyring row in the level's item table, or -1 when the level has
 * no keyring. */
static inline s32 find_keyring_row(iteminfo* q, u8* world)
{
    s32 i;

    for (i = 0; i < *(s32*)(world + 116); i++, q++) {
        iteminfodata* qdata = &q->item;
        if (strcmp("KEYRING", qdata->desc) != 0) {
            continue;
        }
        if (q->type != 1) {
            continue;
        }
        if (qdata->subtype != 2) {
            continue;
        }
        return i;
    }
    return -1;
}

/* gWorldInfo: game/worldinfo.h (WorldInfo, 0x8028CA8C, size 0xA4) */
   /* "%s_D", sdata2 size 0x5     */
     /* scratch name buffer          */

/* 0x8005F0F4 - collision/visibility probe of one item against the segment
 * from -> pos.  Returns the 2D distance to the item (negative = no hit); when
 * `out` is given it receives the pushed-out target position. */

/* float magnitude via sign-bit clear (inline fabs). */

/* dot product in the XZ plane. */
static inline f32 dotXZ_(f32* a, f32* b)
{
    return a[0] * b[0] + a[2] * b[2];
}

f32 (ItemCollSub)(Item* item, f32* from, f32* pos, f32* out, f32 a, f32 b)
{
    iteminfo* info;
    iteminfodata* data;
    s32* sub;
    s32 keep;
    s32 coltype;
    s32 kind;
    s32 type;
    f32 R;
    f32 Rsum;
    f32 dist;
    f32 cx, cz;
    f32 unused2[4];
    f32 nv[3];
    f32 mv[3];
    f32 norm[3];
    f32 hitpt[3];
    f32 f1, f2, f3, f4;
    f32 unused[4];

    (void)unused;
    (void)unused2;

    if (item->active == -1) {
        return -1.0f;
    }
    if ((item->active & 0x8100) != 0) {
        return -1.0f;
    }
    info = item->info;
    type = info->type;
    if (type == -1) {
        return -1.0f;
    }
    if (item->minoff != 0) {
        return -1.0f;
    }
    data = &info->item;
    sub = &data->subtype;
    kind = data->coltype;
    R = data->radius;
    coltype = kind;
    if (kind == 0) {
        return -1.0f;
    }
    if ((item->active & 0x40) == 0 && (item->active & 0x4000) == 0) {
        return -1.0f;
    }

    keep = 1;
    switch (type) {
    case 7:
        if (item->action >= 2 ||
            (item->action == 1 && item->activetime > 0x1E)) {
            keep = 0;
        }
        break;
    case 9:
        if (*sub != 0x32) {
            R = (f32)(R + ((f64)num_live_players - 1.0));
        }
        break;
    case 2:
        switch (*sub) {
        case 0x2B:
            if (item->action == 2) {
                keep = 0;
            }
            break;
        }
        break;
    case 3:
        if (item->armor < 0 && info->item.height <= 3.0) {
            keep = 0;
        }
        break;
    case 4:
        if (*(f32*)&item->data.raw[0xC] >= 0.0) {
            R = *(f32*)&item->data.raw[0xC];
            coltype = 1;
        } else {
            R = 3.0f;
            coltype = 1;
        }
        break;
    case 10:
        switch (*sub) {
        case 0x2B:
        case 0x2C:
        case 0x2D:
            if (item->action > 0) {
                keep = 0;
            }
            break;
        }
        break;
    case 13:
        keep = 0;
        break;
    case 5:
        if ((item->active & 0x400) != 0) {
            keep = 0;
            break;
        }
        if (*(f32*)&item->data.raw[0xC] > 0.0) {
            coltype = 1;
            R = *(f32*)&item->data.raw[0xC];
        } else if (*sub == 0x1B) {
            coltype = 1;
            R *= 2.0;
        }
        if ((*(s16*)&item->data.raw[4] & 0x200) != 0) {
            keep = 0;
        } else if ((*(s16*)&item->data.raw[4] & 0x40) != 0 &&
                   (s8)item->data.raw[6] < 100 &&
                   towerAllPlayersMetBossReq((s8)item->data.raw[6]) != 0) {
            R *= 2.0;
        }
        break;
    }
    if (keep == 0) {
        return -1.0f;
    }

    Rsum = (f32)(a + R);
    cx = item->objgrp.coll_pos[0];
    cz = item->objgrp.coll_pos[2];
    f1 = (f32)(cx - pos[0]);
    f2 = (f32)(cz - pos[2]);
    if (f1 * f1 + f2 * f2 > Rsum * Rsum) {
        return -1.0f;
    }

    f3 = item->objgrp.coll_pos[1];
    nv[0] = (f32)(pos[0] - cx);
    nv[1] = pos[1] - f3;
    nv[2] = (f32)(pos[2] - cz);
    if (coltype != 2) {
        if (wfabsf_(nv[1]) > (f32)(data->height + b)) {
            return -1.0f;
        }
    }
    dist = fqdist(nv[0], nv[2]);
    if (dist > Rsum) {
        return -1.0f;
    }

    switch (coltype) {
    case 1:
        break;
    case 2:
        if (fqdist(dist, nv[1]) > Rsum) {
            keep = 0;
        }
        break;
    case 3:
        /* oriented box footprint */
        if (wfabsf_(nv[0] * item->objgrp.worldmat[0][0] +
                    nv[2] * item->objgrp.worldmat[0][2]) >
            (f32)(data->xdim + a)) {
            keep = 0;
        } else if (wfabsf_(nv[0] * item->objgrp.worldmat[2][0] +
                           nv[2] * item->objgrp.worldmat[2][2]) >
                   (f32)(data->zdim + a)) {
            keep = 0;
        }
        break;
    case 4:
        /* tri-list collision sweep */
        if (ItemObjectCol(item, from, pos, hitpt, norm, a) < 0.0) {
            keep = 0;
        }
        break;
    default:
        keep = 0;
        break;
    }
    if (keep == 0) {
        return -1.0f;
    }

    dist -= R;
    if (dist < 0.0) {
        dist = 0.0f;
    }

    /* soft types accept immediately at the probe point */
    type = item->info->type;
    if (type != 10) {
        if (type < 10) {
            if (type == 5) {
                goto accept_at_pos;
            }
            if (type < 5) {
                goto los_check;
            }
            if (type >= 8) {
                goto accept_at_pos;
            }
        } else if (type < 0xC) {
accept_at_pos:
            if (out != 0) {
                out[0] = pos[0];
                out[1] = pos[1];
                out[2] = pos[2];
            }
            return dist;
        }
    }

los_check:
    /* line-of-sight check from the probe origin */
    keep = 0;
    nv[0] = (f32)(from[0] - cx);
    nv[1] = 0.0f;
    nv[2] = (f32)(from[2] - cz);
    switch (coltype) {
    case 3:
        f1 = nv[0] * item->objgrp.worldmat[0][0] +
             nv[2] * item->objgrp.worldmat[0][2];
        if (wfabsf_(f1) > (f32)(data->xdim + a)) {
            goto los_done;
        }
        f2 = nv[0] * item->objgrp.worldmat[2][0] +
             nv[2] * item->objgrp.worldmat[2][2];
        if (wfabsf_(f2) > (f32)(data->zdim + a)) {
            goto los_done;
        }
        nv[0] = (f32)(pos[0] - cx);
        nv[1] = 0.0f;
        nv[2] = (f32)(pos[2] - cz);
        f3 = nv[0] * item->objgrp.worldmat[0][0] +
             nv[2] * item->objgrp.worldmat[0][2];
        if (f1 < 0.0f) {
            if (f3 > f1) {
                goto los_done;
            }
        }
        if (f1 > 0.0f && f3 < f1) {
            goto los_done;
        }
        f4 = nv[0] * item->objgrp.worldmat[2][0] +
             nv[2] * item->objgrp.worldmat[2][2];
        if (f2 < 0.0f) {
            if (f4 > f2) {
                goto los_done;
            }
        }
        if (f2 > 0.0f && f4 < f2) {
            goto los_done;
        }
        keep = 1;
        break;
    case 1:
        keep = 1;
        break;
    case 4:
        break;
    default:
        if (fqdist(nv[0], nv[2]) > Rsum) {
            break;
        }
        keep = 1;
        break;
    }

los_done:
    if (keep != 0) {
        nv[0] = pos[0] - from[0];
        nv[1] = 0.0f;
        nv[2] = pos[2] - from[2];
        mv[0] = (f32)(cx - from[0]);
        mv[1] = 0.0f;
        mv[2] = (f32)(cz - from[2]);
        NormalVector2D(nv);
        NormalVector2D(mv);
        if (dotXZ_(nv, mv) < 0.0f) {
            return -1.0f;
        }
    }

    if (out != 0) {
        switch (coltype) {
        case 3: {
            f32 px, pz;
            nv[0] = (f32)(pos[0] - cx);
            nv[1] = 0.0f;
            nv[2] = (f32)(pos[2] - cz);
            f3 = nv[0] * item->objgrp.worldmat[0][0] +
                 nv[2] * item->objgrp.worldmat[0][2];
            f4 = nv[0] * item->objgrp.worldmat[2][0] +
                 nv[2] * item->objgrp.worldmat[2][2];
            px = (f32)(data->xdim + a) - wfabsf_(f3);
            pz = (f32)(data->zdim + a) - wfabsf_(f4);
            if (px > 0.0f || pz > 0.0f) {
                if (px < pz && px > 0.0f) {
                    if (f3 > 0.0f) {
                        out[0] = item->objgrp.worldmat[0][0] * px + pos[0];
                        out[1] = item->objgrp.worldmat[0][1] * px + pos[1];
                        out[2] = item->objgrp.worldmat[0][2] * px + pos[2];
                    } else {
                        px = -px;
                        out[0] = item->objgrp.worldmat[0][0] * px + pos[0];
                        out[1] = item->objgrp.worldmat[0][1] * px + pos[1];
                        out[2] = item->objgrp.worldmat[0][2] * px + pos[2];
                    }
                } else if (pz < px && pz > 0.0f) {
                    if (f4 > 0.0f) {
                        out[0] = item->objgrp.worldmat[2][0] * pz + pos[0];
                        out[1] = item->objgrp.worldmat[2][1] * pz + pos[1];
                        out[2] = item->objgrp.worldmat[2][2] * pz + pos[2];
                    } else {
                        pz = -pz;
                        out[0] = item->objgrp.worldmat[2][0] * pz + pos[0];
                        out[1] = item->objgrp.worldmat[2][1] * pz + pos[1];
                        out[2] = item->objgrp.worldmat[2][2] * pz + pos[2];
                    }
                } else {
                    out[0] = from[0];
                    out[1] = from[1];
                    out[2] = from[2];
                }
            } else {
                out[0] = from[0];
                out[1] = from[1];
                out[2] = from[2];
            }
            break;
        }
        case 4: {
            /* push the target out along the tri-list hit normal */
            nv[0] = hitpt[0] - pos[0];
            nv[1] = hitpt[1] - pos[1];
            nv[2] = hitpt[2] - pos[2];
            f1 = dotXZ_(nv, norm);
            f1 += a;
            out[0] = pos[0];
            out[1] = pos[1];
            out[2] = pos[2];
            if (f1 > 0.0f) {
                out[0] = norm[0] * f1 + out[0];
                out[2] = norm[2] * f1 + out[2];
            }
            break;
        }
        case 1:
        default: {
            if (keep == 0) {
                nv[0] = pos[0] - from[0];
                nv[1] = 0.0f;
                nv[2] = pos[2] - from[2];
                mv[0] = (f32)(cx - from[0]);
                mv[1] = 0.0f;
                mv[2] = (f32)(cz - from[2]);
            }
            if (nv[2] * mv[0] - nv[0] * mv[2] > 0.0f) {
                f1 = mv[0];
                mv[0] = -mv[2];
                mv[2] = f1;
            } else {
                f1 = mv[0];
                mv[0] = mv[2];
                mv[2] = -f1;
            }
            NormalVector2D(mv);
            f1 = dotXZ_(nv, mv);
            out[0] = mv[0] * f1 + from[0];
            out[1] = mv[1] * f1 + from[1];
            out[2] = mv[2] * f1 + from[2];
            break;
        }
        }
    }
    return dist;
}

/* 0x8005C1DC - apply a hit of `power` to one world item (item/object damage
 * dispatcher).  Returns the remaining health as a float (-1 none, -2 heavy). */

/* --------------------------------------------------------------------------
 * PlayerItemCollision  0x8005D730  size 0x0720 - resolve a player's collision with a
 * live world item.  The outer switch selects the broad item class; individual
 * cases queue pickups, activate generators, apply hazards, or update the
 * per-player mask carried by linked trigger items.
 * ------------------------------------------------------------------------ */

/* --------------------------------------------------------------------------
 * GrabPowerup  0x8005DE50  size 0x0ABC - item-pickup effect state machine
 * Called once per frame from do_players (player.c) for the item a player is
 * currently touching:  GrabPowerup(player, player->special_collision_item).
 * Dispatches on the item info subtype (b->info->item.subtype) and applies the
 * pickup effect (gold / count / potion / milestone / powerup / shard / rune /
 * boss / level), then reparents + re-shows the item's scene node.
 * ------------------------------------------------------------------------ */

      /* .rodata string (absolute)  */
      /* .rodata string (absolute)  */
/* .sdata2 string (sda21)     */
        /* .sdata2 float              */
        /* .sbss                      */
        /* .sbss float                */
       

/* ---- ProcessItems externs ------------------------------------------------- */

/* world_update's original source wrote these as raw literal constants, not
 * named globals: MWCC pooled them in .sdata2 and cached them in callee-saved
 * FPRs across the two item loops (target world_update saves f14-f31), which
 * extern references can never reproduce because calls may clobber globals.
 * Shadow the names with their exact pool values for this function only. */

/* delete a live item and recycle its pool slot */
#define KILL_ITEM(itm)                                                       \
    do {                                                                     \
        if (*(void**)(itm)->atree != NULL) {                                 \
            AtreeDelete((itm)->atree);                                       \
            *(void**)(itm)->atree = NULL;                                    \
        }                                                                    \
        if ((itm)->objgrp.node != NULL) {                                    \
            MBRemoveNode((itm)->objgrp.node, 0);                             \
            (itm)->objgrp.node = NULL;                                       \
        }                                                                    \
        (itm)->active = -1;                                                  \
        {                                                                    \
            s32 slot_ = ((s32)((u8*)(itm) - (u8*)sItems)) / 0xF0;            \
            if (slot_ < gNextItemIdx) {                                      \
                gNextItemIdx = slot_;                                        \
            }                                                                \
        }                                                                    \
    } while (0)

#define WRAP_ANGLE(dst)                                                          do {                                                                             f64 wa_ = (dst);                                                             if (wa_ > 3.141592654) {                                                                 wa_ = wa_ - 6.283185308;                                                      } else if (wa_ <= -3.141592654) {                                                 wa_ = 6.283185308 + wa_;                                                      }                                                                            (dst) = (f32)wa_;                                                        } while (0)

/* gWorldInfo: game/worldinfo.h (WorldInfo, 0x8028CA8C, size 0xA4) */

            /* "Special trigger has no target" */

/* Fire all special triggers of the given class.
 * dont_inline: the target calls FindWobjWanim (0x80055CB8) out of line from
 * here.  That function used to live in another TU's source slice, so nothing
 * could inline it; now that the split map puts it in this file, -inline auto
 * folds it in and this function stops matching (measured 2026-09-04:
 * 100.0000% -> 77.3853% without this bracket). */
#pragma dont_inline on

#pragma dont_inline reset

/* look up an item definition by name (+ type / optional level) and spawn it. */

/* find the MB object for name, retrying with the "L1" then "ROOT" suffix
 * appended (Xbox PDB: ItemFindMBObjectL1, static; inlined on GC). */
static inline s32 ItemFindMBObjectL1(char* name)
{
    s32 object = MBOX_ReallyFindObject(name, -1, -1, -1);

    if (object < 0) {
        strcat(name, "L1");
        object = MBOX_ReallyFindObject(name, -1, -1, -1);
    }
    if (object < 0) {
        strcat(name, "ROOT");
        object = MBOX_ReallyFindObject(name, -1, -1, -1);
    }
    return object;
}

#define ADD_TRANSMITTER(camera, loc)                                      \
    do {                                                                  \
        if (++sNumTriggerCameras > 256) {                                 \
            FatalError(strings + 1220, 0x800000);                         \
        }                                                                 \
        (camera) =                                                        \
            &(runtime)->triggerCameras[sNumTriggerCameras - 1];           \
        (camera)->eye[0] = (loc)->pos[0];                                 \
        (camera)->eye[1] = (loc)->pos[1];                                 \
        (camera)->eye[2] = (loc)->pos[2];                                 \
        (camera)->target[0] = (loc)->pyr[0];                              \
        (camera)->target[1] = (loc)->pyr[1];                              \
        (camera)->target[2] = (loc)->pyr[2];                              \
    } while (0)
#pragma pop

/* ===== auto/text_8005EFAC.c ===== */
#pragma push

static inline s32 fn_8005EFAC_skip(Item *p) {
    s32 skip = 0;

    switch (p->info->type) {
    case 13:
        skip = 1;
        break;
    case 1:
        if (p->data.powerup.container != NULL) {
            skip = 1;
        }
        break;
    case 8:
        if ((p->action != 2 && p->action != 4) || !(p->active & 1)) {
            skip = 1;
        }
        break;
    }
    return skip;
}

Item *ItemCollide(f32 *from, f32 *to, f32 *out, s32 all, f32 radius) {
    f32 best;
    f32 height;
    Item *p;
    Item *result;
    s32 i;
    f32 d;

    best = 100000.0f;
    height = 1.5 * radius;
    result = NULL;
    StartEnemyGrid(to, radius);
    while ((i = NextGridEnemy()) >= 0) {
        p = &sItems[i];
        if (!fn_8005EFAC_skip(p)) {
            d = ItemCollSub(p, from, to, out, radius, height);
            if (d >= 0.0 && d < best) {
                best = d;
                result = p;
                if (!all) {
                    break;
                }
            }
        }
    }
    return result;
}
#pragma pop

/* ===== auto/text_8005EE18.c ===== */
#pragma push
static inline int fn_8005EE18_isZero(Item *o) {
    return o->data.gen.strength ? 0 : 1;
}

int (WeaponCheckItemCollision)(Item *o, int arg) {
    iteminfo *info = o->info;
    iteminfodata *data = &info->item;
    int ret = 0;

    switch (info->type) {
    case -1:
        break;
    case 1:
        if (o->activetime > 0) {
            ret = 0;
        } else if (o->data.powerup.container != NULL) {
            ret = 0;
        } else {
            switch (data->subtype) {
            case 4:
                ret = 1;
                break;
            }
        }
        break;
    case 2:
    case 7:
        ret = 1;
        break;
    case 3:
        if (fn_8005EE18_isZero(o) == 0) {
            ret = 1;
        }
        break;
    case 4:
        ret = 1;
        break;
    case 10:
        switch (data->subtype) {
        case 0x1e:
            break;
        case 0x29:
            if (o->data.obsticle.strength > 0) {
                ret = 1;
            }
            break;
        case 0x34:
            if (arg >= 0 && !(o->active & 1)) {
                AudioRockFall(o->objgrp.worldmat[3]);
                o->active |= 1;
            }
            ret = 0;
            break;
        case 0x28:
        case 0x31:
        case 0x33:
        case 0x35:
            ret = 0;
            break;
        default:
            ret = 1;
            break;
        }
        break;
    case 8:
        if (data->subtype == 5) {
            if (o->action == 1 || o->action == 2) {
                o->daction = 3;
                ret = 1;
            }
        }
        break;
    case 5:
        if (data->subtype == 0x1f) {
            ret = 1;
        }
        break;
    }
    return ret;
}
#pragma pop

/* ===== auto/text_8005ED44.c ===== */
#pragma push

Item *WeaponItemCollide(f32 *arg0, f32 *arg1, f32 *arg2, s32 arg3, s32 arg4, f32 farg0) {
    f32 best;
    Item *p;
    Item *result;
    s32 i;
    f32 d;

    best = 100000.0f;
    result = NULL;
    StartEnemyGrid(arg1, farg0);
    while ((i = NextGridEnemy()) >= 0) {
        p = &sItems[i];
        if (WeaponCheckItemCollision(p, arg4)) {
            d = ItemCollSub(p, arg0, arg1, arg2, farg0, farg0);
            if (d >= 0.0 && d < best) {
                best = d;
                result = p;
                if (!arg3) {
                    break;
                }
            }
        }
    }
    return result;
}
#pragma pop

/* ===== auto/text_8005E90C.c ===== */
#pragma push
static inline u32 fn_8005E90C_rand(u32 arg0, s32 arg1, s32 arg2) {
    u32 ret;

    if (arg1 != 0) {
        ret = ((sItemRandSeed >> 5) + arg0) % arg1;
    } else {
        ret = 0;
    }
    if (arg2 != 0) {
        sItemRandSeed += 0x1B7;
    }
    return ret;
}

static inline s32 fn_8005E90C_indexOf(Item *obj, Item *base) {
    return obj - base;
}

/* a group entry (type -1) keeps its member count in subtype and the member indices from +8 on */
void (OpenChest)(Item *obj, s32 *arg1) {
    iteminfo *def;
    iteminfo *entry;
    Item *child;
    u32 flags;

    def = obj->info;
    if (obj->data.container.index >= 0) {
        entry = &gWorldInfo.iteminfo[obj->data.container.index];
    } else {
        return;
    }
    while (entry->type == -1) {
        obj->data.container.index = (&entry->item.coltype)[fn_8005E90C_rand(fn_8005E90C_indexOf(obj, sItems), entry->item.subtype, 1)];
        entry = &gWorldInfo.iteminfo[obj->data.container.index];
    }
    if (def->item.subtype == 0x30 && entry->type == 1 && entry->item.subtype == 1) {
        flags = 0;
        if (sChestAtree != NULL) {
            if (((atree *)obj->atree)->root != NULL) {
                AtreeDelete(obj->atree);
            }
            flags |= 0x800;
            flags |= def->item.mbflags;
            ((atree *)obj->atree)->root = AtreeInit(sChestAtree, obj->atree, NULL, flags);
            MBNodeSetParent(((atree *)obj->atree)->root->obj, obj->objgrp.node);
        }
        obj->info = sDeathItemInfo;
        obj->data.powerup.value = entry->item.value;
        return;
    }
    if (def->item.subtype == 0x2F) {
        obj->data.powerup.value = entry->item.value;
        return;
    }
    if (def->item.subtype == 0x2C) {
        obj->active |= 0x40;
        AudioTimeBomb();
        return;
    }
    if (entry->type == 1) {
        switch (entry->item.subtype) {
        case 2:
            if (obj->data.container.value > 1) {
                entry = &gWorldInfo.iteminfo[fn_80063928_find(1, 2, "KEYRING")];
            }
            break;
        }
    }
    if (entry->type == 1 && obj->data.container.attatch != NULL) {
        child = fn_80063928_make(entry, NULL);
        MBNodeSetParent(child->objgrp.node, obj->data.container.attatch);
        obj->data.container.contents = child;
        child->data.powerup.container = obj;
        child->opener = arg1 != NULL ? *arg1 : -1;
        MBTreeSetFlags(child->objgrp.node, 8, 0);
        child->objgrp.node->scale[0] = 0.2f;
        child->objgrp.node->scale[1] = 0.2f;
        child->objgrp.node->scale[2] = 0.2f;
    } else {
        child = fn_80063928_make(entry, obj->objgrp.worldmat[0]);
        if (def->item.subtype == 0x2B) {
            child->opener = arg1 != NULL ? *arg1 : -2;
        } else {
            if (entry->type == 1) {
                child->data.powerup.container = obj;
            }
            child->opener = arg1 != NULL ? *arg1 : -1;
        }
    }
    switch (entry->type) {
    case 1:
        switch (entry->item.subtype) {
        case 14:
            child->data.powerup.value = obj->data.container.value;
            break;
        case 2:
            child->data.powerup.value = obj->data.container.value;
            if (child->data.powerup.value < 1) {
                child->data.powerup.value = 1;
            }
            break;
        }
        child->data.powerup.nograb = 0x1E;
        break;
    case 4:
        child->data.enemy.flags |= 1;
        if (child->data.enemy.etype == 0x1E && gWadAtreeHeaders[0x1E] != 0) {
            MBTreeSetFlags(((atree *)child->atree)->root->obj, 2, 0);
            if (obj->data.container.value != 0) {
                child->data.enemy.strength = 2;
                child->data.enemy.ai = sEnemyDefaultAlgorithm[0x1E];
            }
        }
        child->data.enemy.pickup = -1;
        break;
    }
}
#pragma pop

/* ===== auto/text_8005DE50.c ===== */
#pragma push
#pragma push

void GrabPowerup(Player* a, Item* b)
{
    iteminfo* ev;
    iteminfodata* it;
    s32 ret;
    s32 flag;
    u8 unused[8];
    ret = 0;
    if (b == 0)
        return;
    ev = b->info;
    if (ev == 0)
        return;
    if (a != 0)
        goto process_item;
    if (a == 0)
        goto done;
    goto done;
process_item:
    switch ((it = &ev->item)->subtype) {
    case 1: {
        s32 amount = *(s32*)&b->data.raw[4];
        PlayerGiveGold(a->index, amount);
        {
            s32* row = (s32*)a;
            row += a->character * 7;
            row[777] += amount;
        }
        AudioPickupGold(a->index, *(s32*)&b->data.raw[4]);
        add_got_it(a->index, it->subtype, *(s32*)&b->data.raw[4]);
        a->speak_kind = 1;
        if (gCurWorldIdx == 12) {
            if (towerAwardWorldRunes() != 0) {
                s32 h = AudioSecretChar();
                ControllerMessageBox(-1,
                    FindStringMessageListSub_8001FC4C(0, "AllCoins"), 0, h);
                wave_timer_muted = 1;
                wave_time_left = 1.0f;
            }
        } else if (*(s32*)&b->data.raw[4] >= 25) {
            s8 op;
            msgPost(17, a->index, (char*)a->col_pos);
            op = b->opener;
            if (op >= 0 && op != a->index)
                AudioPlayerStolen(op, a->index);
        }
        ret = 1;
        break;
    }
    case 2: {
        if (a->keys + *(s32*)&b->data.raw[4] <= gItemBodyLoMax) {
            s8 op;
            if (gNumType7Items != 0)
                msgPost(8, a->index, (char*)a->col_pos);
            else
                msgPost(2, a->index, (char*)a->col_pos);
            a->keys += *(s32*)&b->data.raw[4];
            op = b->opener;
            if (op >= 0 && op != a->index)
                AudioPlayerStolen(op, a->index);
            AudioKey(a->index);
            add_got_it(a->index, it->subtype, *(s32*)&b->data.raw[4]);
            a->speak_kind = 1;
            ret = 1;
        } else if (a->keys < gItemBodyLoMax) {
            s32 room = gItemBodyLoMax - a->keys;
            if (gNumType7Items != 0)
                msgPost(8, a->index, (char*)a->col_pos);
            else
                msgPost(2, a->index, (char*)a->col_pos);
            a->keys += room;
            *(s32*)&b->data.raw[4] -= room;
            AudioKey(a->index);
            add_got_it(a->index, it->subtype, *(s32*)&b->data.raw[4]);
            a->speak_kind = 1;
        } else {
            msgPost(4, a->index, (char*)a->col_pos);
        }
        break;
    }
    case 4: {
        s32 j;
        s32 r;
        s8 op;
        if (a->numpotions < gItemBodyHiMax) {
            s32 prop = it->properties;
            for (j = 0; j < *(s32*)&b->data.raw[4]; j++) {
                if (a->numpotions >= gItemBodyHiMax)
                    break;
                *(s32*)((u8*)a + a->numpotions * 4 + 13056) = prop;
                a->numpotions++;
            }
            r = msgPost(7, a->index, (char*)a->col_pos);
            if (r < 0)
                r = msgPost(94, a->index, (char*)a->col_pos);
            if (r < 0)
                msgPost(95, a->index, (char*)a->col_pos);
            op = b->opener;
            if (op >= 0 && op != a->index)
                AudioPlayerStolen(op, a->index);
            AudioPickup(a->index);
            add_got_it(a->index, it->subtype, 0);
            a->speak_kind = 1;
            ret = 1;
        } else {
            msgPost(3, a->index, (char*)a->col_pos);
        }
        break;
    }
    case 3: {
        s8 op;
        f32 amt = (f32)*(s32*)&b->data.raw[4];
        if ((a->flags & 0x400) && strcmp(it->desc, "CHICKEN") == 0)
            amt = -100.0f;
        if (amt >= 0.0f) {
            if (heal_player(a, amt) == 0) {
                msgPost(133, a->index, (char*)a->col_pos);
                break;
            }
        } else {
            damage_player(a->index, -amt, 0, 2048, 0);
        }
        if (*(s32*)&b->data.raw[4] >= 100)
            msgPost(15, a->index, (char*)a->col_pos);
        else if (*(s32*)&b->data.raw[4] >= 50)
            msgPost(16, a->index, (char*)a->col_pos);
        else if (*(s32*)&b->data.raw[4] < 0)
            msgPost(28, a->index, (char*)a->col_pos);
        op = b->opener;
        if (op >= 0 && op != a->index)
            AudioPlayerStolen(op, a->index);
        add_got_it(a->index, it->subtype, (s32)amt);
        if (amt < 0.0) {
            a->speak_kind = 3;
            AudioPlayerSeverePain(a->index);
        } else {
            s32 kind = 0;
            a->speak_kind = 1;
            if (strcmp(it->desc, "PINEAPPLE") == 0)
                kind = 3;
            else if (strcmp(it->desc, "APPLE") == 0)
                kind = 1;
            else if (strcmp(it->desc, "BANANA") == 0)
                kind = 2;
            AudioPlayerEatFood(a->index, kind);
        }
        ret = 1;
        break;
    }
    case 5:
    case 6:
    case 7:
    case 8:
    case 9: {
        s32* data;
        s32 snd;
        s32 flags220;
        s32 subtype;
        data = (s32*)&b->data.raw[0];
        flags220 = data[0];
        snd = -1;
        subtype = it->subtype;
        if (subtype == 9 && (flags220 & 0xF000) && (a->flags & 0xF000))
            break;
        PlayerAddPowerup((f32)data[1], *(f32*)&data[2], a,
                         subtype, flags220);
        switch (it->subtype) {
        case 5: {
            s32 lownib = flags220 & 0xF;
            if (flags220 & 0x80000)
                snd = 37;
            else if (flags220 & 0x400000)
                snd = 47;
            else if (flags220 & 0x200000)
                snd = 38;
            else if (flags220 & 0x100000)
                snd = 48;
            else if (flags220 & 0x10000000)
                snd = 86;
            else if (flags220 & 0x20000000)
                snd = 87;
            else if (lownib == 1)
                snd = 40;
            else if (lownib == 2)
                snd = 41;
            else if (lownib == 3)
                snd = 42;
            else if (lownib == 4)
                snd = 43;
            break;
        }
        case 6:
            if (flags220 & 0x100000)
                snd = 54;
            else if (flags220 & 0x10000)
                snd = 35;
            else if (flags220 & 0x80000)
                snd = 49;
            else if (flags220 & 0x20000)
                snd = 52;
            else if (flags220 & 0x200000)
                snd = 91;
            else if (flags220 & 0x400000)
                snd = 92;
            else if (flags220 & 0x2000)
                snd = 132;
            break;
        case 7:
            snd = 32;
            break;
        case 8:
            snd = 33;
            break;
        case 9:
            if (flags220 & 0x4)
                snd = 36;
            else if (flags220 & 0x2)
                snd = 39;
            else if (flags220 & 0x8)
                snd = 51;
            else if (flags220 & 0x1)
                snd = 53;
            else if (flags220 & 0x10)
                snd = 81;
            else if (flags220 & 0x20)
                snd = 82;
            else if (flags220 & 0x40)
                snd = 83;
            else if (flags220 & 0x80)
                snd = 84;
            else if (flags220 & 0x100)
                snd = 88;
            else if (flags220 & 0x200)
                snd = 89;
            else if (flags220 & 0x400)
                snd = 93;
            else if (flags220 & 0x2000)
                snd = 98;
            else if (flags220 & 0x1000)
                snd = 99;
            else if (flags220 & 0x8000)
                snd = 100;
            else if (flags220 & 0x4000)
                snd = 100;
            else if (flags220 & 0x80000)
                snd = 113;
            else if (flags220 & 0x100000)
                snd = 148;
            else if (flags220 & 0x200000)
                snd = 149;
            else if (flags220 & 0x400000)
                snd = 150;
            break;
        }
        if (snd >= 0)
            msgPost(snd, a->index, (char*)a->col_pos);
        AudioPickupSpecial(a->index, it->subtype, flags220);
        add_got_it(a->index, it->subtype, 0);
        a->speak_kind = 1;
        ret = 1;
        break;
    }
    case 10: {
        s32 i;
        s32 mask;
        s32 count;
        if (PlayerHasShard(a->index, ev->item.value) != 0) {
            msgPost(90, a->index, (char*)a->col_pos);
            ret = 0;
            break;
        }
        for (i = 0; i < 4; i++)
            PlayerGiveShard(i, b->info->item.value);
        AudioPickupRune(a->index);
        add_got_it(a->index, it->subtype, *(s32*)&b->data.raw[4]);
        welcome_timer = 300;
        StartGemFX(b->objgrp.worldmat[3], 1024);
        sSpecialItem10 = 0;
        count = 0;
        mask = 0;
        for (i = 0; i < 4; i++) {
            if (gPlayers[i].state != 0)
                mask |= gPlayers[i].shards;
        }
        for (i = 0; i < 13; i++) {
            if (mask & (1 << i))
                count++;
        }
        AudioNumRunesFound(count);
        ret = 1;
        break;
    }
    case 13:
        msgPost(*(s32*)&b->data.raw[4] + 113, a->index, (char*)a->col_pos);
        towerSetRuneNear(a->index, *(s32*)&b->data.raw[4]);
        AudioPickup(a->index);
        add_got_it(a->index, it->subtype, *(s32*)&b->data.raw[4]);
        ret = 1;
        break;
    case 14:
        ControllerMessageBox(1 << a->index, -1, *(s32*)&b->data.raw[4] - 1, -1);
        ret = 1;
        break;
    case 15: {
        s32 amount = *(s32*)&b->data.raw[4];
        ret = 1;
        StartGemFX(b->objgrp.worldmat[3], amount);
        towerAdvanceBossRecord(-1, amount);
        AudioPickup(a->index);
        add_got_it(a->index, it->subtype, amount);
        break;
    }
    case 16:
        towerAdvanceLevelRecord(-1, *(s32*)&b->data.raw[4]);
        AudioPickup(a->index);
        add_got_it(a->index, it->subtype, *(s32*)&b->data.raw[4]);
        ret = 1;
        StartGemFX(b->objgrp.worldmat[3], 256);
        break;
    }
    flag = ((s8)b->opener == -1) ? 8 : 15;
    if (ret != 0) {
        if (flag < 0)
            b->activetime = 16;
        else
            b->activetime = flag;
        b->active |= 0x100;
        if (*(void**)&b->data.raw[0xC] != 0) {
            if (*(void**)((u8*)b->objgrp.node + 116) != sItemsRootNode) {
                MBNodeSetParent(b->objgrp.node, sItemsRootNode);
                UpdateObjWorldMat(&b->objgrp);
            }
            {
                Item* other = *(Item**)&b->data.raw[0xC];
                if (flag < 0)
                    other->activetime = 16;
                else
                    other->activetime = flag;
                other->active |= 0x100;
            }
        }
    }
done:
    ;
}
#pragma pop
#pragma pop

/* ===== auto/text_8005D730.c ===== */
#pragma push

static inline s32 fn_8005D730_check(Player *w) {
    if (w->keys > 0) {
        w->keys--;
        return -1;
    }
    if (gGameOptions.unlimited & 1) {
        return -1;
    }
    return 0;
}

static inline s32 fn_8005D730_isClear(s8 v) {
    return v ? 0 : 1;
}

static inline s32 fn_8005D730_not(s32 v) {
    return v ? 0 : 1;
}

s32 PlayerItemCollision(Player *w, Item *obj) {
    s32 result = 0;
    iteminfo *cmd = obj->info;
    iteminfodata *info = &cmd->item;
    f32 center[3];
    f32 pos[3];
    u8 unused[0x20];
    f32 d[3];

    GetPlayerPos(w->index, center);
    pos[0] = obj->objgrp.coll_pos[0];
    pos[1] = obj->objgrp.coll_pos[1];
    pos[2] = obj->objgrp.coll_pos[2];

    switch (cmd->type) {
    case 1:
        if (obj->data.powerup.nograb <= 0 && w->speech_req == NULL) {
            w->speech_req = (s32 *)obj;
        }
        break;
    case 2: {
        s32 state = (u8)obj->action;
        result = 1;
        if (state == 2) {
            if (cmd->item.subtype == 0x2F) {
                int n = obj->data.powerup.value;

                if (n >= 0x19) {
                    msgPost(0x11, w->index, w->col_pos);
                }
                PlayerGiveGold(w->index, n);
                AudioPickup(w->index);
                add_got_it(w->index, 1, n);
                obj->activetime = 8;
                obj->active |= 0x100;
                w->save.stats[w->character].gold_found += n;
            } else if (obj->data.container.contents != NULL) {
                result = 0;
                if (w->speech_req == NULL) {
                    w->speech_req = (s32 *)obj->data.container.contents;
                }
            }
        } else if ((obj->active & 0x10) && obj->action == 0 && !(obj->active & 1)) {
            if (fn_8005D730_check(w)) {
                AudioOpenChest(pos);
                obj->active |= 1;
                obj->opener = w->index;
                if (obj->data.container.index >= 0) {
                    OpenChest(obj, &w->index);
                }
            } else if (msgPost(2, w->index, w->col_pos) == 0 && info->subtype == 0x30) {
                msgPost(0x17, w->index, w->col_pos);
            }
        }
        break;
    }
    case 3:
        result = fn_8005D730_not(fn_8005D730_isClear(obj->data.gen.strength));
        break;
    case 4:
        if (obj->data.enemy.rad >= 0.0) {
            obj->data.enemy.flags |= 1;
        }
        if (fqdist(pos[0] - center[0], pos[2] - center[2]) <= info->radius) {
            result = 1;
        } else {
            result = 0;
        }
        break;
    case 7:
        if (obj->action == 0 && !(obj->active & 1)) {
            if ((center[0] - w->prev_pos[0]) * (pos[0] - center[0]) + (center[2] - w->prev_pos[2]) * (pos[2] - center[2]) < 0.0f) {
                result = 1;
            } else if (fn_8005D730_check(w)) {
                obj->active |= 1;
                AudioDoor(pos, info->subtype);
            } else {
                msgPost(1, w->index, obj->objgrp.worldmat[3]);
                result = 1;
            }
        } else {
            result = 1;
        }
        break;
    case 8:
        if (!(w->flags & 1) && gGameTime >= w->fxhittime) {
            int type = info->subtype;
            s32 mode = 2;
            s32 flags = cmd->item.properties | 0x80;
            f32 damage = obj->data.trap.damage;

            if (type == 0 || type == 3 || type == 4) {
                mode = 3;
            }
            if (flags & 0x30) {
                d[0] = -1.0 * obj->objgrp.worldmat[2][0];
                d[1] = -1.0 * obj->objgrp.worldmat[2][1];
                d[2] = -1.0 * obj->objgrp.worldmat[2][2];
                damage_player(w->index, damage, mode, flags, d);
            } else {
                damage_player(w->index, damage, mode, flags, NULL);
            }
            if (gCurWorldIdx == 3 && type == 1 && strcmp(cmd->item.desc, "FLAMEH") == 0) {
                type = 6;
            }
            AudioDamageTile(center, type);
            w->fxhittime = 0.0333333333 * (obj->activetime + 1) + gGameTime;
            msgPost(0x15, w->index, w->col_pos);
        }
        break;
    case 9:
        result = 2;
        obj->data.exit.onexit |= 1 << w->index;
        break;
    case 10:
        switch (info->subtype) {
        case 0x31:
            if (!(obj->active & 1)) {
                AudioLeafFall(obj->objgrp.worldmat[3]);
                obj->active |= 1;
            }
            break;
        case 0x28:
        case 0x35:
            if (!(obj->active & 1)) {
                AudioRockFall(obj->objgrp.worldmat[3]);
                obj->active |= 1;
            }
            break;
        case 0x29:
            if (obj->data.obsticle.strength > 0) {
                result = 1;
            }
            break;
        case 0x33:
        case 0x34:
            break;
        default:
            result = 1;
            break;
        }
        break;
    case 12:
        if (obj->info->item.subtype == 2 && !(obj->active & 1)) {
            obj->active |= 1;
        }
        break;
    case 11:
        result = 2;
        break;
    case 5: {
        Item *p;

        if (obj->data.trigger.flags & 0x100) {
            if (obj->data.trigger.target != NULL && w->floor_wobj != obj->data.trigger.target) {
                s32 found = 0;
                s32 i = obj->data.trigger.target->childidx;
                while (i >= 0) {
                    WorldObj *n = &gWorldInfo.wobjs[i];
                    if (n == w->floor_wobj) {
                        found = 1;
                        break;
                    }
                    i = n->nextidx;
                }
                if (!found) {
                    result = 0;
                    break;
                }
            }
            if (obj->playermask == 0 && num_joined_players > 1 && (obj->data.trigger.flags & 0x400)) {
                msgPost(0x7E, w->index, w->col_pos);
            }
        } else {
            if (obj->playermask == 0 && num_joined_players > 1 && (obj->data.trigger.flags & 0x400)) {
                msgPost(0x7F, w->index, w->col_pos);
            }
        }
        if (obj->data.trigger.flags & 0x40) {
            obj->playermask |= 1 << w->index;
        } else {
            for (p = obj; p != NULL; p = p->data.trigger.next) {
                p->playermask |= 1 << w->index;
            }
        }
        if (gCurWorldIdx == 0xD) {
            int kind = (u8)obj->data.trigger.id;

            if (kind == 0xF0) {
                if (obj->playermask & 0xF) {
                    if (!(obj->playermask & 0x10) && SumnerAnimate(w->index)) {
                        obj->playermask |= 0x10;
                    }
                } else {
                    obj->playermask = 0;
                }
            }
        }
        break;
    }
    }
    return result;
}
#pragma pop

/* ===== auto/text_8005D5C8.c ===== */
#pragma push
s32 CritterColItem(Critter *arg0, Item *arg1) {
    iteminfo *msg;
    s32 ret;
    iteminfodata *data;
    s16 type;

    msg = arg1->info;
    ret = 1;
    data = &msg->item;
    type = arg0->hdr->desc->etype;
    switch (msg->type) {
    case 1:
        ret = 0;
        break;
    case 10:
        switch (data->subtype) {
        case 40:
        case 49:
        case 51:
        case 52:
        case 53:
            ret = 0;
            break;
        case 41:
            if (arg1->data.obsticle.strength > 0) {
                ret = 1;
            }
            break;
        case 43:
        case 44:
        case 45:
            if (type == 3 || type == 7) {
                ret = 3;
            } else {
                ret = 1;
            }
            break;
        default:
            ret = 1;
            break;
        }
        break;
    case 2:
        ret = 1;
        if (data->subtype == 0x2B) {
            if (type == 3 || type == 7) {
                ret = 3;
            }
        } else {
            if (type == 3 || type == 7) {
                ret = 2;
            }
        }
        break;
    case 3:
        ret = ((arg1->data.gen.strength ? 0 : 1) ? 0 : 1);
        if (msg->item.height <= 3.0) {
            if (type == 3 || type == 7) {
                ret = 3;
            } else {
                ret = 0;
            }
        }
        break;
    case 8:
        ret = 0;
        break;
    case 5:
    case 9:
    case 11:
    case 12:
        ret = 0;
        break;
    }
    return ret;
}
#pragma pop

/* ===== auto/text_8005D3D8.c ===== */
#pragma push

s32 EnemyItemCollision(s32 arg0, Item *arg1) {
    iteminfo *msg;
    s32 ret;
    iteminfodata *data;
    Enemy *q;

    msg = arg1->info;
    data = &msg->item;
    if (arg0 >= 0) {
        q = &gEnemies[arg0];
    } else {
        q = NULL;
    }
    ret = 1;
    switch (msg->type) {
    case 1:
        ret = 0;
        break;
    case 10:
        switch (data->subtype) {
        case 40:
        case 49:
        case 51:
        case 52:
        case 53:
            ret = 0;
            break;
        case 41:
            if (arg1->data.obsticle.strength > 0) {
                ret = 1;
            }
            break;
        default:
            ret = 1;
            break;
        }
        break;
    case 2:
        if (q != NULL) {
            if (q->type == 0x1D || q->type == 0x20) {
                ret = 0;
            }
        }
        break;
    case 3:
        if (q != NULL) {
            ret = ((arg1->data.gen.strength ? 0 : 1) ? 0 : 1);
            if (arg1->data.gen.etype == 0x11) {
                ret = 0;
            }
            if (q->type == 0x1D || q->type == 0x20) {
                if (msg->item.height <= 3.0) {
                    ret = 0;
                }
            }
        }
        break;
    case 8:
        if (q != NULL) {
            if (q->type == 0x1E || q->type == 0x1D || q->type == 0x20) {
                ret = 0;
            } else if (q->type == 3 || q->type == 0) {
                if (arg1->action == 2 || arg1->action == 4) {
                    damage_enemy(q, *(f32 *)arg1->data.raw, -1, 0, (s32)q->objgrp.attn_pos, 0, 2);
                }
                ret = 0;
            }
        }
        break;
    case 5:
    case 9:
    case 11:
    case 12:
        ret = 0;
        break;
    }
    return ret;
}
#pragma pop

/* ===== auto/text_8005D20C.c ===== */
#pragma push
s32 DoEnemyItemCollide(s32 arg0, f32 *arg1, f32 *arg2, s32 arg3) {
    Enemy *p = &gEnemies[arg0];
    Item *target = NULL;
    s32 result = 0;
    f32 range = 0.5 * p->rad;
    f32 dist;

    if (arg3 == 0 && p->coll_ip != NULL) {
        target = ItemCollSub(p->coll_ip, arg1, arg2, 0, range, 1.5 * range) >= 0.0 ? p->coll_ip : NULL;
    } else {
        if (arg3 != 0) {
            p->skip_itemcol -= gFrameTicks;
        }
        if (p->skip_itemcol <= 0) {
            target = find_closest_item(arg2, range, 0, NULL, &dist);
            dist -= range;
            if (dist > 0.0f) {
                f64 t = dist * (0.5 * p->atts.invspeed);
                s32 n = t;
                p->skip_itemcol = (s32)t < 30 ? n : 30;
            }
            if (target != NULL) {
                target = ItemCollSub(target, arg1, arg2, 0, range, 1.5 * range) >= 0.0 ? target : NULL;
            }
        }
    }
    if (target != NULL) {
        result = EnemyItemCollision(arg0, target);
    }
    if (result != 0) {
        p->coll_ip = target;
    } else {
        p->coll_ip = NULL;
    }
    return result;
}
#pragma pop

/* ===== auto/text_8005D0C4.c ===== */
#pragma push

static inline f32 fabsf_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

s32 (EnemyPickupItem)(s32 type, f32 *pos) {
    f32 lim;
    f32 dy;
    f32 best = 2.0f;
    s32 result = -1;
    s32 i;
    Item *p;
    f32 v[3];
    f32 d;
    f32 ady;

    if (type != 0x21 && type != 0x20 && type != 0x1D) {
        return -1;
    }
    StartEnemyGrid(pos, -1.0f);
    lim = 3.0f;
    while ((i = NextGridEnemy()) >= 0) {
        p = &sItems[i];
        if (p->active != -1 && !(p->active & 0x8100) &&
            p->minoff == 0 && p->info->type == 1) {
            v[0] = p->objgrp.worldmat[3][0] - pos[0];
            v[2] = p->objgrp.worldmat[3][2] - pos[2];
            dy = p->objgrp.worldmat[3][1] - pos[1];
            d = fqdist(v[0], v[2]);
            if (d < best) {
                ady = fabsf_inline(dy);
                if (ady < lim) {
                    best = d;
                    result = i;
                }
            }
        }
    }
    if (result >= 0) {
        sItems[result].minoff = 10;
        MBTreeSetFlags(sItems[result].objgrp.node, 2, 0);
    }
    return result;
}
#pragma pop

/* ===== auto/text_8005D04C.c ===== */
#pragma push

void DoEnemyPickupItems(void) {
    s32 i;
    Item *p;

    for (i = 0; i < sNumItems; i++) {
        p = &sItems[i];
        if (p->info != NULL && p->info->type == 4) {
            p->data.enemy.pickup = (s16)EnemyPickupItem(p->data.enemy.etype, p->objgrp.worldmat[3]);
        }
    }
}
#pragma pop

/* ===== auto/text_8005C1DC.c ===== */
#pragma push

static inline void SetAnim8005C1DC(Item *o, s32 h) {
    if (((atree *)o->atree)->root != NULL) {
        AtreeDelete(o->atree);
    }
    ((atree *)o->atree)->root = AtreeInit(h, o->atree, 0, 0x800);
    MBNodeSetParent(((atree *)o->atree)->root->obj, o->objgrp.node);
}

static inline void PlayAnim8005C1DC(Item *o, void *bank, char *name) {
    s32 anim = (s32)AtreeMatch(bank, name, 1);

    SetAnim8005C1DC(o, anim);
}

static inline void Free8005C1DC(Item *o) {
    if (((atree *)o->atree)->root != NULL) {
        AtreeDelete(o->atree);
        ((atree *)o->atree)->root = NULL;
    }
    if (o->objgrp.node != NULL) {
        MBRemoveNode(o->objgrp.node, 0);
        o->objgrp.node = NULL;
    }
    o->active = -1;
    {
        s32 idx = o - sItems;

        if (idx < gNextItemIdx) {
            gNextItemIdx = idx;
        }
    }
}

static inline void Remove8005C1DC(Item *o) {
    if (o->info->type == 1 && o->data.powerup.container != NULL) {
        DeleteItem(o->data.powerup.container, 0);
    }
    if (o->info->type == 2 && o->data.container.contents != NULL) {
        DeleteItem(o->data.container.contents, 0);
    }
    if (((atree *)o->atree)->root != NULL) {
        AtreeDelete(o->atree);
        ((atree *)o->atree)->root = NULL;
    }
    if (o->objgrp.node != NULL) {
        MBRemoveNode(o->objgrp.node, 0);
        o->objgrp.node = NULL;
    }
    o->active = -1;
    {
        s32 idx = o - sItems;

        if (idx < gNextItemIdx) {
            gNextItemIdx = idx;
        }
    }
}

static inline iteminfo *GetDef8005C1DC(s16 idx) {
    iteminfo *def = NULL;

    if (idx >= 0) {
        def = &gWorldInfo.iteminfo[idx];
    }
    return def;
}

static inline s32 FindDef8005C1DC(char *name, s32 sub) {
    iteminfo *d = gWorldInfo.iteminfo;
    s32 i;

    for (i = 0; i < gWorldInfo.niteminfos; i++, d++) {
        iteminfodata *s = &d->item;
        if (strcmp(name, s->desc) == 0 && d->type == 1 && s->subtype == sub) {
            return i;
        }
    }
    return -1;
}

static inline s32 IsZero8005C1DC(s32 v) {
    return v == 0 ? 1 : 0;
}

static inline s32 Damage8005C1DC(Item *o, f32 d) {
    o->health -= Round(d);
    if (o->health < 0) {
        o->health = 0;
    }
    return o->health == 0 ? 1 : 0;
}

static inline s32 LookupModel8005C1DC(char *buf, s32 *out) {
    s32 n = MBOX_ReallyFindObject(buf, -1, -1, -1);

    if (n < 0) {
        strcat(buf, "L1");
        n = MBOX_ReallyFindObject(buf, -1, -1, -1);
    }
    if (n < 0) {
        strcat(buf, "ROOT");
        n = MBOX_ReallyFindObject(buf, -1, -1, -1);
    }
    *out = n;
    return n < 0;
}

static inline void SetModel8005C1DC(Item *o, s32 n) {
    if (n < 0) {
        if (((atree *)o->atree)->root != NULL) {
            AtreeDelete(o->atree);
            ((atree *)o->atree)->root = NULL;
        }
        if (o->objgrp.node != NULL) {
            MBRemoveNode(o->objgrp.node, 0);
            o->objgrp.node = NULL;
        }
        o->active = -1;
        {
            s32 idx = o - sItems;

            if (idx < gNextItemIdx) {
                gNextItemIdx = idx;
            }
        }
    } else {
        MBSetObject(o->objgrp.node, n);
    }
}

f32 (DamageItem)(Item *o, f32 d, u32 flags, s32 idx) {
    s32 nodmg;
    s32 broke = 0;
    s32 hp;
    iteminfodata *s = &o->info->item;
    char buf[0x24];
    f32 pos[3];
    s32 show;

    if (o->info->type == 3 && idx >= 0) {
        f32 t = gCurLevel->plevel;

        if (t > 0.0f) {
            f32 k = 1.0f;
            s32 level = gPlayers[idx].level;
            f32 lv = level;

            if (level < t) {
                k = 1.0 - 0.01 * (t - lv);
            } else if (lv > t) {
                k = 1.0 + 0.1 * (lv - t);
            }
            d *= k;
            if (d < 1.0) {
                d = 1.0f;
            }
        }
    }

    nodmg = flags & 0x800;
    if (nodmg) {
        if (d <= 2.0f) {
            hp = -1;
        } else {
            hp = -2;
        }
        d = 0.0f;
        show = 0;
    } else {
        if (o->armor >= 0) {
            d -= o->armor;
            if (d <= 0.0f) {
                d = 1.0f;
            }
            broke = Damage8005C1DC(o, d);
        }
        if (o->armor == -1) {
            hp = -1;
            show = 0;
        } else {
            show = 1;
            hp = (f32)o->health;
        }
    }

    pos[0] = o->objgrp.coll_pos[0];
    pos[1] = o->objgrp.coll_pos[1];
    pos[2] = o->objgrp.coll_pos[2];
    pos[1] += 2.0;

    switch (o->info->type) {
    case 1:
        switch (s->subtype) {
        case 4:
            if (hp == 0) {
                start_magic(0.8f, -1, o->objgrp.attn_pos, o->info->item.properties, 0);
                Remove8005C1DC(o);
            }
            break;
        case 3:
            if (hp == -2) {
                if (o->health == 2) {
                    PlayAnim8005C1DC(o, sPowerupsBuf, "BADMEAT");
                    o->data.powerup.value = -100;
                } else {
                    PlayAnim8005C1DC(o, sPowerupsBuf, "GAPPLE");
                    o->data.powerup.value = -50;
                }
                broke = 1;
                msgPost(0x88, -1, 0);
            }
        default:
            if ((flags & 0x400) && d >= 5.0f) {
                StartFXMat(0x20, o->objgrp.worldmat[0]);
                StartFXMat(0x21, o->objgrp.worldmat[0]);
                MBOX_NewObject("ITEMEXP0", o->objgrp.node, o->objgrp.node->parent, 0x80800);
                Remove8005C1DC(o);
                msgPost(0x87, -1, 0);
            }
            break;
        case 1:
            if ((flags & 0x400) && d >= 5.0f) {
                StartFXMat(0x20, o->objgrp.worldmat[0]);
                StartFXMat(0x21, o->objgrp.worldmat[0]);
                PlayAnim8005C1DC(o, sPowerupsBuf, "TREAS_JUNK");
                o->data.powerup.value = 10;
            }
            break;
        case 2:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
        case 16:
            break;
        }
        break;
    case 2: {
        iteminfo *def = GetDef8005C1DC(o->data.container.index);

        if (def != NULL && (flags & 0x200) && EnemyDescType(def->item.desc) == 0x1E && s->subtype != 0x2B) {
            s->subtype = 1;
            o->data.container.index = (s16)FindDef8005C1DC("APPLE", 3);
            AudioPlayEvt101(pos);
            show = 1;
            o->data.container.timer = (s32)(3.0f * d);
        } else if (broke && (o->active & 0x200)) {
            if (!(o->active & 1)) {
                o->active |= 1;
                OpenChest(o, NULL);
                if (s->subtype == 0x2B) {
                    AudioWoodBarrel(pos);
                    msgPost(0x1B, -1, pos);
                }
            }
        } else if ((flags & 0x400) && d >= 5.0f) {
            if (s->subtype == 0x2C) {
                o->action = o->daction = 2;
                o->active |= 1;
                OpenChest(o, NULL);
            } else {
                if (def != NULL && EnemyDescType(def->item.desc) == 0x1E) {
                    OpenChest(o, NULL);
                }
                StartFXMat(0x1F, o->objgrp.worldmat[0]);
                StartFXMat(0x21, o->objgrp.worldmat[0]);
                if (s->subtype == 0x30) {
                    MBOX_NewObject("CHESTSEXP0", o->objgrp.node, o->objgrp.node->parent, 0x80800);
                } else {
                    MBOX_NewObject("CHESTGEXP0", o->objgrp.node, o->objgrp.node->parent, 0x80800);
                }
                Remove8005C1DC(o);
            }
        }
        break;
    }
    case 3: {
        s32 level;
        s32 max = o->info->item.hitpoints * gCurLevel->gen_health;
        s16 *pdc = &o->data.gen.etype;

        if (hp >= 0) {
            if (broke) {
                level = 0;
            } else if (o->health <= max) {
                level = 1;
            } else if (o->health <= max * 2) {
                level = 2;
            } else {
                level = 3;
            }
            if (level != o->data.gen.strength) {
                s32 anim;

                o->data.gen.strength = level;
                if (level == 0) {
                    o->armor = -1;
                } else {
                    o->data.gen.maxenemies *= 2;
                }
                if (o->data.gen.ai == 0x1C || o->data.gen.ai == 0x1D) {
                    o->data.gen.ai = 0;
                }
                if ((o->data.gen.ai & 0xFF) == 0x1E) {
                    o->data.gen.ai = 0;
                }
                if (stricmp(buf, "BOSSGEN") != 0) {
                    if (o->data.gen.etype < -1) {
                        sprintf(buf, "GEN_SPECIAL%d", o->data.gen.strength);
                    } else {
                        sprintf(buf, "GEN_%s%d", EnemyTypePrefix(o->data.gen.etype), o->data.gen.strength);
                    }
                }
                anim = (s32)AtreeMatchAnyHeader(buf, 1);
                if (anim != 0) {
                    SetAnim8005C1DC(o, anim);
                } else {
                    s32 n;

                    if (LookupModel8005C1DC(buf, &n)) {
                        Free8005C1DC(o);
                    } else {
                        MBSetObject(o->objgrp.node, n);
                    }
                }
                if (level == 0) {
                    o->active &= ~1;
                    o->armor = -1;
                }
                if (level == 0) {
                    StartGenHitFx(o->objgrp.worldmat[0], *pdc, 1);
                } else {
                    StartGenHitFx(o->objgrp.worldmat[0], *pdc, 0);
                }
            }
            if (level == 0) {
                s32 i;

                AudioGeneratorDies(pos, *pdc);
                for (i = 0; i < gNumEnemies; i++) {
                    if (o == gEnemies[i].generator) {
                        gEnemies[i].generator = NULL;
                    }
                }
            } else {
                AudioGeneratorDamaged(pos, *pdc);
            }
        }
        break;
    }
    case 10:
        if (hp >= 0) {
            if (show && !broke && o->info->item.subtype != 0x29) {
                o->data.obsticle.flash = 1;
            }
            switch (o->info->item.subtype) {
            case 0x2B:
            default:
                if (broke) {
                    o->active |= 1;
                    AudioWoodBarrel(pos);
                    broke = 0;
                } else {
                    AudioWeaponHitBarrel(pos);
                }
                break;
            case 0x2C:
                if (broke) {
                    f32 time = 30.0 * gCurLevel->trap_damage;

                    o->active |= 1;
                    StartExplosion(o->objgrp.worldmat[0], 0x18, time);
                    AudioBarrelExplode(pos);
                    MBOX_NewObject("BAREXP0", o->objgrp.node, o->objgrp.node->parent, 0x80800);
                    show = 0;
                    hp = -2;
                    broke = 0;
                } else {
                    AudioWeaponHitBarrel(pos);
                }
                break;
            case 0x2D:
                if (broke) {
                    f32 time = 10.0 * gCurLevel->trap_damage;

                    o->active |= 1;
                    StartExplosion(o->objgrp.worldmat[0], 0x19, time);
                    AudioPoisonBarrel(pos);
                    MBOX_NewObject("BARPOI0", o->objgrp.node, o->objgrp.node->parent, 0x80800);
                    show = 0;
                    hp = -2;
                    broke = 0;
                } else {
                    AudioWeaponHitBarrel(pos);
                }
                break;
            case 0x2A:
                AudioExplodeWall(pos, o->health);
                break;
            case 0x29:
                if (o->data.obsticle.strength >= 0) {
                    AddItemWobj(o);
                    broke = 0;
                }
                break;
            }
            if (broke) {
                Free8005C1DC(o);
            }
        }
        break;
    case 4:
        o->data.enemy.flags |= 1;
        break;
    case 5:
        if (!nodmg) {
            if (o->info->item.subtype == 0x1F) {
                Item *p;

                hp = 1;
                for (p = o; p != NULL; p = p->data.trigger.next) {
                    p->playermask |= 0xF;
                }
            }
        }
        break;
    }

    if (show) {
        s32 n = AddItemHitCol(pos, flags, broke);

        if (n >= 0) {
            MBTreeSetZsortAdd(Effects[n].node, -64.0f * s->radius, 1);
        }
    }
    return hp;
}
#pragma pop

/* ===== auto/text_8005BA1C.c ===== */
#pragma push

static inline void SetAnim(Item *o, s32 h) {
    if (((atree *)o->atree)->root != NULL) {
        AtreeDelete(o->atree);
    }
    ((atree *)o->atree)->root = AtreeInit(h, o->atree, 0, 0x800);
    MBNodeSetParent(((atree *)o->atree)->root->obj, o->objgrp.node);
}

static inline void PlayAnim(Item *o, void *bank, char *name) {
    s32 anim = (s32)AtreeMatch(bank, name, 1);

    SetAnim(o, anim);
}

static inline void ClearAnim(Item *o) {
    if (((atree *)o->atree)->root != NULL) {
        AtreeDelete(o->atree);
        ((atree *)o->atree)->root = NULL;
    }
    if (o->objgrp.node != NULL) {
        MBRemoveNode(o->objgrp.node, 0);
        o->objgrp.node = NULL;
    }
}

static inline void RestoreObj(Item *o, s32 anim) {
    SetAnim(o, anim);
    o->action = 0;
    o->daction = 0;
    o->active = 0;
}

static inline iteminfodata *GetInfoData(iteminfo *info) {
    return &info->item;
}

static inline s32 GetPhase(Player *c) {
    return c->char_type & 3;
}

static inline iteminfo *GetInfo(Item *o) {
    return o->info;
}

static inline s32 ObjIndex(Item *o) {
    return o - sItems;
}

static inline void RemoveObj(Item *o) {
    s32 idx;

    ClearAnim(o);
    o->active = -1;
    idx = ObjIndex(o);
    if (idx < gNextItemIdx) {
        gNextItemIdx = idx;
    }
}

static inline iteminfo *GetDef(s32 idx) {
    return &gWorldInfo.iteminfo[idx];
}

static inline s32 FindDef(char *name, s32 sub) {
    iteminfo *d = gWorldInfo.iteminfo;
    s32 i;

    for (i = 0; i < gWorldInfo.niteminfos; i++, d++) {
        iteminfodata *s = &d->item;
        if (strcmp(name, s->desc) == 0 && d->type == 1 && s->subtype == sub) {
            return i;
        }
    }
    return -1;
}

void HealItem(Item *o, Player *c) {
    s32 a = -1;
    s32 b = -1;
    iteminfo *info = GetInfo(o);
    s32 type = info->type;
    iteminfodata *s = GetInfoData(info);
    s32 cnt = c->level;
    s32 m = GetPhase(c);

    switch (type) {
    case 1:
        switch (s->subtype) {
        case 3:
            if (m == 2) {
                if (o->data.powerup.value <= -100) {
                    if (cnt >= 50) {
                        PlayAnim(o, sPowerupsBuf, "CHICKEN");
                        o->data.powerup.value = 100;
                        a = 0x2F;
                        b = 0x90;
                    }
                } else if (o->data.powerup.value < 0) {
                    if (cnt >= 25) {
                        PlayAnim(o, sPowerupsBuf, "APPLE");
                        o->data.powerup.value = 50;
                        a = 0x2F;
                        b = 0x8F;
                    }
                }
            }
            break;
        case 1:
            if (m == 0) {
                if (o->data.powerup.value <= 10) {
                    if (cnt >= 50) {
                        PlayAnim(o, sPowerupsBuf, "TREAS_GOLD");
                        o->data.powerup.value = 200;
                        a = 0x30;
                        b = 0x8C;
                    } else if (cnt >= 25) {
                        PlayAnim(o, sPowerupsBuf, "TREAS_SILVER");
                        o->data.powerup.value = 100;
                        a = 0x30;
                        b = 0x8B;
                    }
                }
            }
            break;
        case 2:
            break;
        }
        break;
    case 2:
        if (o->data.container.index >= 0) {
            iteminfo *e = GetDef(o->data.container.index);

            switch (e->type) {
            case 1:
                switch (e->item.subtype) {
                case 3:
                    if (o->action <= 0 && m == 2) {
                        if (e->item.value <= -100) {
                            if (cnt >= 50) {
                                o->data.container.index = (s16)FindDef("CHICKEN", 3);
                                a = 0x2F;
                                b = 0x90;
                            }
                        } else if (e->item.value < 0) {
                            if (cnt >= 25) {
                                o->data.container.index = (s16)FindDef("APPLE", 3);
                                a = 0x2F;
                                b = 0x8F;
                            }
                        }
                    }
                    break;
                case 1:
                    if (m == 0) {
                        if (e->item.value <= 10) {
                            if (cnt >= 50) {
                                if (s->subtype != 0x2B) {
                                    PlayAnim(o, sGoodWizObj, "CHESTG3");
                                }
                                o->data.container.value = 200;
                                if (o->action == 0) {
                                    o->data.container.value = 200;
                                    o->data.container.index = (s16)FindDef("TREAS_GOLD", 1);
                                } else {
                                    o->data.powerup.value = 200;
                                }
                                a = 0x30;
                                b = 0x8C;
                            } else if (cnt >= 25) {
                                if (s->subtype != 0x2B) {
                                    PlayAnim(o, sGoodWizObj, "CHESTG1");
                                }
                                if (o->action == 0) {
                                    o->data.container.value = 100;
                                    o->data.container.index = (s16)FindDef("TREAS_SILVER", 1);
                                } else {
                                    o->data.powerup.value = 100;
                                }
                                a = 0x30;
                                b = 0x8B;
                            }
                        }
                    }
                    break;
                case 2:
                    break;
                }
                break;
            }
        }
        break;
    case 10:
        switch (s->subtype) {
        case 0x29:
        case 0x2B:
            break;
        case 0x2A:
        default:
            if (m == 3) {
                if (cnt >= 50) {
                    DamageItem(o, 9999.0f, 0, c->index);
                    b = 0x92;
                } else {
                    o->data.obsticle.flash = 4;
                    b = 0x91;
                }
            }
            break;
        }
        break;
    case 8:
        if (m == 1) {
            if (cnt >= 50) {
                if (o->active != 0) {
                    s32 r;

                    sprintf(tbuf, "%s_D", info->item.desc);
                    r = (s32)AtreeMatchAnyHeader(tbuf, 0);
                    if (r != 0) {
                        RestoreObj(o, r);
                    } else {
                        RemoveObj(o);
                    }
                    b = 0x8E;
                    a = 0x31;
                }
            } else {
                if (o->activetime < 0x21C) {
                    a = 0x31;
                }
                o->action = 0;
                o->daction = 0;
                o->activetime = 0x258;
                AnimateATree(o->atree, o->daction, 3);
                b = 0x8D;
            }
        }
        break;
    }
    if (a >= 0) {
        StartHealFx(&o->objgrp, a);
    }
    if (b >= 0) {
        msgPost(b, c->index, c->pos);
    }
}
#pragma pop

/* ===== auto/text_8005B988.c ===== */
#pragma push

void do_items(void) {
    s32 i;

    if ((gGameBusy | gGameplayPauseTimer) == 0) {
        ProcessItems();
        if (sGoodWizObj != NULL) {
            DoTexMods(sGoodWizObj);
        }
        if (sItemFile1Buf != NULL) {
            DoTexMods(sItemFile1Buf);
        }
        if (sWeaponsBuf != NULL) {
            DoTexMods(sWeaponsBuf);
        }
        if (sPowerupsBuf != NULL) {
            DoTexMods(sPowerupsBuf);
        }
        for (i = 0; i < 4; i++) {
            SetupPlayerTexMods(i);
        }
        DoSpecialTexmods();
    }
}
#pragma pop

/* ===== auto/text_8005B8FC.c ===== */
#pragma push

s32 player_collis_exit(Player *arg0) {
    s32 ret;
    Item *obj;
    iteminfo *info;

    ret = 0;
    if (level_exit_code != 0) {
        ret = -1;
    }
    obj = arg0->special_collision_item;
    if (obj != NULL) {
        info = obj->info;
        if (info->type == 9 && info->item.subtype != 0x32) {
            ret = obj->data.exit.wave;
        }
    }
    if ((gGameMode & 0x8000) && ret != 0) {
        msgPost(0x61, arg0->index, arg0->col_pos);
    }
    return ret;
}
#pragma pop

/* ===== auto/text_8005B8B0.c ===== */
#pragma push
Item *player_collis_trans(Player *arg0) {
    Item *t = arg0->special_collision_item;
    Item *dest = NULL;

    if (t != NULL && t->info->type == 0xB) {
        dest = t->data.trans.dest;
        if (dest->active == -1 || dest->minoff != 0 || !(dest->active & 0x4000)) {
            return NULL;
        }
    }
    return dest;
}
#pragma pop

/* ===== auto/text_8005B5B8.c ===== */
#pragma push

void HideExits(void) {
    s32 mask[14];
    char name[32];
    u8 buf[64];
    s32 i;
    s32 j;
    Player *p;
    Item *obj;
    s32 lo;
    s32 k;
    s32 hi;
    s32 doit;
    s32 val;
    WorldObj *res;

    for (i = 0; i < 14; i++) {
        mask[i] = 0;
    }
    for (j = 0; j < 4; j++) {
        p = &gPlayers[j];
        if (p->state != 0) {
            for (i = 0; i < 14; i++) {
                mask[i] |= towerGetLevelFlag(p, i);
            }
        }
    }
    for (k = 0; k < sNumItems; k++) {
        doit = 0;
        obj = &sItems[k];
        if (obj->active == -1 || obj->info->type != 9) {
            continue;
        }
        hi = obj->data.exit.wave >> 8;
        lo = obj->data.exit.wave & 0xFF;
        if (gDemoMode != 0) {
            doit = 1;
            switch (hi) {
            case 7:
                if (lo == 0) {
                    doit = 0;
                }
                break;
            case 11:
                if (lo == 3) {
                    doit = 0;
                }
                break;
            case 10:
                if (lo == 5) {
                    doit = 0;
                }
                break;
            }
        } else {
            switch (hi) {
            case 7:
            default:
                if (lo - 1 >= 0 && !((1 << (lo - 1)) & mask[hi])) {
                    doit = 1;
                }
                break;
            case 5:
            case 6:
                if (WorldOpen(hi) == 0) {
                    doit = 1;
                }
                break;
            case 8:
                if (WorldOpen(hi) == 0) {
                    doit = 1;
                } else if (lo == 3) {
                    if (PlayerHasShard(-1, 0x1FFF) == 0) {
                        doit = 1;
                    }
                } else if (lo - 1 >= 0 && !((1 << (lo - 1)) & mask[hi])) {
                    doit = 1;
                }
                break;
            }
        }
        if (doit) {
            val = (s32)obj->objgrp.node->parent;
            CopyMat4(obj->objgrp.node, buf);
            if (((atree *)obj->atree)->root != NULL) {
                AtreeDelete(obj->atree);
                ((atree *)obj->atree)->root = NULL;
            }
            if (obj->objgrp.node != NULL) {
                MBRemoveNode(obj->objgrp.node, 0);
                obj->objgrp.node = NULL;
            }
            obj->objgrp.node = MBOX_NewObject("EXIT_OFF", buf, val, 0);
            obj->active = -0x8000;
            sprintf(name, "L1NSNC%c%d_ACTIVE", hi + 0x40, lo + 1);
            if ((res = FindWORLDOBJ(name)) != NULL) {
                MBTreeSetFlags(res->nodeptr, 2, 0);
            } else {
                ErrorPrintf("No Exit Obj: %s", name);
            }
        }
    }
}
#pragma pop

/* ===== auto/text_8005B558.c ===== */
#pragma push
Item *FindExit(s32 arg0) {
    s32 i;
    Item *p;

    for (i = 0; i < sNumItems; i++) {
        p = &sItems[i];
        if (p->active != -1 && p->info->type == 9 && arg0 == p->data.exit.wave) {
            return p;
        }
    }
    return NULL;
}
#pragma pop

/* ===== auto/text_8005B274.c ===== */
#pragma push
static inline f32 fabs_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

f32 closest_generator(f32 *pos, f32 *dir, f32 *out, Item **outObj, f32 a, f32 range) {
    f32 d[3];
    Item *obj;
    iteminfodata *data;
    s32 i;
    s32 bestIdx;
    f32 b[3];
    f32 dist;
    f32 best;
    f32 k;
    f32 h;
    s32 type;
    s16 flags;

    best = range;
    bestIdx = -1;
    k = (1.0 - a) / range;
    StartEnemyGrid(pos, range);
    while ((i = NextGridEnemy()) >= 0) {
        obj = &sItems[i];
        flags = obj->active;
        if (flags == -1) continue;
        if (flags & 0x8100) continue;
        if (obj->armor == -1) continue;
        type = obj->info->type;
        if (type == -1) continue;
        if (obj->minoff != 0) continue;
        data = &obj->info->item;
        if (!(flags & 0x4000)) continue;
        switch (type) {
        case 2:
        case 10:
            if (type == 2 && data->subtype != 0x2B && data->subtype != 0x2C && data->subtype != 0x2D) continue;
            if (type == 10 && data->subtype == 0x29) continue;
            if ((data->subtype == 0x2B || data->subtype == 0x2C || data->subtype == 0x2D) && obj->action > 0) continue;
        case 5:
            if (type == 5 && data->subtype != 0x1F) continue;
        case 3:
            break;
        default:
            continue;
        }
        d[0] = obj->objgrp.coll_pos[0] - pos[0];
        d[1] = obj->objgrp.coll_pos[1] - pos[1];
        d[2] = obj->objgrp.coll_pos[2] - pos[2];
        if (fabs_inline(d[1]) > 2.0 * data->height) continue;
        dist = NormalVector(d);
        if (obj->info->type != 3) {
            if (data->subtype == 0x2C) {
                dist *= 0.9;
            } else if (data->subtype == 0x2D) {
                dist *= 0.9;
            } else {
                dist *= 1.2;
            }
        }
        dist -= data->radius < 5.0 ? data->radius : 5.0;
        if (dist > range) continue;
        h = fqdist(d[0], d[2]);
        if (d[0] * dir[0] + d[2] * dir[2] < h * (dist * k + a)) continue;
        if (dist < best) {
            best = dist;
            b[0] = d[0];
            b[1] = d[1];
            bestIdx = i;
            b[2] = d[2];
        }
    }
    if (bestIdx >= 0) {
        out[0] = b[0];
        out[1] = b[1];
        out[2] = b[2];
        if (outObj != NULL) {
            *outObj = &sItems[bestIdx];
        }
    } else if (outObj != NULL) {
        *outObj = NULL;
    }
    return best;
}
#pragma pop

/* ===== auto/text_8005B198.c ===== */
#pragma push

f32 (print_closest_item)(f32 radius, f32 *pos, Item **out) {
    f32 best;
    Item *p;
    Item *result;
    s32 i;
    f32 d;
    f32 v[3];

    best = -1.0f;
    result = NULL;
    StartEnemyGrid(pos, radius);
    while ((i = NextGridEnemy()) >= 0) {
        p = &sItems[i];
        if (p->active != -1 && p->minoff == 0) {
            v[0] = p->objgrp.coll_pos[0] - pos[0];
            v[1] = p->objgrp.coll_pos[1] - pos[1];
            v[2] = p->objgrp.coll_pos[2] - pos[2];
            d = NormalVector(v);
            if (best < 0.0f || d < best) {
                result = p;
                best = d;
            }
        }
    }
    *out = result;
    return best;
}
#pragma pop

/* ===== auto/text_8005AF98.c ===== */
#pragma push

static inline f64 fabs(f64 x) {
    return __fabs(x);
}

static inline s32 iabs(s32 x) {
    return fabs(x);
}

static inline void leafInfo(iteminfo *node, s32 *a, s32 *b, s32 *c, s32 *d, char **e) {
    *a = node->type;
    *b = node->item.subtype;
    *c = node->item.value;
    if (node->type != 1 || node->item.subtype != 3) {
        *c = iabs(*c);
    }
    *d = node->item.properties;
    *e = node->item.desc;
}

/* a group node (type -1) keeps its child count in subtype and the child indices from +8 on */
static inline iteminfo *getNodes(void) {
    return gWorldInfo.iteminfo;
}

static inline iteminfo *childNode(iteminfo *node, s32 i) {
    return getNodes() + (&node->item.coltype)[i];
}

void (get_info_type)(iteminfo *arg0, s32 *arg1, s32 *arg2, s32 *arg3, s32 *arg4, char **arg5) {
    s32 unused[2]; // never accessed; the original frame has these 8 extra bytes
    s32 a0, b0, c0, d0;
    s32 a1, b1, c1, d1;
    char *name0;
    char *name1;
    s32 n;
    s32 i;

    if (arg0->type == -1) {
        n = arg0->item.subtype;
        get_info_type(childNode(arg0, 0), &a0, &b0, &c0, &d0, &name0);
        for (i = 1; i < n; i++) {
            get_info_type(childNode(arg0, i), &a1, &b1, &c1, &d1, &name1);
            if (a1 != a0) {
                a0 = 0;
            }
            if (b1 != b0) {
                b0 = 0;
            }
            if (c1 != c0) {
                c0 = 0;
            }
            if (d1 != d0) {
                d0 = 0;
            }
            if (name0 != NULL && name1 != NULL) {
                if (strcmp(name0, name1) != 0) {
                    name0 = NULL;
                }
            } else {
                name0 = name1 = NULL;
            }
        }
        *arg1 = a0;
        *arg2 = b0;
        *arg3 = c0;
        *arg4 = d0;
        *arg5 = name0;
        return;
    }
    leafInfo(arg0, arg1, arg2, arg3, arg4, arg5);
}
#pragma pop

/* ===== auto/text_8005ACE0.c ===== */
#pragma push

void print_item_info(f32 *pos) {
    Item *obj;
    s32 type;
    s32 sub;
    s32 id;
    s32 unk20;
    s32 x;
    s32 y;
    char *unk14;
    s16 idx;
    s32 sx;
    s32 sy;
    s32 kind;

    print_closest_item(20.0f, pos, &obj);
    if (obj == NULL) {
        return;
    }
    get_info_type(obj->info, &type, &sub, &id, &unk20, &unk14);
    get_screen_pos(0, &x, &y, obj->objgrp.worldmat[3]);
    if (type == 2 && (idx = obj->data.container.index) >= 0) {
        get_info_type(&gWorldInfo.iteminfo[idx], &type, &sub, &id, &unk20, &unk14);
    }
    if ((sx = x) <= 32 || sx >= 480 || (sy = y) < 0 || sy >= 384) {
        return;
    }
    kind = type;
    switch (kind) {
    case 1:
        if ((u32)sub < 17) {
            DrawText(-sx, sy, 0, 0xFFFFFF, "%s:%s:%d(%d)", sItemTypeNames[kind], sItemSubtypeNames[sub], id, obj->minplayers);
        }
        break;
    case 5:
    case 12:
        if (obj->data.trigger.target != NULL) {
            if (kind == 12) {
                sprintf(tbuf, "ROT:");
            } else if (sub == 20 || sub == 22) {
                sprintf(tbuf, "BRID:");
            } else if (sub == 21 || sub == 23) {
                sprintf(tbuf, "DOOR:");
            } else if (sub == 25 || sub == 26) {
                sprintf(tbuf, "ELEV:");
            } else if (sub >= 27 && sub <= 29) {
                sprintf(tbuf, "LIFT:");
            } else {
                sprintf(tbuf, "TRIG:");
            }
            DrawText(-x, y, 0, 0xFFFFFF, "%s:%s(%d)", tbuf, obj->data.trigger.target, obj->minplayers);
        }
        break;
    default:
        DrawText(-sx, sy, 0, 0xFFFFFF, "%s(%d)", sItemTypeNames[kind], obj->minplayers);
        break;
    }
}
#pragma pop

/* this file's .sbss (0x803448E0..0x80344980), defined after the code and in
 * reverse address order (MWCC allocates .sbss in reverse order of definition) */
void* sItemsRootNode;
void* sGoodWizObj;
void* sItemFile1Buf;
void* sWeaponsBuf;
void* sPowerupsBuf;
s32 sItemFile0Handle;
s32 sItemFile1Handle;
s32 gCamTargetItemIdx;
s32 default_gen_count;
s32 sSafeRockCount;
s32 sPreviousSafeRockCount;
Item * sItems;
s32 sNumItems;
s32 gMaxItems;
s32 gNextItemIdx;
u32 sItemRandSeed;
void * sChestAtree;
void* sDeathIconAtree;
void* sKeyringAtree;
iteminfo* sDeathItemInfo;
s32 sNumItemWobjs;
s32 sUnusedItemState;
s32 sSpecialItem10;
s32 sSpecialItem13;
s32 sNumMilestones;
s32 sNumTriggerCameras;
Transmitter* gStartTransmitter;
Transmitter* sSpecialTransmitter;
Transmitter* sWindowCameras[2];
s32 sLastTransmitter;
s32 sNumLookoutParams;
s32 sLastPlayerStart;
s32 sShownCameras;
s32 sShownMilestones;
s32 sVisibleSumCoinCount;
s32 sMusicSubIndex;
s32 sMusicSubState;
Transmitter* sCrystalCamera;
s32 sUnusedResetState;
