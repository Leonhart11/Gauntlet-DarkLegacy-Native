#include "types.h"
#include "game/mb_font.h"
#include "game/options.h"
#include "game/controls.h"
#include "game/critter.h"
#include "game/enemy.h"
#include "game/gamemode.h"
#include "game/item.h"
#include "game/effect.h"
#include "game/leveldata.h"
#include "game/mbobject.h"
#include "game/worldinfo.h"
#include "game/player.h"
#include "game/camera.h"

/*
 * game/game/gamemain.c -- the top-level game-flow TU (a slice of it).
 *
 * This is the GameCube build's master "game" translation unit: the main
 * game-loop state machine (game_main), the between-level flow (load a
 * tower / select, transition screens), the end-of-level FINAL STATS
 * display, the on-screen thermometer/wave-timer HUD gadgets, per-world
 * enemy-type setup and boss / good-wizard orchestration.
 *
 * The current GameCube split is [0x80052134, 0x80055CB8). The separate
 * GAMEDEFS prefix is reconstructed in gamedefs.c with its option record;
 * the world-loader block after this range belongs to gauntworld.c.
 * Retail string-pool bases and exception records corroborate the boundaries.
 * The optional 1.2.5s profile source-links this TU after complete native
 * code/data/EH verification; the stock profile retains extracted fallback.

 */

/* MWCC deferred inlining emits these definitions in reverse order. The
 * reversed public definitions and deferred BSS declarations recover retail
 * text order, the ten BSS objects, and the complete 0x130-byte numeric pool.
 * The string region is reconstructed below as typed objects and literals.
 * Stock output retains game_main's adjacent instruction-order difference;
 * the disclosed 1.2.5s profile closes it without object postprocessing. */

extern level_data* gCurLevel;
extern s32 soft_reset[];
extern void* SandglassBlit[4];

/* These names describe verified uses, not recovered original identifiers.
 * The renderer accepts packed RGB; FatalError records its second argument as
 * an error code. next_world adds WORLD_OVERRIDE_BASE to an explicit selection,
 * distinguishing it from the ordinary exit-reason range below that value. */
enum {
    TEXT_RGB_WHITE = 0xFFFFFF,
    WORLD_LOAD_TIMEOUT_ERROR = 0x8000,
    WORLD_OVERRIDE_BASE = 0x10000,
    WORLD_RANDOM_SEED = 0x12D687
};

/* SDA-relative scalars (all in .sdata/.sbss). */
extern s32   oldfps;
extern u64   gControllerButtons;
extern s32   gSoftResetPending;
extern s32   tower_preload_id;
extern s32   select_model;
extern s32   title_model;
extern s32   gLevelBeatenWorld;
extern s32   gLevelBeatenLevel;
extern void* transition_blit;
extern s32   gBossType;            /* 0x8034439C */

/* Game-mode ids held in gGameMode: enum e_mode, now in game/gamemode.h
 * (included above) so consumer TUs can reference the names too. */

extern s32   gGameMode;
/* Xbox MILESTONE is an OBJGRP wrapper (misc.h, size 0x68). GC confirms
 * stride 104 and node at +96 in do_show_path; ShowMilestones supplies the
 * matrix to add_arrow and stores that returned node at the same offset.
 * Keep this declaration local: no shared-header layout change is needed. */
typedef struct MILESTONE {
    OBJGRP objgrp;
} MILESTONE;
extern MILESTONE sMilestones[];
extern s32   sNumMilestones;
extern f64   __frsqrte(f64 x);
extern f32   gIdentityMatrix[];       /* identity matrix */

extern void  AtreeAlloc(s32 a, s32 b);
extern void* MBOX_NewObject(const char* name, f32* matrix, void* parent, u32 flags);

/* game_init_data externs. */
extern s32   game_frame_count;
extern s32   lbl_803447C0;
extern s32   gLanguageId;
extern s32   lbl_80344830;
extern s32   sfx_alt_sounds;
extern s32   hidden_chars_allowed;
extern s32   lbl_80344758;
extern s32   gRecordWorldLevel;
extern s32   player_windows_on;
extern s32   ResetCount;
extern s32   level_exit_code;
extern s32   sLastWorldLevel;
extern s32   sFirstWorldId;
extern u32   pbLoad;
extern s32   gDemoMode;
extern s32   opt_force_player;
extern void* Compass;
extern s32   options_state;
extern s32   optionsAudioAndPrefs30[];
extern s16   CompassPos[2];
extern f32   CompassScale;
extern f32   CompassZ;
extern s32   CompassAlpha;
/* Verified partial view of mb_window.c's MBWINDOW/MBCamNode.
 * The camera basis starts at +0x64; position follows its twelve floats. */
typedef struct GamemainWindowCamera {
    f32 mat[12];
    f32 pos[3];
} GamemainWindowCamera;
typedef struct GamemainWindowView {
    f32 xscale;
    f32 yscale;
    f32 xcenter;
    f32 ycenter;
    f32 invunitscale;
    f32 width;
    f32 height;
    f32 ang;
    f32 hang;
    f32 tanAng;
    f32 tanHang;
    f32 cotAng;
    f32 cotHang;
    f32 cosAng;
    f32 cosHang;
    f32 rect1[4];
    f32 rect2[4];
    f32 nearZ;
    f32 farZ;
    GamemainWindowCamera cam;
} GamemainWindowView;
extern GamemainWindowView* gMBCurWindow;
extern void  InitPlayerControls(void);
extern void  ControlsUpdate(void);
extern void  AnimInit(void);
extern void  AtreeInitLists(s32 arg0);
extern void  AudioRegisterMenu(void);
extern void  AudioResetInput(void);
extern void  InitLighting(s32 arg0);
extern void  reset_sel_menu(void);
extern void  reset_attract_mode(void);
extern void  bulletproof_printf(const char* fmt, ...);
extern void  AudioInit(void);
extern void  serve_busy(s32 arg0);
extern s32   AudioSysUpdate(s32 arg0);
extern void  ResolveWorldData(s32 worldlevel);
extern void  FatalError(const char* msg, s32 code);
extern void  SelectLoadStart(void);
extern s32   SelectLoadDone(void);
extern void  FontInitSpecial(void* def, s32 font);
extern void  ShopLoadData(void);
extern void  LoadItems(void);
extern void  EndFireScroll(void);
extern void  DeleteOptionBlits(void);
extern void  SumnerEnd(void);
extern void  Randomize(u32 seed);
extern void  ResetPlayerMissiles(void);
extern void  ClearAllPlyrData(void);
extern void  InitializeClockIRQ(void);
extern void  vibrators_off(void);
extern void  WorldRestoreInitState(void);
extern void  MBOX_ResetUnlockedModels(s32 mode);
extern void  ResetTexmods(void);
extern void  MBCompVertScaleAddUV(s32 a, s32 b, f32 x, f32 y, f32 z,
                                  f32 u, f32 v);
extern void  ResetWorlds(void);
extern void  InitItems(void);
extern s32   good_wiz_enabled;
extern s32   good_wiz_state;
extern void* white_texture;
extern void* glow_tex;
extern void* button_x_tex;
extern void* button_tri_tex;
extern void* button_sq_tex;
extern void* button_o_tex;
extern void* button_l_tex;
extern void* button_r_tex;
extern void* button_u_tex;
extern void* button_d_tex;

/* World-load / blit / fx externs. */
extern s32   sWorldDataConst;      /* 0x80344848 */
/* World IDs from WAVETYPE in the Xbox symbols, independently confirmed by
 * the little-endian WRLD.type in all 14 Gauntlet/WDATA/*.WAD files. The
 * GC ResolveWorldData path stores worldlevel >> 8 in gCurWorldIdx: despite
 * that provisional symbol name, these comparisons select a world, not music.
 * MOUNT.WAD is MOUNTAIN; TEMPLE.WAD is BOSSWAVE. */
enum WAVETYPE {
    TESTWAVE = 0,
    CASTLE = 1,
    MOUNTAIN = 2,
    DESERT = 3,
    FOREST = 4,
    BOSSWAVE = 5,
    HELL = 6,
    TOWN = 7,
    BATTLE = 8,
    ICE = 9,
    DREAM = 10,
    SKY = 11,
    SECRET = 12,
    TOWER = 13,
    NUMWORLDS = 14
};
extern s32   gCurWorldIdx;        /* 0x803448D8: current WAVETYPE, or -1 */
extern s32   world_mem_used;
extern s32   show_path_cancel;
extern s32   show_path;
extern s32   lbl_803447F0;
extern s32   show_path_timer;
extern s32   wave_timer_muted;
extern f32   wave_time_total;
extern f32   wave_time_left;
extern s32   BytesFree(void);
extern s32   LoadValidWave(s32 code, s32 mask);
extern void  NewWorld(s32 arg0);
extern void  init_players(void);
extern void  ResetItems(void);
extern void  ClearControls(void);
extern void  BossInit(void);
extern void  GameCameraInit(void);
extern void  BossCameraInit(void);
extern void* MBOX_FindTexture(const char* name, s32 arg1);
extern s32   MBOX_FindTexture_Err(const char* name, void** out, s32 flag);
extern void* MBCreateBlit(s32 a, void* tex, s32 c, s32 d, s32 e, s32 f);
extern void  mbInitBlitEntry(void* blit, u32 texture, s32 frame);
extern void  mbBlitProject(void* blit, s32 a, s32 b);
extern void  mbBlitCvtCoord(void* blit, f32 c);
extern void  mbBlitSetupVerts(void* blit, f32 a, f32 b, f32 c, f32 d);
extern void  mbBlitCalcY(void* blit, s32 y);
extern s32   Round(f32 value);
extern void  MBBlitSetAlpha(void* blit, s32 a);

extern s32 MBOX_BGLoadModelDone(void);

/* do_over / SetPlayerVars externs. */
extern s32   gGameBusy;
extern s32   game_over_timer;
extern s32   gFrameTicks;
extern s32   game_mode_timer;
extern s32   attract_after_game;
extern void  AudioGameOver(void);
extern f32   SetDrawStringScale(f32 s);
/* MBTextMsg from game/mb_font.h is returned through the opaque
 * DrawStringText API. GC MBDrawText uses a 44-byte stride and initializes
 * the complete record; its +0x10 pointer addresses copied character data.
 * do_over truncates that copy, not the original string resource. */
/* DrawStringText's GC va_list starts after six GPR arguments; the message
 * index is fixed, not the first variadic argument. */
extern void* DrawStringText(s32 x, s32 y, u32 flags, u32 color,
                            s32 message, s32 index, ...);
extern f32   RestoreDrawStringScale(void);
extern void  init_attract_mode(s32 mode);
extern Player gPlayers[];      /* gPlayerRecords[4], stride 13148 (0x335C) */
extern f32   old_shrink_scale;
extern f32   shrink_scale;
extern s32   time_stop_active;
extern s32   playing_player_mask;

/* Called helpers; pointer/FPR argument order follows the owning APIs. */
extern int   sprintf(char* s, const char* fmt, ...);
extern void* LevelEnemyDesc(s32 key);
extern void  mbBlitInit3414(void* blit, s32 hide);
extern void  reset_players(void);
extern void  LoadPdataFile(void);
extern void  setup_player_models(void);
extern void  UnloadWeaponsPowerups(void);
extern void  LoadWeapons(void);
extern void  LoadWorldData(void);
extern void  MBOX_LockModels(s32 slot);
extern void  AtreeListLock(s32 arg0);
extern void  AudioStopSelect(void);
extern void  init_prefs(void);
extern void  MBTreeSetFlags(void* node, s32 flags, s32 arg2);
extern void  MBTreeClearFlags(void* node, s32 flags, s32 arg2);
extern void  MBTreeSetAlpha(void* node, s32 alpha, s32 arg2);
extern void  MBWindowTo3D(s16* screen, GamemainWindowCamera* camera,
                          f32* out, f32 depth);

/* Other game entry points. */
extern s32 LoadGauntWorldStart(s32 arg0);   /* gauntworld.obj */
void GetEnemyTypes(void);
void world_update(void);
void PrintWorldMemSizes(void);
s32  GetEnemySubtype(s32 type);
s32  InLevel(const char* tag);
s32  LevelLetter(s32 arg0);
s32  NextAttractWave(s32 level);
s32  PrevWorldLevel(s32 waveMask);
s32  NextWorldLevel(s32 waveMask);
s32  WorldExplosion(s32 arg0);
s32  LoadGauntWorldDone(s32 arg0, s32 arg1);
s32  GauntLoadWorld(s32 arg0, s32 arg1);
void ResetEnemies(void);
s32 find_closest_milestone(f32* pos);
char* EnemyDesc(s32 world, s32 lvl, s32 flag);

/* Entry points now owned by enemy.c. */
void init_enemy_vars(s32 slot, s32 spew, f32 scale);
void format_brain(s32 index);
void SetEnemyObj(Enemy* enemy, s32 type, s32 level);
void SetupEnemyTexMods(void);
void FinishEnemyLoad(s32 arg0);
void AllocEnemy(s32 id, s32 model);
void LoadEnemy(s32 id, s32 model);
void GetEnemyDir(char* buf, s32 id, s32 qty);
s32 GetEnemyType(s32 w, s32 l);
void ResetEnemies(void);
void InitEnemies(void);
int find_next_milestone(int arg0, f32 arg1);
s32 find_closest_milestone(f32* pos);
void find_closest_chest(s32 index);
void find_closest_player(s32 slot);
void GetRightPath(void);
char* EnemyDesc(s32 world, s32 lvl, s32 flag);
void* EnemyTypePrefix(s32 id);
void* EnemyTypeDesc(s32 id);
s32 EnemyDescType(const char* name);
void SetNumPlayers(s32 arg0, s32 arg1, s32 arg2);
void load_options(void);

extern void* gMBOverlayDistObjNode;

/* Shared controller record, as reconstructed by controls.c (0x3C stride).
 * The tally helpers read held buttons, not a character descriptor. */

extern void DrawTextKeepScale(f32 scale, s32 x, s32 y, s32 flags, s32 color,
                              const char* fmt);
extern s32  DrawNormalText(f32 scale, char* s, s32 flags);
extern void WritePlayerInfo(s32 player);
extern void AudioCountDown(s32 arg0);
extern void AudioStopMusicA(void);
extern s32  strcmp(const char* a, const char* b);
struct MBBLIT;
extern int MBRemoveBlit(struct MBBLIT* blit);

/* Independent GAMEMAIN statics: GC references establish the element widths
 * and layout; Xbox GAMEMAIN.OBJ corroborates these names and array bounds. */
static int screenblitxy[4][2] = {{0, 359}, {256, 359}, {0, 103}, {256, 103}};
/* The statistics string objects occupy retail .rodata+0..0x5B. Names are
 * descriptive, not recovered identifiers. The last two have no recovered
 * caller; the Xbox PDB also names an unrecovered statistics initializer.
 * Retain the known data without inventing that missing function's body.
 * Array lengths follow the strings, with alignment left to the compiler. */
static const char stats_title[] = "FINAL STATS";
static const char stats_generators_label[] = "GENERATORS";
static const char stats_treasures_label[] = "TREASURES";
static const char stats_playtime_label[] = "PLAYTIME";
static const char stats_playtime_format[] = "%3d:%02d:%02d";
static const char stats_boss_texture[] = "bosstats";
static const char stats_tally_texture_format[] = "TALBOARD%02d";

static void* stats_bg_blit[4];
static int tbuf_treasures[4];
static int tbuf_enemies[4];
static int tbuf_generators[4];
static int tbuf_playtime[4];
static int tbuf_timer[4];
static int tbuf_step[4];
/* SandglassBlit[4], soft_reset[4] and restore_pos[4][3] in the Xbox PDB.
 * GC references confirm their respective 16-, 16- and 48-byte extents. */
f32 restore_pos[4][3];
s32 soft_reset[4];
void* SandglassBlit[4];
static int stat_lx[4] = {0, 0, 256, 256};
static int stat_cx[4] = {128, 128, 384, 384};
static int stat_rx[4] = {245, 245, 501, 501};
static int stat_ty[4] = {33, 177, 33, 177};
static int stat_yoff[7] = {4, 26, 46, 66, 86, 106, 126};

/* GC small-data initializers. The compass position is two signed shorts,
 * confirmed by both MBWindowTo3D's reads and Xbox's CompassPos[2]. Its
 * scale, depth and alpha are separate scalars, not fields in a packed blob.
 * The final four zero bytes of the claimed range are alignment slack. */
s32 game_preload_model = -1;
s32 game_preload_wave = -1;
f32 therm_dist_scale = 1.0f;
s32 oldfps = 30;
s32 tower_preload_id = -1;
s16 CompassPos[2] = {64, 128};
f32 CompassScale = 1.5f;
f32 CompassZ = 10.0f;
s32 CompassAlpha = 128;

#define CHAR_STAT(p) ((p)->save.stats[(p)->character])

int sprintf(char* s, const char* fmt, ...);
void* LevelEnemyDesc(s32 key);

extern s32 level_play_ticks;
extern s32 show_path_count;
extern s32 show_path_old;
extern s32 ShowMilestones(s32 idx);
extern s32 msgPost(s32 message, s32 player, char* position);

extern void* ThermBlit[2];        /* meter blit handles */
extern Item* sSpecialItem10;
extern s32 hot_voice1;
extern s32 hot_voice2;
extern f32 therm_dist_scale;
extern s32 mbBlitReset33F8(void* blit);
extern s32 PlayerHasShard(s32 player, s32 shard);
extern s32 PlayerHasRune(s32 player, s32 rune);
extern s32 GetWorldOrder(s32 world);
extern void AudioRuneGetCloser(f32* pos);
extern void AudioRuneIsNear(f32* pos);

extern s32  opt_restart_request;
extern void AudioReset(s32 force);
extern void ClearErrors(void);
extern s32  good_wiz_exit_timer;
extern s32  good_wiz_exit_now;
extern s32  players_must_stop;
extern s32  lbl_803447C8;
extern s32  lbl_803447C4;
extern s32  game_preload_wave;
extern s32  game_preload_model;
extern s32  gCurLevelIdx;
extern s32  gNextLevelWorld;
extern s32  gNextLevelLevel;
extern void SetScrollLevelMsgList(s32 mode, void* list);
extern void sumnerUpdatePresence(void);
void GauntWorldInit(void);
extern void SetupDynGrid(void);
extern void CreateDynobjGrid(void);
extern void player_store_in_save(void* pl);
extern void PlayerRestoreState(s32 player);
extern void EnterTower(void);
extern void InitCamera(s32 mode);
extern u32  active_player_mask;
extern void load_player(s32 player);
extern void add_target(void* mat);
extern void LoadPlyrData(s32 player, s32 pad, s32 mode);
extern void CopyMat3(f32* src, f32* dst);
extern f32  restore_pos[4][3];
extern void UpdatePlayerWorldMat(void* player, s32 force);
extern void setup_player_display(s32 player);
extern void PlayerSaveState(s32 player, s32 mode);
extern void camera_mode_level(s32 mode);
extern s32  exit_progress;
extern void LoadAllRecords(void);
extern void BGMusicStart(void);
extern void SetPlayerWindows(s32 mode);
extern void StdCamInit(s32 arg0);
extern void do_items(void);
extern void do_enemies(void);
extern void AudioMusicVolUpdate(void);
extern s32  welcome_timer;

extern s32  level_intro_state;
extern s32  gGameplayPauseTimer;
extern f32  gClockFrameStep;
extern void AudioFootstep(s32 n);
extern void AudioTimeRunsOut(void);
extern void AudioCountDown(s32 n);
extern void DoAudioTallySFX(s32 sel);
extern void init_got_it(void);
extern void DrawText(s32 x, s32 y, s32 flags, s32 color, ...);

extern s32  opt_quit_request;
extern s32  screen2d_shown;
extern s32  exit_attract_pending;
extern s32  shop_skip_players;
extern s32  gScriptedCameraState;
extern f32  gThermometerPos[];
extern void* gMBOverlayDistObjNode;
extern s32  old_game_mode;
extern u8   prefs_initted;
extern u32  gLoadedWorld;
extern s32  gLoadedLevel;

extern s32  OptionsDone(void);
extern void AudioSelectReset(void);
extern void AudioEndGame(void);
extern void TriggerCameraEnd(void);
extern void AudioClearInputFlag(void);
extern void init_targets(void);
extern void end_all_optmenus(void);
extern void FireScrollReset(void);
extern void TowerInit(void);
extern void load_options(void);
extern void enemy_update(void);
extern void do_flyby(void);
extern void do_credits(void);
extern void do_screen2d(void);
extern void do_movie(void);
extern void do_titlescreen(void);
extern void check_prefs_loaded(void);
extern void init_titlescreen(void);
extern void ProcessEffects(void);
extern void AudioUnshrink(void);
extern void abort_player(s32 player);
extern void kill_player(s32 player);
extern void init_player_select(s32 mode);
extern void init_shop(s32 mode);
extern s32  init_gamemovie(s32 mode);
extern void WritePlayerInfo(s32 player);
extern s32  LoadGauntWorldDone(s32 a, s32 b);
extern s32  FileSystemBusy(void);
extern s32  new_start(s32 a);
extern s32  assigned_controller(s32 a);
extern void assign_controller(s32 a);
extern s32  ExitAttract(void);
extern s32  do_players(void);
extern s32  do_player_select(void);
extern s32  do_mapscreen(s32 mode);
extern s32  do_gamemovie(void);
extern s32  do_shop(void);
extern s32  check_active_players(void);
extern s32  sndFxUpdate(s32 a);
extern void AudioExitAnim(s32 a, s32 b);
extern s32  init_mapscreen(s32 a, s32 b);
extern void towerRecordLevelBeaten(u32 a, s32 b);
extern s32  pbDiagDrawMenu(void);

/* Same-TU entry points; deferred inlining also sees later definitions. */
void default_options(void);
void StartCompass(void);
void do_over(void);
s32 do_stats_display(void);
void ResetModels(void);
void init_moving_objects(void);
void TransitionBlitHide(void);
void EndTower(void);
void ShowLoading(void);
s32 SetMaxFPS(s32 arg0);
void LockModels(s32 arg0);
void game_init_data(void);
void TransitionBlitShow(s32 arg0);
void LoadTowerAndSelect(void);
s32 GameDataInit(s32 wave, s32 mode, s32 loadResult);
s32 next_world(void);
void modify_sandglass(f32 total, f32 current);
s32 CheckSoftReset(void);
void init_wave_timer(void);
s32 reset_game_data(s32 arg0, s32 arg1, s32 arg2);
void UpdateCompass(void);
void SetPlayerVars(void);
void AllocMBMem(void);
void do_show_path(void);
void modify_thermometer(f32* a, f32* b);
void init_thermometer(void);
void init_next_level(void);
void game_main(void);
void do_wave_timer(void);


static inline int tally_treasures(Player* pp)
{
    int amount = tbuf_step[pp->index];

    if (gGameBusy != 0) {
        return 0;
    }
    if (PlayerControl[pp->index].levels & 0x0F000000) {
        amount *= 6;
    }
    tbuf_treasures[pp->index] += amount;
    if (tbuf_treasures[pp->index] < CHAR_STAT(pp).gold_found) {
        return 0;
    }
    tbuf_treasures[pp->index] = CHAR_STAT(pp).gold_found;
    return 1;
}


static inline int tally_enemies(Player* pp)
{
    int amount = tbuf_step[pp->index];

    if (gGameBusy != 0) {
        return 0;
    }
    if (PlayerControl[pp->index].levels & 0x0F000000) {
        amount *= 6;
    }
    tbuf_enemies[pp->index] += amount;
    if (tbuf_enemies[pp->index] < CHAR_STAT(pp).enemies_killed) {
        return 0;
    }
    tbuf_enemies[pp->index] = CHAR_STAT(pp).enemies_killed;
    return 1;
}


static inline int tally_generators(Player* pp)
{
    int amount = tbuf_step[pp->index];

    if (gGameBusy != 0) {
        return 0;
    }
    if (PlayerControl[pp->index].levels & 0x0F000000) {
        amount *= 6;
    }
    tbuf_generators[pp->index] += amount;
    if (tbuf_generators[pp->index] < CHAR_STAT(pp).generators_destroyed) {
        return 0;
    }
    tbuf_generators[pp->index] = CHAR_STAT(pp).generators_destroyed;
    return 1;
}


static inline int tally_playtime(Player* pp)
{
    int amount = tbuf_step[pp->index];

    if (gGameBusy != 0) {
        return 0;
    }
    if (PlayerControl[pp->index].levels & 0x0F000000) {
        amount *= 6;
    }
    tbuf_playtime[pp->index] += amount;
    if (tbuf_playtime[pp->index] < CHAR_STAT(pp).total_playtime) {
        return 0;
    }
    tbuf_playtime[pp->index] = CHAR_STAT(pp).total_playtime;
    return 1;
}


static inline void disp_pname(Player* pp)
{
    char buf[16];

    sprintf(buf, "%s", pp->save.name);
    if (strcmp(buf, "___") == 0) {
        strcpy(buf, "NO NAME");
    }
    DrawTextKeepScale(0.6f, -stat_cx[pp->index],
                      stat_yoff[0] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, buf);
}


static inline void disp_enemies(Player* pp)
{
    char buf[16];
    int width;

    DrawTextKeepScale(0.5f, stat_lx[pp->index] + 7,
                      stat_yoff[1] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, "ENEMIES");
    sprintf(buf, "%d", tbuf_enemies[pp->index]);
    width = DrawNormalText(0.5f, buf, 7);
    DrawTextKeepScale(0.5f, stat_rx[pp->index] - width,
                      stat_yoff[1] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, buf);
}


static inline void disp_generators(Player* pp)
{
    char buf[16];
    int width;

    DrawTextKeepScale(0.5f, stat_lx[pp->index] + 7,
                      stat_yoff[2] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, stats_generators_label);
    sprintf(buf, "%d", tbuf_generators[pp->index]);
    width = DrawNormalText(0.5f, buf, 7);
    DrawTextKeepScale(0.5f, stat_rx[pp->index] - width,
                      stat_yoff[2] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, buf);
}


static inline void disp_treasures(Player* pp)
{
    char buf[16];
    int width;

    DrawTextKeepScale(0.5f, stat_lx[pp->index] + 7,
                      stat_yoff[3] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, stats_treasures_label);
    sprintf(buf, "%d", tbuf_treasures[pp->index]);
    width = DrawNormalText(0.5f, buf, 7);
    DrawTextKeepScale(0.5f, stat_rx[pp->index] - width,
                      stat_yoff[3] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, buf);
}


static inline void disp_playtime(Player* pp)
{
    char buf[16];
    int width;
    int time = tbuf_playtime[pp->index] / 60;
    int seconds = time % 60;
    int minutes;
    time /= 60;
    minutes = time % 60;
    time /= 60;

    DrawTextKeepScale(0.5f, stat_lx[pp->index] + 7,
                      stat_yoff[5] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, stats_playtime_label);
    sprintf(buf, stats_playtime_format, time, minutes, seconds);
    width = DrawNormalText(0.5f, buf, 7);
    DrawTextKeepScale(0.5f, stat_rx[pp->index] - width,
                      stat_yoff[5] + stat_ty[pp->index], 7, TEXT_RGB_WHITE, buf);
}

/* This exit-reason test recurs in next_world, level entry and game_main.
 * The local name describes its use; the original helper name is unknown. */
static inline s32 is_level_transition(s32 state)
{
    s32 transitioning = 0;
    if (state >= 13 && state < WORLD_OVERRIDE_BASE) {
        transitioning = 1;
    }
    return transitioning;
}

/* SDK-style four-step square root (MSL math_ppc.h, sqrtf_accurate).
 * Positive inputs round through float storage; other inputs pass through.
 * Both GC proximity-meter routines embed it; no standalone copy is needed. */
static inline f32 sqrtf_accurate(f32 value)
{
    // lint-allow-next-line FM003: Four Newton steps end with the GC-observed float store/reload, as in MSL math_ppc.h; rounded is used, not padding.
    volatile f32 rounded;
    if (value > 0.0f) {
        f64 guess = __frsqrte(value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        guess = 0.5 * guess * (3.0 - guess * guess * value);
        rounded = (f32)(value * guess);
        value = rounded;
    }
    return value;
}

/* The game-over and good-wizard timers use this decrement/store/test shape.
 * Return the stored value, without reloading the timer. This descriptive
 * inline's original name is unknown; no extra timer storage is needed. */
static inline s32 countdown_ticks(s32* timer, s32 ticks)
{
    return *timer -= ticks;
}

/* Public definitions: reverse of their emitted order. */
/* 0x80055AFC -- milestone blink cycle: flash the milestone markers while the
 * party is idle at a boss gate. */
void do_show_path(void)
{
    // lint-allow-next-line FM003: User-approved compatibility reservation (2026-09-08): retail reserves 32 otherwise unaccessed bytes beyond the recovered locals; their original source identity remains unknown. No runtime reads or writes are added.
    u8 unrecovered_stack[32];
    s32 i;
    MILESTONE* ms;
    s32 n;
    s32 limit;

    if (ShowMilestones(-1) != 0) {
        return;
    }
    if (level_play_ticks < 1200) {
        return;
    }
    switch (show_path_count) {
    case 0:
        limit = 600;
        break;
    default:
        limit = 420;
        break;
    }
    n = 0;
    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state == ACTIVE) {
            break;
        }
        n++;
    }
    if (n == 4) {
        show_path_timer = limit;
        show_path_cancel = 1;
    }
    if (gGameBusy != 0) {
        return;
    }
    if (gBossType >= 0) {
        return;
    }
    if (show_path_cancel != 0) {
        show_path = 0;
    }
    n = show_path_timer + gFrameTicks;
    show_path_timer = n;
    if (n < limit) {
        return;
    }
    if (show_path != 0) {
        ms = sMilestones;
        i = 0;
        while (i < sNumMilestones) {
            MILESTONE* mp = &ms[i];
            MBTreeClearFlags(mp->objgrp.node, 2, 0);
            i++;
        }
        if (sNumMilestones > 0 && show_path_old == 0) {
            msgPost(29, -1, 0);
        }
        show_path_count = show_path_count + 1;
    } else {
        ms = sMilestones;
        i = 0;
        while (i < sNumMilestones) {
            MILESTONE* mp = &ms[i];
            MBTreeSetFlags(mp->objgrp.node, 2, 0);
            i++;
        }
    }
    show_path_old = show_path;
    show_path = 1;
    show_path_timer = show_path_timer - limit;
}


void init_thermometer(void)
{
    void** blits;
    s32 player;
    s32 enabled;
    u32 texture;
    f32 length;
    f32 x;
    f32 yCoord;
    f32 z;

    enabled = 1;
    hot_voice2 = hot_voice1 = 0;
    if ((gGameMode & MODE_GROUP_GAME) != 0 && sSpecialItem10 != 0) {
        player = 0;
        do {
            Player* playerData = &gPlayers[player];
            if (PlayerHasShard(player, sSpecialItem10->info->item.value) != 0) {
                enabled = 1;
                break;
            }
            if (gCurWorldIdx == BATTLE) {
                s32 charIdx = playerData->character;
                if ((playerData->save.waves[charIdx][BATTLE] & 4) != 0) {
                    enabled = 0;
                }
            } else if (PlayerHasRune(player, GetWorldOrder(5)) != 0) {
                enabled = 0;
            }
            player++;
        } while (player < 4);
    }

    ThermBlit[0] = MBCreateBlit(0, 0, 392, -1, -1, -1);
    *(blits = &ThermBlit[1]) = MBCreateBlit(0, 0, 392, -1, -1, -1);
    mbBlitCvtCoord(ThermBlit[0], 63912.0f);
    mbBlitCvtCoord(*blits, 63911.0f);
    mbBlitInit3414(ThermBlit[0], enabled);
    mbBlitInit3414(*blits, enabled);
    texture = MBOX_FindTexture_Err("THERMBASE", 0, 1);
    mbInitBlitEntry(ThermBlit[0], texture, 0);
    mbInitBlitEntry(*blits, MBOX_FindTexture_Err("THERMCOL", 0, 1), 0);
    mbBlitSetupVerts(*blits, -1.0f, -1.0f,
                     0.7890625f, 1.0f);
    mbBlitProject(*blits, 0, 27);

    x = gWorldInfo.worldsize[0];
    yCoord = gWorldInfo.worldsize[1];
    z = gWorldInfo.worldsize[2];
    length = sqrtf_accurate(x * x + yCoord * yCoord + z * z);
    therm_dist_scale = (f32)(1.0 / (0.7 * length));
}

/* 0x80055678 -- update the special-item proximity meter blits from the
 * distance between the two given points. */
void modify_thermometer(f32* a, f32* b)
{
    f32 d;
    f32 dx;
    f32 dy;
    f32 dz;

    if (mbBlitReset33F8(ThermBlit[0]) != 0 || sSpecialItem10 == 0) {
        mbBlitInit3414(ThermBlit[0], 1);
        mbBlitInit3414(ThermBlit[1], 1);
    } else {
        dx = a[0] - b[0];
        dy = a[1] - b[1];
        dz = a[2] - b[2];
        d = sqrtf_accurate(dx * dx + dy * dy + dz * dz);
        d = (f32)(d - 8.0);
        d = d * therm_dist_scale;
        {
            f64 clamped = d < 0.0f ? 0.0 : d > 1.0 ? 1.0 : d;
            d = (f32)clamped;
        }
        d = (f32)(1.0 - (1.0 - d) * (1.0 - d));
        if (hot_voice1 == 0 && d < 0.25) {
            hot_voice1 = 1;
            AudioRuneGetCloser(b);
        } else if (hot_voice2 == 0 && d < 0.025) {
            hot_voice2 = 1;
            AudioRuneIsNear(b);
        }
        d = (f32)(1.0 - d);
        mbBlitSetupVerts(ThermBlit[1], -1.0f, -1.0f,
                         (f32)((101.0 - 73.0 * d) / 128.0),
                         -1.0f);
        mbBlitProject(ThermBlit[1], 0, Round((f32)(73.0 * d)) + 27);
        mbBlitCalcY(ThermBlit[1], 102 - Round((f32)(73.0 * d)));
    }
}

/* 0x800553B4 -- initialize the four timer/thermometer HUD blits. */
void init_wave_timer(void)
{
    s32 i;
    s32 hide;
    s32 texture;

    if ((gCurLevel->flags & 4) != 0) {
        if ((gControllerButtons & 0x10) != 0) {
            wave_time_total = 100.99f;
        } else {
            wave_time_total =
                (f32)(0.99 + (f64)gCurLevel->wavetime);
        }
        wave_time_left = wave_time_total;
    }

    wave_timer_muted = 0;
    SandglassBlit[0] = MBCreateBlit(0, 0, 1, 1, -1, -1);
    SandglassBlit[1] = MBCreateBlit(0, 0, 1, 24, -1, -1);
    SandglassBlit[2] = MBCreateBlit(0, 0, 1, 106, -1, -1);
    SandglassBlit[3] = MBCreateBlit(0, 0, 63, 58, -1, -1);

    mbBlitCvtCoord(SandglassBlit[0], 63913.0f);
    mbBlitCvtCoord(SandglassBlit[1], 63911.0f);
    mbBlitCvtCoord(SandglassBlit[2], 63911.0f);
    mbBlitCvtCoord(SandglassBlit[3], 63912.0f);

    if ((gControllerButtons & 0x10) == 0) {
        if ((gCurLevel->flags & 4) != 0) {
            hide = 0;
        } else {
            hide = 1;
        }
    } else {
        hide = 1;
    }
    for (i = 0; i < 4; i++) {
        mbBlitInit3414(SandglassBlit[i], hide);
    }
    mbBlitInit3414(SandglassBlit[3], 1);

    texture = MBOX_FindTexture_Err("TIMER", 0, 1);
    mbInitBlitEntry(SandglassBlit[0], texture, 0);
    mbInitBlitEntry(SandglassBlit[1],
                    MBOX_FindTexture_Err("TIMER_SAND", 0, 1), 0);
    mbInitBlitEntry(SandglassBlit[2],
                    MBOX_FindTexture_Err("TIMER_SAND", 0, 1), 0);
    mbInitBlitEntry(SandglassBlit[3],
                    MBOX_FindTexture_Err("SAND_ANIM", 0, 1), 0);

    mbBlitSetupVerts(SandglassBlit[1], -1.0f, -1.0f,
                     0.1796875f, 0.5f);
    mbBlitProject(SandglassBlit[1], 0, 41);
    mbBlitSetupVerts(SandglassBlit[2], -1.0f, -1.0f,
                     0.8203125f, 1.0f);
    mbBlitProject(SandglassBlit[2], 0, 23);
}

/* 0x800552A4 -- animate the two halves of the loading thermometer. */
void modify_sandglass(f32 total, f32 current)
{
    f32 remaining = total - current;
    f32 progress = remaining / total;
    mbBlitSetupVerts(SandglassBlit[1], -1.0f, -1.0f,
                     (f32)((41.0 * progress + 23.0) / 128.0), -1.0f);
    mbBlitProject(SandglassBlit[1], 0, 41 - Round((f32)(39.0 * progress)));
    mbBlitCalcY(SandglassBlit[1], Round((f32)(39.0 * progress)) + 24);
    mbBlitSetupVerts(SandglassBlit[2], -1.0f, -1.0f,
                     (f32)((105.0 - 38.0 * progress) / 128.0), -1.0f);
    mbBlitProject(SandglassBlit[2], 0, Round((f32)(38.0 * progress)) + 23);
    mbBlitCalcY(SandglassBlit[2], 106 - Round((f32)(38.0 * progress)));
}


void do_wave_timer(void)
{
    s32 active;
    s32 i;

    if (level_intro_state != 0) {
        active = 0;
    } else {
        active = 1;
    }

    if ((gControllerButtons & 0x10) == 0) {
        if (active != 0 && (gCurLevel->flags & 4) &&
            SandglassBlit[3] != 0) {
            mbBlitInit3414(SandglassBlit[3], 0);
        }
        if (wave_time_left >
            1.0f + (f32)gCurLevel->wavetime) {
            wave_time_total = 5.0f;
            wave_time_left = 5.0f;
        }
    }

    if ((gCurLevel->flags & 4) &&
        (gGameBusy | gGameplayPauseTimer) == 0 &&
        (gControllerButtons & 4) == 0 && active != 0) {
        f32 nt;
        s32 oldi;

        oldi = (s32)wave_time_left;
        wave_time_left -= gClockFrameStep;
        nt = wave_time_left;
        if (nt <= 0.0) {
            for (i = 0; i < 4; i++) {
                if (SandglassBlit[i] != 0) {
                    MBRemoveBlit(SandglassBlit[i]);
                    SandglassBlit[i] = 0;
                }
            }
            wave_time_left = 0.0f;
            active = 0;
            if ((gControllerButtons & 0x10) != 0 &&
                (gGameOptions.startwave >> 8) == 12) {
                s32 player_index;
                Player* player;

                level_exit_code = 2;
                player = gPlayers;
                for (player_index = 0; player_index < 4;
                     player_index++, player++) {
                    if (player->state != INACTIVE) {
                        restore_pos[player_index][0] = player->pos[0];
                        restore_pos[player_index][1] = player->pos[1];
                        restore_pos[player_index][2] = player->pos[2];
                    }
                }
            } else {
                level_exit_code = 13;
            }
            init_got_it();
        } else if (wave_timer_muted == 0) {
            s32 n = (s32)nt;
            if (oldi != (s32)nt) {
                AudioFootstep(n);
                if (n == 8) {
                    AudioTimeRunsOut();
                } else if (n <= 5 && level_exit_code == 0) {
                    DoAudioTallySFX(n);
                }
            }
        }

        if (active != 0) {
            modify_sandglass((f32)(60.0 * wave_time_total),
                         (f32)(60.0 * wave_time_left));

            if ((gControllerButtons & 0x10) != 0) {
                DrawText(-256, 8, 6, TEXT_RGB_WHITE, "%.1f",
                         wave_time_total - wave_time_left);
            } else if ((gControllerButtons & 0x10) != 0) {
                DrawText(-256, 8, 6, TEXT_RGB_WHITE, "%.1f", wave_time_left);
            }
        }
    }
}

/* 0x80054E68 -- set-and-return the previous value of oldfps. */
s32 SetMaxFPS(s32 arg0)
{
    s32 old = oldfps;
    oldfps = arg0;
    return old;
}


s32 next_world(void)
{
    s32 world;
    s32 forced;
    s32 transitioning;
    s32 state = level_exit_code;
    s32 t2;
    register s32 selected;

    transitioning = is_level_transition(state);
    if (transitioning != 0) {
        t2 = 1;
    } else {
        t2 = 0;
    }
    forced = 0;
    if (state >= 2) {
        forced = 1;
    }
    if (t2) {
        world = gRecordWorldLevel;
        forced = 1;
    } else if (sLastWorldLevel < 0) {
        selected = gGameOptions.startwave;
        world = selected;
        if ((selected >> 8) >= NUMWORLDS) {
            world = sFirstWorldId;
        }
        level_exit_code = world + WORLD_OVERRIDE_BASE;
        forced = 1;
    } else {
        s32 i;

        world = -1;
        for (i = 0; i < 4; i++) {
            Player* player;
            state = (player = &gPlayers[i])->state;
            if (state != 0 && state != 2) {
                state = player->exit_dest;
                if (world < state) {
                    world = state;
                }
            }
        }
        if (world < 0) {
            world = sWorldDataConst;
        }
        if ((world >> 8) >= NUMWORLDS) {
            world = sFirstWorldId;
        }
    }
    ResolveWorldData(world);
    if (!forced && ((gCurLevel->enabled & 1) == 0)) {
        world = NextWorldLevel(1);
        ResolveWorldData(world);
    }
    return world;
}

/* 0x80054CDC -- flag if any of the 4 thresholds exceeds 120. */
s32 CheckSoftReset(void)
{
    s32 i;

    for (i = 0; i < 4; i++) {
        if (soft_reset[i] > 120) {
            gSoftResetPending = 1;
        }
    }
    return gSoftResetPending;
}

/* User-approved compatibility reconstruction (2026-09-08). Xbox STATS.OBJ
 * identifies a one-byte HistHero(int) no-op. Its original GameCube linkage
 * and caller identity remain unproven. Inlining this disabled statistics hook
 * preserves GC's otherwise unused player-mask loop without volatile accesses
 * or generated-code rewriting; it is not a recovered original definition. */
static inline void HistHero(int hero) {}

/* 0x80054230 - top-level per-frame game mode dispatcher. */
void game_main(void)
{
    s32 i;
    s32 v;
    s32 new_var;
    s32 reset_player;
    s32 cond;
    s32 flag;
    s32 lvl;
    s32 next;
    s32 all;
    s32 c;

    game_frame_count++;
    if (gGameMode & MODE_GROUP_GAME) {
        for (i = 0; i < 4; i++) {
            if (soft_reset[i] > 120) {
                gSoftResetPending = 1;
            }
        }
    }
    if (opt_quit_request && OptionsDone()) {
        opt_quit_request = 0;
        gGameMode = MG_OVER;
        gGameBusy = 0;
        AudioStopSelect();
        AudioSelectReset();
        AudioEndGame();
        game_over_timer = 0;
        game_mode_timer = 240;
        for (i = 0; i < 4; i++) {
            abort_player(i);
        }
        active_player_mask = 0;
        TriggerCameraEnd();
    }
    if (opt_restart_request) {
        if (gGameMode == MG_PLAY && gCurWorldIdx != 13) {
            if (OptionsDone()) {
                for (i = 0; i < 4; i++) {
                    kill_player(i);
                }
            }
        } else {
            opt_restart_request = 0;
        }
    }
    if (gGameMode & MODE_GROUP_ATTRACT) {
        if (gControllerButtons & 4) {
            if (!assigned_controller(0)) {
                assign_controller(0);
            }
        }
    }
    if (gSoftResetPending && gGameMode != MG_GAMEMOVIE) {
        while (!LoadGauntWorldDone(0, 1)) {
            serve_busy(-1);
        }
        while (!MBOX_BGLoadModelDone()) {
            serve_busy(-1);
        }
        while (FileSystemBusy()) {
            serve_busy(-1);
        }
        while (AudioSysUpdate(10)) {
            serve_busy(-1);
        }
        while (FileSystemBusy()) {
            serve_busy(-1);
        }
        bulletproof_printf("Audio Stop\n");
        AudioStopSelect();
        AudioSelectReset();
        bulletproof_printf("Reinit stuff\n");
        player_windows_on = 0;
        load_options();
        AudioClearInputFlag();
        init_targets();
        gSoftResetPending = 0;
        options_state = 0;
        end_all_optmenus();
        FireScrollReset();
        TriggerCameraEnd();
        TowerInit();
        for (reset_player = 0; reset_player < 4; reset_player++) {
            abort_player(reset_player);
        }
        bulletproof_printf("Reset Models\n");
        GameDataInit(-1, 0, -1);
        bulletproof_printf("Init attract\n");
        tower_preload_id = -1;
        select_model = -1;
        title_model = -1;
        AudioStopSelect();
        gLevelBeatenWorld = -1;
        gLevelBeatenLevel = -1;
        while (!MBOX_BGLoadModelDone()) {
        }
        init_attract_mode(MA_TITLESCREEN);
    }
    cond = is_level_transition(c = level_exit_code);
    flag = cond ? 1 : 0;
    SetPlayerVars();
    if (shrink_scale > old_shrink_scale && gGameMode == MG_PLAY) {
        AudioUnshrink();
    }
    c = gGameMode;
    switch (c) {
    case MA_CREDITS:
    case MA_TITLEMOVIE:
    case MA_MOVIE:
    case MA_INSTRUCT:
    case MA_SCREEN2D:
    case MA_CONTEST:
    case MA_DEMO:
    case MA_HSTABLE:
    case MA_FLYBY:
    case MA_TITLESCREEN:
        {
            switch (c) {
            default:
            case MA_CREDITS:
            case MA_HSTABLE:
                do_credits();
                goto attract_tail;
            case MA_SCREEN2D:
            case MA_CONTEST:
                if (!prefs_initted) {
                    prefs_initted = 1;
                    check_prefs_loaded();
                }
                do_screen2d();
                goto attract_tail;
            case MA_TITLEMOVIE:
            case MA_MOVIE:
                do_movie();
                goto attract_tail;
            case MA_TITLESCREEN:
                do_titlescreen();
                goto attract_tail;
            case MA_INSTRUCT:
            case MA_DEMO:
            case MA_FLYBY:
                world_update();
                do_items();
                do_enemies();
                enemy_update();
                do_flyby();
            attract_tail:
        if (gGameMode != MA_TITLESCREEN && gGameMode != MG_PLAYER_SELECT && screen2d_shown > 1) {
            v = new_start(-1);
            if (gGameMode & MODE_GROUP_ATTRACT) {
                if (gControllerButtons & 4) {
                    if (assigned_controller(0)) {
                        v = 1;
                    }
                }
            }
            if (v) {
                exit_attract_pending = 1;
            }
        }
                if (exit_attract_pending) {
                    if (ExitAttract()) {
                        exit_attract_pending = 0;
                        init_titlescreen();
                    }
                }
                break;
            }
        }
        break;
    case MG_PLAYER_SELECT:
        if (!(gGameOptions.skip & 1)) {
            WritePlayerInfo(-1);
        }
        if (gGameBusy) {
            break;
        }
        do_players();
        if (gGameMode == MA_TITLESCREEN) {
            break;
        }
        if (!do_player_select()) {
            break;
        }
        if (AudioSysUpdate(100000)) {
            break;
        }
        /* See the explicitly approved HistHero reconstruction above. */
        {
            Player* player = gPlayers;
            for (i = 0; i < 4; i++, player++) {
                if (active_player_mask & (1 << i)) {
                    HistHero(player->character);
                }
            }
        }
        init_next_level();
        break;
    case MG_MAPSCREEN:
        WritePlayerInfo(-1);
        if (do_mapscreen(flag) && !AudioSysUpdate(100000)) {
            ResolveWorldData(game_preload_wave);
            if (!init_gamemovie(flag)) {
                init_next_level();
            }
        } else {
            do_players();
        }
        break;
    case MG_GAMEMOVIE:
        c = do_gamemovie();
        if (c == 2) {
            init_shop(0);
        } else if (c) {
            init_next_level();
        }
        break;
    case MG_ROUND_START:
        gGameMode = MG_PLAY;
        WritePlayerInfo(-1);
        AudioMusicVolUpdate();
        if (!gGameBusy && gCurWorldIdx != 12) {
            level_play_ticks += gFrameTicks;
        }
        SetPlayerWindows(0);
        break;
    case MG_PLAY:
        show_path_cancel = 0;
        if (!(gGameBusy | gGameplayPauseTimer | gScriptedCameraState)) {
            if (good_wiz_exit_timer > 0) {
                if (countdown_ticks(&good_wiz_exit_timer, gFrameTicks) <= 0) {
                    good_wiz_exit_now = 1;
                }
            }
        }
        do_wave_timer();
        modify_thermometer(gThermometerPos, gCameras[0].attn);
        if (!level_intro_state) {
            StartCompass();
        }
        if (gCurWorldIdx == 13 && !options_state && !level_intro_state) {
            if (check_active_players()) {
                init_player_select(1);
                break;
            }
        }
        AudioMusicVolUpdate();
        if (!gGameBusy && gCurWorldIdx != 12) {
            level_play_ticks += gFrameTicks;
        }
        if (!active_player_mask) {
            gGameMode = MG_OVER;
            gGameBusy = 0;
            AudioStopSelect();
            AudioSelectReset();
            AudioEndGame();
            game_over_timer = 0;
            game_mode_timer = 240;
            for (i = 0; i < 4; i++) {
                abort_player(i);
            }
            active_player_mask = 0;
            TriggerCameraEnd();
            break;
        }
        world_update();
        do_items();
        do_enemies();
        enemy_update();
        if (do_players() && !sndFxUpdate(1)) {
            s32 flag2;
            lvl = (gLoadedWorld << 8) | (gLoadedLevel & 0xFF);
            if (!active_player_mask) {
                gGameMode = MG_OVER;
                gGameBusy = 0;
                AudioStopSelect();
                AudioSelectReset();
                AudioEndGame();
                game_over_timer = 0;
                game_mode_timer = 240;
                for (i = 0; i < 4; i++) {
                    abort_player(i);
                }
                active_player_mask = 0;
                TriggerCameraEnd();
                break;
            }
            AudioExitAnim(2, 0);
            if (lvl == sWorldDataConst) {
                tower_preload_id = -1;
                select_model = -1;
                title_model = -1;
                AudioStopSelect();
                gLevelBeatenWorld = -1;
                gLevelBeatenLevel = -1;
                game_preload_wave = next_world();
                ResolveWorldData(game_preload_wave);
                game_preload_model = init_mapscreen(120, 0);
                break;
            }
            next = -1;
            c = level_exit_code;
            cond = is_level_transition(c);
            /* GC normalizes this predicate again. Use it for the destination
             * decision, retaining the map-screen argument across later calls. */
            cond = cond ? 1 : 0;
            flag2 = cond;
            all = 1;
            for (i = 0; i < 4; i++) {
                v = gPlayers[i].state;
                if (v != 0 && v != 11) {
                    all = 0;
                }
            }
            if (all) {
                next = sWorldDataConst;
            } else if (cond) {
                next = gRecordWorldLevel;
            } else if (opt_restart_request) {
                next = sWorldDataConst;
            } else if (c == 0 || c == 12) {
                if (gBossType == E_GARM) {
                    init_gamemovie(E_GARM);
                    sLastWorldLevel = sWorldDataConst;
                    next = -2;
                } else if (gBossType == E_SKORNE2) {
                    init_gamemovie(E_SKORNE2);
                    sLastWorldLevel = sWorldDataConst;
                    next = -2;
                } else if ((s32)gLoadedWorld == 12) {
                    next = lvl + 1;
                } else if ((s32)gLoadedWorld == 5 && gLoadedLevel == 0) {
                    next = lvl + 1;
                } else if ((s32)gLoadedWorld == 6 && gLoadedLevel == 0) {
                    next = lvl + 1;
                } else {
                    next = sWorldDataConst;
                }
            }
            if (!all) {
                towerRecordLevelBeaten(gLoadedWorld, gLoadedLevel);
            }
            if (next != -2) {
                if (next == sWorldDataConst) {
                    init_shop(0);
                } else {
                    if (next >= 0) {
                        game_preload_wave = next;
                        ResolveWorldData(game_preload_wave);
                    } else {
                        game_preload_wave = sLastWorldLevel;
                    }
                    new_var = 120;
                    game_preload_model = init_mapscreen(new_var, flag2);
                }
            }
        } else {
            ProcessEffects();
            do_show_path();
        }
        break;
    case MG_SHOP:
        c = do_shop();
        if (c) {
            if (c == 2 && !shop_skip_players) {
                init_player_select(2);
            } else {
                init_next_level();
            }
        } else {
            do_players();
        }
        break;
    case MG_OVER:
        world_update();
        do_items();
        do_enemies();
        do_players();
        do_over();
        break;
    case MG_STATS:
        if (do_stats_display()) {
            init_gamemovie(E_GARM);
        } else {
            do_players();
        }
        break;
    case MA_VIEWMENU:
        if (pbDiagDrawMenu() == 2) {
            gGameMode = old_game_mode;
        }
        break;
    default:
        break;
    }
}

/* 0x8005412C -- categorise the loaded worlds and update the flow globals. */
void SetPlayerVars(void)
{
    s32 bossType = gBossType;
    s32 count1 = 0;
    s32 count2 = 0;
    s32 count3 = 0;
    Player* e;
    s32 i;
    s32 type;
    s32 playerFlags;

    old_shrink_scale = shrink_scale;
    time_stop_active = 0;
    shrink_scale = 1.0f;
    playing_player_mask = 0;
    for (i = 0; i < 4; i++) {
        type = (e = &gPlayers[i])->state;
        if (type != 0) {
            count1++;
            if (type != 2 && type != 3) {
                count2++;
            }
        }
        if (type == 1 || type == 5) {
            playing_player_mask |= (1 << i);
            count3++;
        }
        if (type == 1) {
            playerFlags = e->flags;
            if (playerFlags & 0x8) {
                time_stop_active = 1;
            }
            if (bossType < 0 && (playerFlags & 0x200)) {
                shrink_scale *= 0.667;
            }
        }
        e->hud_flags2 = 0;
    }
    SetNumPlayers(count1, count2, count3);
}

/* 0x80054070 -- load a world/level, measuring its heap usage. */
s32 reset_game_data(s32 arg0, s32 arg1, s32 arg2)
{
    s32 free;

    world_mem_used = BytesFree();
    gCurWorldIdx = -1;
    if (arg0 == sWorldDataConst) {
        LoadValidWave(sWorldDataConst, 0);
    } else if (arg0 >= 0) {
        arg2 = GauntLoadWorld(arg0, arg2);
    }
    free = BytesFree();
    world_mem_used = world_mem_used - free;
    show_path_cancel = 0;
    show_path = 0;
    lbl_803447F0 = 0;
    show_path_timer = 0;
    NewWorld(0);
    init_players();
    ResetEnemies();
    ResetItems();
    ClearControls();
    BossInit();
    GameCameraInit();
    BossCameraInit();
    return arg2;
}

/* 0x8005403C -- lock the model box, then run AtreeListLock. */
void LockModels(s32 arg0)
{
    MBOX_LockModels(arg0);
    AtreeListLock(arg0);
}

/* 0x80053D08 -- tear down the current front-end/world state and load a wave. */
s32 GameDataInit(s32 wave, s32 mode, s32 loadResult)
{
    s32 result;
    f32 zero;

    EndFireScroll();
    DeleteOptionBlits();
    Compass = 0;
    SumnerEnd();
    AudioStopSelect();
    good_wiz_enabled = 0;
    Randomize(WORLD_RANDOM_SEED);
    good_wiz_state = 0;
    ResetPlayerMissiles();
    ClearAllPlyrData();
    InitializeClockIRQ();
    vibrators_off();

    if ((gControllerButtons & 0x10) != 0) {
        LoadWorldData();
    }

    if (tower_preload_id >= 0) {
        WorldRestoreInitState();
        MBOX_ResetUnlockedModels(2);
        AtreeInitLists(2);
        ResetTexmods();
        result = reset_game_data(wave, mode, loadResult);
    } else if (loadResult < 0) {
        bulletproof_printf("Starting wave %d... MEM=%d\n", wave, BytesFree());
        if (wave >= 0 && wave != sWorldDataConst) {
            result = -1;
            tower_preload_id = result;
            select_model = result;
            title_model = result;
            AudioStopSelect();
            gLevelBeatenWorld = result;
            gLevelBeatenLevel = result;
        }

        InitErrors(2, -1);
        if (wave == sWorldDataConst && (gGameMode & MODE_GROUP_ATTRACT) == 0) {
            MBOX_ResetUnlockedModels(2);
            AtreeInitLists(2);
        } else {
            MBOX_ResetUnlockedModels(1);
            AtreeInitLists(1);
        }

        zero = 0.0f;
        MBCompVertScaleAddUV(0, 0, zero, zero, zero, zero, zero);
        ResetTexmods();
        bulletproof_printf("  Worlds... MEM=%d\n", BytesFree());
        ResetWorlds();
        bulletproof_printf("  Enemies... MEM=%d\n", BytesFree());
        InitEnemies();
        bulletproof_printf("  Items... MEM=%d\n", BytesFree());
        InitItems();
        bulletproof_printf("  Critters... MEM=%d\n", BytesFree());
        CritterInit();
        bulletproof_printf("  Game... MEM=%d\n", BytesFree());
        result = reset_game_data(wave, mode, -1);
        bulletproof_printf("  Done. MEM=%d\n", BytesFree());
    } else {
        MBOX_ResetUnlockedModels(2);
        AtreeInitLists(2);
        zero = 0.0f;
        MBCompVertScaleAddUV(0, 0, zero, zero, zero, zero, zero);
        ResetTexmods();
        result = reset_game_data(wave, mode, loadResult);
    }

    transition_blit = 0;
    white_texture = MBOX_FindTexture("AAAWHITE", 0);
    glow_tex = MBOX_FindTexture("FONT32_GLOW", 0);
    button_x_tex = MBOX_FindTexture("BUTTON_X", 0);
    button_tri_tex = MBOX_FindTexture("BUTTON_TRI", 0);
    button_sq_tex = MBOX_FindTexture("BUTTON_SQ", 0);
    button_o_tex = MBOX_FindTexture("BUTTON_O", 0);
    button_l_tex = MBOX_FindTexture("BUTTON_L", 0);
    button_r_tex = MBOX_FindTexture("BUTTON_R", 0);
    button_u_tex = MBOX_FindTexture("BUTTON_U", 0);
    button_d_tex = MBOX_FindTexture("BUTTON_D", 0);
    AudioRegisterMenu();
    InitLighting(0);
    return result;
}

/* 0x80053C70 -- pick Atree list sizes from the current game-mode id. */
void AllocMBMem(void)
{
    switch (gGameMode) {
    case MA_MOVIE:
    case MG_MAPSCREEN:
    case MA_SCREEN2D:
        AtreeAlloc(64, 64);
        break;
    case MG_SHOP:
    case MA_TITLESCREEN:
        AtreeAlloc(3584, 3072);
        break;
    default:
        AtreeAlloc(-1, -1);
        break;
    }
}

/* 0x80053B88 -- finish async tower loading, then initialize the selected level. */
void LoadTowerAndSelect(void)
{
    u32 timeout = pbLoad + 900;

    if (select_model < 0) {
        GameDataInit(-1, 0, -1);
        SelectLoadStart();
        while (SelectLoadDone() == 0) {
            if (pbLoad > timeout) {
                FatalError("LoadTowerAndSelect Timeout", WORLD_LOAD_TIMEOUT_ERROR);
            }
        }
    }
    if (tower_preload_id < 0) {
        GameDataInit(sWorldDataConst, 1, -1);
        FontInitSpecial("shopatt9", 8);
        ShopLoadData();
        LoadItems();
        tower_preload_id = LoadGauntWorldStart(sWorldDataConst);
        if (gDemoMode == 0) {
            opt_force_player = 0;
        }
    } else {
        GameDataInit(-1, 1, -1);
    }
}

/* 0x80053B60 -- start something at slot 1. */
void ShowLoading(void)
{
    LoadGauntWorldDone(1, 0);
}

/* 0x80053B20 -- reset the selection/flow globals and stop select audio. */
void EndTower(void)
{
    tower_preload_id = -1;
    select_model = -1;
    title_model = -1;
    AudioStopSelect();
    gLevelBeatenWorld = -1;
    gLevelBeatenLevel = -1;
}

/* 0x80053A68 -- create/refresh the loading-screen blit. */
void TransitionBlitShow(s32 arg0)
{
    f32 coord;
    s32 sz;

    if (arg0 != 0) {
        coord = 100.0f;
        sz = 384;
    } else {
        sz = 320;
        coord = 64100.0f;
    }
    if (transition_blit == 0) {
        void* tex = MBOX_FindTexture("TRANSITION_SCREEN", 0);
        transition_blit = MBCreateBlit(0, tex, 0, 0, 512, sz);
    }
    mbBlitProject(transition_blit, 0, sz);
    mbBlitCvtCoord(transition_blit, coord);
    MBBlitSetAlpha(transition_blit, 0);
    mbBlitInit3414(transition_blit, 0);
}

/* 0x80053A38 -- hide the blit at transition_blit if present. */
void TransitionBlitHide(void)
{
    if (transition_blit != 0) {
        mbBlitInit3414(transition_blit, 1);
    }
}

/* 0x80053A10 -- clear two per-enemy fields for all 25 enemy records. */
void init_moving_objects(void)
{
    Enemy* e = gEnemies;
    s32 i;

    for (i = 0; i < 25; i++, e++) {
        e->state = INACTIVE;
        e->objgrp.node = 0;
    }
}


void init_next_level(void)
{
    s32 t;
    s32 state = level_exit_code;
    s32 inTower;
    s32 isSelect;
    s32 i;
    Player* p;

    t = is_level_transition(state);
    if (t != 0) {
        inTower = 1;
    } else {
        inTower = 0;
    }
    if (state == 2) {
        isSelect = 1;
    } else {
        isSelect = 0;
    }

    opt_restart_request = 0;
    AudioReset(0);
    ClearErrors();
    gGameMode = MG_ROUND_START;
    gGameBusy = 0;
    good_wiz_exit_timer = 0;
    good_wiz_exit_now = 0;
    players_must_stop = 0;
    show_path_count = 0;
    show_path_old = 0;
    old_shrink_scale = 1.0f;
    shrink_scale = 1.0f;
    lbl_803447C8 = 0;
    lbl_803447C4 = 0;

    if (tower_preload_id < 0) {
        next_world();
        if (game_preload_wave != sLastWorldLevel) {
            game_preload_model = -1;
        }
        level_exit_code = 0;
        GameDataInit(sLastWorldLevel, 1, game_preload_model);
        AllocMBMem();
    } else {
        GameDataInit(sWorldDataConst, 1, tower_preload_id);
        AllocMBMem();
    }

    InitLighting(1);
    gNextLevelWorld = gCurWorldIdx;
    gNextLevelLevel = gCurLevelIdx;
    game_preload_model = -1;
    SetScrollLevelMsgList(0, gCurLevel->name);
    {
        Enemy* e = gEnemies;
        for (i = 0; i < 25; i++, e++) {
            e->state = 0;
            e->objgrp.node = 0;
        }
    }
    sumnerUpdatePresence();
    GauntWorldInit();
    SetupDynGrid();
    CreateDynobjGrid();

    if (gCurWorldIdx == 13) {
        s32 one = 1;
        for (i = 0, p = gPlayers; i < 4; i++, p++) {
            Player* player = p;
            s32 st = player->state;
            if (st == 1) {
                player_store_in_save(p);
            } else if (st == 11) {
                PlayerRestoreState(i);
                player->state = one;
            }
        }
        EnterTower();
    }

    if (gCurWorldIdx != 12 && inTower == 0) {
        level_play_ticks = 0;
    }

    InitCamera(0);
    {
        for (i = 0, p = gPlayers; i < 4; i++, p++) {
            p->exit_dest = sLastWorldLevel;
            p->node = 0;
            p->atree_root = 0;
            if ((active_player_mask & (1 << i)) && p->state != INTOWER) {
                Player* player = p;
                player->state = ACTIVE;
                load_player(i);
                add_target(player->mat);
                LoadPlyrData(i, player->character, 1);
                if (isSelect != 0) {
                    f32* v;
                    CopyMat3(gIdentityMatrix, player->mat);
                    v = restore_pos[i];
                    player->pos[0] = v[0];
                    player->pos[1] = v[1];
                    player->pos[2] = v[2];
                    UpdatePlayerWorldMat(player, 0);
                }
            }
            setup_player_display(i);
        }
    }

    if (inTower == 0) {
        for (i = 0; i < 4; i++) {
            Player* player = &gPlayers[i];
            if (player->state != INACTIVE) {
                if (gCurWorldIdx == 13) {
                    PlayerSaveState(i, 0);
                } else if (gCurWorldIdx != 12) {
                    PlayerSaveState(i, 1);
                }
                {
                    s32* experience;
                    /* Preserve GC's field-address-before-test idiom. The
                     * pointer names the real exp member, then updates it;
                     * its original local spelling is not known. */
                    if (*(experience = &player->exp) == 0) {
                        *experience = 1;
                        player->save.saved = 0;
                    }
                }
            }
        }
        camera_mode_level(0);
        exit_progress = 0;
        GetRightPath();
    } else {
        LoadAllRecords();
        gRecordWorldLevel = -1;
    }

    BGMusicStart();
    SetPlayerWindows(0);
    StdCamInit(inTower);
    do_items();
    do_enemies();
    init_wave_timer();
    init_thermometer();
    AudioMusicVolUpdate();
    {
        s32 mt = gCurWorldIdx;
        if (mt != 12) {
            welcome_timer = 300;
        }
        if (mt == 13) {
            for (i = 0, p = gPlayers; i < 4; i++, p++) {
                if (p->state == ACTIVE) {
                    p->save_backup = p->save;
                }
            }
        }
    }
}

/* 0x80053420 -- second-stage game/audio init (main() calls this). */
void game_init_data(void)
{
    // lint-allow-next-line FM003: User-approved compatibility reservation (2026-09-08): retail reserves 8 otherwise unaccessed bytes beyond the recovered save area; their original source identity remains unknown. No runtime reads or writes are added.
    u8 unrecovered_stack[8];

    InitPlayerControls();
    ControlsUpdate();
    AnimInit();
    AtreeInitLists(0);
    AudioRegisterMenu();
    AudioResetInput();
    AudioRegisterMenu();
    game_frame_count = 0;
    lbl_803447C0 = 0;
    gLanguageId = 0;
    lbl_80344830 = 99999;
    sfx_alt_sounds = 0;
    hidden_chars_allowed = 1;
    ControlsUpdate();
    InitLighting(0);
    gSoftResetPending = 0;
    gGameMode = MA_MOVIE;
    lbl_80344758 = 0;
    gRecordWorldLevel = -1;
    reset_sel_menu();
    player_windows_on = 0;
    reset_attract_mode();
    ControlsUpdate();
    bulletproof_printf("Initializing Audio...\n");   /* "Initializing Audio..." */
    AudioInit();
    bulletproof_printf("Loading Audio...\n");  /* "Loading Audio..."      */
    while (AudioSysUpdate(1) != 0) {
        serve_busy(-1);
    }
    bulletproof_printf("Loading Game.\n");  /* "Loading Game."         */
    ControlsUpdate();
    ResetCount = 0;
}

/* 0x800533E4 -- reload player data / models / weapons / world. */
void ResetModels(void)
{
    reset_players();
    LoadPdataFile();
    setup_player_models();
    UnloadWeaponsPowerups();
    LoadPowerups(0);
    LoadWeapons();
    LoadWorldData();
}


s32 do_stats_display(void)
{
    Player* p;
    int i;
    int stalled = 0;
    int done = 1;

    DrawTextKeepScale(0.75f, -256, 0, 7, TEXT_RGB_WHITE, stats_title);
    for (i = 0, p = gPlayers; i < 4; i++, p++) {
        if (p->state != 1 && p->state != 5 && p->state != 4) {
            continue;
        }
        disp_pname(p);

        switch (p->shop_x) {
        case 0:
            tbuf_enemies[i] = tbuf_generators[i] = tbuf_treasures[i] =
                (tbuf_playtime[i] == 0);
            tbuf_timer[i] = 480;
            p->shop_x++;
            tbuf_step[i] = CHAR_STAT(p).enemies_killed / 60;
            if (tbuf_step[i] < 1) {
                tbuf_step[i] = 1;
            }
        case 1:
            done = 0;
            if (tally_enemies(p)) {
                p->shop_x++;
                tbuf_step[i] = CHAR_STAT(p).generators_destroyed / 60;
                if (tbuf_step[i] < 1) {
                    tbuf_step[i] = 1;
                }
            } else {
                stalled = 1;
            }
            disp_enemies(p);
            break;
        case 2:
            done = 0;
            disp_enemies(p);
            if (tally_generators(p)) {
                p->shop_x++;
                tbuf_step[i] = CHAR_STAT(p).gold_found / 60;
                if (tbuf_step[i] < 1) {
                    tbuf_step[i] = 1;
                }
            } else {
                stalled = 1;
            }
            disp_generators(p);
            break;
        case 3:
            done = 0;
            disp_enemies(p);
            disp_generators(p);
            if (tally_treasures(p)) {
                p->shop_x++;
                tbuf_step[i] = (int)(CHAR_STAT(p).total_playtime / 60.0f);
                if (tbuf_step[i] < 60) {
                    tbuf_step[i] = 60;
                }
                if (tbuf_step[i] < 1) {
                    tbuf_step[i] = 1;
                }
            } else {
                stalled = 1;
            }
            disp_treasures(p);
            break;
        case 4:
            p->shop_x++;
        case 5:
            done = 0;
            disp_enemies(p);
            disp_generators(p);
            disp_treasures(p);
            if (tally_playtime(p)) {
                p->shop_x++;
            } else {
                stalled = 1;
            }
            disp_playtime(p);
            break;
        case 6:
            done = 0;
            disp_enemies(p);
            disp_generators(p);
            disp_treasures(p);
            disp_playtime(p);
            if ((tbuf_timer[i] -= gFrameTicks) <= 0) {
                p->shop_x++;
            }
            break;
        default:
            disp_enemies(p);
            disp_generators(p);
            disp_treasures(p);
            disp_playtime(p);
            break;
        }
    }
    WritePlayerInfo(-1);
    AudioCountDown(stalled);
    if (done) {
        for (i = 0; i < 4; i++) {
            MBRemoveBlit(stats_bg_blit[i]);
        }
        AudioStopMusicA();
    }
    return done;
}

/* 0x800521E8 -- animate the loading-timer HUD, arm attract on timeout. */
void do_over(void)
{
    s32 idx;
    s32 flag = gGameBusy;
    s32 oldTimer = game_over_timer;
    s32 newTimer;
    MBTextMsg* txt;
    char* textData;

    game_over_timer = oldTimer + gFrameTicks;
    newTimer = game_over_timer;
    idx = (newTimer - 60) >> 3;
    if (oldTimer < 60 && newTimer >= 60) {
        AudioGameOver();
    }
    if (idx < 0) {
        idx = 0;
    } else if (idx > 9) {
        idx = 9;
    }
    SetDrawStringScale(2.0f);
    txt = (MBTextMsg*)DrawStringText(-256, 120, 6, TEXT_RGB_WHITE, 169, 0);
    RestoreDrawStringScale();
    textData = txt->text;
    textData[idx] = 0;
    if (flag != 0) {
        return;
    }
    {
        s32 remaining = countdown_ticks(&game_mode_timer, gFrameTicks);
        if (remaining > 0) {
            return;
        }
    }
    tower_preload_id = -1;
    select_model = -1;
    title_model = -1;
    AudioStopSelect();
    gLevelBeatenWorld = -1;
    gLevelBeatenLevel = -1;
    attract_after_game = 1;
    init_attract_mode(MA_MOVIE);
}

/* 0x80052134 -- update the option marker's visibility and screen position. */
void UpdateCompass(void)
{
    s32 i;

    if (Compass != 0) {
        if (options_state != 0 ||
            optionsAudioAndPrefs30[6] == 0) {
            MBTreeSetFlags(Compass, 1, 0);
        } else {
            MBTreeClearFlags(Compass, 1, 0);
            MBWindowTo3D(CompassPos, &gMBCurWindow->cam,
                         ((MBObject*)Compass)->mat[3], CompassZ);
            for (i = 0; i < 3; i++) {
                ((MBObject*)Compass)->scale[i] = CompassScale;
            }
            MBTreeSetAlpha(Compass, CompassAlpha, 0);
        }
    }
}

/* Xbox exposes StartCompass as a standalone function; GC embeds this
 * same creation sequence in game_main. A native whole-link control verifies
 * that mwld discards the unused outlined body and its exception records. */
void StartCompass(void)
{
    if (Compass == 0) {
        Compass = MBOX_NewObject("COMPASS", 0, gMBOverlayDistObjNode, 8);
    }
}

/* this file's .sbss (0x80344760..0x80344838), defined after the code and in
 * reverse address order (MWCC allocates .sbss in reverse order of definition) */
s32 lbl_80344830;
s32 sfx_alt_sounds;
s32 hidden_chars_allowed;
u32 active_player_mask;
s32 sLastWorldLevel;
s32 level_exit_code;
f32 wave_time_left;
f32 wave_time_total;
s32 wave_timer_muted;
s32 good_wiz_exit_timer;
s32 good_wiz_exit_now;
s32 players_must_stop;
s32 game_frame_count;
s32 lbl_803447FC;
s32 lbl_803447F8;
s32 show_path_timer;
s32 lbl_803447F0;
s32 show_path;
s32 show_path_count;
s32 show_path_cancel;
s32 playing_player_mask;
s32 time_stop_active;
f32 shrink_scale;
f32 old_shrink_scale;
s32 exit_progress;
s32 level_play_ticks;
s32 lbl_803447C8;
s32 lbl_803447C4;
s32 lbl_803447C0;
s32 gScriptedCameraState;
s32 level_intro_state;
s32 wave_end_state;
void* transition_blit;
void* ThermBlit[2];
s32 world_mem_used;
void* white_texture;
void* Compass;
u8 prefs_initted;
s32 exit_attract_pending;
s32 hot_voice1;
s32 hot_voice2;
s32 old_game_mode;
s32 ResetCount;
s32 show_path_old;
s32 gGameMode;
s32 game_mode_timer;
s32 game_over_timer;
s32 gGameplayPauseTimer;
s32 num_joined_players;
s32 num_live_players;
s32 gNumPlayers;
s32 num_playing_players;
