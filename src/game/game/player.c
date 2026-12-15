/* game/game/player.c: 0x80074640-0x8008091c, merged from 83 single-function units. */
#include "common.h"
#pragma auto_inline off

/* ---- from game/ml_text.h ---- */
#ifndef GAME_ML_TEXT_H
#define GAME_ML_TEXT_H

/* ---- from types.h ---- */
#ifndef TYPES_H
#define TYPES_H

typedef signed char s8;
typedef signed short s16;
typedef signed long s32;
typedef signed long long s64;
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef unsigned long long u64;

typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile u64 vu64;
typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;
typedef volatile s64 vs64;

typedef float f32;
typedef double f64;
typedef volatile f32 vf32;
typedef volatile f64 vf64;

typedef int BOOL;
typedef unsigned int uint;
typedef unsigned long size_t;

#define TRUE 1
#define FALSE 0

#ifndef NULL
#define NULL 0
#endif

#ifdef __MWERKS__
#define DECL_SECT(name) __declspec(section name)
#define WEAKFUNC __declspec(weak)
#define ASM asm
#else
#define DECL_SECT(name)
#define WEAKFUNC
#define ASM
#endif

#define SECTION_INIT DECL_SECT(".init")

#ifdef __MWERKS__
#define ATTRIBUTE_ALIGN(n) __attribute__((aligned(n)))
#else
#define ATTRIBUTE_ALIGN(n)
#endif

#endif

/* ---- end types.h ---- */

/* ML_TEXT entry points. Existing GC exports are retained until a coordinated
 * rename; in particular the color setter returns the previous signed color. */
void dbgTextInit(void);
void dbgTextPrintfCell(s32 color, s32 x, s32 line, void *fmt, ...);
void dbgTextPrintfCol(s32 x, s32 line, void *fmt, ...);
void dbgTextPrintfPx(s32 color, s32 x, s32 line, void *fmt, ...);
void xyechofc(s32 color, s32 x, s32 line, void *fmt, ...);
void xyechof(s32 x, s32 line, void *fmt, ...);
s32 text_set_color(s32 color);
void text_clear(void);

#endif

/* ---- end game/ml_text.h ---- */
/*
 * player.c -- GCN PLAYER.OBJ (shell3D.pdb module .\Release\PLAYER.OBJ), FULL MODULE.
 *
 * Per-player game logic + the in-game player HUD: the parent/grab attachment
 * ops used by critters and PlayerMotion, the per-frame HUD writers (health,
 * gold, items, rune stones, power meter, "IT" tag), the experience/level
 * math, potion magic launch, the master per-frame driver do_players(), and
 * (back slice) damage/death/lifecycle, the per-character save image, model
 * loading, powerups, see-thru, got-it ticker and mini-inventory.
 *
 * CLAIM (extended to the whole module 2026-07-27):
 * .text       0x800745D0..0x8008091C  (92 GC functions)
 * extab       0x80006900..0x80006B30  (70 entries x 8)
 * extabindex  0x8000A5D0..0x8000A918  (70 entries x 12)
 *
 * Not claimed yet: .data (potionicon tables at 0x80124C70.., blit pos tables
 * 0x8011FC48.., hidden-char table 0x80120618, pup-cheat table 0x801209E4),
 * .bss (HUD/state block 0x80274EA0..0x80275AE0 + player records), .sdata
 * (welcome/it globals 0x80344AF0..), .sdata2 pool (0x80347608 "XRay" onward).
 *
 * BOUNDARY EVIDENCE:
 *  - FRONT seam OPTIONS | PLAYER at 0x800745D0: see options.c header
 *    (extabindex run + sdata2/sdata seams; last OPTIONS entry:
 *    fn 0x80074548 -> extab 0x800068F8 / extabindex 0x8000A5D0).
 *  - BACK seam PLAYER | PMOTION at 0x8008091C: extabindex is fn-address
 *    ordered; the entry at 0x8000A918 is {fn 0x8008091C (get_player_pos,
 *    PMOTION.OBJ's first fn), extab 0x80006B30} -- so PLAYER.OBJ's extab
 *    run ends exactly at 0x80006B30 / extabindex at 0x8000A918.  All 53
 *    back-slice extab entries are contiguous 8-byte records.
 *
 * GC function order does NOT match the Xbox PDB listing (Xbox /Gy reorder);
 * names anchored by behavior + strings + caller symmetry:
 *
 *   0x800745D0 PlayerAttacking     (G) action-state query [critter.c 0x8003BAFC]
 *   0x80074640 PlayerUnsetParent   (G) detach from carrier, clear 0x20/0x4000 [critter.c]
 *   0x800746B0 PlayerUnsetGrabbed  (G) release grab, optional pos restore [PlayerMotion x4]
 *   0x80074734 PlayerSetParent     (G) attach to carrier node + offset [critter.c]
 *   0x80074818 PlayerSetGrabbed    (G) grab attach, optional pos [PlayerMotion x4]
 *   0x800748BC del_player_blits    (G) hide all per-player HUD blits [auxscreen]
 *   0x800749D8 WritePlayerInfo     (G) per-frame HUD driver (one/all players)
 *   0x80074B74 show_crystals       (L) picked-up crystal/fang/coin ticker
 *   0x80074D64 ShowRuneStones      (G) rune/crystal collection icons (welcome_timer)
 *   0x80074F78 write_health_and_items (L) name/level/health/keys/potions writer
 *   0x800755C4 debug_player_pos    (L) floor name + pos + facing debug text
 *   0x80075798 write_gold          (L) gold counter (right-aligned, 99999 cap)
 *   0x80075894 draw_power_meter    (L) turbo meter bar + flash states
 *   0x80075D18 setup_player_display(G) rebuild the 6 portrait-frame blits
 *   0x800760C8 get_display_mode    (G) player state -> HUD display mode
 *   0x800761B0 AddExp              (G) score exp (recurses into familiar)
 *   0x80076440 ModifyExp           (L) exp delta + level-up/down loop
 *   0x800765B8 ExpToLevel          (G) inverse level curve (99..1 scan)
 *   0x80076618 LevelToExp          (G) level curve
 *   0x8007664C PlayerGiveGold      (G) gold add, 99999 cap
 *   0x80076684 start_magic         (G) potion-magic FX/sound launcher
 *   0x80076998 do_players          (G) per-frame master driver [gamemain]
 *
 * BACK SLICE names (same rules; all Xbox-listed unless marked GC-only):
 *   0x80077BF0 PlayerProcessScale      0x80077D04 PlayerSelecting
 *   0x80077D38 do_exit (L)             0x80077FBC do_weakening (L)
 *   0x80078108 all_players_go_to_same_level (L)
 *   0x800781C0 PlayerOnMovingObject    0x80078260 OtherPlayerOnOtherMovingObject
 *   0x800782D8 do_heal_players         0x800784E0 heal_player
 *   0x8007857C player_max_health       0x800785CC damage_player
 *   0x80078E0C player_can_be_damaged   0x80078E54 kill_player
 *   0x80079100 inactivate_player       0x80079484 abort_player
 *   0x80079770 GetPlayerColPos         0x8007979C GetPlayerPos
 *   0x800797C8 remove_player_geo       0x80079A6C change_player
 *   0x80079B38 new_player              0x80079BA0 clear_player
 *   0x80079D94 activate_player         0x80079F44 load_player
 *   0x8007A3B8 PlayerLoadSaveFile      0x8007A4D4 PlayerWriteSaveFile
 *   0x8007A560 PlayersRestoreHealth    0x8007A614 PlayerRestoreState
 *   0x8007A6DC PlayerSaveState         0x8007A7A4 player_get_from_save
 *   0x8007AA4C player_store_in_save    0x8007AC58 player_save_controls
 *   0x8007ACC8 check_player_atts        0x8007AE68 set_player_default_atts
 *   0x8007AEF0 load_player_geo ("PLAYER.OBJ NODE EXISTS BEFORE LOAD")
 *   0x8007B558 set_hidden_player ("Access?".."Rand??" cheat strings)
 *   0x8007BEC8 load_player_model ("players\\%s\\sfx%s")
 *   0x8007C008 load_player_model_sub ("players\\%s\\%s(%d0)","..\\anim")
 *   0x8007C1D8 SetupPlayerTexMods      0x8007C230 DoPlayerTexMods [items.c]
 *   0x8007C298 init_players            0x8007C3FC create_player_blits (L, GC-only name)
 *   0x8007C938 reset_players           0x8007C998 setup_player_models
 *   0x8007CA8C GetMaxPlayerModelSize (L)  0x8007CC30 PlayerModel
 *   0x8007CC48 PlayerProcessPowerups (0x18F8; implemented, see body note)
 *   0x8007E540 PlayerProcessSkinFX (L)    0x8007E950 PlayerProcessMikeyPUP
 *   0x8007EC24 AppendBigapePowerupsToScene  0x8007ECB0 AppendItemToLevel
 *   0x8007EDE8 do_see_thru (L; end_see_thru inlined)
 *   0x8007F32C ClosestChest (L)        0x8007F4A8 player_get_powerup_state
 *   0x8007F580 PlayerAddPowerup        0x8007F704 PlayerIncSpeed
 *   0x8007F760 PlayerIncMagic          0x8007F7BC PlayerIncArmor
 *   0x8007F818 PlayerIncFight (Inc* stat index proven by 0xA98/9C/A0/A4
 *   displacement scan; GC order is Xbox order REVERSED)
 *   0x8007F874 PlayerUpdateAtts (player_max_att auto-inlined x4)
 *   0x8007FAB4 SetPlayerWindows        0x8007FC80 do_got_it_8007FC80 (L)
 *   0x80080158 kill_got_it             0x800801EC add_got_it
 *   0x80080270 init_got_it             0x800802E4 UpdatePlayerWorldMat
 *   0x8008033C mini_inventory_update   0x80080718 mini_inventory_draw_label
 *   0x800807CC mini_inventory_find_previous_selectable_item
 *   0x80080854 mini_inventory_find_next_selectable_item
 *   0x800808D4 mini_inventory_setup ("INVENTORY")
 *
 * Xbox fns NOT present as GC symbols (auto-inlined into the hosts above,
 * inlined-shared-helper law): player_dies + drop_keys (kill_player /
 * inactivate_player / abort_player), end_see_thru (do_see_thru),
 * player_max_att (PlayerUpdateAtts x4), PlayerRestoreState's copy loop
 * (inactivate_player), LevelDeltaExp, GetFight..GetMissileSpd accessors,
 * PlayerUsePowerup / DropMikey /
 * player_find_powerup_from_typemask (PlayerProcessPowerups giant),
 * SetDebugNode/clearDebugNode, hide_power_meter, write_health, WriteName,
 * IncLevel/SetPlayerLevel/IncAtt, UserYes, CopyPlayer, def_char_type,
 * save_player_atts/load_player_atts, anybody_playing, advance_ok,
 * ReplaceTree (recovered below), DropMikey (inlined or hosted elsewhere).
 * Xbox/PS2 PlayerProcessFamiliar corresponds to GC PlayerProcessSkinFX;
 * it is not part of the seven-way temporary powerup tree selection.
 *
 * MATCH STATUS (2026-07-27 wiring pass, cflags_demo probed best on both
 * compilers): BYTE-EXACT (reloc-name noise only): PlayerAttacking,
 * PlayerUnsetParent, PlayerUnsetGrabbed, PlayerSetGrabbed, PlayerGiveGold,
 * del_player_blits.  NEAR: LevelToExp (isel: lis+add vs addis on the 0x28550
 * tail -- 3 spellings tried), ExpToLevel (ctr-loop matched; same lis-hoist
 * isel + renumber), WritePlayerInfo (renum: p/i r27<->r28 web swap only).
 * PlayerSetParent: target spills the 3 fsubs deltas to stack slots before
 * the calls (no saved FPRs); scalar temps, d[3] array and inlined VecSub all
 * keep them in f26-f31 -- structural lever still missing.  The remaining
 * bodies are faithful Ghidra transcriptions pending match passes (biggest
 * first: do_players, write_health_and_items, draw_power_meter,
 * setup_player_display, start_magic).
 *
 * BACK-SLICE MATCH STATUS (2026-07-27 extension pass):
 * BYTE-EXACT (0 real diff lines): SetupPlayerTexMods, DoPlayerTexMods,
 * PlayerModel, kill_got_it, init_got_it, add_got_it, mini_inventory_setup.
 * These prove the player_multiple_models[]/got_it[] static layouts (their displacements
 * link off in-TU statics, so they land exact pre-flip).
 * BSS-POOLING GATE (opcode-identical, displacement-only): GetPlayerPos,
 * GetPlayerColPos, PlayerSelecting, new_player, change_player,
 * player_can_be_damaged, all_players_go_to_same_level and every other fn
 * touching gPlayerRecords: the TARGET pools all player-record accesses off
 * potion_blit_idx (.bss block base, -0xC40 from the records), so our
 * extern-based displacements differ by construction until the flip-time
 * .bss claim; gPlayerRecords itself must stay extern gPlayers
 * (Matching shopquery pin).  NOT a per-fn matching failure -- do not grind.
 * All other back-slice bodies are faithful Ghidra transcriptions pending
 * match passes (biggest first: PlayerProcessPowerups (skeleton -- real body
 * needed), set_hidden_player, damage_player, do_see_thru, load_player,
 * load_player_geo, do_got_it_8007FC80, create_player_blits, mini_inventory_update).
 *
 * FLIP GATES (claimcheck): .bss 0xC40 (the HUD block below -- size exact),
 * .data 0x5C (jumptable), .rodata 0x104 (strings), .sdata2 0x198 (pool)
 * need claims when this TU flips to Matching.
 *
 * gPlayerRecords = gPlayers ([4] x 0x335C player records; stays lbl_ --
 * Matching shopquery.c references it).  HUD .bss layout (PLAYER.OBJ's own):
 *   0x80274EA0 potion_blit_idx[5]   potion-type -> texture id (the Xbox name
 *                                potionicon_tab is the char *[5] at 0x8011FCD4)
 *   0x80274EB4 hod_blit[4]         hand-of-death (shards&0x1000) icons
 *   0x80274EC4 quest_blit[4]       QUEST_ICON blits
 *   0x80275394 tbuf[...]           sprintf scratch (tbuf+0xE truncation)
 *   0x80275880 rune13_blit[4]      13th-rune icons
 *   0x80275890 pm_blit[4][7]       power-meter blit septet
 *   0x80275900 key_blit[4][4]      key icons
 *   0x80275940 crystal_blit[4][8]  crystal icons (welcome display)
 *   0x802759C0 rune_blit[4][12]    rune-stone icons
 *   0x80275A80 frame_blit[4][6]    portrait frame set (own symbol frame_blit)
 *   (interior of potion_blit_idx / mini_inv -- .bss unclaimed, extern here)
 *
 * Player-record field offsets confirmed by this slice (extends player.h map):
 *   0x010 respawn char, 0x074 scene node, 0x0DC saved pos[3], 0x10C magic power,
 *   0x6C8 icon node, 0x828/0x82C power target/level, 0x834 quest flag,
 *   0x838 parent-anchor pos[3], 0x844 anchor fwd[3], 0x8C4/0x8C8 floor,
 *   0x8D4 world-obj flags (0x4000 = parented), 0x8F0 action id,
 *   0x91C/0x920 counters, 0x928/0x92C/0x930 got-item id/timer/count,
 *   0x964/0x966 HUD flag words (0x20 = attached), 0xA60 display mode,
 *   0xA80 name[8], 0x1EB4 health f32, 0x1EB8 keys, 0x1EBC potions,
 *   0x1EC0 exp, 0x1EC4 gold, 0x1ECA rune/shard mask, 0x32FC potion types,
 *   0x3324 level, 0x3338 motion state, 0x3340/0x3344 meter flash state/timer.
 */

/* types.h: already included above */
/* ---- from game/options.h ---- */
#ifndef GAME_OPTIONS_H
#define GAME_OPTIONS_H

/* types.h: already included above */

/* Debug/game option words (Xbox shell3D.pdb struct OPTIONS, type 0x3f45,
 * size 0x30; the Xbox global is `Options`). The GameCube object is
 * gGameOptions (.bss 0x80257590, 0x30 bytes). */
typedef struct OPTIONS {
    /* 0x00 */ s32 no_damage;
    /* 0x04 */ s32 unlimited;
    /* 0x08 */ s32 gen_active;
    /* 0x0C */ s32 players;
    /* 0x10 */ s32 items;
    /* 0x14 */ s32 showcam;
    /* 0x18 */ s32 fly;
    /* 0x1C */ s32 showfps;
    /* 0x20 */ s32 showpos;
    /* 0x24 */ s32 startwave;
    /* 0x28 */ s32 testai;
    /* 0x2C */ s32 skip;
} OPTIONS;

extern OPTIONS gGameOptions;

#endif

/* ---- end game/options.h ---- */
/* ---- from game/controls.h ---- */
#ifndef GAME_CONTROLS_H
#define GAME_CONTROLS_H

/* types.h: already included above */

/* Per-player assembled control state (Xbox shell3D.pdb struct PLAYERCONTROL,
 * type 0x6187, size 0x3C; every offset is verified by controls.c's own
 * accesses on the GameCube). The four records are `PlayerControl`. */
typedef struct PLAYERCONTROL {
    /* 0x00 */ u32 inactive;     /* clear/hold-off countdown */
    /* 0x04 */ s32 levels;       /* held buttons */
    /* 0x08 */ s32 edges;        /* new presses (new_* family reads) */
    /* 0x0C */ s32 repedges;     /* auto-repeat edges */
    /* 0x10 */ s32 specialdelay; /* special-move cooldown */
    /* 0x14 */ s32 special;      /* CheckSpecials result this frame */
    /* 0x18 */ s32 lastspecial;  /* last special id */
    /* 0x1C */ f32 joyang;       /* analog stick state */
    /* 0x20 */ f32 joymag;
    /* 0x24 */ f32 fireang;
    /* 0x28 */ f32 firemag;
    /* 0x2C */ s32 scheme;       /* enum CTRL_SCHEME: control scheme (SpecialData row) */
    /* 0x30 */ s32 rumble;       /* abHasActuator */
    /* 0x34 */ s32 autoaim;
    /* 0x38 */ s32 autoattack;
} PLAYERCONTROL;

extern PLAYERCONTROL PlayerControl[4];

#endif

/* ---- end game/controls.h ---- */
/* ---- from game/gamemode.h ---- */
#ifndef GAME_GAMEMODE_H
#define GAME_GAMEMODE_H

/*
 * e_mode -- the game-mode vocabulary held in the global `gGameMode`.
 *
 * Source of names + values: shell3D.pdb "enum e_mode", see
 * research/xbox_symbols/misc.h.  Every value below was re-verified against
 * that dump verbatim (the dump spells them in decimal; the hex spelling here
 * is the same value in the form the GC target disassembly compares against),
 * and the declaration order is the PDB's own -- note MG_WORLD_SELECT precedes
 * MG_ROUND_START there, which is why they appear out of numeric order.
 *
 * The mode id carries its group in the high bits: 0x8000 marks the
 * attract-loop modes (MA_*) and 0x4000 the in-game modes (MG_*), which is why
 * the code tests `gGameMode & 0x8000` / `& 0x4000` to classify a mode without
 * listing its members.  The bare M_* ids are the ungrouped/base modes and the
 * low byte of a grouped id is its M_* counterpart (MG_SHOP 0x4012 -> M_SHOP
 * 18), so the three families are one numbering scheme, not three.
 *
 * This header holds no prototypes and no aggregate types: it is pure enum
 * text, so adopting it is a value-identity respelling that constant-folds and
 * is byte-neutral by construction
 * (claim.law.raw-offset-form-supplies-value-identity-not-addressing-shape).
 * It is deliberately NOT the place for a gamemain.h with declarations -- see
 * claim.gamemode-enum-needs-a-header-owner.20260831.v1.
 */
enum e_mode {
    M_CREDITS         = 0,
    M_TITLEMOVIE      = 1,
    M_MOVIE           = 2,
    M_INSTRUCT        = 3,
    M_SCREEN2D        = 4,
    M_CONTEST         = 5,
    M_DEMO            = 6,
    M_HSTABLE         = 7,
    M_FLYBY           = 8,
    M_TITLESCREEN     = 9,
    M_VIEWMENU        = 10,
    M_PLAYER_SELECT   = 11,
    M_ROUND_START     = 12,
    M_WORLD_SELECT    = 13,
    M_GAMEMOVIE       = 14,
    M_MAPSCREEN       = 15,
    M_PLAY            = 16,
    M_VICTORY         = 17,
    M_SHOP            = 18,
    M_LEVEL_ADVANCE   = 19,
    M_OVER            = 20,
    M_ENDING          = 21,
    M_STATS           = 22,
    M_GWIZ_SPEECH     = 23,
    M_CHAR_MANAGEMENT = 24,

    MA_CREDITS        = 0x8000,
    MA_TITLEMOVIE     = 0x8001,
    MA_MOVIE          = 0x8002,
    MA_INSTRUCT       = 0x8003,
    MA_SCREEN2D       = 0x8004,
    MA_CONTEST        = 0x8005,
    MA_DEMO           = 0x8006,
    MA_HSTABLE        = 0x8007,
    MA_FLYBY          = 0x8008,
    MA_TITLESCREEN    = 0x8009,
    MA_VIEWMENU       = 0x800A,

    MG_PLAYER_SELECT  = 0x400B,
    MG_WORLD_SELECT   = 0x400D,
    MG_ROUND_START    = 0x400C,
    MG_GAMEMOVIE      = 0x400E,
    MG_MAPSCREEN      = 0x400F,
    MG_PLAY           = 0x4010,
    MG_VICTORY        = 0x4011,
    MG_SHOP           = 0x4012,
    MG_LEVEL_ADVANCE  = 0x4013,
    MG_OVER           = 0x4014,
    MG_ENDING         = 0x4015,
    MG_STATS          = 0x4016,
    MG_GWIZ_SPEECH    = 0x4017
};

/*
 * Family-bit masks for the groups described above.
 *
 * DERIVATION (from the enum values alone, then corroborated at every use
 * site).  Partitioning all 49 e_mode constants by their high bits gives a
 * clean, disjoint three-way split with no exceptions:
 *
 *   bit 0x8000 set : exactly the 11 MA_* ids, MA_CREDITS(0x8000) through
 *                    MA_VIEWMENU(0x800A) -- i.e. base ids 0..10.
 *   bit 0x4000 set : exactly the 13 MG_* ids, MG_PLAYER_SELECT(0x400B)
 *                    through MG_GWIZ_SPEECH(0x4017) -- i.e. base ids 11..23.
 *   neither set    : exactly the 25 bare M_* ids, 0..24.
 *   both set       : NO constant.  The two groups are disjoint, and no
 *                    grouped id's low bits collide with the other group's
 *                    (MA_* covers base 0..10, MG_* covers base 11..23), so
 *                    `& 0x8000` and `& 0x4000` each select one whole family
 *                    and nothing else.
 *
 * The names come from the enum's own prefixes -- MA_ = attract, MG_ = game --
 * not from an interpretation of behaviour; the use sites merely agree.  They
 * do: gamemain.c tests `& 0x8000` inside the attract-loop dispatch itself
 * (the MA_FLYBY arm's `attract_tail`) and to let a start press assign a
 * controller, and gauntworld.c writes `(gGameMode & 0x8000) && gGameMode !=
 * MA_DEMO && gGameMode != MA_INSTRUCT`, excluding two MA_* ids from the very
 * set the mask selects.  The `& 0x4000` sites are in-game-session work --
 * per-player display setup, shard checks, per-player timers.
 *
 * Spelled as macros rather than enumerators deliberately: an e_mode
 * enumerator would assert these masks are themselves modes (they are not),
 * and a macro expanding to the identical literal token keeps every converted
 * site byte-identical by construction rather than by constant folding.
 */
#define MODE_GROUP_ATTRACT 0x8000
#define MODE_GROUP_GAME    0x4000

#endif /* GAME_GAMEMODE_H */

/* ---- end game/gamemode.h ---- */
/* ---- from game/player.h ---- */
#include "game/player.h"

/* ---- end game/player.h ---- */
/* game/atree.h: already included above */
/* ---- from game/effect.h ---- */
#ifndef GAME_EFFECT_H
#define GAME_EFFECT_H

/* types.h: already included above */
/* game/atree.h: already included above */

/*
 * SFX live-effect record and effect-definition tables for Gauntlet Dark Legacy.
 *
 * Reconstructed from the Xbox debug PDB (research/xbox_symbols/misc.h):
 *   struct effect       -> Effect        (Id=3298, Size=0xF0)
 *   struct EFFECTHEADER -> EffectHeader  (Id=3354, Size=0x0C)
 *   struct EFFECTINFO   -> (documented below; Id=3504, Size=0x28)
 *   enum   fx_type      (Id spanning 0..217, MAXEFFECTTYPES=218)
 *   enum   DMG_TYPE
 *
 * Every field offset below was VERIFIED against the GameCube (GUNE5D) target
 * asm of the SFX.OBJ effect routines (ZeroEffect@0x800979D4,
 * FindEffectIdx@0x80097394, ChangeEffect, DeleteEffect, ProcessEffects):
 *   - stride is 0xF0  (ZeroEffect/FindEffectIdx: "mulli rX,rIdx,240")
 *   - node   @+0x14   (ChangeEffect: lwz r,20(effect))
 *   - atree  @+0x18   (ChangeEffect: lwz r,24(effect); deref .root at +0)
 *   - type   @+0x60   (FindEffectIdx: stw 0,96(effect) before DeleteEffect)
 *   - flags  @+0x64   (FindEffectIdx: lwz 0,100; andis. ...; ZeroEffect same)
 *   - endtime@+0x68   (FindEffectIdx: lfs f,104(effect) life compare)
 *   - vel[3]@+0x80, pyrvel[3]@+0x8c, colrad@+0x98, weight@+0xa0,
 *     dragx@+0xa4, dragz@+0xa8, fxhit@+0xbe, fxmorph@+0xc0, fxmorph2@+0xc2,
 *     hit_audio@+0xcc, wall_sound@+0xd0, streak@+0xd4, minendtime@+0x70,
 *     damagedelay@+0x7c, childfx@+0xe8  (all confirmed in ZeroEffect stores).
 * The GC layout matches the Xbox `struct effect` byte-for-byte. (The earlier
 * hand notes of node@+0x04 / flags@+0x54 / timer@+0x58 were off by 0x10 and
 * are superseded by the asm above.)
 *
 * Live effect array : Effects[64]   @ .bss 0x80285BB8  (64 * 0xF0 = 0x3C00)
 * Active-slot count : NumEffects    @ .sbss 0x80344BDC (high-water mark)
 * Effect def table  : EffectInfo[]  @ .bss 0x80285018  (0xBA0 = 248 * 0x0C,
 *                     entries are EffectHeader: [atreeheader*, zmod, alpha])
 */

/* Shared engine types referenced only by pointer; defined by their own
 * subsystems. Forward declarations keep this header self-contained. */
struct mbnode;      /* MB (model-behaviour) scene node */
struct polyinst;    /* streak / poly instance          */
struct item;        /* pickup item spawned by an effect */
struct atreeheader; /* animation-tree header (def table) */

/* Effect / SFX kind. `Effect.type` selects the def-table row. */
typedef enum fx_type {
    FX_NONE = 0,
    FX_HIT = 1,
    FX_DMG = 2,
    FX_DIE = 3,
    FX_BLOODDMG = 4,
    FX_BLOODDIE = 5,
    FX_BLOOD1 = 6,
    FX_BLOOD2 = 7,
    FX_BLOOD3 = 8,
    FX_BLOOD4 = 9,
    FX_FIREHIT = 10,
    FX_FIREDMG = 11,
    FX_FIREDIE = 12,
    FX_ELECHIT = 13,
    FX_ELECDMG = 14,
    FX_ELECDIE = 15,
    FX_LIGHTHIT = 16,
    FX_LIGHTDMG = 17,
    FX_LIGHTDIE = 18,
    FX_ACIDHIT = 19,
    FX_ACIDDMG = 20,
    FX_ACIDDIE = 21,
    FX_EXPLODE = 22,
    FX_EXPSMALL = 23,
    FX_EXPBARREL = 24,
    FX_EXPPOISON = 25,
    FX_EXPPOISON2 = 26,
    FX_EXPPOISON3 = 27,
    FX_EXPRING = 28,
    FX_EXPCHEST = 29,
    FX_GENDEST = 30,
    FX_CHESTDEST = 31,
    FX_ITEMDEST = 32,
    FX_DESTSMOKE = 33,
    FX_START_MAGIC = 34,
    FX_MAGIC_FIRE = 35,
    FX_MAGIC_ELEC = 36,
    FX_MAGIC_LIGHT = 37,
    FX_MAGIC_ACID = 38,
    FX_SHIELD_FIRE = 39,
    FX_SHIELD_ELEC = 40,
    FX_SHIELD_LIGHT = 41,
    FX_SHIELD_ACID = 42,
    FX_MAGIC_THROW_FIRE = 43,
    FX_MAGIC_THROW_ELEC = 44,
    FX_MAGIC_THROW_LIGHT = 45,
    FX_MAGIC_THROW_ACID = 46,
    FX_HEALFOOD = 47,
    FX_HEALGOLD = 48,
    FX_HEALTRAP = 49,
    FX_HEALENEMY = 50,
    FX_MAGICHEAL = 51,
    FX_BREATHE_FIRE = 52,
    FX_BREATHE_ACID = 53,
    FX_BREATHE_ELEC = 54,
    FX_SHLDFX_ELEC = 55,
    FX_BOSS_BREATHE = 56,
    FX_LEVELUP_YEL = 57,
    FX_LEVELUP_BLU = 58,
    FX_LEVELUP_RED = 59,
    FX_LEVELUP_GRE = 60,
    FX_COMBO_SPHERE = 61,
    FX_COMBO_YEL = 62,
    FX_COMBO_BLU = 63,
    FX_COMBO_RED = 64,
    FX_COMBO_GRE = 65,
    FX_BLOCK = 66,
    FX_ENTER = 67,
    FX_BAG_THROW = 68,
    FX_BAG_HIT = 69,
    FX_GEM_ORANGE = 70,
    FX_GEM_RED = 71,
    FX_GEM_PURPLE = 72,
    FX_GEM_CYAN = 73,
    FX_GEM_GREEN = 74,
    FX_GEM_YELLOW = 75,
    FX_GEM_WHITE = 76,
    FX_GEM_BLACK = 77,
    FX_GET_GARG = 78,
    FX_GET_RUNE = 79,
    FX_SUICIDEEXP = 80,
    FX_GENFX1 = 81,
    FX_GENFX2 = 82,
    FX_GENFX3 = 83,
    FX_ALTHIT = 84,
    FX_ALTDIE = 85,
    FX_ENEATK1 = 86,
    FX_ENEATK2 = 87,
    FX_ENEDEATH1 = 88,
    FX_ENEDEATH2 = 89,
    FX_LEGEND1 = 90,
    FX_LEGEND2 = 91,
    FX_LEGENDHLD = 92,
    FX_LEGENDPRJ = 93,
    FX_WORLD_EXP = 94,
    FX_DEATH_HEALTH = 95,
    FX_DEATH_EXP = 96,
    FX_CUSTOM1 = 97,
    FX_CUSTOM_LAST = 217,
    MAXEFFECTTYPES = 218
} fx_type;

/* Damage class + modifier bitmask. `Effect.damagetype` combines a base class
 * (DMG_NORMAL..DMG_MAXTYPES) with modifier bits (DMG_KNOCKBACK and up). */
typedef enum DMG_TYPE {
    DMG_NORMAL = 0,
    DMG_FIRE = 1,
    DMG_ELEC = 2,
    DMG_LIGHT = 3,
    DMG_ACID = 4,
    DMG_MAXTYPES = 5,
    DMG_KNOCKBACK = 0x10,
    DMG_KNOCKDOWN = 0x20,
    DMG_BLOWNAWAY = 0x40,
    DMG_STUN = 0x80,
    DMG_KNOCKOVER = 0x100,
    DMG_MAGIC = 0x200,
    DMG_EXPLODE = 0x400,
    DMG_POISONGAS = 0x800,
    DMG_DEATHSTUN = 0x1000,
    DMG_SPIKE = 0x2000,
    DMG_GRABBED = 0x4000,
    DMG_THROWN = 0x8000,
    DMG_WHIRLWIND = 0x10000,
    DMG_ARROW = 0x20000,
    DMG_FBALL = 0x40000,
    DMG_3WAY = 0x80000,
    DMG_SUPER = 0x100000,
    DMG_REFLECT = 0x200000,
    DMG_5WAY = 0x400000,
    DMG_HEAL = 0x800000,
    DMG_NOHITFX = 0x1000000,
    DMG_TURBO = 0x2000000,
    DMG_STICKY = 0x4000000,
    DMG_BOSSHIT = 0x8000000,
    DMG_HAMMER = 0x10000000,
    DMG_RAPIDFIRE = 0x20000000,
    DMG_LOW = 0x40000000
} DMG_TYPE;

/*
 * Effect-definition table entry (Xbox `struct EFFECTHEADER`, 0x0C bytes).
 * This is the element type of the runtime EffectInfo[] table @0x80285018:
 * a resolved animation-tree pointer plus the per-def z-bias and alpha.
 */
typedef struct EffectHeader {
    struct atreeheader* atree; /* 0x00 resolved anim-tree for this def   */
    s32 zmod;                  /* 0x04 z-bias applied to the effect polys */
    s32 alpha;                 /* 0x08 base alpha / blend for the effect  */
} EffectHeader; /* size 0x0C */

/*
 * Live SFX effect record. One entry per active on-screen effect;
 * ProcessEffects walks the Effects[64] pool each frame.
 * Xbox `struct effect`, size 0xF0 -- GC layout verified identical.
 */
typedef struct Effect {
    f32 lightcolor[4];         /* 0x00 dynamic light RGBA emitted by fx   */
    f32 lightrad;              /* 0x10 dynamic light radius               */
    struct mbnode* node;       /* 0x14 owning scene node                  */
    atree atree;              /* 0x18 runtime animation tree (0x48)       */
    fx_type type;              /* 0x60 which effect kind (enum fx_type)   */
    s32 flags;                 /* 0x64 runtime state bits                 */
    f32 endtime;               /* 0x68 life timer / death time            */
    f32 maxtime;               /* 0x6c total lifetime                     */
    f32 minendtime;            /* 0x70 earliest allowed end time          */
    f32 morphtime;             /* 0x74 time to morph into fxmorph         */
    f32 webtime;               /* 0x78 web/link timer                     */
    f32 damagedelay;           /* 0x7c delay before damage is applied     */
    f32 vel[3];                /* 0x80 linear velocity                    */
    f32 pyrvel[3];             /* 0x8c pitch/yaw/roll angular velocity    */
    f32 colrad;                /* 0x98 collision radius                   */
    f32 mindp;                 /* 0x9c min dot-product for facing tests   */
    f32 weight;                /* 0xa0 gravity weight                     */
    f32 dragx;                 /* 0xa4 horizontal drag                    */
    f32 dragz;                 /* 0xa8 vertical drag                      */
    f32 damage;                /* 0xac damage dealt on hit                */
    f32 hitscale;              /* 0xb0 hit scaling factor                 */
    DMG_TYPE damagetype;       /* 0xb4 damage class + modifier bitmask    */
    f32 damageradius;          /* 0xb8 splash/AoE radius                  */
    s16 owner;                 /* 0xbc spawning entity index              */
    s16 fxhit;                 /* 0xbe fx spawned on hit (fx_type)        */
    s16 fxmorph;               /* 0xc0 fx to morph into                   */
    s16 fxmorph2;              /* 0xc2 second morph fx                    */
    s16 hitcount;              /* 0xc4 remaining hits                     */
    s16 debugcount;            /* 0xc6 debug counter                      */
    f32 fxfade;                /* 0xc8 fade rate                          */
    s32 hit_audio;             /* 0xcc sound id played on hit             */
    s32 wall_sound;            /* 0xd0 sound id played on wall impact     */
    struct polyinst* streak;   /* 0xd4 trailing streak poly instance      */
    f32 streakfwdmul;          /* 0xd8 streak forward multiplier          */
    f32 streakscale;           /* 0xdc streak width scale                 */
    struct mbnode* dmgdebug;   /* 0xe0 damage debug node                  */
    struct mbnode* targetnode; /* 0xe4 homing / attach target node        */
    s16 childfx;               /* 0xe8 child fx slot index (-1 = none)    */
    s16 id;                    /* 0xea unique effect id                   */
    struct item* additem;      /* 0xec item to spawn on completion        */
} Effect; /* size 0xF0 */

/*
 * Authoring/source effect-def struct (Xbox `struct EFFECTINFO`, 0x28 bytes):
 *   char desc[32];  int zmod;  int alpha;
 * The name string is resolved to an atree pointer at load time, producing the
 * runtime EffectHeader rows above; the GC EffectInfo[] global holds the
 * resolved EffectHeader form, so the source struct is documented here only.
 */

#endif /* GAME_EFFECT_H */

/* ---- end game/effect.h ---- */
/* ---- from game/leveldata.h ---- */
#ifndef GAME_LEVELDATA_H
#define GAME_LEVELDATA_H

/* types.h: already included above */

/* level_data - the active level descriptor (gCurLevel @ 0x8034483C points
 * at one of these).
 *
 * Authoritative field names + offsets: Xbox shell3D.pdb dump,
 *   research/xbox_symbols/misc.h -> "struct level_data // Size=0x10c (Id=3267)".
 *
 * GC offset verification (2026-08-30), three independent anchors:
 *   +0x60 camera     matches newcam.c's documented "+0x60 = active CAMERA*"
 *   +0x9C plevel     matches DamageItem's gold-ramp f32 read (matched region)
 *   +0xCC..0xDC gen_health..trap_damage
 *                    match items.c's generator/trap tuning reads
 * GC offset verification (2026-08-30 secondary enemy.c de-fakematch pass),
 * four more anchors confirmed by fnasm.py displacement + byte-gate (two of
 * the five converting functions are byte-exact MATCHED, unchanged after):
 *   +0xAC ene_health do_enemy_attack(x0)/damage_enemy(fight-threshold)/
 *                    init_enemy(scale) - lfs ...,172(rN) in all three
 *   +0xB0 ene_speed  do_enemies per-type speed-table refresh -
 *                    lfs ...,176(rN)
 *   +0xBC ene_damage do_enemy_attack(x2, MATCHED fn unchanged)/damage_enemy(x3)
 *                    suicide-explosion scale - lfs ...,188(rN)
 *   +0xC0 ene_mrate  move_logic30 (MATCHED fn unchanged) dead-end timer -
 *                    lfs ...,192(rN)
 * See attempt.enemy-c-defakematch-tupass.20260830.v2.
 * GC offset verification (2026-08-30 gauntworld-defake2 pass), two more:
 *   +0xB4 ene_visrad ProcessEnemyItem (game/world/gauntworld.c) - fnasm.py on the
 *                    TARGET showed `lwz r3,0(0) @gCurLevel; lfs f0,180(r3)`
 *                    at both call sites; the pre-existing source had
 *                    `*(f32*)(gCurLevel + 180)` with NO `(u8*)` cast, so it
 *                    scaled by sizeof(level_data) instead of by 1 - a real
 *                    latent bug, not just an unnamed offset. Casting/naming
 *                    it fixed the bug and improved ProcessEnemyItem's real diff
 *                    (299 -> 293); see attempt.gauntworld-defake2-tupass.
 *   +0xA8..0xDC (difficulty..trap_damage, all 14 consecutive f32 fields)
 *                    ResolveWorldDataPointers's per-level float-normalise
 *                    loop (byte-exact MATCHED, unchanged after conversion)
 *                    touches offsets 168/172/.../220 in lockstep 4-byte
 *                    steps with zero gaps - independently confirms this
 *                    whole span's stride/order against the struct below
 *                    (does not by itself confirm the Xbox NAMES for the
 *                    still-unmarked fields in this span, only the layout).
 * Remaining fields carry the Xbox names unverified; verify a field's
 * displacement against GC target asm before relying on it in matching work.
 */

struct camera_data;   /* Xbox camera_data 0x6C (misc.h Id=3269) */
struct audio_data;
struct map_data;
struct bosscam_data;

typedef struct level_data {
    s32   flags;              /* 0x00 */
    s16   enabled;            /* 0x04 */
    s16   setup;              /* 0x06 */
    char  name[4];            /* 0x08 */
    s16   wavetime;           /* 0x0C */
    s16   dummy;              /* 0x0E */
    char  prep[4];            /* 0x10 */
    char  title[16];          /* 0x14 */
    char  audbank[16];        /* 0x24 */
    char  movie[16];          /* 0x34 */
    s32   bosstype;           /* 0x44 */
    s32   earlyenemies;       /* 0x48 */
    s16   enemytype[6];       /* 0x4C */
    s16   camidx;             /* 0x58 */
    s16   audidx;             /* 0x5A */
    s16   mapidx;             /* 0x5C */
    u8    align0[2];          /* 0x5E */
    struct camera_data*  camera;   /* 0x60 GC-VERIFIED (newcam bounds) */
    struct audio_data*   audio;    /* 0x64 */
    struct map_data*     mapdata;  /* 0x68 */
    struct bosscam_data* bosscam;  /* 0x6C */
    u8    fog[0x1C];          /* 0x70 fog_data (misc.h Id near 3267) */
    s16   bosscamidx;         /* 0x8C */
    s16   maxenemies;         /* 0x8E */
    s16   rune;               /* 0x90 */
    s16   legend;             /* 0x92 */
    f32   musicvol;           /* 0x94 */
    f32   soundvol;           /* 0x98 */
    f32   plevel;             /* 0x9C GC-VERIFIED (DamageItem gold ramp) */
    f32   xpmul;              /* 0xA0 */
    f32   damagemul;          /* 0xA4 */
    f32   difficulty;         /* 0xA8 */
    f32   ene_health;         /* 0xAC GC-VERIFIED (enemy.c fight threshold/scale) */
    f32   ene_speed;          /* 0xB0 GC-VERIFIED (do_enemies speed-table refresh) */
    f32   ene_visrad;         /* 0xB4 GC-VERIFIED (ProcessEnemyItem lfs 180(rN)) */
    f32   ene_attack;         /* 0xB8 */
    f32   ene_damage;         /* 0xBC GC-VERIFIED (enemy.c suicide-explosion scale) */
    f32   ene_mrate;          /* 0xC0 GC-VERIFIED (move_logic30 dead-end timer) */
    f32   ene_mspeed;         /* 0xC4 */
    f32   ene_macc;           /* 0xC8 */
    f32   gen_health;         /* 0xCC GC-VERIFIED (items generator tuning) */
    f32   gen_rate;           /* 0xD0 */
    f32   gen_max;            /* 0xD4 */
    f32   trap_rate;          /* 0xD8 */
    f32   trap_damage;        /* 0xDC */
    s32   shop_maxgold;       /* 0xE0 */
    s32   shop_maxkills;      /* 0xE4 */
    s32   shop_maxexp;        /* 0xE8 */
    f32   ambient;            /* 0xEC */
    f32   lightdir[3];        /* 0xF0 */
    f32   lightcolor_fp[3];   /* 0xFC */
    f32   lightinten;         /* 0x108 */
} level_data;                 /* size 0x10C */

#ifdef __MWERKS__
/* offset-exact size guard */
typedef char _level_data_size_check[sizeof(level_data) == 0x10C ? 1 : -1];
#endif

#endif /* GAME_LEVELDATA_H */

/* ---- end game/leveldata.h ---- */
/* ---- from game/worldobj.h ---- */
#ifndef GAME_WORLDOBJ_H
#define GAME_WORLDOBJ_H

/* types.h: already included above */

/* WorldObj - one node in the Gauntlet world scene-graph (Xbox "WORLD.OBJ").
 *
 * Authoritative field names + offsets come from the Xbox shell3D.pdb dump:
 *   research/xbox_symbols/misc.h  ->  "struct worldobj // Size=0x3c (Id=3253)".
 *
 * Every offset below was re-verified against the GameCube (GUNE5D) DOL asm of
 * src/game/world/world.c (WorldObjGetAllFlags, NewWorldObject, CreateWorldNode,
 * FindWORLDOBJ) via tools/gdl/fnasm.py.  The GC layout is identical to the Xbox
 * layout - same fields, same offsets, same 0x3C stride (CreateWorldNode/
 * FindWORLDOBJ index the array with `mulli ...,60`).
 *
 * GC vs Xbox notes:
 *   - flags lives at 0x10 on BOTH targets (an earlier work-order guess of
 *     "flags@0" was wrong; asm reads `lwz r0,16(r3)`).
 *   - src/game/world/world.c's local struct named 0x2C "child" and 0x2E
 *     "sibling"; that is inverted.  The asm shows 0x2E is recursed into with the
 *     current node passed as parent (= childidx) while 0x2C is iterated at the
 *     same tree level (= nextidx), matching the authoritative Xbox names used
 *     here: nextidx@0x2C, childidx@0x2E.
 *   - The struct is fully packed on both targets: every field is naturally
 *     aligned and contiguous, so no explicit padding members are required.
 */

struct mbnode; /* g3d/mb display node (opaque here) */

typedef struct worldobj {
    char           desc[16];       /* 0x00 name / strcmp key ("PSYS" etc.)    */
    s32            flags;          /* 0x10 object flag word                    */
    s16            triggertype;    /* 0x14                                     */
    s8             triggerstate;   /* 0x16                                     */
    s8             ptriggerstate;  /* 0x17 previous trigger state             */
    struct worldobj* parent;       /* 0x18 parent link (OR'd by GetAllFlags)  */
    f32            pos[3];         /* 0x1C x, y, z                            */
    struct mbnode* nodeptr;        /* 0x28 g3d display node                    */
    s16            nextidx;        /* 0x2C next-sibling index (-1 = none)      */
    s16            childidx;       /* 0x2E first-child index (-1 = none)       */
    f32            rad;            /* 0x30 bounding radius                     */
    s8             checked;        /* 0x34 traversal visited flag             */
    s8             nocol;          /* 0x35 no-collision flag                   */
    s16            nctris;         /* 0x36 collision triangle count           */
    s32            ctriidx;        /* 0x38 collision triangle index           */
} WorldObj;                        /* sizeof == 0x3C                          */

#ifdef __MWERKS__
/* offset-exact size guard (included by world.c and enemy.c) */
typedef char _worldobj_size_check[sizeof(WorldObj) == 0x3C ? 1 : -1];
#endif

#endif /* GAME_WORLDOBJ_H */

/* ---- end game/worldobj.h ---- */
/* ---- from game/mbnode.h ---- */
#ifndef GAME_MBNODE_H
#define GAME_MBNODE_H

/* types.h: already included above */

/* mbnode - one node of the MB scene graph (the handle every placed object,
 * player, enemy, critter and effect hangs its geometry from).
 *
 * The layout is the Xbox shell3D.pdb record `struct mbnode // Size=0x80
 * (Id=3249)` in research/xbox_symbols/misc.h, adopted here field for field.
 * Before this header the same record existed only as a partial file-local
 * view in src/game/sfx/sfx.c, so every other consumer addressed it with raw
 * byte offsets; those offsets are what pinned the layout on GameCube, and
 * each one below is annotated with the access that proves it:
 *
 *   mat[3][0..2]  0x30/0x34/0x38  the node's world translation row -
 *                 f32 stores in sfx.c (SfxSetNodePos), gauntworld.c
 *                 ProcessItemWobjs (WorldObj.nodeptr + 48/52/56) and player.c
 *                 do_players (PF(p->mbnode, 0x30..0x38, f32)).
 *   scale[0..2]   0x40/0x44/0x48  three consecutive f32 stores in sfx.c
 *                 (SfxScaleNode, which also divides by each parent's scale)
 *                 and gauntworld.c ProcessItems's see-thru overlay.
 *   alpha         0x53            gauntworld.c ProcessItemWobjs reads it as a u8
 *                 and feeds 255 - alpha to MBTreeSetAlpha.
 *   flags         0x60            u32 bit tests in sfx.c (`& 8`, `|= 0x10`),
 *                 gauntworld.c (`& 0x200`, `|= 2`).
 *   ambient_add   0x6A            s16; sfx.c's local view called this
 *                 `frame` from its own use as an animation counter - the
 *                 offset, width and signedness agree, only the name is the
 *                 PDB's rather than that reading.
 *   parent        0x74            gauntworld.c and player.c both load it as
 *                 the saved reparent target; sfx.c walks it.
 *   child         0x78            gauntworld.c EnemyPickupItem region.
 *   next          0x7C            sfx.c's recursive sibling walk called this
 *                 `sibling`; same offset and width.
 *
 * Fields with no GameCube access in this tree keep their PDB name and type
 * because the record is fully described by the PDB and its 0x80 stride is
 * what every consumer above assumes; they are not independently GC-verified.
 * `data` is the PDB's `union __unnamed` (Id=3248, a union of pointers to
 * ROMOBJECT, polyheader, blitinst and PSYS) and is left as a plain pointer
 * here: this tree has no declaration for any of those pointees. */
typedef struct mbnode {
    /* 0x00 */ f32 mat[4][4];      /* [3][0..2] is the world translation    */
    /* 0x40 */ f32 scale[4];
    /* 0x50 */ u16 id;
    /* 0x52 */ s8  type;
    /* 0x53 */ u8  alpha;
    /* 0x54 */ f32 zsort_add;
    /* 0x58 */ u32 texaltidx;
    /* 0x5C */ s16 texchangeidx;
    /* 0x5E */ u8  tex_shift_idx;
    /* 0x5F */ u8  extra_byte;
    /* 0x60 */ u32 flags;
    /* 0x64 */ u32 color;
    /* 0x68 */ s16 zmod;
    /* 0x6A */ s16 ambient_add;    /* sfx.c reads this as an anim frame     */
    /* 0x6C */ u32 index;
    /* 0x70 */ void* data;         /* PDB union: obj/poly/blit/psys         */
    /* 0x74 */ struct mbnode* parent;
    /* 0x78 */ struct mbnode* child;
    /* 0x7C */ struct mbnode* next;
} mbnode;                          /* sizeof == 0x80 */

#ifdef __MWERKS__
/* offset-exact size guard */
typedef char _mbnode_size_check[sizeof(struct mbnode) == 0x80 ? 1 : -1];
#endif

#endif /* GAME_MBNODE_H */

/* ---- end game/mbnode.h ---- */
/* ---- from game/mbobject.h ---- */
#ifndef GAME_MBOBJECT_H
#define GAME_MBOBJECT_H

/*
 * mbobject.h - Midway "MB" 2D/scene-graph record structs.
 *
 * The MB layer draws menu-board / HUD / billboard content through a small set
 * of fixed-pool record types: textured 2D sprites ("blits"), instanced screen
 * polygons ("poly instances" + their vertex arena), a deferred alpha-sort draw
 * queue, and the shared scene-graph node (mbnode) every drawable hangs off of.
 *
 * Layouts are the Xbox shell3D PDB structs (blitinst / polyinst / PolyVert /
 * polyheader / mbnode, in research/xbox_symbols/misc.h), each field verified
 * offset-for-offset against the GameCube DOL asm (dtk-extracted mb_blit.o /
 * mb_objects.o / mb_poly.o via tools/gdl/fnasm.py). The GC and Xbox record
 * layouts are identical; the one GC-only type is MBObjEntry (the 0x4C
 * alpha-sort queue entry, which has no Xbox PDB counterpart).
 *
 * Sources:
 *   research/xbox_symbols/misc.h:
 *     blitinst   Size=0x38 (Id=2170)   -> MBBlit
 *     polyinst   Size=0x24 (Id=3299)   -> PolyInstance
 *     PolyVert   Size=0x20 (Id=3336)   -> PolyVert
 *     polyheader Size=0x10 (Id=3339)   -> PolyHeader
 *     mbnode     Size=0x80 (Id=3249)   -> MBObject
 *     enum MBNODE_TYPE (Id near 15236) -> MBNodeType
 *   GC asm (offset verification, fnasm.py on the mb_* TUs):
 *     MBCreateBlit / MBNewObject / DrawSortObjectsSub / AddDistObject
 *     MBNewPoly / MBPolyInstUpdateTex / DoPolyInst
 *
 * NonMatching TUs that model these records inline today:
 *   src/game/mb/mb_blit.c    (MBBLIT / MBNODE)
 *   src/game/mb/mb_objects.c (MBObject / MBObjEntry)
 *   src/game/mb/mb_poly.c    (PolyVert / PolyInstance / PolyHeader / PolyContext)
 */

/* types.h: already included above */

struct MBBlit;
struct MBObject;
struct PolyVert;
struct PolyInstance;
struct PolyHeader;

/* Xbox: enum MBNODE_TYPE. The mbnode "type" byte (+0x52) selects both the
 * scene-graph behaviour and, for leaf nodes, which member of MBNodeData is
 * live. Verified in DrawSortObjectsSub (type read via lbz+extsb, compared to
 * 2 / 12 / 14) and in the MBNewNode(...) node-alloc calls across the MB TUs
 * (blit=13, object=2, poly=10). */
typedef enum MBNodeType {
    MB_EMPTY_NODE        = 0,
    MB_NULL_NODE         = 1,
    MB_OBJECT_NODE       = 2,
    MB_ALPHATREE_NODE    = 3,
    MB_NOALPHASORT_NODE  = 4,
    MB_DRAW_SPECIAL_NODE = 5,
    MB_MESH_OBJECT_NODE  = 6,
    MB_SORT_OBJECTS_NODE = 7,
    MB_DIST_OBJECTS_NODE = 8,
    MB_PSYS_DRAW_NODE    = 9,
    MB_POLY_NODE         = 10,
    MB_POLY_SHADOW_NODE  = 11,
    MB_OBJECT_BLIT_NODE  = 12,
    MB_BLIT_NODE         = 13,
    MB_PSYS_NODE         = 14,
    MB_FONT_NODE         = 15
} MBNodeType;

/*
 * One 2D blit (textured screen quad). Xbox: struct blitinst, Size=0x38.
 * GC-verified in MBCreateBlit: pool stride 56 (0x38), flags@0, tex@0x04=-1,
 * argb[4]@0x1C, prev@0x2C, next@0x30, node@0x34; the owning node's list head
 * lives in mbnode.data.blit (+0x70). flags bit1 (0x2) = live/removed marker
 * (tested via rlwinm.,30,30), bit6 (0x40) = hidden-from-window-reproject.
 */
typedef struct MBBlit {
    /* 0x00 */ u32 flags;
    /* 0x04 */ s32 tex_idx;          /* texture handle, init -1 */
    /* 0x08 */ s16 x;                /* screen x */
    /* 0x0A */ s16 y;                /* screen y */
    /* 0x0C */ u32 z;                /* depth / scale (fp -> u32) */
    /* 0x10 */ u16 width;
    /* 0x12 */ u16 height;
    /* 0x14 */ u16 s_left;           /* texcoord rect */
    /* 0x16 */ u16 s_right;
    /* 0x18 */ u16 t_top;
    /* 0x1A */ u16 t_bot;
    /* 0x1C */ u32 argb[4];          /* four corner colors, init 0x80808080 */
    /* 0x2C */ struct MBBlit* prev;
    /* 0x30 */ struct MBBlit* next;
    /* 0x34 */ struct MBObject* node;/* owning scene-graph (BLIT_NODE) */
} MBBlit;                            /* 0x38 */

/*
 * One screen-poly vertex. Xbox: struct PolyVert, Size=0x20.
 * GC-verified in MBNewPoly / MBPolyInstUpdateTex: arena stride 32 (0x20),
 * s@0x18 / t@0x1A written via sth, used@0x1C written via sth. pos[0..2] are
 * model-space x/y/z; pos[3] is the projection clip scratch (mb_poly's sClip).
 */
typedef struct PolyVert {
    /* 0x00 */ f32 pos[4];           /* model-space xyz + clip-w scratch */
    /* 0x10 */ u16 x;                /* projected screen x (12.4) */
    /* 0x12 */ u16 y;                /* projected screen y (12.4) */
    /* 0x14 */ u32 z;                /* projected screen z / clip flag */
    /* 0x18 */ u16 s;                /* texcoord s (fixed point) */
    /* 0x1A */ u16 t;                /* texcoord t (fixed point) */
    /* 0x1C */ u16 used;             /* 1 = active vertex */
    /* 0x1E */ u16 dummy;
} PolyVert;                          /* 0x20 */

/*
 * One poly instance (tri/quad). Xbox: struct polyinst, Size=0x24.
 * GC-verified in MBNewPoly / DoPolyInst: nverts@0 read via lha (signed),
 * hide@0x02 read via lhz (UNSIGNED - so u16, matching prior matching-work
 * notes), tex@0x04, argb@0x08, zmod@0x0C / dzmod@0x0E stored via sth,
 * vertidx@0x10, verts@0x14, prev@0x18, next@0x1C, header@0x20.
 * (mb_poly.c's reconstruction labelled 0x0C/0x0E "texW"/"span"; the
 *  authoritative PDB names are zmod/dzmod, and DoPolyInst uses dzmod as the
 *  running tex/z-offset advance.)
 */
typedef struct PolyInstance {
    /* 0x00 */ s16 nverts;           /* vertex count: 3=tri, 4=quad */
    /* 0x02 */ u16 hide;             /* nonzero = hidden */
    /* 0x04 */ s32 tex_idx;          /* texture id, -1 = none */
    /* 0x08 */ u32 argb;             /* packed color */
    /* 0x0C */ s16 zmod;             /* z-sort modifier */
    /* 0x0E */ s16 dzmod;            /* delta-z / draw advance */
    /* 0x10 */ s32 vertidx;          /* first vertex index in the arena */
    /* 0x14 */ struct PolyVert* verts;
    /* 0x18 */ struct PolyInstance* prev;
    /* 0x1C */ struct PolyInstance* next;
    /* 0x20 */ struct PolyHeader* header;
} PolyInstance;                      /* 0x24 */

/*
 * Poly-instance list header + its vertex arena. Xbox: struct polyheader,
 * Size=0x10. GC-verified in MBCreatePolyHeader / MBNewPoly: polys@0 (list
 * head), vertlist@0x04 (base into the shared vertex pool), maxverts@0x08,
 * numverts@0x0C.
 */
typedef struct PolyHeader {
    /* 0x00 */ struct PolyInstance* polys;
    /* 0x04 */ struct PolyVert* vertlist;
    /* 0x08 */ s32 maxverts;
    /* 0x0C */ s32 numverts;
} PolyHeader;                        /* 0x10 */

/*
 * Leaf-node payload union at mbnode+0x70. Xbox: mbnode.data is a union of
 * { polyheader* poly; blitinst* blit; PSYS* psys; }. On GC an OBJECT_NODE
 * stores its resolved rom-object/texture pointer in the same slot (mb_objects
 * derefs it at +4 / +8), so a generic member is included for that case.
 */
typedef union MBNodeData {
    struct PolyHeader* poly;         /* POLY_NODE / POLY_SHADOW_NODE */
    struct MBBlit*     blit;         /* BLIT_NODE / OBJECT_BLIT_NODE list head */
    void*              psys;         /* PSYS_NODE */
    void*              romobj;       /* OBJECT_NODE resolved rom object/texture */
} MBNodeData;

/*
 * The shared MB scene-graph node. Xbox: struct mbnode, Size=0x80.
 * Every drawable (object, blit list, poly list, particle system) is an mbnode;
 * mb_objects.c calls it "MBObject", mb_blit.c "MBNODE", mb_poly.c "PolyContext"
 * - they are the same 0x80 record viewed through different leaf payloads.
 * GC-verified in MBNewObject / DrawSortObjectsSub / AddDistObject:
 *   type@0x52 (signed byte: MBNodeType), zsort_add@0x54, flags@0x60,
 *   index@0x6C, data@0x70.
 */
typedef struct MBObject {
    /* 0x00 */ f32 mat[4][4];        /* local transform */
    /* 0x40 */ f32 scale[4];
    /* 0x50 */ u16 id;
    /* 0x52 */ s8  type;             /* MBNodeType */
    /* 0x53 */ u8  alpha;
    /* 0x54 */ f32 zsort_add;        /* per-node sort-key bias */
    /* 0x58 */ u32 texaltidx;
    /* 0x5C */ s16 texchangeidx;
    /* 0x5E */ u8  tex_shift_idx;
    /* 0x5F */ u8  extra_byte;
    /* 0x60 */ u32 flags;            /* draw / category flag bits */
    /* 0x64 */ u32 color;
    /* 0x68 */ s16 zmod;
    /* 0x6A */ s16 ambient_add;
    /* 0x6C */ u32 index;            /* rom object index / node index */
    /* 0x70 */ MBNodeData data;      /* leaf payload (poly/blit/psys/romobj) */
    /* 0x74 */ struct MBObject* parent;
    /* 0x78 */ struct MBObject* child;
    /* 0x7C */ struct MBObject* next;
} MBObject;                          /* 0x80 */

/*
 * One deferred alpha-sort draw-queue entry. GC-only (no Xbox PDB struct):
 * the psys/dist/sort queues in mb_objects.c are fixed arrays of this record.
 * GC-verified in AddDistObject: array stride 76 (0x4C); key@0x40 (float),
 * obj@0x44, page@0x48; CopyMat4(mtx, e) fills the 0x40-byte transform.
 */
typedef struct MBObjEntry {
    /* 0x00 */ f32 mtx[16];          /* 4x4 transform */
    /* 0x40 */ f32 key;              /* sort key (camera distance / explicit z) */
    /* 0x44 */ struct MBObject* obj;
    /* 0x48 */ u32 page;             /* blit / texture page */
} MBObjEntry;                        /* 0x4C */

#endif /* GAME_MBOBJECT_H */

/* ---- end game/mbobject.h ---- */
/* ---- from game/enemy.h ---- */
#ifndef GAME_ENEMY_H
#define GAME_ENEMY_H

/* types.h: already included above */
/* game/atree.h: already included above */

/* Gauntlet Dark Legacy - enemy record (the "Enemy" / ENEMY.OBJ struct).
 *
 * Reconstructed from the Xbox debug PDB (research/xbox_symbols/game.h,
 * `struct enemy` Size=0x394 Id=3245) with the sub-structs pulled from
 * research/xbox_symbols/{misc,graphics}.h.  Field names and offsets are the
 * real Midway source names.
 *
 * GameCube (GUNE5D) anchor:
 *   gEnemies    @0x80251C18  Enemy[25]  (stride 0x394, total size 0x5978)
 *   gNumEnemies @0x80344744  s32
 *
 * Offsets VERIFIED against the GC DOL asm (dtk-extracted game/enemy/enemy.o,
 * via tools/gdl/fnasm.py) in uncouple_enemy / do_enemies / generate_enemy:
 *   type        0x000  lwz  (== 0/E_SCORP, 29/E_GOLEM, gBossType compares)
 *   atree.root  0x06C  lwz  (non-null test before animate)
 *   state       0x0B4  lwz  (== 1/ACTIVE)
 *   action      0x0CC  stw  (result of AI dispatch)
 *   daction     0x0D0  stw  (0/1/3)
 *   coll_offset 0x230  lfs  (Y collision offset add)
 *   rad         0x238  lfs
 *   genang_off  0x258  stfs
 *   generator   0x290  lwz/stw (item*)
 *   algorithm   0x310  lha/sth (short)
 *   prev_enemy  0x334  lwz/stw (int)
 *   next_enemy  0x338  lwz/stw (int)
 * GC-vs-Xbox delta: NONE observed - the GC build uses the identical layout.
 * (On GC the array base is materialised as 0x80250E00 + 0xE18; 0x80250E00 is a
 * separate preceding global, and gEnemies == 0x80250E00 + 0xE18.)
 */

/* -- enemy type ids (research/xbox_symbols/misc.h enum e_e_tpye Id=... ) -- */
typedef enum e_e_tpye {
    E_SCORP = 0,   E_TROLL = 1,     E_DEMON = 2,      E_RAT = 3,
    E_GRUNT = 4,   E_KNIGHT = 5,    E_SNAKE = 6,      E_SORCERER = 7,
    E_MUMMY = 8,   E_SPIDER = 9,    E_LIZARDMAN = 10, E_TREEFOLK = 11,
    E_MAGGOT = 12, E_ZOMBIE = 13,   E_PLAGUE = 14,    E_WOLF = 15,
    E_ICE = 16,    E_WORM = 17,     E_DOG = 18,       E_SKELETON = 19,
    E_GHOST = 20,  E_ACID = 21,     E_HAND = 22,      E_IMP = 23,
    E_WARLOCK = 24, E_SKY = 25,     E_WHIRLWIND = 26, E_GARM2 = 27,
    E_NTYPES = 28, E_GOLEM = 29,    E_DEATH = 30,     E_IT = 31,
    E_GARGOYLE = 32, E_GENERAL = 33, E_DRAGON = 34,   E_CHIMERA = 35,
    E_DJINN = 36,  E_DRIDER = 37,   E_PBOSS = 38,     E_YETI = 39,
    E_WRAITH = 40, E_LICH = 41,     E_SKORNE1 = 42,   E_SKORNE2 = 43,
    E_GARM = 44,   E_MAXTYPES = 45
} e_e_tpye;

/* -- entity lifecycle state (research/xbox_symbols/misc.h enum state) -- */
typedef enum state {
    INACTIVE = 0, ACTIVE = 1,  SELECT = 2,        SELECTED = 3,
    ON_EXIT = 4,  ON_NEXT_LEVEL = 5, SLEEP = 6,   DECORATION = 7,
    DYING = 8,    ERROR = 9,   CONTINUE = 10,     INTOWER = 11
} state;

/* -- per-action animation entry (enemy_action_type indexes actionlist[]) -- */
typedef enum enemy_action_type {
    E_READY = 0,       E_START = 1,       E_TAUNT = 2,        E_WALK = 3,
    E_RUN = 4,         E_FLY = 5,         E_HOVER = 6,        E_LANDING = 7,
    E_WALKTOREADY = 8, E_READYTOWALK = 9, E_RUNTOREADY = 10,  E_READYTORUN = 11,
    E_ATTACK = 12,     E_ATTACK_R = 13,   E_ATTACK2 = 14,     E_ATTACK2_R = 15,
    E_ATTACK_PWR = 16, E_ATTACK_PWR_R = 17, E_ATTACK4 = 18,   E_ATTACK4_R = 19,
    E_ATTACK5 = 20,    E_ATTACK5_R = 21,  E_RUNATTACK = 22,   E_RUNATTACK2 = 23,
    E_THROW = 24,      E_THROW2 = 25,     E_THROW_FINISH = 26, E_THROWTOREADY = 27,
    E_HIT_REACT1 = 28, E_HIT_REACT2 = 29, E_HIT_REACT3 = 30,  E_GETUP = 31,
    E_DYING = 32,      E_NACTIONS = 33
} enemy_action_type;

/* forward decls for pointer-only members (defined by their own modules) */
struct mbnode;
struct Item;   /* include/game/item.h: the shipped tag is `Item` */
struct worldobj;
struct anode;
struct anodeinfo;
struct atreeseq;
struct animheader;
struct objanimheader;

/* -- OBJGRP (misc.h Id=2284, 0x68): world transform + collision block -- */
#ifndef GAME_OBJGRP_DEFINED
#define GAME_OBJGRP_DEFINED
typedef struct OBJGRP {
    f32 worldmat[4][4];      /* 0x00 */
    f32 attn_pos[4];         /* 0x40 */
    f32 coll_pos[4];         /* 0x50 */
    struct mbnode *node;     /* 0x60 */
    s32 flags;               /* 0x64 */
} OBJGRP;                     /* size 0x68 */
#endif


/* -- E_ATTRIBUTES (misc.h Id=3246, 0x14): per-enemy combat attributes -- */
typedef struct E_ATTRIBUTES {
    f32 invspeed;            /* 0x00 */
    f32 fight;               /* 0x04 */
    f32 armor;               /* 0x08 */
    s32 damagetype;          /* 0x0C */
    s32 armortype;           /* 0x10 */
} E_ATTRIBUTES;              /* size 0x14 */

/* -- ACTIONANIM (graphics.h Id=3247, 0x08): anim range for one action -- */
typedef struct ACTIONANIM {
    s32 animidx;             /* 0x00 */
    s32 nframes;             /* 0x04 */
} ACTIONANIM;                /* size 0x08 */

/* -- skinfx (misc.h Id=3250, 0x18): skin/texture FX playback -- */
typedef struct skinfx {
    f32 nframes;             /* 0x00 */
    f32 frame;               /* 0x04 */
    f32 rate;                /* 0x08 */
    s32 texidx;              /* 0x0C */
    s32 repeat;              /* 0x10 */
    f32 ambientadd;          /* 0x14 */
} skinfx;                    /* size 0x18 */

/* ==================================================================== *
 *  Enemy - the active enemy record (0x394 / 916 bytes)                  *
 * ==================================================================== */
typedef struct Enemy {
    e_e_tpye type;                     /* 0x000 enemy type id            */
    OBJGRP objgrp;                     /* 0x004 world transform + coll   */
    atree atree;                       /* 0x06C animation tree instance  */
    state state;                       /* 0x0B4 lifecycle state          */
    E_ATTRIBUTES atts;                 /* 0x0B8 combat attributes        */
    s32 action;                        /* 0x0CC current action           */
    s32 daction;                       /* 0x0D0 desired/next action      */
    ACTIONANIM actionlist[33];         /* 0x0D4 per-action anim ranges   */
    struct mbnode *shadow;             /* 0x1DC shadow scene node        */
    s32 specialfx;                     /* 0x1E0                          */
    skinfx skinfx;                     /* 0x1E4 skin FX state            */
    s16 gridnext;                      /* 0x1FC spatial grid link        */
    s16 area;                          /* 0x1FE                          */
    f32 health;                        /* 0x200                          */
    s16 damage_count;                  /* 0x204                          */
    s16 org_lvl;                       /* 0x206 original level           */
    s32 attack_timer;                  /* 0x208                          */
    s32 stun_timer;                    /* 0x20C                          */
    f32 trans[3];                      /* 0x210 world position           */
    f32 flooroffset;                   /* 0x21C                          */
    f32 attn_offset[3];                /* 0x220                          */
    f32 coll_offset[3];                /* 0x22C                          */
    f32 rad;                           /* 0x238 collision radius         */
    f32 hht;                           /* 0x23C half height              */
    f32 pyr[3];                        /* 0x240 pitch/yaw/roll           */
    f32 ang;                           /* 0x24C facing angle             */
    f32 angbak;                        /* 0x250                          */
    f32 anghit;                        /* 0x254                          */
    f32 genang_offset;                 /* 0x258                          */
    f32 pushed[3];                     /* 0x25C knockback vector         */
    f32 pushang;                       /* 0x268                          */
    f32 pushmag2;                      /* 0x26C                          */
    s32 push_cnt;                      /* 0x270                          */
    s16 closest;                       /* 0x274 closest player index     */
    s16 prev_closest;                  /* 0x276                          */
    f32 close_dist;                    /* 0x278                          */
    f32 actual_dist;                   /* 0x27C                          */
    s16 moved;                         /* 0x280                          */
    s16 stopped;                       /* 0x282                          */
    s32 coll_pnum;                     /* 0x284 collided player number   */
    s32 coll_enenum;                   /* 0x288 collided enemy number    */
    struct Item *coll_ip;              /* 0x28C collided item            */
    struct Item *generator;            /* 0x290 owning generator/head    */
    f32 floory;                        /* 0x294                          */
    struct worldobj *floor_wobj;       /* 0x298                          */
    s32 floor_surf;                    /* 0x29C floor surface type       */
    f32 damage;                        /* 0x2A0 pending damage           */
    s32 damagetype;                    /* 0x2A4                          */
    f32 damagedir[3];                  /* 0x2A8                          */
    f32 fxhittime[5];                  /* 0x2B4                          */
    s32 fxhitidx;                      /* 0x2C8                          */
    s16 attack_index;                  /* 0x2CC                          */
    s16 attack_count;                  /* 0x2CE                          */
    s32 attack_flag;                   /* 0x2D0                          */
    s16 endurance;                     /* 0x2D4                          */
    s16 watchdog;                      /* 0x2D6                          */
    s16 birth_style;                   /* 0x2D8                          */
    s16 visible;                       /* 0x2DA                          */
    s16 visactive;                     /* 0x2DC                          */
    s16 recognized;                    /* 0x2DE                          */
    f32 dest[3];                       /* 0x2E0 AI destination           */
    f32 birth_pos[3];                  /* 0x2EC spawn position           */
    u32 sensor;                        /* 0x2F8                          */
    f32 view;                          /* 0x2FC view cone                */
    f32 sight;                         /* 0x300 sight range              */
    f32 xspd;                          /* 0x304                          */
    f32 zspd;                          /* 0x308                          */
    f32 prev_dir;                      /* 0x30C                          */
    s16 algorithm;                     /* 0x310 AI algorithm id          */
    s16 old_ai;                        /* 0x312                          */
    s16 prev_ai;                       /* 0x314                          */
    s16 mode1;                         /* 0x316                          */
    s16 mode2;                         /* 0x318                          */
    u8 pad0x31a[2];                    /* 0x31A alignment (Xbox __align0)*/
    s32 flag1;                         /* 0x31C                          */
    s32 flag2;                         /* 0x320                          */
    s32 counter1;                      /* 0x324                          */
    s32 counter2;                      /* 0x328                          */
    s32 skip_itemcol;                  /* 0x32C                          */
    u32 ai_flags;                      /* 0x330                          */
    s32 prev_enemy;                    /* 0x334 gen spawn-list prev      */
    s32 next_enemy;                    /* 0x338 gen spawn-list next      */
    s32 guard_mode;                    /* 0x33C                          */
    s32 guard_closest;                 /* 0x340                          */
    f32 guard_dist;                    /* 0x344                          */
    s32 plr_ms;                        /* 0x348                          */
    s32 ms_idx;                        /* 0x34C milestone index          */
    s32 max_msidx;                     /* 0x350                          */
    s32 route;                         /* 0x354                          */
    s32 dead_end;                      /* 0x358                          */
    s32 count;                         /* 0x35C                          */
    s32 lost;                          /* 0x360                          */
    s16 collided;                      /* 0x364                          */
    s16 stuck_count;                   /* 0x366                          */
    s32 operation_speed;               /* 0x368                          */
    s32 operation_count;               /* 0x36C                          */
    s32 lv;                            /* 0x370 level                    */
    s32 play;                          /* 0x374                          */
    f32 idle_time;                     /* 0x378                          */
    f32 idle_secs;                     /* 0x37C                          */
    f32 idle_frac;                     /* 0x380                          */
    struct Item *gotitem;              /* 0x384                          */
    s32 alpha;                         /* 0x388                          */
    f32 prev_frame;                    /* 0x38C                          */
    s32 anim_done;                     /* 0x390                          */
} Enemy;                               /* size 0x394 (916) */

/* -- module globals (GC GUNE5D) -- */
extern Enemy gEnemies[25];  /* 0x80251C18 active enemy records */
extern s32 gNumEnemies;     /* 0x80344744 number of active slots */

#endif /* GAME_ENEMY_H */

/* ---- end game/enemy.h ---- */
/* ---- from game/plyrdata.h ---- */
#ifndef GAME_PLYRDATA_H
#define GAME_PLYRDATA_H

/* types.h: already included above */

/* plyr_data - the per-character record the PDATA WADs ship, one per class.
 *
 * PROVENANCE.  orig/GUNE5D/Gauntlet/PDATA holds 16 WADs (ARC DWF FAL HYE JAC
 * JES KNI MED MIN OGR SOR TIG UNI VAL WAR WIZ) in the same container the
 * CRITTER WADs use: `u32 dirOffset; u32 sectionCount; u32 0; u32 0;` then the
 * payloads, then `sectionCount` 16-byte directory entries `char tag[4]`
 * (stored reversed) `u32 offset; u32 count; u32 count`.  Reading the strides
 * from the directory's own start/count pairs - never from spacing - gives
 * SFXX 0x50, DAMG 0x58 (NOT critter's 0x50) and PDAT exactly ONE record of
 * 0x180 bytes, in all 16 files (build/d_lane/d_pdata.py).
 *
 * That 0x180 is the Xbox PDB's `struct plyr_data // Size=0x180 (Id=3433)`
 * (research/xbox_symbols/misc.h), field for field.  The payloads are PS2
 * little-endian and are byte-swapped at load, so the shipped values only read
 * as sane numbers little-endian; every value quoted below is LE.
 *
 * A field is TYPED here only where a GameCube access in src/game/game/player.c
 * proves its width, and the citation is on the member.  weapon_offset, turboa_offset and streakfwdmul are typed on
 * src/game/game/combat.c's accesses instead.  Fields whose only reader is
 * src/game/sfx/psfx.c stay sized raw runs naming the PDB field.
 *
 * The shipped values corroborate the PDB's names independently:
 *   fight/speed/armor/magic min-max are per-class 100..999 pairs with
 *   min < max in every file; height is 5.0 and width 1.5 in all 16, and
 *   player.c stores them into Player.col_height (halved) and col_radius;
 *   attny 4.4 and coly 2.5 go to Player.anchor_pos[1]/anchor_fwd[1];
 *   weapon_fx_offset[t] is an XYZ offset whose x is 0 in every file and
 *   whose y is negative and z positive (WAR tier 0: 0, -0.35, 0.75), while
 *   weapon_fx_scale[t] is a 0.45..0.9 scale triple, often uniform (WIZ tier
 *   0: 0.6, 0.6, 0.6).  player.c had these two as an invented `TierColor`
 *   with an `rgb[3]` member; they are not colours. */
/* One SFXX row, stride 0x50 from the PDATA directory, == the Xbox PDB
 * `struct plyr_sfx // Size=0x50 (Id=3434)`.  The shipped payloads corroborate
 * every field read little-endian (build/d_lane/d_sfxrec.py): WAR sfx[0] has
 * fxdesc "DRAGKEY_PART" and snddesc "R_WRIST" as NUL-terminated ASCII at 0x10
 * and 0x20, nextfxidx -1, zmod 200, alphamod 150, offset {0,0,2}, maxlen 0.5,
 * radius 5, scale 2, color 0x7FFFFFFF; WIZ sfx[0] chains nextfxidx 1 to
 * sfx[1].  psfx.c reads each of these at the width shown. */
typedef struct plyr_sfx {
    /* 0x00 */ u32 flags;
    /* 0x04 */ u32 nextfxidx;      /* chained record index, -1 = none */
    /* 0x08 */ s32 sfxidx;         /* resolved effect/texture handle  */
    /* 0x0C */ s32 sndidx;         /* resolved sound/mbox handle      */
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

/* One DAMG row, stride 0x58 from the directory, == the Xbox PDB
 * `struct plyr_damage // Size=0x58 (Id=3432)`.  Shipped corroboration: WAR
 * dmg[0] reads type 4, dmgtype 33, hitrad 3, radius 5, minrad 0, delay 0.25,
 * amount -0.5, fxidx 1, hitfxidx/loopfxidx/next -1, startframe 6 - all sane
 * only little-endian.  psfx.c's PlyrSfxDoDamage family walks `next` as the
 * chain link and indexes plyr_data.sfx with fxidx/hitfxidx/loopfxidx. */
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
    /* 0x000 */ s16 numsfx;        /* psfx.c LoadPdataFile byte-swaps it as a
                                   * u16 and uses it as the plyr_sfx count   */
    /* 0x002 */ s16 numdamage;     /* same swap; the plyr_damage row count    */
    /* 0x004 */ u8* sfx;           /* plyr_sfx[numsfx]; MBGetFromWad("SFXX")  */
    /* 0x008 */ u8* damage;        /* plyr_damage[numdamage]; "DAMG"          */
    /* 0x00C */ s16 turboAclose;   /* every s16 from here to victory is       */
    /* 0x00E */ s16 turboAlow;     /* byte-swapped one u16 at a time by       */
    /* 0x010 */ s16 turboAstep;    /* LoadPdataFile, which is what fixes      */
    /* 0x012 */ s16 turboA360;     /* their width and their boundaries        */
    /* 0x014 */ s16 turboAthrow;
    /* 0x016 */ s16 turboB;
    /* 0x018 */ s16 turboC1;
    /* 0x01A */ s16 turboC2;
    /* 0x01C */ s16 combo1;
    /* 0x01E */ s16 combo2;
    /* 0x020 */ s16 combohit;
    /* 0x022 */ s16 victory;
    /* 0x024 */ s32 initflag;      /* psfx.c clears it per level              */
    /* 0x028 */ f32 fight_min;     /* player_get_powerup_state base          */
    /* 0x02C */ f32 fight_max;     /* the cap it clamps against              */
    /* 0x030 */ f32 speed_min;
    /* 0x034 */ f32 speed_max;
    /* 0x038 */ f32 armor_min;
    /* 0x03C */ f32 armor_max;
    /* 0x040 */ f32 magic_min;
    /* 0x044 */ f32 magic_max;
    /* 0x048 */ f32 height;        /* load_player: Player.col_height = h*0.5 */
    /* 0x04C */ f32 width;         /* load_player: Player.col_radius         */
    /* 0x050 */ f32 attny;         /* load_player: Player.anchor_pos[1]      */
    /* 0x054 */ f32 coly;          /* load_player: Player.anchor_fwd[1]      */
    /* 0x058 */ f32 powerup_time;  /* scales the powerup strength            */
    /* 0x05C */ f32 weapon_offset[3];  /* combat.c aim_from_mode passes it to
                                       * MulVecMat3 as the f32 source vector  */
    /* 0x068 */ f32 weapon_fx_offset[10][3]; /* per weapon tier              */
    /* 0x0E0 */ f32 weapon_fx_scale[10][3];  /* per weapon tier              */
    /* 0x158 */ f32 turboa_offset[3];  /* combat.c, the mode-2 MulVecMat3 arm */
    /* 0x164 */ f32 familiar_offset[3];      /* familiar node placement      */
    /* 0x170 */ f32 fam_proj_offset[3];
    /* 0x17C */ f32 streakfwdmul;      /* combat.c SfxSetStreak's last f32 arg */
} plyr_data;                       /* 0x180 == the shipped PDAT stride */

#ifdef __MWERKS__
/* offset-exact size guard against the shipped record */
typedef char _plyr_data_size_check[sizeof(plyr_data) == 0x180 ? 1 : -1];
typedef char _plyr_sfx_size_check[sizeof(plyr_sfx) == 0x50 ? 1 : -1];
typedef char _plyr_damage_size_check[sizeof(plyr_damage) == 0x58 ? 1 : -1];
#endif

/* The loaded record for each active player lives at gPlyrData[4]; the
 * symbol keeps its address name until a rename is coordinated, so consumers
 * declare it themselves rather than this header inventing a name. */

#endif /* GAME_PLYRDATA_H */

/* ---- end game/plyrdata.h ---- */
/* ---- from game/item.h ---- */
#ifndef GAME_ITEM_H
#define GAME_ITEM_H

/* types.h: already included above */

/* Gauntlet Dark Legacy item / world-object system (Xbox ITEMS.OBJ).
 *
 * Struct layouts are taken from the Xbox shell3D.pdb debug build
 * (research/xbox_symbols/misc.h) and are byte-for-byte the retail GC layout
 * (item stride 0xF0 confirmed from the DOL: `mulli rX,idx,240`).
 */

struct iteminfo;
struct mbnode;
struct Player;
struct Item;
struct worldobj;

/* Camera/lookout waypoint record == the Xbox PDB record LOOKOUT (misc.h,
 * 0x6C): an OBJGRP-shaped prefix {worldmat/attn_pos/coll_pos/node/flags}
 * followed by {s16 next; s16 param}.  The former opaque data[0x30]/pos/pad
 * run is the world matrix -- add_arrow writes it via its matrix-out arg, and
 * the old pos[3]@0x30 was worldmat[3][0..2], its translation row.  The
 * OBJGRP correspondence is spelled with plain scalar arrays rather than an
 * embedded OBJGRP member: an aggregate-typed member in a widely-included
 * header regresses unrelated functions TU-wide (embedded-cascade law). */
typedef struct LookoutParam {
    /* 0x00 */ f32 worldmat[4][4]; /* == OBJGRP.worldmat; [3][0..2] = position */
    /* 0x40 */ f32 attn_pos[4];    /* == OBJGRP.attn_pos */
    /* 0x50 */ f32 coll_pos[4];    /* == OBJGRP.coll_pos */
    /* 0x60 */ struct mbnode* node;/* == OBJGRP.node */
    /* 0x64 */ s32 flags;          /* == OBJGRP.flags */
    /* 0x68 */ s16 next;
    /* 0x6A */ s16 param;
} LookoutParam; /* 0x6C */

/* An OBJGRP is the transform / node handle shared by every placed object.   */
#ifndef GAME_OBJGRP_DEFINED
#define GAME_OBJGRP_DEFINED
typedef struct OBJGRP {
    /* 0x00 */ f32 worldmat[4][4];
    /* 0x40 */ f32 attn_pos[4];
    /* 0x50 */ f32 coll_pos[4];
    /* 0x60 */ struct mbnode* node;
    /* 0x64 */ s32 flags;
} OBJGRP; /* 0x68 */
#endif

/* Per-type static item description (loaded from the item-info resource).     */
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
    /* 0x48 */ void* atreeheader;
} iteminfodata; /* 0x4C */

typedef struct iteminfo {
    /* 0x00 */ s32 type;        /* enum item_type */
    /* 0x04 */ iteminfodata item;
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

/* Compact world-locator record consumed by AddLocatorInstList. */
typedef struct locator {
    /* 0x00 */ u8  type;
    /* 0x01 */ u8  subtype;
    /* 0x02 */ s16 index;
    /* 0x04 */ f32 pos[3];
    /* 0x10 */ f32 pyr[3];
} locator; /* 0x1C */


/* ==========================================================================
 * Item.data -- the per-item-type union
 *
 * The Xbox PDB declares Item.data as `union __unnamed data; // Offset=0xdc
 * Size=0x14` (research/xbox_symbols/misc.h line 27771, Id=3251) with eleven
 * variants, every one at offset 0x00 of the 0x14-byte member.  The variant is
 * selected by Item.info->type, and the GameCube code proves that selection
 * independently: ProcessItems (src/game/world/gauntworld.c) dispatches on
 * `type = it->info->type` and the case labels it uses -- 1, 2, 3, 5, 9, 0xA,
 * 0xC, 0xD -- reach exactly the field sets that the PDB's powerupdata,
 * containerdata, gendata, triggerdata, exitdata, obsticledata, rotdata and
 * sounddata name, matching the PDB's own `enum item_type` values
 * (ITEM_POWERUP=1, ITEM_CONTAINER=2, ITEM_GENERATOR=3, ITEM_TRIGGER=5,
 * ITEM_EXIT=9, ITEM_OBSTICLE=10, ITEM_TRANSPORTER=11, ITEM_ROTATOR=12,
 * ITEM_SOUND=13).
 *
 * A field below is TYPED only where a GameCube access proves its width and
 * signedness; the citation is on the member.  Everything else stays a sized
 * raw array naming the PDB field it stands for -- an unproven name is not a
 * recovery.  Byte offsets are relative to the start of the union (Item+0xDC).
 * ========================================================================== */

/* ITEM_POWERUP (info->type 1).  PDB powerupdata, misc.h Id=3317. */
typedef struct powerupdata {
    /* 0x00 */ u8  _pad00[4];   /* PDB: unsigned int properties - unproven   */
    /* 0x04 */ s32 value;       /* gold amount: gauntworld GrabPowerup reads
                                 * *(s32*)&b->data[4] for subtype ITEM_GOLD  */
    /* 0x08 */ u8  _pad08[4];   /* PDB: float duration - unproven            */
    /* 0x0C */ struct Item* container;  /* gauntworld DamageItem: guarded by
                                 * info->type == 1, passed to DeleteItem     */
    /* 0x10 */ s16 nograb;      /* gauntworld ProcessItems case 1: `> 0` then
                                 * `-= gFrameTicks`, a s16 countdown         */
    /* 0x12 */ u8  _pad12[2];   /* PDB: short dummy - unproven               */
} powerupdata; /* 0x14 */

/* ITEM_CONTAINER (info->type 2).  PDB containerdata, misc.h Id=3327. */
typedef struct containerdata {
    /* 0x00 */ s16 index;       /* gauntworld DamageItem case 2: indexes
                                 * gWorldInfo.iteminfo[] after a `>= 0` test */
    /* 0x02 */ s16 timer;       /* ProcessItems case 2: `- gFrameTicks`,
                                 * clamped at 0, then tested `& 8`           */
    /* 0x04 */ f32 yaw;         /* ProcessItems case 2: loaded into the yaw
                                 * slot of the CreateYPRMatrix argument      */
    /* 0x08 */ struct mbnode* attatch;  /* gauntworld EnemyPickupItem region:
                                 * passed to MBNodeSetParent as the parent   */
    /* 0x0C */ struct Item* contents;   /* same site stores the item it just
                                 * created here; ProcessItems case 2 walks it */
    /* 0x10 */ u8  _pad10[2];   /* PDB: short value - unproven               */
    /* 0x12 */ u8  _pad12[2];   /* PDB: short temp - unproven                */
} containerdata; /* 0x14 */

/* ITEM_GENERATOR (info->type 3).  PDB gendata, misc.h Id=3328.  Every field
 * is proven by ProcessItems's generator case in src/game/world/gauntworld.c. */
typedef struct gendata {
    /* 0x00 */ s16 etype;         /* `== -1` idle test; generate_enemy type  */
    /* 0x02 */ s8  numenemies;    /* compared against maxenemies, ++ per spawn*/
    /* 0x03 */ s8  maxenemies;
    /* 0x04 */ s8  num_generated; /* `& 1` alternation (ai 0x0E), `>= 3` (0x0C)*/
    /* 0x05 */ s8  tail;          /* previous spawn's gEnemies slot, linked
                                   * through Enemy.prev_enemy/next_enemy     */
    /* 0x06 */ s8  strength;      /* generate_enemy argument 3, sign-extended*/
    /* 0x07 */ s8  ai;            /* generate_enemy argument 5; 0x0C..0x0F   */
    /* 0x08 */ s16 counter;       /* stored from the wob scale as (s16)      */
    /* 0x0A */ u8  flags;         /* byte store of 0 on the ai 0x0C path     */
    /* 0x0B */ u8  interval;      /* read zero-extended into the wob scale   */
    /* 0x0C */ f32 genratio;      /* accumulated per spawn, wrapped at radius*/
    /* 0x10 */ f32 ang;           /* added to Enemy.genang_offset            */
} gendata; /* 0x14 */

/* ITEM_ENEMYINFO (info->type 4).  PDB enemydata, game.h Id=3325.  Proven by
 * ProcessEnemyItem in src/game/world/gauntworld.c. */
typedef struct enemydata {
    /* 0x00 */ s16 etype;       /* switch selector and generate_enemy type   */
    /* 0x02 */ s8  strength;    /* generate_enemy argument 3, sign-extended  */
    /* 0x03 */ s8  ai;          /* generate_enemy argument 5, sign-extended  */
    /* 0x04 */ u8  _pad04[4];   /* PDB: float ang - not read by any GC site  */
    /* 0x08 */ u32 flags;       /* the `& 1` spawn gate                      */
    /* 0x0C */ f32 rad;         /* scaled by gCurLevel->ene_visrad into
                                 * Enemy.sight and crit_inst+0xAD0           */
    /* 0x10 */ s16 interval;    /* scaled by sItemFloorYOffset into idle_time*/
    /* 0x12 */ s16 pickup;      /* sItems element index -> Enemy.gotitem     */
} enemydata; /* 0x14 */

/* ITEM_TRIGGER (info->type 5).  PDB triggerdata, misc.h Id=3294. */
typedef struct triggerdata {
    /* 0x00 */ struct worldobj* target;  /* ActivateSpecialTrigger drives its
                                 * flags/triggerstate/ptriggerstate/nodeptr  */
    /* 0x04 */ s16 flags;       /* ProcessItems case 5 tests 0x40/0x100/0x400 */
    /* 0x06 */ s8  id;          /* ActivateSpecialTrigger's `type` key; also
                                 * the tower level / garg argument           */
    /* 0x07 */ s8  nextid;      /* items.c LinkItemTriggers reads it as s8   */
    /* 0x08 */ struct Item* next;       /* items.c LinkItemTriggers stores the
                                 * successor here; case 5 fans playermask    */
    /* 0x0C */ u8  _pad0C[4];   /* PDB: float rad - unproven                 */
    /* 0x10 */ s16 idletime;    /* case 5: `> 0` then `-= gFrameTicks`       */
    /* 0x12 */ s16 camid;       /* case 5: `>= 0`, then indexes the camera
                                 * record array with stride 0x28             */
} triggerdata; /* 0x14 */

/* ITEM_TRAP (info->type 6).  PDB trapdata, misc.h Id=3333, size 0x8. No GC
 * access in the current source proves either field, so both stay raw. */
typedef struct trapdata {
    /* 0x00 */ u8 _pad00[4];    /* PDB: float damage                         */
    /* 0x04 */ u8 _pad04[2];    /* PDB: short interval                       */
} trapdata; /* 0x8 */

/* ITEM_EXIT (info->type 9).  PDB exitdata, misc.h Id=3329, size 0x8. */
typedef struct exitdata {
    /* 0x00 */ s16 wave;        /* ProcessItems case 9 reads it as s16 and
                                 * narrows it to u8 for a table index        */
    /* 0x02 */ u8  _align0[2];  /* PDB: unsigned char __align0[2]            */
    /* 0x04 */ s32 onexit;      /* case 9: a player bitmask, compared against
                                 * pmask and cleared with 0                  */
} exitdata; /* 0x8 */

/* ITEM_OBSTICLE (info->type 10).  PDB obsticledata, misc.h Id=3332. */
typedef struct obsticledata {
    /* 0x00 */ s16 subtype;    /* items.c ShowSafeRocks, guarded by
                                * info->type == 10, compares it as an s16
                                * against 0x29                              */
    /* 0x02 */ s16 strength;    /* EnemyItemCollision case 10 gates on `> 0`        */
    /* 0x04 */ s16 flash;       /* case 0xA: decremented, `== 1`, cleared    */
    /* 0x06 */ s16 timer;       /* case 0xA: `+= gFrameTicks`, wrapped 0x3C  */
    /* 0x08 */ f32 vel[3];      /* case 0xA writes three consecutive f32 from
                                 * dir[0..2] and integrates by gClockFrameStep*/
} obsticledata; /* 0x14 */

/* ITEM_TRANSPORTER (info->type 11).  PDB transdata, misc.h Id=3330, size 0xC.
 * All three fields are proven by MatchTransporters in src/game/world/items.c,
 * which is guarded by `info->type == 11` and addresses them as word indices
 * 0x37/0x38/0x39 off the Item (bytes 0xDC/0xE0/0xE4). */
typedef struct transdata {
    /* 0x00 */ s32 id;
    /* 0x04 */ s32 destid;
    /* 0x08 */ struct Item* dest;
} transdata; /* 0xC */

/* ITEM_ROTATOR (info->type 12).  PDB rotdata, misc.h Id=3290, size 0x10.
 * All four fields are proven by ProcessItems case 0xC. */
typedef struct rotdata {
    /* 0x00 */ struct worldobj* target;  /* YawMat3 is applied to its nodeptr*/
    /* 0x04 */ f32 speed;       /* multiplied by gFrameTicks into an angle   */
    /* 0x08 */ f32 delta;       /* the +/- limit curang is compared against  */
    /* 0x0C */ f32 curang;      /* accumulated by the per-frame angle        */
} rotdata; /* 0x10 */

/* ITEM_SOUND (info->type 13).  PDB sounddata, audio.h Id=3331. */
typedef struct sounddata {
    /* 0x00 */ f32 radius;      /* case 0xD: the attenuation range           */
    /* 0x04 */ s32 sound;       /* case 0xD: AudioSecretProc's sound argument*/
    /* 0x08 */ struct mbnode* parent;   /* case 0xD: GetWorldMat's node      */
    /* 0x0C */ s16 musicarea;   /* case 0xD: read as s16 into the sub select */
    /* 0x0E */ s16 active;      /* case 0xD: holds vmask / -vinst / 0 and is
                                 * tested both `< 0` and `> 0`               */
    /* 0x10 */ s16 fade;        /* case 0xD: AudioSecretProc's state argument*/
    /* 0x12 */ s16 flags;       /* PDB: short flags (no GC consumer)         */
} sounddata; /* 0x14 */

/* The union itself.  `raw` is NOT a PDB member: it is the byte view that the
 * not-yet-converted accesses in gauntworld.c, items.c and recorder.c still
 * use, kept so those sites stay byte-identical while their variants are
 * recovered one measured region at a time.  It is staged reconstruction debt,
 * not recovered source. */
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

/* A live placed item instance.                                               */
typedef struct Item {
    /* 0x00 */ iteminfo* info;
    /* 0x04 */ OBJGRP objgrp;
    /* 0x6C */ u8 atree[0x48];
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

/* ---- items.c globals (r13 / SDA-relative in the DOL) --------------------- */
extern Item* sItems;             /* pool base, alloc'd by ResetItems         */
extern s32   sWeaponsHandle;
extern void* sWeaponsBuf;
extern s32   sPowerupsHandle;
extern void* sPowerupsBuf;
extern s32   sItemFile0Handle;
extern void* sGoodWizObj;        /* level-zero item resource buffer */
#define sItemFile0Buf sGoodWizObj
extern s32   sItemFile1Handle;
extern void* sItemFile1Buf;
extern u32   sItemRandSeed;
/* NB: the "weapons"/"powerups" resource names are string literals in
 * LoadWeapons/LoadPowerups (-str readonly: <=8 bytes -> .sdata2/r2). */

/* ---- items.c public API ------------------------------------------------- */
void  InitItems(void);
void  ResetItems(void);
void  LoadItems(void);
void  SetupItemTexMods(void);
void  UnloadWeaponsPowerups(void);
void  LoadWeapons(void);
void  LoadPowerups(void *name);
void  SetupWeaponPowerupTexMods(void);
s32   RandItemIdx(s32 n, s32 mod, s32 advance);
void  InitItemInfoData(void);
struct mbnode* ItemGetNode(s32 idx);
Item* NewItemPtr(void);
Item* AddItem(void* a, void* b);
void  AddItemInstList(void);
Item* PlaceItem(s32 type, s32 level, void *name, void* matrix);
void  SetItem(void *item, void *instance, void *info, void *matrix);
void  MatchTransporters(void);
void  AddLocatorInstList(void);
LookoutParam* FindLookoutParam(s32 id);
LookoutParam* FindClosestWaypoint(f32 maxDist, void *pos, s32 all);
LookoutParam* NextWaypoint(void *waypoint);
s32   ClosestStartPos(void *pos);
s32   ShowCameras(s32 idx);
s32   ShowMilestones(s32 idx);
void  GetMilestonePos(s32 idx, void *out);
void  update_player_milestone(void *player);
void  RuneCamActivate(s32 idx);
void  WindowCamActivate(s32 idx);
void  SumnerCamActivate(s32 idx, s32 sub);
void  CrystalCamActivate(void);

#endif /* GAME_ITEM_H */

/* ---- end game/item.h ---- */
/* ---- from game/worldinfo.h ---- */
#ifndef GAME_WORLDINFO_H
#define GAME_WORLDINFO_H

/* types.h: already included above */

/* WorldInfo - the loaded world/level scene descriptor.
 *
 * GameCube global: gWorldInfo @ 0x8028CA8C, size 0xA4 (see config symbols.txt).
 *
 * Source of truth for the field names and offsets is the Xbox debug PDB:
 *   research/xbox_symbols/misc.h  ->  struct WORLDINFO  // Size=0xa4 (Id=2207)
 * The GameCube build uses this layout byte-for-byte; every offset below that
 * could be reached in the DOL was cross-checked against the GameCube
 * disassembly of the world/collision/item/camera consumers and matched the
 * Xbox layout exactly (no GC deltas).  Verified field offsets (base gWorldInfo):
 *   +0x04 wobjs   (obj array, stride 0x3C)   world.o, items.o
 *   +0x08 ctris                              WorldObjCollide
 *   +0x0C gridrow                            WorldCollide
 *   +0x18 worldmin[3] (lfs)                  camera.o, dyngrid.o, dynobjgrid.o
 *   +0x24 worldmax[3] (lfs)                  dyngrid.o, dynobjgrid.o
 *   +0x48 gridsize / +0x4C invgridsize (lfs) NextGrid
 *   +0x50 gridnumx / +0x54 gridnumz          NextGrid
 *   +0x58 checknum / +0x5C coltrichecked     WorldCollide / CTriListCollide
 *   +0x60 nwobjs                             items.o
 *   +0x68 iteminfo +0x6C iteminst +0x70 locators
 *   +0x74 niteminfos +0x78 niteminsts +0x7C nlocators   items.o
 *   +0x80 atreelist +0x84 model              world.o
 *
 * NOTE: the Xbox PDB struct tag is WORLDINFO; it is exposed here as WorldInfo
 * to match the GameCube global name gWorldInfo.  The world.c NonMatching model
 * treats a larger struct starting 0xE4 (228) bytes earlier at 0x8028C9A8 (a
 * separate preceding name/state buffer) so its documented offsets (obj@232,
 * count@324, ...) are (this struct's offset + 228): 232->+0x04, 324->+0x60.
 */

struct worldobj;   /* Xbox worldobj   0x3C */
struct coltri;     /* Xbox coltri     0x28 */
struct GRIDROW;    /* Xbox GRIDROW    0x08 */
struct GRIDENTRY;  /* Xbox GRIDENTRY  0x04 */
struct iteminfo;   /* Xbox iteminfo   0x50 */
struct iteminst;   /* Xbox iteminst   0x3C */
struct locator;    /* Xbox locator    0x1C */
struct atreelist;  /* Xbox atreelist  0x18 */
struct worldanim;  /* Xbox worldanim  0x10 */
struct animheader; /* Xbox animheader 0x1C */
struct animdata;   /* Xbox animdata   0xA0 */
struct WORLDPSYS;  /* Xbox WORLDPSYS  0x138 */

typedef struct WorldInfo {
    /* 0x00 */ s32                inited;
    /* 0x04 */ struct worldobj*   wobjs;
    /* 0x08 */ struct coltri*     ctris;
    /* 0x0C */ struct GRIDROW*    gridrow;
    /* 0x10 */ struct GRIDENTRY*  grid;
    /* 0x14 */ char*              gridobjlist;
    /* 0x18 */ f32                worldmin[3];
    /* 0x24 */ f32                worldmax[3];
    /* 0x30 */ f32                worldsize[3];
    /* 0x3C */ f32                worldcenter[3];
    /* 0x48 */ f32                gridsize;
    /* 0x4C */ f32                invgridsize;
    /* 0x50 */ s32                gridnumx;
    /* 0x54 */ s32                gridnumz;
    /* 0x58 */ s32                checknum;
    /* 0x5C */ char*              coltrichecked;
    /* 0x60 */ s32                nwobjs;
    /* 0x64 */ s32                nctris;
    /* 0x68 */ struct iteminfo*   iteminfo;
    /* 0x6C */ struct iteminst*   iteminst;
    /* 0x70 */ struct locator*    locators;
    /* 0x74 */ s32                niteminfos;
    /* 0x78 */ s32                niteminsts;
    /* 0x7C */ s32                nlocators;
    /* 0x80 */ struct atreelist*  atreelist;
    /* 0x84 */ s32                model;
    /* 0x88 */ s32                whitetex;
    /* 0x8C */ struct worldanim*  worldanims;
    /* 0x90 */ s32                nworldanims;
    /* 0x94 */ struct animheader* animheader;
    /* 0x98 */ struct animdata*   animdata;
    /* 0x9C */ struct WORLDPSYS*  worldpsys;
    /* 0xA0 */ s32                nworldpsys;
} WorldInfo; /* size 0xA4 */

extern WorldInfo gWorldInfo; /* 0x8028CA8C */

#endif /* GAME_WORLDINFO_H */

/* ---- end game/worldinfo.h ---- */

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* ------------------------------------------------------------------ */
/* player records                                                      */
/* ------------------------------------------------------------------ */

extern Player gPlayers[]; /* gPlayerRecords[4], stride 0x335C */
#define gPlayerRecords gPlayers
#define PREC_STRIDE 0x335C
#define P(i)          (&gPlayerRecords[i])
#define PT(i)         P(i)

/* ------------------------------------------------------------------ */
/* extern data                                                         */
/* ------------------------------------------------------------------ */

/*
 * This TU's .bss (0x80274EA0..0x80275AE0, 0xC40 bytes).  The target pools
 * every access off the FIRST symbol (potion_blit_idx @0x80274EA0) with folded
 * constant deltas (sibling-symbol pooling law), so the arrays are DEFINED
 * here with the exact layout; the DOL-splitter names for the block are
 * potion_blit_idx / player_model_slots / got_it / gDefaultPlayerPosition / mini_inv /
 * frame_blit.  pad_* regions belong to PLAYER fns beyond this slice
 * (mini-inventory tables, got_it state, mini_inv) -- refine when wired.
 * NonMatching TU: these never link; the DOL keeps the original .bss.
 */
static void* potion_blit_idx[5];    /* 0x000 (0x80274EA0) potion type -> texture */
static void* hod_blit[4];          /* 0x014 hand-of-death icons */
static void* quest_blit[4];        /* 0x024 QUEST_ICON blits */
static u8 hud_pad_034[0x4C0];      /* 0x034 (0x80274ED4, unmapped scratch) */
static char tbuf[0x20];            /* 0x4F4 (0x80275394) sprintf/path scratch */

/* per-player model arena slot (0x802753B4, stride 0x4C).  Xbox analogue:
 * the player_multiple_models/got_max_player_sizes machinery. */
typedef struct PlayerModelSlot {
    /* 0x00 */ s32 cur_class;      /* loaded class id, -1 = empty */
    /* 0x04 */ s32 cur_pad;        /* controller/costume index at load */
    /* 0x08 */ s32 cur_tier;       /* level/10 weapon tier at load */
    /* 0x0C */ u32 cur_override;   /* hidden-char name ptr at load (0 = none) */
    /* 0x10 */ void* arena;        /* texture arena (PlayerModel() handle) */
    /* 0x14 */ s32 anim_remap;     /* anim remap table (SetupAtreeList), -1 */
    /* 0x18 */ u32 model_max;      /* model arena byte budget   (0x0B800) */
    /* 0x1C */ u32 model_buf_max;  /* model file byte budget    (0x4D800) */
    /* 0x20 */ u32 arena_max;      /* texture arena byte budget (0x0B000) */
    /* 0x24 */ char* model_buf;    /* model file buffer */
    /* 0x28 */ u32 anim_max;       /* anim file byte budget     (0x01000) */
    /* 0x2C */ s32 anim_remap2;    /* -1 */
    /* 0x30 */ char* anim_buf;     /* anim file buffer */
    /* 0x34 */ void* sfx_arena;    /* sfx model arena (0x2BC00 budget) */
    /* 0x38 */ s32 sfx_remap;      /* -1 */
    /* 0x3C */ u32 sfx_max;        /* sfx model budget (0x2BC00) */
    /* 0x40 */ u32 sfx_buf_max;    /* sfx file budget  (0x0C000) */
    /* 0x44 */ u32 sfx_arena_max;  /* sfx arena budget (0x18000) */
    /* 0x48 */ char* sfx_buf;      /* sfx file buffer */
} PlayerModelSlot;
PlayerModelSlot player_model_slots[4];
#pragma auto_inline on
static PlayerModelSlot *getEntry(s32 i) {
    return &player_model_slots[i];
}
#pragma auto_inline off
 /* 0x514 (0x802753B4) */


/* AppendItemToLevel template (0x802754E4, 0x50 bytes incl. name buf) */
static iteminfo appended_item_template; /* 0x644 (0x802754E4) */

/* got-it ticker entries (0x80275534, 24 entries) */
typedef struct GotIt {
    /* 0x00 */ s32 state;          /* 0 free, 1 fade-in, 2 hold, 3 wait, 4 out */
    /* 0x04 */ s32 player;
    /* 0x08 */ s32 type;           /* item class (1..10, 0xD, 0xF, 0x10) */
    /* 0x0C */ s32 count;
    /* 0x10 */ s32 timer;          /* hold countdown (0x5A) */
    /* 0x14 */ void* blit1;        /* count text blit */
    /* 0x18 */ void* blit2;        /* item icon blit */
} GotIt;
static GotIt got_it[24];           /* 0x694 (0x80275534) */

f32 gDefaultPlayerPosition[3]; /* 0x934 (0x802757D4) last death position;
                                    * the file-static definition of the symbol
                                    * seven TUs import (symbols.txt, .bss) */

static inline void vec_copy(f32* dst, f32* src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}

#pragma auto_inline on
static void get_death_pos(f32* dst, f32* tmp) {
    vec_copy(dst, gDefaultPlayerPosition);
}
#pragma auto_inline off


/* mini-inventory per-player state at 0x802757E0: the Xbox PDB's
 * `struct _mini_inv_state` (0x28 bytes, stride confirmed by the target's
 * `mulli 40`).  The Xbox name tb_info belongs to the 140-byte .data
 * _blit_setup[7] at 0x8011FC48, not here. */
typedef struct MiniInvState {
    /* 0x00 */ s32 selection;           /* selected powerup slot, -1 none */
    /* 0x04 */ s32 state;               /* 0 closed, 1 open, 2 sliding in, 3 out */
    /* 0x08 */ s32 transition_counter;  /* slide position 0..0x80 */
    /* 0x0C */ s32 center_x[2];         /* {label x (right anchor - 0x34), box x (right anchor - 0x40)} */
    /* 0x14 */ s32 center_y[2];         /* {0x14F, 0x143} */
    /* 0x1C */ s32 depth_z[2];          /* blit tex ids 0xF9F1, 0xF9F2 */
    /* 0x24 */ char* label_string;      /* current powerup label */
} MiniInvState;
static MiniInvState mini_inv[4];    /* 0x940 (0x802757E0) */

static void* rune13_blit[4];       /* 0x9E0 (0x80275880) 13th-rune icons */
static MBBlit* pm_blit[4][7];        /* 0x9F0 (0x80275890) power-meter septet */
static void* key_blit[4][4];       /* 0xA60 (0x80275900) key icons */
static void* crystal_blit[4][8];   /* 0xAA0 (0x80275940) crystal icons */
static void* rune_blit[4][12];     /* 0xB20 (0x802759C0) rune-stone icons */
static void* frame_blit[4][6];     /* 0xBE0 (0x80275A80) portrait frame set */
Player gPlayers[4];            /* 0xC40 (0x80275AE0) gPlayers[4], 0x335C each, ends at 0x80282850.  Defined in this TU (not extern) because the target pools it off potion_blit_idx like the rest of the HUD bss. */


/* ------------------------------------------------------------------ */
/* This TU's .data tables, 0x8011FC48..0x80120B4C.                     */
/*                                                                     */
/* Recovered from the DOL run and the Xbox PLAYER.OBJ globals: every    */
/* object's size equals its PDB size, the declaration order below is    */
/* the DOL address order, and the string initialisers are the .rodata   */
/* front block 0x80113AE0..0x80113E28 in creation order.  The HUD code  */
/* below still reaches most of them through `(u8*)tb_info + N`, which   */
/* is how the original addressed the run; those sites are unchanged.    */
/* heart_rate (0x801201C4), box_lx (0x80120238) and box_cx (0x80120240) */
/* stay extern: the target materialises their addresses with addend 0,  */
/* so they are separate objects, and MWCC places an initialised object  */
/* of 8 bytes or less in .sdata, which would move them out of .data.    */
/* ------------------------------------------------------------------ */

/* 0x8011FC48, PDB tb_info, 7 x 20 B.  Only the DOL's field widths are  */
/* recovered ({s32, char*, s32, s32, s32}); the roles of the three      */
/* trailing words are not, so they keep offset names.                   */
typedef struct BlitSetup {
    /* 0x00 */ s32 tex;
    /* 0x04 */ char* name;
    /* 0x08 */ s32 x;
    /* 0x0C */ s32 y;
    /* 0x10 */ s32 z;
} BlitSetup;

/* 0x8011FCE8, PDB mini_inv_items, 75 x 12 B; layout from the Xbox
 * `mini_inv_item` struct row (type, specialflags, name). */
typedef struct MiniInvItem {
    /* 0x00 */ s32 type;
    /* 0x04 */ s32 specialflags;
    /* 0x08 */ char* name;
} MiniInvItem;

/* 0x80120274, PDB gOverlayPUPParams (Xbox tPUPType[3]). */
typedef struct BigapePowerupInfo {
    char* name;
    u32 flags;
} BigapePowerupInfo;

/* 0x8012028C, PDB fNewPUPDescs (Xbox tPUPDesc[39]). */
typedef struct BigapePowerupSpawn {
    char level[4];
    s32 type;
    f32 x;
    f32 y;
    f32 z;
} BigapePowerupSpawn;

/* 0x80120618, PDB Hidden, 27 x 0x24. */
/* 0x80120638, PDB Hidden, 27 x 0x24; the PDB field names. */
typedef struct HiddenChar {
    /* 0x00 */ s32 color;      /* class_id given to the player */
    /* 0x04 */ s32 type;       /* character given to the player */
    /* 0x08 */ char name[8];   /* 6-char cheat name ("ICE600"..) */
    /* 0x10 */ char dir[16];   /* model/dir override tag */
    /* 0x20 */ s32 disable;    /* 0 = available without the cheat */
} HiddenChar;

/* 0x801209E4, PDB Cheats, 18 x 0x14; the PDB field names. */
typedef struct PupCheat {
    /* 0x00 */ char name[8];
    /* 0x08 */ s32 type;
    /* 0x0C */ f32 add;
    /* 0x10 */ u32 flags;
} PupCheat;

static BlitSetup tb_info[7] = {
    { -1, "trbo_full_new", 0, 304, 63998 },
    { -1, "trbo_full_new", 0, 304, 63999 },
    { -1, "trbo_glint", 0, 304, 63997 },
    { -1, "turbo_glow_new", 0, 304, 63996 },
    { -1, "black_bar", -1, -1, 63995 },
    { -1, "black_bar", -1, -1, 63995 },
    { -1, "trbo_gleem1", 80, 310, 63995 },
};

static char* potionicon_tab[5] = {
    "POTION_ICON_RED",
    "POTION_ICON_RED",
    "POTION_ICON_BLU",
    "POTION_ICON_YEL",
    "POTION_ICON_GRE",
};

static MiniInvItem mini_inv_items[75] = {
    { 9, 0x00000001, "Levitation" },
    { 9, 0x00000002, "XRay" },
    { 9, 0x00000004, "Invisible" },
    { 9, 0x00000008, "StopTime" },
    { 9, 0x00000010, "FireBreath" },
    { 9, 0x00000020, "AcidBreath" },
    { 9, 0x00000040, "LightningBreath" },
    { 9, 0x00000080, "Phoenix" },
    { 9, 0x00000100, "Growth" },
    { 9, 0x00000200, "EnemyShrink" },
    { 9, 0x00000400, "Pojo" },
    { 9, 0x00001000, "BossHorns" },
    { 9, 0x00002000, "BossMask" },
    { 9, 0x00004000, "BossGauntR" },
    { 9, 0x00008000, "BossGauntL" },
    { 9, 0x00010000, "Speed" },
    { 9, 0x00020000, "Heath" },
    { 9, 0x00040000, "Dummy" },
    { 9, 0x00080000, "Turbo" },
    { 9, 0x00100000, "Mikey" },
    { 9, 0x00200000, "HandOfDeath" },
    { 9, 0x00400000, "HealthVamp" },
    { 6, 0x00000001, "Fire Shield" },
    { 6, 0x00000002, "Elec Shield" },
    { 6, 0x00000004, "Resist Light" },
    { 6, 0x00000008, "Gas Mask" },
    { 6, 0x00000010, "Resist Magic" },
    { 6, 0x00000100, "Immune Fire" },
    { 6, 0x00000200, "Immune Elec" },
    { 6, 0x00000400, "Immune Light" },
    { 6, 0x00000800, "Immune Acid" },
    { 6, 0x00001000, "Immune Magic" },
    { 6, 0x00002000, "Immune Gas" },
    { 6, 0x00010000, "Invulnerable" },
    { 6, 0x00020000, "Reflective Armor" },
    { 6, 0x00040000, "Knockback Armor" },
    { 6, 0x00080000, "AntiDeath" },
    { 6, 0x00100000, "Gold Invuln" },
    { 6, 0x00200000, "Fire Armor" },
    { 6, 0x00400000, "Elec Armor" },
    { 6, 0x00800000, "Armor Protect" },
    { 6, 0x01000000, "Armor Reflect" },
    { 5, 0x00000010, "KnockBack" },
    { 5, 0x00000020, "KnockDown" },
    { 5, 0x00000040, "BlownAway" },
    { 5, 0x00000080, "Stun" },
    { 5, 0x00000100, "KnockOver" },
    { 5, 0x00000200, "Magic" },
    { 5, 0x00000400, "Explode" },
    { 5, 0x00000800, "PoisonGas" },
    { 5, 0x00001000, "DeathStun" },
    { 5, 0x00002000, "Spike" },
    { 5, 0x00004000, "Grabbed" },
    { 5, 0x00008000, "Thrown" },
    { 5, 0x00010000, "Whirlwind" },
    { 5, 0x00020000, "Arrow" },
    { 5, 0x00040000, "FireBall" },
    { 5, 0x00080000, "3Way Shot" },
    { 5, 0x00100000, "Super Shot" },
    { 5, 0x00200000, "Weapon Reflect" },
    { 5, 0x00400000, "5Way Shot" },
    { 5, 0x00800000, "Weapon Heal" },
    { 5, 0x01000000, "No Hit" },
    { 5, 0x02000000, "Weapon Turbo" },
    { 5, 0x04000000, "Weapon Sticky" },
    { 5, 0x08000000, "Weapon Sticky" },
    { 5, 0x10000000, "Hammer" },
    { 5, 0x20000000, "RapidFire" },
    { 5, 0x40000000, "Weapon Low" },
    { 5, 0x00000000, "Weapon" },
    { 7, 0x00000000, "Speed" },
    { 8, 0x00000000, "Magic" },
    { 9, 0x00000000, "Special" },
    { 6, 0x00000000, "Armor" },
    { 0, 0x00000000, "Cheat" },
};

char player_desc[17][4] = {
    "war",
    "val",
    "wiz",
    "arc",
    "dwf",
    "kni",
    "sor",
    "jes",
    "min",
    "fal",
    "jac",
    "tig",
    "ogr",
    "uni",
    "med",
    "hye",
    "sum",
};

char player_desc_uc[17][4] = {
    "WAR",
    "VAL",
    "WIZ",
    "ARC",
    "DWF",
    "KNI",
    "SOR",
    "JES",
    "MIN",
    "FAL",
    "JAC",
    "TIG",
    "OGR",
    "UNI",
    "MED",
    "HYE",
    "SUM",
};

static char* player_color[4] = {
    "yel",
    "blu",
    "red",
    "gre",
};

char* player_color_uc[4] = {
    "YEL",
    "BLU",
    "RED",
    "GRE",
};

static char* player_blit_color[4] = {
    "YELO",
    "BLUE",
    "RED",
    "GREEN",
};

static char* player_pri_atts[8] = {
    "STRENTH",
    "ARMOR",
    "MAGIC",
    "SPEED",
    "STRENTH",
    "ARMOR",
    "MAGIC",
    "SPEED",
};

static char* player_lhand[16] = {
    "L_WRIST",
    "L_WRIST",
    "L_WRIST",
    "L_WRIST",
    "LEFTHAND",
    "LEFTHAND",
    "LEFTHAND",
    "LEFTHAND",
    "L_WRIST",
    "L_WRIST",
    "L_WRIST",
    "L_WRIST",
    "LEFTHAND",
    "LEFTHAND",
    "LEFTHAND",
    "LEFTHAND",
};

static char* player_rhand[16] = {
    "R_WRIST",
    "R_WRIST",
    "R_WRIST",
    "R_WRIST",
    "RIGHTHAN",
    "RIGHTHAN",
    "RIGHTHAN",
    "RHEND",
    "R_WRIST",
    "R_WRIST",
    "R_WRIST",
    "R_WRIST",
    "RIGHTHAN",
    "RIGHTHAN",
    "RIGHTHAN",
    "RHEND",
};

/* ------------------------------------------------------------------ */
/* This TU's .sdata, 0x80343D68..0x80343DB0 (12 objects).  Four names come
 * from the Xbox PLAYER.OBJ globals; the six two-float ranges have no PDB
 * name and keep their addresses.  The target reaches every one of them
 * through R_PPC_EMB_SDA21. */
static s32 mini_inv_item_count = 75;          /* = mini_inv_items[75] */
char* player_sumner_desc = "sum";             /* select.c and tower.c read it */
/* the save-menu answer lists the cheat prompts pass to saveMenuPrompt:
 * .sdata2 0x80347734 (the two-pointer array) and 0x80347740; their
 * literals "Yes", "No" and "Ok!" open the 0x8034772C run.  No attested
 * name. */
static const char str_yes[] = "Yes";
static const char str_no[] = "No";
static const char* const opt_yes = str_yes;
static const char* const opt_no = str_no;
static char* const opt_ok = "Ok!";
static f32 player_lightattn = 10.0f;
static f32 player_lightrad = 20.0f;
static f32 player_lightdy = 10.0f;
static f32 stat_damage_range[2] = { 5.0f, 20.0f };    /* damage range */
static f32 stat_armor_range[2] = { 0.0f, 5.0f };     /* armor range */
static f32 stat_magic_range[2] = { 8.0f, 32.0f };    /* magic range */
static f32 stat_speed_range[2] = { 5.0f, 12.5f };    /* speed range */
static f32 stat_missile_damage_range[2] = { 5.0f, 20.0f };    /* missile damage range */
static f32 stat_missile_speed_range[2] = { 20.0f, 60.0f };   /* missile speed range */
static s32 giOverlayPUPCount = 39;            /* = fNewPUPDescs[39] */

/* 0x80113E0C "MIKEYPUP" and the 16 bytes at 0x80113E18 are both in the DOL's
 * .rodata run, and a whole-image word scan finds no pointer to either: they
 * are compiled here, dead-stripped by mwld as unreferenced, and only their
 * bytes reach the image -- the same compiler-object-only device as
 * any_player_walking.  Both are load-bearing input for the literal pool.
 * The Xbox PDB names gMikeyPUPName in PLAYER.OBJ; the const is anonymous
 * there too (PLAYER.OBJ .rdata row 0001:0005C998, 16 bytes), so it keeps the
 * project's lbl_ADDR placeholder until a name appears. */
static char* gMikeyPUPName = "MIKEYPUP";
static const s32 lbl_80113E18[4] = { 1, 15, 37, 51 };

/* heart_rate: declared first with an unknown size, so MWCC keeps the
 * 4-byte definition in .data (not .sdata) like the DOL does. */
extern u8 heart_rate[];
u8 heart_rate[4] = { 0x00, 0x5A, 0x3C, 0x1E };
static u32 player_pal[4] = { 0x00FFFF80, 0x0087CEEB, 0x00FFC0E0, 0x0080FF80 };
static u32 player_rgb[4] = { 0x00787800, 0x001E1E78, 0x00780000, 0x00006400 };
static u32 player_inactive_rgb[4] = { 0x005A5A1E, 0x001E1E69, 0x00642828, 0x001E4B1E };

static f32 player_light_color[4][4] = {
    { 2.0f, 2.0f, 1.5f, 0.0f },
    { 1.5f, 1.5f, 2.0f, 0.0f },
    { 2.0f, 1.5f, 1.5f, 0.0f },
    { 1.5f, 2.0f, 1.5f, 0.0f },
};

/* Xbox PDB box_lx (0x80120238) and box_cx (0x80120240).  Both are 8 bytes,
 * so MWCC would put them in .sdata; the DOL keeps them in the .data run, so
 * they carry an explicit section.  message.c reads box_cx by name.
 * The declarations sit after player_light_color because setup_player_display
 * reads them at tb_info + 1520 while it reads player_rgb at tb_info + 1424 and
 * player_inactive_rgb at tb_info + 1440. */
__declspec(section ".data") u16 box_lx[4] = { 0x0, 0x80, 0x100, 0x180 };
__declspec(section ".data") u16 box_cx[4] = { 0x40, 0xC0, 0x140, 0x1C0 };

static char sHANDOFDEATH[15] = "HANDOFDEATHPUP";
static char sHEALTHVAMP[14] = "HEALTHVAMPPUP";
static char sMIKEY[9] = "MIKEYPUP";

static BigapePowerupInfo gOverlayPUPParams[3] = {
    { sHANDOFDEATH, 0x00200000 },
    { sHEALTHVAMP, 0x00400000 },
    { sMIKEY, 0x00100000 },
};

static BigapePowerupSpawn fNewPUPDescs[39] = {
    { "G3", 0, 99.9f, -20.0f, -293.6f },
    { "B3", 2, 72.3f, 35.3f, -13.5f },
    { "B4", 1, 1.2f, 1.0f, 25.3f },
    { "B5", 2, 67.3f, 5.8f, -186.5f },
    { "A1", 0, 50.9f, 0.0f, 20.6f },
    { "A3", 1, 79.6f, 43.6f, -111.3f },
    { "A4", 2, 0.6f, -16.1f, -34.2f },
    { "K1", 2, 57.8f, 0.0f, 21.8f },
    { "K2", 0, -21.8f, 49.6f, 71.7f },
    { "K3", 1, -116.0f, 35.3f, -378.6f },
    { "K4", 2, -77.2f, 3.0f, 46.0f },
    { "K4", 1, -201.4f, -16.0f, 101.7f },
    { "D1", 1, 2.7f, 14.6f, 95.2f },
    { "D1", 2, 111.8f, 12.2f, 8.5f },
    { "D2", 1, 32.0f, 18.0f, -87.3f },
    { "D2", 0, 86.8f, 6.4f, -47.5f },
    { "D3", 2, -126.9f, 69.3f, -17.9f },
    { "D3", 2, 138.7f, 65.5f, 20.0f },
    { "D4", 1, -151.2f, 8.4f, -75.1f },
    { "D4", 2, -53.5f, 5.0f, -147.1f },
    { "D4", 0, 97.4f, -18.8f, -178.0f },
    { "C1", 1, 6.5f, -12.1f, 12.7f },
    { "C3", 2, -64.7f, 30.0f, 58.5f },
    { "C4", 0, -112.3f, -10.0f, -142.9f },
    { "C4", 2, -135.3f, 0.0f, -26.7f },
    { "C4", 0, -30.5f, 0.0f, -13.4f },
    { "C4", 1, -42.5f, 0.0f, -27.2f },
    { "I1", 2, 167.4f, 4.2f, 71.9f },
    { "I1", 0, 295.5f, 10.0f, -188.8f },
    { "I2", 1, -46.2f, 35.0f, 83.0f },
    { "I4", 1, -17.9f, -56.3f, 15.1f },
    { "J1", 2, -5.8f, 0.0f, -19.2f },
    { "J1", 0, -89.8f, 0.0f, -10.6f },
    { "J2", 0, 80.9f, 1.5f, 48.0f },
    { "J2", 2, -69.8f, 0.1f, 144.8f },
    { "J2", 1, -158.8f, 28.0f, 111.4f },
    { "J3", 0, 80.9f, 55.5f, -68.6f },
    { "J4", 2, 133.5f, 49.4f, 92.1f },
    { "J4", 1, 190.0f, 38.6f, 174.9f },
};

static s32 player_multiple_models[16] = {
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    1,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
};

static char rune_color[8][4] = {
    "blu",
    "red",
    "yel",
    "gre",
    "blu",
    "red",
    "yel",
    "gre",
};

static char key_color[8][4] = {
    "blu",
    "red",
    "yel",
    "gre",
    "gre",
    "red",
    "yel",
    "blu",
};

static HiddenChar Hidden[27] = {
    { 2, 4, "ICE600", "gei", 0 },
    { 1, 4, "NUD069", "snm", 0 },
    { 1, 7, "STX222", "stk", 0 },
    { 3, 7, "KJH105", "kjh", 0 },
    { 0, 7, "PNK666", "pnk", 0 },
    { 3, 5, "BAT900", "geb", 0 },
    { 2, 5, "TAK118", "nin", 0 },
    { 3, 5, "STG333", "stg", 0 },
    { 2, 5, "KAO292", "wtr", 0 },
    { 0, 5, "CSS222", "css", 0 },
    { 1, 5, "RIZ721", "riz", 0 },
    { 1, 5, "ARV984", "arv", 0 },
    { 2, 5, "DIB626", "dib", 0 },
    { 1, 5, "SJB964", "sjb", 0 },
    { 1, 1, "NAK069", "nud", 1 },
    { 3, 1, "TWN300", "get", 0 },
    { 1, 1, "AYA555", "sch", 0 },
    { 3, 1, "CEL721", "cel", 0 },
    { 1, 0, "CAS400", "gec", 0 },
    { 2, 0, "MTN200", "gem", 0 },
    { 2, 0, "RAT333", "rat", 0 },
    { 0, 2, "GARM99", "ga2", 0 },
    { 3, 2, "GARM00", "gam", 0 },
    { 0, 2, "DES700", "ged", 0 },
    { 3, 2, "SKY100", "gep", 0 },
    { 0, 2, "SUM224", "sum", 0 },
    { 3, 5, "DARTHC", "dcy", 0 },
};

static PupCheat Cheats[18] = {
    { "INVULN", 6, 0.0f, 65536 },
    { "SSHOTS", 5, -1.0f, 1048576 },
    { "EGG911", 9, 0.0f, 1024 },
    { "1ANGEL", 9, 0.0f, 1 },
    { "1ANGEL", 6, 0.0f, 524288 },
    { "DELTA1", 9, 0.0f, 768 },
    { "000000", 9, 0.0f, 4 },
    { "PEEKIN", 9, 0.0f, 2 },
    { "PURPLE", 9, 0.0f, 524288 },
    { "XSPEED", 9, 4.0f, 65536 },
    { "QCKSHT", 5, 0.0f, 536870912 },
    { "MENAGE", 5, 0.0f, 524288 },
    { "REFLEX", 5, 0.0f, 2097152 },
    { "ALLFUL", 2, 9.0f, 0 },
    { "ALLFUL", 4, 9.0f, 0 },
    { "10000K", 1, 10000.0f, 0 },
    { "NOVATO", 9, 0.0f, 8 },
    { "MEBERT", 9, 0.0f, 128 },
};

/* this TU's .data (unclaimed) */
extern s32 tower_boss_req[];   /* crystal totals per color {0,15,100,...,250} */
extern char crystal_names[][8];  /* crystal color names, 8-byte entries "TOWER".. */
extern s32 garg_item_totals[];   /* boss-item totals {12,20,28} */
extern char garg_item_names[][14];  /* boss item names, 0xE entries "FANGS".. */
extern s32 p_actnames[];   /* action-init bank table (InitActions 3rd arg) */
/* The HUD name/flag tables (0x801200B0..0x80120598) sit inside the
 * tb_info .data blob; the original code addressed them off the blob
 * base with folded byte offsets (target asm: 1128/1212/1276/1340/2384). */
#define HUDTAB(off, T)  ((T*)((u8*)tb_info + (off)))
extern f32 gZeroVector[];   /* zero vec */
extern f32 gIdentityMatrix[];   /* identity matrix */

#define pm_bar_x    (((s32*)tb_info)[2])
#define pm_bar_y    (((s32*)tb_info)[3])
#define pm_bar_z    (((s32*)tb_info)[4])
#define pm_frame_x  (((s32*)tb_info)[7])
#define pm_frame_y  (((s32*)tb_info)[8])
#define pm_frame_z  (((s32*)tb_info)[9])
#define pm_frames   (((s32*)tb_info)[30])

/* effects (sfx TU) */
extern Effect Effects[];

/* enemies/world debug */

/* controls (pad state, stride 0xF words per player) */

/* game/world state (.sbss/.sdata) */
extern s32 gGameMode;   /* game state */
extern s32 options_state;
extern s32 attract_exit;
extern s32 active_player_mask;   /* active-player mask */
extern s32 num_playing_players;
extern u32 sFlags;   /* sFlags: pause/movie */
extern u64 gControllerButtons;
extern s32 gFrameTicks;   /* frame delta (int) */
extern s32 gClockStepTicks; /* vb elapsed */
extern f32 gClockFrameStep; /* frame delta (float) */
extern f32 gGameTime;
extern s32 sVisibleSumCoinCount;   /* total visible sum-coin count */
extern s32 gCurWorldIdx;   /* music track */
extern s32 gCurLevelIdx;
extern s32 gLevelBeatenWorld;
extern s32 gLevelBeatenLevel;
extern s32 gBossRuneState;
extern level_data* gCurLevel;   /* 0x8034483C active level record */
extern s32 level_exit_code;
extern s32 players_must_stop;   /* any player needs pad */
extern s32 good_wiz_exit_now;
extern s32 gScriptedCameraState;
extern s32 level_intro_state;   /* paused */
extern s32 wave_end_state;
extern s32 gGameplayPauseTimer;
extern s32 lbl_80344A28;
extern s32 gModalRenderDepth;
extern s32 gInventoryPanelsShown;
extern s32 opt_restart_request;
extern u32 opt_force_player;   /* demo-message once flags */
extern s32 key_blit_idx;   /* key texture id */
extern s32 player_windows_on;
extern void* it_blit; /* it_blit */
extern s32 firstgetidx;   /* speech round-robin counter */
extern s32 welcome_delay;   /* welcome-speech delay */
extern s32 randpottype;   /* magic color cycle counter */
extern s32 welcome_timer;   /* welcome_timer */
extern s32 it_player;   /* "it" player */
extern void* player_root_node; /* world root node */

/* .sbss 0x80344AF8..0x80344B30 (MWCC emits these globals in reverse declaration order) */
void* player_root_node;
s32 inventory_model;
s32 it_player;
f32 xray_time_total;
s32 welcome_timer;
f32 gPlayerStartYaw;
s32 randpottype;
s32 welcome_delay;
s32 firstgetidx;
s32 got_max_player_sizes;
void* it_blit;
s32 player_windows_on;
s32 key_blit_idx;
u32 opt_force_player;
extern s32 tower_enter_count;
extern s32 sumner_anim_oneshot;
extern f32 sumner_appear_time;
extern s32 gSumnerReady;
extern s32 sumner_anim_idx;
extern s32 gMessageActive;
extern s32 gDemoMode;
extern s32 gGameBusy;
extern s32 gTriggerCameraState;
extern s32 gBossType;
extern s32 gBossActive;
extern s32 gBossDead;
extern s32 ignore_cam_limit;
extern s32 lock_zoom_in;
extern s32 camreset_timer;
extern s32 need_camreset;
extern s32 camreset_mode;
extern f32 trans_ratio;
extern s32 lock_transmitter;
extern s32 closest_trans2;
extern s32 closest_trans1;
extern s32 dbgTextFlagA;
extern void* button_tri_tex;   /* HUD button textures */
extern void* button_x_tex;

/* ------------------------------------------------------------------ */
/* extern functions                                                    */
/* ------------------------------------------------------------------ */

extern int sprintf(void *buf, void *fmt, ...);

/* mb blit/text library */
extern void* MBOX_FindTexture(void *name, void *out);
extern void* MBOX_FindTexture_Err(void *name, void *out, s32 err);
extern void* MBOX_FindTexture_Sub(void *name, void *out, s32 a, s32 b, s32 err);
extern void* MBNewBlit(void *name, s32 x, s32 y);
extern void* MBNewTempBlit(void* tex, s32 x, s32 y, s32 w, s32 h);
extern void* MBRemoveBlit(void* blit);
extern void mbBlitInit3414(void* blit, s32 hide);
extern void mbInitBlitEntry(void* blit, u32 frames, s32 frame);
extern void MBBlitSetColor(void* blit, u32 rgb);
extern void MBBlitSetAlpha(void* blit, s32 alpha);
extern void mbBlitCalcWidth(void* blit, s32 x, s32 y, f32 z);
extern void mbBlitProject(void* blit, s32 w, s32 h);
extern void mbBlitCvtCoord(void* blit, f32 z);
extern void mbBlitUpdateEntry(void* blit, u32 mask, u32 set);
extern void* MBRomTexPtr(u32 tex);
extern f32 MBSetFontZ(f32 z);
extern s32 MBSetFontFlags(s32 flags);
extern void MBWorldToScreen(void *out, void *pos);

/* text */
extern s32 DrawNormalText(f32 scale, void *text, s32 font);
extern void DrawTextKeepScale(f32 scale, s32 x, s32 y, s32 font, u32 rgb, void *text);
extern s32 DrawText(s32 x, s32 y, s32 font, u32 rgb, void *fmt, ...);

/* scene nodes */
extern void MBNodeSetParent(void* node, void* parent);
extern void CopyMat4(void *src, void* node);
extern void MBTreeClearFlags(void* node, s32 mask, s32 set);
extern void* MBTreeSetFlags(void* node, s32 mask, s32 set);
extern void MBTreeSetScale(void* node, f32 r, f32 g, f32 b);
extern void WorldVector(void *vector, void *out, void *matrix);
extern f32 NormalVector2D(void *v);
extern s32 MBBackgroundLoading(void);

/* math / world */
extern void GetObjWorldMat(void *mat, void *fwd, void *pos);
extern void UpdateObjWorldMat(void *mat);
extern f32 get_actual_screen_pos(s32 a, void *out1, void *out2, void *pos);
extern void add_target(void *mat);
extern s32 DamageColor(u32 flags);
extern s32 MBPosLightNew(void *pos, void *color, f32 radius, f32 intensity);

/* tower / sounds / messages */
extern s32 towerBossStatus(s32 player, s32 which);
extern s32 towerGetLevelRecord(s32 player, s32 which);
extern void towerClearRuneNear(s32 player, s32 track);
extern void TowerCheckMessages(s32 a);
extern s32 sumnerSpeechActive(void);
extern f32 msgUpdate(void);
extern s32 msgPost(s32 code, s32 player, void* arg);
extern s32 FindStringMessageListSub_8001FC4C(s32 list, void *name);
extern void ControllerMessageBox(s32 a, s32 msg, s32 b, s32 c);
extern void CrystalCamActivate(void);
extern void AudioExitAnim(s32 mode, void *pos);
extern void AudioAmbientUpdate(void);
extern void AudioWaitToExit(s32 player);
extern void AudioHeroicEffort(s32 player);
extern void AudioSuchBravery(s32 player);
extern void AudioExp(s32 player, s32 a);
extern void AudioPotion(u32 color, void *pos, s32 heal);
extern void update_player_milestone(void *player);
extern void print_item_info(void *pos);
extern void GrabPowerup(void* p, void *req);
extern void update_class_spec(s32 player);

/* sfx */
extern s32 StartShieldFX(void *pos, s32 type, s32 player, f32 dmg, f32 size);
extern s32 StartMagicFX(void *pos, s32 type, s32 player, f32 power, f32 scale);
extern s32 StartThrowMagicFX(void *pos, void *vel, s32 type, s32 player, s32 snd, f32 weight, f32 dmg, f32 size);
extern s32 StartLevelUpFX(s32 arg0, s32 classId);
extern s32 StartMagicHealFX(void *pos, f32 scale);
extern s32 PlaceEffectOnFloor(s32 fx, void *pos);
extern void SfxSetParent(s32 fx, void* node);

/* this TU, back slice (0x80077BF0..0x8008091C), forward decls */
void PlayerProcessScale(u8 *arg0);
void do_exit(u8 *arg0, s32 arg1);
s32 do_weakening(u8 *obj, s32 arg1);
s32 all_players_go_to_same_level(void);
void inactivate_player(s32 i);
void abort_player(s32 arg0);
s32 activate_player(s32 arg0);
void PlayerProcessPowerups(struct PlayerPowerupsView *p);
void PlayerProcessSkinFX(struct PlayerSkinFXView *obj);
void PlayerUpdateAtts(struct PlayerUpdateAttsView *p, s32 idx, struct PlayerAttAddsEntry *e);
void do_got_it_8007FC80(void);
void mini_inventory_update(s32 arg0);
s32 heal_player(u8 *arg0, f32 amount);
f32 player_max_health(u8 *arg0);
s32 player_can_be_damaged(void *arg0);
void kill_player(s32 idx);
void clear_player(s32 arg0, s32 arg1);
void load_player(s32 i);
void load_player_geo(s32 arg0, struct PlayerGeoView *o);
s32 set_hidden_player(struct PlayerHiddenView *p);
s32 load_player_model(s32 arg0, s32 *arg1, s32 arg2, s32 arg3);
s32 load_player_model_sub(s32 arg0, Player *p, s32 type, u32 arg3, PlayerModelSlot *e);
void player_get_from_save(struct PlayerGetFromSaveView *p, s32 arg1);
void player_store_in_save(struct PlayerStoreInSaveView *p);
void check_player_atts(struct PlayerAttsView *p);
void set_player_default_atts(s32 *arg0);
void GetMaxPlayerModelSize(void);
void PlayerProcessMikeyPUP(u8 *obj);
void AppendItemToLevel(const char *name, s32 arg1, f32 x, f32 y, f32 z);
void do_see_thru(u8 *obj);
s32 ClosestChest(u8 *obj);
void PlayerAddPowerup(struct PlayerPowerupStateView *p, s32 type, s32 mask, f32 amount, f32 scale);
void kill_got_it(s32 arg0);
void SetPlayerWindows(s32 arg0);
void PlayerRestoreState(s32 arg0);
void PlayerSaveState(s32 arg0, s32 arg1);
void mini_inventory_draw_label(s32 arg0);
s32 mini_inventory_find_previous_selectable_item(s32 arg0);
s32 mini_inventory_find_next_selectable_item(s32 arg0);
void mini_inventory_setup(void);
void init_got_it(void);
void add_got_it(s32 arg0, s32 arg1, s32 arg2);
void UpdatePlayerWorldMat(u8 *arg0, s32 arg1);
s32 PlayerModel(s32 arg0);
void reset_players(void);
void init_players(void);
void setup_player_models(void);
void SetupPlayerTexMods(s32 arg0);
void DoPlayerTexMods(s32 arg0);
void player_save_controls(s32 arg0);
s32 PlayerLoadSaveFile(s32 arg0, s32 arg1);
s32 PlayerWriteSaveFile(s32 arg0, s32 arg1);
void PlayersRestoreHealth(void);
void change_player(s32 arg0, s32 arg1);
void new_player(s32 arg0);
s32 damage_player(s32 idx, f32 damage, s32 type, s32 flags, f32 *dir);
void do_heal_players(struct PlayerHealView *p, s32 arg1, f32 amount);
s32 PlayerOnMovingObject(void);
BOOL OtherPlayerOnOtherMovingObject(s32 arg0, WorldObj *arg1);
void GetPlayerPos(s32 arg0, f32 *arg1);
void GetPlayerColPos(s32 arg0, f32 *arg1);
BOOL PlayerSelecting(s32 arg0);
s32 player_get_powerup_state(struct PlayerPowerupStateView *p, s32 type, s32 mask, f32 amount);
void PlayerIncFight(struct PlayerIncFightView *arg0, s32 arg1);
void PlayerIncArmor(struct PlayerIncArmorView *arg0, s32 arg1);
void PlayerIncMagic(struct PlayerIncMagicView *arg0, s32 arg1);
void PlayerIncSpeed(struct PlayerIncSpeedView *arg0, s32 arg1);
void inactivate_player(s32 i);
void abort_player(s32 arg0);
void AppendBigapePowerupsToScene(void);
void remove_player_geo(s32 arg0);

/* player display (this slice, forward decls) */
void setup_player_display(s32 arg0);
void write_health_and_items(s32 arg0);
void show_crystals(u8 *p);
void write_gold(s32 arg0, s32 arg1);
void draw_power_meter(s32 idx);
void debug_player_pos(s32 arg0);
s32 get_display_mode(s32 arg0);
void del_player_blits(s32 arg0);
void ShowRuneStones(void);
s32 ModifyExp(u8 *p, s32 amount);
s32 LevelToExp(s32 level);
void WritePlayerInfo(s32 arg0);

/* motion (PMOTION.OBJ) */
extern void PlayerMotion(void* p);
extern void PlayerMotion_SetAnimState(void* p);

/* enemy/anim */
extern void DoPlayerAction(void* p);
extern void PlayerCheckMovingFloor_80088688(void* p);
extern void PlayerDoWeapTrail(void* p);

















/* Rune-stone / crystal collection icons; live while welcome_timer runs. */




/* Debug HUD: floor name, position, facing. */


struct PlayerGeoView;
struct PlayerSkinFXView;
struct PlayerPowerupsView;
struct PlayerGetFromSaveView;
struct PlayerHiddenView;
struct PlayerStoreInSaveView;
struct PlayerIncSpeedView;
struct PlayerIncMagicView;
struct PlayerIncArmorView;
struct PlayerIncFightView;
struct PlayerUpdateAttsView;
struct PlayerAttAddsEntry;
WorldObj;
struct PlayerAttsView;
struct PlayerPowerupStateView;
struct PlayerHealView;
struct MagicVec3;
extern void* gSeeThruAtree[4][0x12];
extern s32 gSeeThruObj[4];
extern Item* gSeeThruItem[4];
extern s32 gSeeThruItemParent[4];
extern mbnode* gSeeThruSavedNode[4];
extern void* sKeyringAtree;
extern void* sDeathIconAtree;
extern plyr_data* gPlyrData[4];
extern void* FamiliarTree[4][2];
extern void* WeapHoldFxTree[4][5];
extern void* PojoTree;
extern void* FireShieldTree;
extern void* PhoenixTree;
extern void* BreatheFireTree;
extern void* BreatheAcidTree;
extern void* BreatheElecTree;
extern void* WingsTree;
extern void* gSceneRoot;
extern void* gFxNodeRoot;
extern s32 ProcessSkinFX(void *, void *, s32);
extern void AudioPlayerExit(void *);
extern s32 NextWorldLevel(s32);
extern s32 PrevWorldLevel(s32);
extern void SetSkinFX(void *, s32, s32, s32, f32);
extern void del_target(void *);
extern void YawMat3(void *, f32);
extern s32 player_collis_exit(void *);
extern void StartHealFx(s32, s32);
extern f32 atan2(f32, f32);
extern void ModifyDamage(void *arg0, void *arg1, s32 arg2, f32 farg0);
extern void do_vibe(s32, s32, s32);
extern s32 StartBlockFX(s32, f32);
extern void AudioPlayerHit(s32, s32);
extern void AtreeDelete(void *root);
extern void MBTreeSetAlpha(void *, s32, s32);
extern void CopyMat3(void *, void *);
extern void *memset(void *, int, unsigned long);
extern int rand(void);
extern s32 strncmp(void *a, void *b, u32 n);
extern void* memcpy(void* d, const void* s, u32 n);
extern void FatalError(void *text, s32 errorCode);
extern void FatalErrorf(void *fmt, ...);
extern int bulletproof_printf(void *fmt, ...);
extern void* AllocMem(u32 size);
extern void* AllocFile(void *wad, void *name);
extern int MLMReadFile(void *wad, void *name, int maxLen, void* dest);
extern void* AtreeMatch(void* bank, void *name, s32 a);
extern u32 MBOX_LoadModelFixed(void *name, u32 arena, s32 a, void *b, u32 c);
extern void* MBOX_AllocModelMem(s32 objectSize, s32 textureSize, void *name);
extern s32 MBOX_FindObject(void *name);
extern void* MBOX_NewObject(void *name, void *mat, void* parent, u32 flags);
extern void MBSetObject(void* node, s32 object);
extern void* AtreeInit(void *header, void *tree, void *prefix, u32 flags);
extern s32 AnimateATree(void *tree, s32 a, s32 b);
extern void StartGemFX(void *pos, s32 n);
extern s32 StartDeathFX(void* node, s32 kind, u32 flags);
extern void AudioPlayEvt102Follow(void *pos, s32 player);
extern void AddItemSub(void *item);
extern void LoadPlyrData(s32 player, s32 chartype, s32 flag);
extern void strcpy(void *dst, void *src);
extern s32 toupper(s32 c);
extern void strncpy(void *dst, void *src, s32 n);
extern void* MBNewNode(void* parent, void *mat, s32 a);
extern void* AtreeListInit(void* modelbuf, void *name, void* atree_out, void *tmp, s32 size);
extern void InitActions(void* atree, void* animctx, s32 bank);
extern s32 MBOX_ReallyFindObject(void *name, s32 a, s32 b, s32 dir);
extern s32* AtreeFindMbidxNode(void* atree, s32 idx);
extern void* MBNewObject(s32 node, void *mat, void* c, u32 flags);
extern void MBPsysSetDebugNode(void* node, s32 a);
extern s32 AddSpecialTexmod(s32 model, void *fmt, void *code, void *d, s32 e, s32 f);
extern void mbBlitCalcRect(void* blit, void *x, void *y, void *z);
extern void DrawGlowText(f32 scale, s32 x, s32 y, void *text);
extern s32 PointVisible(f32 r, void *pos);
extern s32 memCardErrorPrompt();
extern s32 saveMenuPrompt(void *prompt, void *options, s32 n);
extern void OptionsSetup(void);
extern s32 InitTexMods(void* modelbuf, u32 arena);
extern void DoTexMods(void* modelbuf);
extern s32 SetupAtreeList(void* hdr, s32 arg1, s32 slot);
extern void UpdateObjOffsets(void *mat, void *fwd, void *pos);
extern void ShopLoadData(void);
extern s32 InLevel(void *entry);
extern void ErrorPrintf(void *fmt, ...);
extern void SfxDeleteParented(void *node, s32 a, s32 player);
/* ---- externs hoisted from the merged units ---- */
extern s32 gBoss398;
extern s32 gClockFrameNumber;
extern s32 gNumEnemies;
extern s32 good_wiz_state;
extern s32 got_max_player_sizes;

extern s32 gSeeThruAnim[4];
extern s32 lbl_80285BB8_w[];
extern s32 ThermBlit[];
extern s32 lbl_803447C0;
extern s32 exit_progress;
extern s32 hidden_chars_allowed;
extern f32 xray_time_total;
extern s32 inventory_model;
extern s32 gRecordWorldLevel;
extern s32 gDeathLightFx;
extern s32 gChromeGoldTex;
extern s32 gChromeSilverTex;
extern u32 loaded_world;
extern s32 sLastWorldLevel;
extern void * sPowerupsBuf;
extern void * sWeaponsBuf;
extern s32 sWorldDataConst;

/* ===== auto/text_80074640.c ===== */
#pragma push
void PlayerUnsetParent(void *arg0) {
    M2C_FIELD(M2C_FIELD(arg0, void **, 0x74), f32 *, 0x30) = (f32) M2C_FIELD(arg0, f32 *, 0x44);
    M2C_FIELD(M2C_FIELD(arg0, void **, 0x74), f32 *, 0x34) = (f32) M2C_FIELD(arg0, f32 *, 0x48);
    M2C_FIELD(M2C_FIELD(arg0, void **, 0x74), f32 *, 0x38) = (f32) M2C_FIELD(arg0, f32 *, 0x4C);
    MBNodeSetParent(M2C_FIELD(arg0, void **, 0x74), player_root_node);
    M2C_FIELD(arg0, s16 *, 0x964) = (s16) (M2C_FIELD(arg0, s16 *, 0x964) & 0xFFFFFFDF);
    M2C_FIELD(arg0, s32 *, 0x8D4) = (s32) (M2C_FIELD(arg0, s32 *, 0x8D4) & 0xFFFFBFFF);
}
#pragma pop

/* ===== auto/text_800746B0.c ===== */
#pragma push
typedef struct {
    f32 x, y, z;
} Vec3f;

static inline void SetVec3f(Vec3f *v, f32 x, f32 y, f32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

void PlayerUnsetGrabbed(void *arg0, s32 arg1) {
    f32 pad[16];
    if (arg1 == 1) {
        M2C_FIELD(arg0, f32 *, 0x44) = M2C_FIELD(arg0, f32 *, 0xDC);
        M2C_FIELD(arg0, f32 *, 0x48) = M2C_FIELD(arg0, f32 *, 0xE0);
        M2C_FIELD(arg0, f32 *, 0x4C) = M2C_FIELD(arg0, f32 *, 0xE4);
    }
    M2C_FIELD(M2C_FIELD(arg0, void **, 0x74), f32 *, 0x30) = (f32) M2C_FIELD(arg0, f32 *, 0x44);
    M2C_FIELD(M2C_FIELD(arg0, void **, 0x74), f32 *, 0x34) = (f32) M2C_FIELD(arg0, f32 *, 0x48);
    M2C_FIELD(M2C_FIELD(arg0, void **, 0x74), f32 *, 0x38) = (f32) M2C_FIELD(arg0, f32 *, 0x4C);
    MBNodeSetParent(M2C_FIELD(arg0, void **, 0x74), player_root_node);
    M2C_FIELD(arg0, s16 *, 0x964) = (s16) (M2C_FIELD(arg0, s16 *, 0x964) & 0xFFFFFFDF);
}
#pragma pop

/* ===== auto/text_80074734.c ===== */
#pragma push
#pragma exceptions on


static inline void Vec3f_Sub(Vec3f *out, Vec3f *a, Vec3f *b) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}


static inline void fn_80074734_SetPos(u8 *arg0, s32 arg1, f32 *pos) {
    *(f32 *)(arg0 + 0xDC) = *(f32 *)(arg0 + 0x44);
    *(f32 *)(arg0 + 0xE0) = *(f32 *)(arg0 + 0x48);
    *(f32 *)(arg0 + 0xE4) = *(f32 *)(arg0 + 0x4C);
    MBNodeSetParent(*(void **)(arg0 + 0x74), (void *)arg1);
    CopyMat4((f32 *)gIdentityMatrix, *(void **)(arg0 + 0x74));
    *(f32 *)(*(u8 **)(arg0 + 0x74) + 0x30) = pos[0];
    *(f32 *)(*(u8 **)(arg0 + 0x74) + 0x34) = pos[1];
    *(f32 *)(*(u8 **)(arg0 + 0x74) + 0x38) = pos[2];
    GetObjWorldMat((f32 *)(arg0 + 0x14), (f32 *)(arg0 + 0x844), (f32 *)(arg0 + 0x838));
    *(s16 *)(arg0 + 0x964) |= 0x20;
}

void PlayerSetParent(u8 *arg0, s32 arg1, Vec3f *arg2) {
    f32 v[3];

    if (arg2 == NULL) {
        arg2 = (Vec3f *)gZeroVector;
    }
    Vec3f_Sub((Vec3f *)v, arg2, (Vec3f *)(arg0 + 0x838));
    fn_80074734_SetPos(arg0, arg1, v);
    *(u32 *)(arg0 + 0x8D4) |= 0x4000;
}
#pragma pop

/* ===== auto/text_80074818.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
void PlayerSetGrabbed(u8 *arg0, s32 arg1, f32 *arg2) {
    *(f32 *)(arg0 + 0xDC) = *(f32 *)(arg0 + 0x44);
    *(f32 *)(arg0 + 0xE0) = *(f32 *)(arg0 + 0x48);
    *(f32 *)(arg0 + 0xE4) = *(f32 *)(arg0 + 0x4C);
    MBNodeSetParent(*(void **)(arg0 + 0x74), (void *)arg1);
    CopyMat4((f32 *)gIdentityMatrix, *(void **)(arg0 + 0x74));
    if (arg2 != NULL) {
        *(f32 *)(*(u8 **)(arg0 + 0x74) + 0x30) = arg2[0];
        *(f32 *)(*(u8 **)(arg0 + 0x74) + 0x34) = arg2[1];
        *(f32 *)(*(u8 **)(arg0 + 0x74) + 0x38) = arg2[2];
    }
    GetObjWorldMat((f32 *)(arg0 + 0x14), (f32 *)(arg0 + 0x844), (f32 *)(arg0 + 0x838));
    *(s16 *)(arg0 + 0x964) |= 0x20;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800748BC.c ===== */
#pragma push

#pragma exceptions on

#pragma optimize_for_size on
#pragma opt_propagation off
void del_player_blits(s32 arg0) {
    s32 i;

    for (i = 0; i < 6; i++) {
        mbBlitInit3414(frame_blit[arg0][i], 1);
    }
    for (i = 0; i < 12; i++) {
        mbBlitInit3414(rune_blit[arg0][i], 1);
    }
    for (i = 0; i < 8; i++) {
        mbBlitInit3414(crystal_blit[arg0][i], 1);
    }
    for (i = 0; i < 4; i++) {
        mbBlitInit3414(key_blit[arg0][i], 1);
    }
    mbBlitInit3414(hod_blit[arg0], 1);
    mbBlitInit3414(quest_blit[arg0], 1);
    mbBlitInit3414(rune13_blit[arg0], 1);
}
#pragma opt_propagation reset
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800749D8.c ===== */
#pragma push

void WritePlayerInfo(s32 arg0) {
    u8 *p;
    s32 i;
    s32 start;
    s32 end;
    s32 idx;
    s32 unused[2];

    if ((gGameMode & 0x8000) && attract_exit != 0) {
        return;
    }
    if (arg0 >= 0 && !(active_player_mask & (1 << arg0))) {
        return;
    }
    if (arg0 >= 0) {
        start = arg0;
        end = arg0 + 1;
    } else {
        start = 0;
        end = 4;
    }
    p = (u8 *)((u8 *)gPlayers) + start * 0x335C;
    for (i = start; i < end; i++, p += 0x335C) {
        if (!(active_player_mask & (1 << i))) {
            continue;
        }
        if (*(s16 *)(p + 0x966) & 1) {
            continue;
        }
        *(s16 *)(p + 0x966) |= 1;
        switch (*(u32 *)(p + 0xA60)) {
        case 0:
        case 3:
            break;
        case 10:
            write_health_and_items(i);
            break;
        case 6:
            write_health_and_items(i);
            break;
        default:
            write_health_and_items(i);
            show_crystals(p);
            break;
        }
    }
    if (arg0 < 0) {
        ShowRuneStones();
        if (it_blit != NULL) {
            MBRemoveBlit((void *)it_blit);
            it_blit = NULL;
        }
        idx = it_player;
        if (idx >= 0 && (active_player_mask & (1 << idx))) {
            it_blit = MBNewBlit("IT", box_lx[idx] + 0x22, -0x15D);
            mbBlitProject((void *)it_blit, 0x20, 0x20);
            mbBlitCvtCoord((void *)it_blit, 64000.0f);
        }
    }
}
#pragma pop

/* ===== auto/text_80074B74.c ===== */
#pragma push
#pragma exceptions on
#pragma exceptions on

#pragma optimize_for_size on
void show_crystals(u8 *p) {
    s32 i;
    s32 cnt;
    s32 total;
    s32 type;
    void *tex;

    if (welcome_timer > 0) {
        return;
    }
    if (options_state != 0) {
        return;
    }
    switch (gGameMode) {
    case 0x4010:
        break;
    default:
        return;
    }

    if ((f64)*(f32 *)(p + 0x92C) > 0.0) {
        i = *(s32 *)p;
        *(f32 *)(p + 0x92C) = *(f32 *)(p + 0x92C) - gClockFrameStep;
        type = *(s32 *)(p + 0x928);
        if (type >= 0x200) {
            cnt = *(s32 *)(p + 0x930);
            total = sVisibleSumCoinCount;
            if (type - 0x200 < 0x10) {
                sprintf(tbuf, "16_%sCOIN", player_desc_uc[type - 0x200]);
            } else {
                sprintf(tbuf, "16_SUM");
            }
        } else if (type >= 0x100) {
            cnt = towerGetLevelRecord(i, type -= 0x100);
            total = garg_item_totals[type];
            sprintf(tbuf, "SM_%s", garg_item_names[type]);
        } else {
            cnt = towerBossStatus(i, type);
            total = tower_boss_req[type];
            sprintf(tbuf, "SM_CRYSTAL_%s", crystal_names[type]);
        }
        tbuf[14] = 0;
        tex = MBOX_FindTexture(tbuf, 0);
        MBNewTempBlit(tex, box_lx[i] + 0x1C, 0x120, 0x10, 0x10);
        if (cnt < 0) {
            cnt = total;
        }
        sprintf(tbuf, "%d/%d", cnt, total);
        DrawTextKeepScale(1.5f, box_lx[i] + 0x30, 0x124, 1, 0xFFFFFF, tbuf);
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80074D64.c ===== */
#pragma push

static inline s32 BitClear_80074D64(s32 mask, s32 bit) {
    if (mask & (1 << bit)) {
        return 0;
    }
    return 1;
}

static inline void ShowObjs_80074D64(void *(*objs)[8], s32 player) {
    s32 j;
    void **row = objs[player];

    for (j = 0; j < 8; j++) {
        if (row[j] != NULL) {
            mbBlitInit3414((void *)row[j], 1);
        }
    }
}
#pragma exceptions on
#pragma optimize_for_size on
void ShowRuneStones(void) {
    s32 i;
    s32 j;
    u8 *p;
    s32 state;
    s32 t;

    if (welcome_timer > 0 && options_state == 0) {
        t = welcome_timer - gFrameTicks;
        welcome_timer = t;
        if (t < 0) {
            welcome_timer = 0;
        }
        for (i = 0; i < 4; i++) {
            p = (u8 *)&gPlayers[i];
            state = *(s32 *)(p + 0xE8);
            if (!(*(s16 *)(p + 0x966) & 2)) {
                *(s16 *)(p + 0x966) |= 2;
                if (state == 1 || state == 2 || state == 4 || state == 5) {
                    for (j = 0; j < 8; j++) {
                        if (crystal_blit[i][j] != NULL) {
                            s32 on = BitClear_80074D64(*(u16 *)(p + *(s32 *)(p + 0xC) * 0xF0 + 0xDD4), j);
                            mbBlitInit3414(crystal_blit[i][j], on);
                        }
                    }
                } else {
                    ShowObjs_80074D64(crystal_blit, i);
                }
                if (!(gGameMode & 0x8000) && (state == 1 || state == 5)) {
                    for (j = 0; j < 12; j++) {
                        if (rune_blit[i][j] != NULL) {
                            s32 on = BitClear_80074D64(*(u16 *)(p + 0x1ECA), j);
                            mbBlitInit3414(rune_blit[i][j], on);
                        }
                    }
                }
            }
        }
    } else {
        s32 k;
        s32 n;

        for (k = 0; k < 4; k++) {
            for (n = 0; n < 8; n++) {
                if (crystal_blit[k][n] != NULL) {
                    mbBlitInit3414(crystal_blit[k][n], 1);
                }
            }
        }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80074F78.c ===== */
#pragma push

// the file's .data and .rodata have to be defined here for mwcc to address each from
// one base; only the layout is right so far, not the values

static inline void hudShowIcons(void *(*icons)[7], s32 player) {
    void **row = icons[player];
    s32 i;

    for (i = 0; i < 7; i++) {
        mbBlitInit3414((void *)row[i], 1);
    }
}

#pragma exceptions on
#pragma optimize_for_size on
void write_health_and_items(s32 arg0) {
    Player *p = &gPlayers[arg0];
    s32 hide = 0;
    s32 timer = 1;
    s32 color = player_pal[p->class_id];
    f32 old;
    char text[44];
    char time[16];
    s32 unused[8];
    s32 x;

    mini_inventory_update(arg0);
    old = MBSetFontZ(63990.0f);
    if (lbl_80344A28 != 0 || gGameOptions.showpos != 0) {
        hide = 1;
    }
    if (gGameMode == 0x4010 && num_playing_players > 0 && p->state == 0xB && p->motion_state == 1) {
        hide = 1;
        x = box_lx[arg0] + 6;
        MBNewTempBlit(button_x_tex, x, 0x14C, 0xE, 0xE);
        MBNewTempBlit(button_tri_tex, x, 0x160, 0xE, 0xE);
        DrawTextKeepScale(1.2f, x + 0xE, 0x150, 1, 0xFFFFFF, "Wait In Tower");
        DrawTextKeepScale(1.2f, x + 0xE, 0x164, 1, 0xFFFFFF, "Quit Game");
        timer = 0;
    }
    if ((p->state == 5 || p->state == 0xB) && gGameMode != 0x400D && gGameMode != 0x4013 && gGameMode != 0x4017 && hide == 0) {
        hide = 1;
        setup_player_display(arg0);
        if (p->state == 0xB) {
            DrawTextKeepScale(1.2f, -box_cx[arg0], 0x154, 1, color, "IN TOWER");
        } else {
            hide = 0;
        }
    }
    if (timer != 0 && player_windows_on == 0) {
        write_gold(arg0, 1);
        if (frame_blit[arg0][5] != NULL) {
            if (p->health > 9999.0) {
                p->health = 9999.0f;
            }
            sprintf(time, "%d", (s32)p->health);
            DrawText(box_lx[arg0] + 0x74 - DrawNormalText(1.0f, time, 4), 0x167, 4, player_pal[p->class_id], time);
            mbBlitInit3414((void *)frame_blit[arg0][5], 0);
        }
    } else {
        write_gold(arg0, 0);
        if (frame_blit[arg0][5] != NULL) {
            if (p->health > 9999.0) {
                p->health = 9999.0f;
            }
            mbBlitInit3414((void *)frame_blit[arg0][5], 1);
        }
    }
    switch (p->display_mode) {
    case 6:
        if (hide == 0) {
            DrawTextKeepScale(0.667f, -box_cx[arg0], 0x153, 7, color, p->save.name);
        }
        break;
    case 1:
    case 2:
        if (gGameOptions.showpos != 0 && p->state == 1) {
            hide = 1;
            if (gGameOptions.showpos == 1) {
                debug_player_pos(arg0);
            } else {
                DrawText(box_lx[arg0] + 8, 0x154, 1, 0xFFFFFF, "XP: %d", p->exp);
            }
        }
    case 5:
        if (hide == 0) {
            DrawTextKeepScale(0.667f, -box_cx[arg0], 0x153, 7, color, p->save.name);
        }
        if (lbl_80344A28 != 0 || hide == 0) {
            sprintf(text, "LV %d", p->level);
            DrawText(-box_cx[arg0], 0x146, 1, 0xFFFFFF, text);
        }
        break;
    case 3:
    case 4:
    case 10:
        break;
    }
    if (p->state != 2 && p->display_mode != 0 && player_windows_on == 0) {
        if (p->keys > 0) {
            mbBlitCvtCoord(MBNewTempBlit((void *)key_blit_idx, box_lx[arg0] + 8, 0x143, -1, -1), 64000.0f);
            sprintf(text, "%d", p->keys);
            DrawTextKeepScale(0.8f, box_lx[arg0] + 0x1A, 0x147, 4, color, text);
        }
        if (p->numpotions > 0) {
            mbBlitCvtCoord(MBNewTempBlit(potion_blit_idx[p->potion_type[p->numpotions - 1]], box_lx[arg0] + 0x66, 0x143, -1, -1), 64000.0f);
            sprintf(text, "%d", p->numpotions);
            DrawTextKeepScale(0.8f, box_lx[arg0] + 0x5C, 0x147, 4, color, text);
        }
    }
    if (p->health > 0.0f && gInventoryPanelsShown == 0) {
        if (gGameMode == 0x4010 && p->quest_state != 0 && gCurWorldIdx != 0xD) {
            mbBlitInit3414((void *)quest_blit[arg0], 0);
        } else {
            mbBlitInit3414((void *)quest_blit[arg0], 1);
        }
        if ((gGameMode == 0x400F || gGameMode == 0x4010) && (p->shards & 0x1000)) {
            mbBlitInit3414((void *)hod_blit[arg0], 0);
        } else {
            mbBlitInit3414((void *)hod_blit[arg0], 1);
        }
        if (gGameMode == 0x4010) {
            draw_power_meter(arg0);
        }
    } else {
        hudShowIcons(pm_blit, arg0);
    }
    MBSetFontZ(old);
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800755C4.c ===== */
#pragma push




static inline BOOL isDifferent_800755C4(f32 a, f32 b) {
    return a != b;
}

#pragma exceptions on
#pragma opt_propagation off
void debug_player_pos(s32 arg0) {
    s32 unused[4];
    s32 old;
    f32 x;
    f32 y;
    f32 v[4];
    s32 pad;
    Player *p = &gPlayers[arg0];
    char *name;
    name = "NO FLOOR";

    if (gGameMode == 0x4010) {
        text_set_color(0x80FF80);
        get_actual_screen_pos(0, &x, &y, p->col_pos);
        dbgTextFlagA = 1;
        if ((char *)p->wall_wobj && isDifferent_800755C4(PlayerControl[arg0].joymag, 0.0f)) {
            name = (char *)p->wall_wobj;
        } else if ((char *)p->floor_wobj) {
            name = (char *)p->floor_wobj;
        }
        old = MBSetFontFlags(0x40000);
        y = 330.0f;
        DrawText(box_lx[arg0] + 8, y, 1, 0xFFFFFF, name);
        y += 10.0f;
        sprintf(tbuf, "%.1Lf %.1Lf %.1Lf", p->pos[0], p->pos[1], p->pos[2]);
        DrawText(box_lx[arg0] + 8, y, 1, 0xFFFFFF, tbuf);
        y += 10.0f;
        MBWorldToScreen(v, p->pos);
        sprintf(tbuf, "%.0Lf %.0Lf", v[0], v[1]);
        DrawText(box_lx[arg0] + 8, y, 1, 0xFFFFFF, tbuf);
        MBSetFontFlags(old);
    }
}
#pragma opt_propagation reset
#pragma pop

/* ===== auto/text_80075798.c ===== */
#pragma push
#pragma exceptions on
typedef struct FrameBlitEntry {
    u8 unk_0x0[0x10];
    u32 unk_0x10;
    u8 unk_0x14[0x4];
} FrameBlitEntry;
#pragma optimize_for_size on
void write_gold(s32 arg0, s32 arg1) {
    char buf[16];
    void **h = (void **)((FrameBlitEntry *)frame_blit);
    u8 *p;

    h += arg0 * 6;
    p = ((u8 *)((u8 *)gPlayers) + arg0 * 0x335C);
    if (*(h += 4) != 0) {
        if (*(s32 *)(p + 0x1EC4) > 99999) {
            *(s32 *)(p + 0x1EC4) = 99999;
        }
        if (arg1 != 0) {
            sprintf(buf, "%d", *(s32 *)(p + 0x1EC4));
            DrawText(box_lx[arg0] + 0x3C - DrawNormalText(1.0f, buf, 4), 0x167, 4,
                        player_pal[*(s32 *)(p + 0x4)], buf);
            mbBlitInit3414((void *)*h, 0);
        } else {
            mbBlitInit3414((void *)*h, 1);
        }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80075894.c ===== */
#pragma push




typedef struct {
    u8 pad0[0xA];
    u16 width;
} PowerMeterTexView;



static inline MBBlit **getRow(MBBlit *(*objs)[7], s32 player) {
    MBBlit **row = objs[player];
    return row;
}

#pragma optimize_for_size on
void draw_power_meter(s32 idx) {
    s32 frame;
    s32 state;
    s32 oldState;
    f32 hp;
    f32 frac;
    Player *p = &gPlayers[idx];
    MBBlit **row = getRow(pm_blit, idx);
    s32 i;

    for (i = 0; i < 7; i++) {
        mbBlitInit3414((void *)row[i], 1);
    }

    hp = 0.01 * p->power_level;
    if (hp < 0.4) {
        oldState = 1;
    } else if (hp < 0.99) {
        oldState = 2;
    } else {
        oldState = 3;
    }

    if (p->power_target > 100.0) {
        p->power_target = 100.0f;
    }
    if (p->power_level < p->power_target) {
        if ((p->power_level += (u32)gClockStepTicks) > p->power_target) {
            p->power_level = p->power_target;
        }
    } else {
        if ((p->power_level -= (u32)gClockStepTicks * 2) < p->power_target) {
            p->power_level = p->power_target;
        }
    }

    hp = 0.01 * p->power_level;
    if (hp < 0.4) {
        state = 1;
        frac = hp / 0.4f;
    } else if (hp < 0.99) {
        state = 2;
        frac = (hp - 0.4f) / 0.6f;
    } else {
        frac = 1.0f;
        state = 3;
    }

    if (oldState == state && oldState == 3 && p->power_bar_mode == 0) {
        oldState = -1;
    }
    if (oldState != state) {
        if (state == 3) {
            p->power_bar_mode = 2;
        } else {
            p->power_bar_mode = 1;
        }
        p->meter_timer = 0;
    }

    mbBlitInit3414(pm_blit[idx][1], 0);
    mbBlitInit3414((void *)row[0], 0);
    mbBlitInit3414(pm_blit[idx][2], 0);

    switch (p->power_bar_mode) {
    case 0: {
        s32 color = 0;
        s32 color2 = 0;
        s32 c = 127.0 * frac + 128.0;
        s32 width;
        s32 half;
        s32 w;

        switch (state) {
        case 0:
            color = (u8)c << 8;
            color2 = 0;
            break;
        case 1:
            color = ((u8)c << 16) | ((u8)c << 8);
            color2 = 0;
            break;
        case 2:
        case 3:
            color = (u8)c << 16;
            color2 = 0xFFFF00;
            break;
        }
        width = ((PowerMeterTexView *)MBRomTexPtr(getRow(pm_blit, idx)[0]->tex_idx))->width;
        w = (s32)(width * frac) >> 1;
        half = w;
        if (w < 1) {
            half = 1;
        }
        mbBlitCalcWidth(getRow(pm_blit, idx)[0], tb_info[0].x + (idx << 7) + width / 2 - half, tb_info[0].y, tb_info[0].z);
        mbBlitProject(getRow(pm_blit, idx)[0], half * 2, 0);
        mbBlitCalcWidth(pm_blit[idx][1], tb_info[1].x + (idx << 7), tb_info[1].y, tb_info[1].z);
        MBBlitSetColor(getRow(pm_blit, idx)[0], color);
        MBBlitSetColor(pm_blit[idx][1], color2);
        break;
    }
    case 1: {
        frame = p->meter_timer >> 2;
        if (frame >= 5 && frame < 10) {
            frame = 4 - (frame - 5);
        }
        if (frame < 5) {
            mbBlitInit3414(pm_blit[idx][6], 0);
            mbInitBlitEntry(pm_blit[idx][6], tb_info[6].tex, frame);
        } else {
            p->power_bar_mode = 0;
        }
        break;
    }
    case 2: {
        s32 v = (p->meter_timer << 9) / 120;
        int alpha = v;
        if (v > 0xFF && alpha <= 0x1FF) {
            alpha = 0x1FF - alpha;
        }
        if (alpha <= 0xFF) {
            mbBlitInit3414(pm_blit[idx][3], 0);
            MBBlitSetAlpha(pm_blit[idx][3], 0xFF - alpha);
        } else {
            p->meter_timer = 0;
        }
        MBBlitSetColor(getRow(pm_blit, idx)[0], 0xFF0000);
        MBBlitSetColor(pm_blit[idx][1], 0xFF0000);
        break;
    }
    }
    p->meter_timer += gFrameTicks;
}
#pragma pop

/* ===== auto/text_80075D18.c ===== */
#pragma push








static inline s32 getStr(char *s) { return (s32)MBOX_FindTexture_Err(s, 0, 1); }
#pragma exceptions on
#pragma optimize_for_size on
void setup_player_display(s32 arg0) {
    Player *p = &gPlayers[arg0];
    u16 x = box_lx[arg0];
    s32 type = get_display_mode(arg0);
    void *new_var;
    s32 idx = p->class_id;
    s32 idx2;
    s32 i;
    char buf[0x20];
    // Dead int->float conversions: mwcc reserves its 8-byte conversion slots
    // in the frame even when the converted values are optimized away.
    f32 dead0 = (f32)x;
    f32 dead1 = (f32)idx;

    del_player_blits(arg0);
    idx2 = p->character;
    p->display_mode = type;
    mbInitBlitEntry((void *)frame_blit[arg0][0], getStr("S3"), 0);
    mbBlitInit3414((void *)frame_blit[arg0][0], 0);
    mbInitBlitEntry((void *)frame_blit[arg0][1], getStr("S4"), 0);
    mbBlitInit3414((void *)frame_blit[arg0][1], 0);
    if (p->state == 0) {
        MBBlitSetColor((void *)frame_blit[arg0][1], player_inactive_rgb[idx]);
    } else {
        MBBlitSetColor((void *)frame_blit[arg0][1], player_rgb[idx]);
    }
    mbInitBlitEntry((void *)frame_blit[arg0][2], getStr("S4_FRAME"), 0);
    mbBlitInit3414((void *)frame_blit[arg0][2], 0);
    mbInitBlitEntry((void *)frame_blit[arg0][4], getStr("coin"), 0);
    mbBlitInit3414((void *)frame_blit[arg0][4], 0);
    mbBlitCalcWidth((void *)frame_blit[arg0][4], x + 6, 0x165, 63990.0f);
    mbInitBlitEntry((void *)frame_blit[arg0][5], getStr("heart"), 0);
    mbBlitInit3414((void *)frame_blit[arg0][5], 0);
    mbBlitCalcWidth((void *)frame_blit[arg0][5], x + 0x3D, 0x165, 63990.0f);
    switch (type) {
    case 0:
    case 3:
        mbBlitInit3414((void *)frame_blit[arg0][4], 1);
        mbBlitInit3414((void *)frame_blit[arg0][5], 1);
        break;
    case 6:
        idx2 = p->respawn_char;
    case 1:
    case 2:
    case 5:
        new_var = frame_blit[arg0][4];
        mbBlitInit3414((void *)new_var, 0);
        mbBlitInit3414((void *)frame_blit[arg0][5], 0);
        sprintf(buf, "BK_RUNE_STONE_02");
        mbInitBlitEntry((void *)frame_blit[arg0][0], (u32)MBOX_FindTexture_Sub(buf, 0, 0, 0, 1), 0);
        sprintf(buf, "S4_%s", player_desc_uc[idx2]);
        mbInitBlitEntry((void *)frame_blit[arg0][1], getStr(buf), 0);
        if (!(gGameMode & 0x8000)) {
            for (i = 0; i < 12; i++) {
                s32 hide = (p->shards & (1 << i)) ? 0 : 1;
                mbBlitInit3414((void *)rune_blit[arg0][i], hide);
            }
        }
        if (active_player_mask & (1 << arg0)) {
            mbBlitInit3414((void *)rune13_blit[arg0], 0);
        }
        mbInitBlitEntry((void *)quest_blit[arg0], (u32)MBOX_FindTexture_Err("QUEST_ICON", 0, 0), 0);
        break;
    }
    if (gGameMode == 0x400B || gGameMode == 0x4012) {
        mbBlitUpdateEntry((void *)frame_blit[arg0][0], -1, 0x4010);
        mbBlitUpdateEntry((void *)frame_blit[arg0][2], -1, 0x4010);
    } else {
        mbBlitUpdateEntry((void *)frame_blit[arg0][0], -0x4011, 0);
        mbBlitUpdateEntry((void *)frame_blit[arg0][2], -0x4011, 0);
    }
}
#pragma pop

/* ===== auto/text_800760C8.c ===== */
#pragma push
/* Functions from 0x800760C8 to 0x800761B0, found by decomp-toolkit. */

s32 get_display_mode(s32 arg0) {
    u8 *p = (u8 *)((u8 *)gPlayers) + arg0 * 0x335C;

    switch (*(s32 *)(p + 0xE8)) {
    case 1:
    case 4:
    case 5:
        if (gGameMode == 0x4012) {
            return 5;
        }
        if (*(u32 *)(p + 0x74) != 0) {
            return 1;
        }
        return 1;
    case 2:
        switch (*(s32 *)(p + 0x3338)) {
        case 3:
            return 3;
        case 1:
        case 2:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14:
            return 1;
        case 4:
            return 6;
        case 0:
        default:
            return 0;
        }
    case 3:
        return 2;
    case 11:
        return 10;
    }
    return 0;
}
#pragma pop

/* Derive one combat stat from an attribute norm x its class range.
 * Only ever inlined in the shipped build. */
static f32 player_scale_att(f32* att, f32* range)
{
    return 0.001 * *att * (range[1] - range[0]) + range[0];
}

#pragma auto_inline on
/* Stamp a level on p: its exp, the class norms and full health.  Not
 * called out of line in the shipped build (load_player inlines it). */
static void SetPlayerLevel(Player* p, f32 flevel) {
    s32 level = (s32)flevel;
    s32 exp;
    s32 product;

    if ((s32)flevel <= 60) {
        exp = (level - 1) * (level * 30 + 1000);
    } else {
        product = (level - 60) * 4600;
        exp = 0x28550;
        exp += product;
    }
    p->exp = exp;
    p->level = level;
    set_player_default_atts((s32 *)p);
    PlayerUpdateAtts((void *)p, p->character, NULL);
    p->health = 100.0 * (level - 1) + 500.0;
}
#pragma auto_inline off

/* ===== auto/text_800761B0.c ===== */
#pragma push
#pragma exceptions on


static inline s32 fn_800761B0_secs(u8 *p) {
    s32 time;
    if (*(s32 *)(p + 0x3324) <= 60) {
        time = (*(s32 *)(p + 0x3324) - 1) * 60 + 1000;
    } else {
        time = 4600;
    }
    return 0.01 * (f32)time;
}

s32 AddExp(s32 idx, s32 amount, s32 mode) {
    u8 *p = (u8 *)((u8 *)gPlayers) + idx * 0x335C;
    s32 result;
    s32 value;
    f32 lvl;
    f32 scale;
    s32 secs; /* respawn delay in seconds */

    if (mode == -2) {
        if (amount < 0 && *(s32 *)(p + 0x3324) == 99) {
            return 0;
        }
        secs = fn_800761B0_secs(p);
        value = amount * secs;
    } else {
        lvl = *(f32 *)((*(u8 * *)&gCurLevel) + 0x9C);
        scale = *(f32 *)((*(u8 * *)&gCurLevel) + 0xA0);
        if (lvl > 0.0f && (f32)*(s32 *)(p + 0x3324) > lvl) {
            scale = scale * (1.0 / (0.1 * ((f32)*(s32 *)(p + 0x3324) - lvl) + 1.0));
        }
        value = (f32)amount * scale;
        if (gControllerButtons & 0x10) {
            value *= 5.0;
        }
    }
    result = ModifyExp(p, value);
    if (mode == 1) {
        if (*(s32 *)(p + 0x8F0) < 11) {
            *(f32 *)(p + 0x828) += 0.025 * (f32)value;
        }
        if (*(f32 *)(p + 0x828) > 100.0) {
            *(f32 *)(p + 0x828) = 100.0f;
        }
    }
    if (result != 0) {
        if (value < 0) {
            AudioExp(idx, -1);
        } else if (value > 0) {
            msgPost(0x22, idx, p + 0x54);
            SfxSetParent(StartLevelUpFX(0, *(s32 *)(p + 4)), *(void **)(p + 0x74));
            *(f32 *)(p + 0x1EB4) += 100.0;
        }
    }
    if (mode >= 0 && *(s32 **)(p + 0x6B8) != NULL) {
        AddExp(**(s32 **)(p + 0x6B8), value, -1);
    }
    return result;
}
#pragma pop

/* ===== auto/text_80076440.c ===== */
#pragma push
#pragma exceptions on

static inline s32 expForLevel(s32 level) {
    s32 exp;

    if (level <= 60) {
        return (level - 1) * (level * 30 + 1000);
    }
    exp = 165200;
    exp += (level - 60) * 4600;
    return exp;
}

static inline s32 getLevel(u8 *p) {
    s32 level = *(s32 *)(p + 0x3324);
    return level;
}

#pragma push
#pragma optimize_for_size on
s32 ModifyExp(u8 *p, s32 amount) {
    s32 result = 0;
    s32 next;
    s32 level;

    *(s32 *)(p + 0x1EC0) += amount;
    if (*(s32 *)(p + 0x1EC0) < 0) {
        *(s32 *)(p + 0x1EC0) = 0;
    }
    if (amount > 0) {
        for (next = expForLevel(getLevel(p) + 1); *(s32 *)(p + 0x1EC0) >= next && *(s32 *)(p + 0x3324) < 99; next = expForLevel(getLevel(p) + 1)) {
            result = 1;
            *(s32 *)(p + 0x3324) += 1;
            PlayerUpdateAtts((void *)p, *(s32 *)(p + 0xC), 0);
        }
    } else if (amount < 0) {
        while ((level = *(s32 *)(p + 0x3324)) > 1) {
            if (*(s32 *)(p + 0x1EC0) >= expForLevel(level)) {
                break;
            }
            result = -1;
            *(s32 *)(p + 0x3324) -= 1;
            PlayerUpdateAtts((void *)p, *(s32 *)(p + 0xC), 0);
        }
    }
    return result;
}
#pragma pop
#pragma pop

/* ===== auto/text_800765B8.c ===== */
#pragma push


#pragma push
#pragma optimize_for_size on
s32 ExpToLevel(s32 exp) {
    s32 level;

    for (level = 99; level > 0; level--) {
        if (exp >= expForLevel(level)) {
            return level;
        }
    }
    return 1;
}
#pragma pop
s32 LevelToExp(s32 level) {
    s32 exp;

    if (level <= 60) {
        return (level - 1) * (level * 30 + 1000);
    }
    exp = 165200;
    exp += (level - 60) * 4600;
    return exp;
}

void PlayerGiveGold(s32 player, s32 amount) {
    u8 *p = (u8 *)((u8 *)gPlayers) + player * 0x335C;

    *(s32 *)(p + 0x1EC4) += amount;
    if (*(s32 *)(p + 0x1EC4) > 99999) {
        *(s32 *)(p + 0x1EC4) = 99999;
    }
}
#pragma pop

/* ===== auto/text_80076684.c ===== */
#pragma push
#pragma exceptions on

typedef struct MagicVec3 {
    f32 x, y, z;
} MagicVec3;

typedef struct {
    u8 pad0[0x34];
    MagicVec3 mat_row2;
    u8 pad40[0x34];
    s32 node;
    u8 pad78[0x94];
    f32 magic_power;
    u8 pad110[0x848];
    s16 throw_str;
    u8 pad95A[0x29CA];
    s32 level;
    u8 pad3328[0x34];
} PlayerMagicView;



static inline void fn_80076684_lead(MagicVec3 *dst, MagicVec3 *vel) {
    dst->x = 2.0 * vel->x + dst->x;
    dst->y = 2.0 * vel->y + dst->y;
    dst->z = 2.0 * vel->z + dst->z;
}

static inline s32 fn_80076684_model(s32 idx) {
    return (s32)Effects[idx].node;
}


static inline void fn_80076684_lift(MagicVec3 *dst) {
    dst->y += 4.0;
}






#pragma optimize_for_size on
void start_magic(s32 player, MagicVec3 *pos, u32 flags, s32 mode, f32 vol) {
    f32 pitch = 1.0f;
    f32 v;
    PlayerMagicView *p = NULL;
    s32 chan;
    MagicVec3 at;
    MagicVec3 vel;
    f32 scale;
    s32 idx;

    if (player >= 0) {
        p = (PlayerMagicView *)((PlayerMagicView *)gPlayers + (player));
        v = p->magic_power * vol;
        if (player == DamageColor(flags)) {
            v *= 1.1;
            pitch += 0.1;
        }
        if (p->level >= 0x19) {
            flags |= 0x800000;
        }
    } else {
        pitch = 0.8f;
        v = 20.0 * vol;
    }
    chan = flags & 0xF;
    if ((flags & 0xF) == 0) {
        chan = randpottype++ % 4 + 1;
        flags |= chan;
    }
    flags |= 0x200;
    if (player < 0) {
        mode = 0;
    }
    if (mode >= 2) {
        scale = 1.5 * p->throw_str + 5.0;
        vel.x = p->mat_row2.x;
        vel.y = p->mat_row2.y;
        vel.z = p->mat_row2.z;
        at.x = pos->x;
        at.y = pos->y;
        at.z = pos->z;
        fn_80076684_lead(&at, &vel);
        fn_80076684_lift(&at);
        vel.x *= 0.707;
        vel.y = 0.707f;
        vel.z *= 0.707;
        vel.x *= scale;
        vel.y *= scale;
        vel.z *= scale;
        StartThrowMagicFX((f32 *)&at, (f32 *)&vel, flags, player, chan + 7, 100.0f, 40.0 * pitch, 0.75 * v);
    } else if (mode == 1) {
        idx = StartShieldFX(0, flags, player, 25.0 * pitch, 0.25 * v);
        MBNodeSetParent((void *)fn_80076684_model(idx), (void *)p->node);
        if (player >= 0) {
            AudioPotion(chan, (f32 *)pos, 1);
        }
    } else {
        PlaceEffectOnFloor(StartMagicFX((f32 *)pos, flags, player, 40.0 * pitch, v), 0);
        if (player >= 0) {
            AudioPotion(chan, (f32 *)pos, 0);
        }
    }
    if (p != NULL && p->level >= 0x4B && mode != 1) {
        SfxSetParent(StartMagicHealFX(0, v), (void *)p->node);
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80076998.c ===== */
#pragma push
/* ------------------------------------------------------------------ */
/* experience / gold                                                   */
/* ------------------------------------------------------------------ */

static inline s32 CalcLevelExp(s32 lv) {
    s32 product;
    s32 result;

    if (lv <= 60) {
        return (lv - 1) * (lv * 30 + 1000);
    }
    product = (lv - 60) * 4600;
    result = 0x28550;
    result += product;
    return result;
}


/* (sibling static ModifyExp copy removed: the real ModifyExp is defined above) */









/* ------------------------------------------------------------------ */
/* master driver                                                       */
/* ------------------------------------------------------------------ */

/* The original advance_ok helper is inlined in both waiting-player states. */
static inline s32 advance_ok(s32 me) {
    s32 j;

    for (j = 0; j < 4; j++) {
        s32 state;
        if (me != j && (state = PT(j)->state) != 0 && state != 2 && state != 3) {
            break;
        }
    }
    if (j >= 4) {
        return 0;
    }
    return -1;
}

/* WriteName is also a local helper in the Xbox/PS2 builds. The GC caller
 * places its eight-character buffer after the four-float screen vector.
 * MBWorldToScreen writes all four components, not only displayed X/Y. */
static inline void WriteName(Player* p) {
    f32 screen[4];
    char name[8];
    s32 j;

    for (j = 0; j < 8; j++) {
        name[j] = p->save.name[j];
        if (name[j] == '_') {
            name[j] = ' ';
        }
    }
    name[6] = 0;
    MBWorldToScreen(screen, p->col_pos);
    DrawTextKeepScale(0.5f, -(s32)screen[0], (s32)screen[1], 7,
                      0xFFFFFF, name);
}

/* Is any player still walking in or ghost-walking?  Inlined into the
 * do_players exit check: the target's `li 1; b <join>` at +0x970 and the
 * trailing `li 0` at +0x980 are this function's two returns, and the walked
 * `q` is its own induction variable. */
static inline s32 any_player_walking(void) {
    s32 j;
    Player* q;

    for (j = 0, q = PT(0); j < 4; j++, q++) {
        s32 st = q->state;

        if (st == 1 || st == 8) {
            return 1;
        }
    }
    return 0;
}

/* Per-frame driver for all four players: welcome/demo speech, beacon
 * light decay, state machine per player (select/dead/ghost/tower),
 * action + motion, "IT" search, speech round-robin, ambient audio. */
/* Layout placeholder: the real TU holds 156 bytes of .rodata strings ahead of
 * the first string used here (functions from the 0x80074F78.. fragments not
 * merged into this file yet). Remove once those functions are merged. */

#pragma opt_propagation off
s32 do_players(void) {
    Player* p;
    s32 loaded;
    s32 k;
    s32 state;
    s32 i;
    s32 m;
    s32 exit_level;
    f32 best;
    Player* r;
    Player* q;
    Player* new_var;
    s32 j;
    s32 it;
    s32 it_idx;
    u8 unused[0x48];

    exit_level = 0;
    loaded = (u32)active_player_mask != 0 ? 1 : 0;
    it = -1;
    best = 9999.0f;
    if (gControllerButtons & 0x10) {
        opt_force_player = 0xFFFFFFFF;
    }
    if (gGameMode == MG_PLAY && (s32)opt_force_player >= 0) {
        if (gScriptedCameraState != 0 || level_intro_state != 0) {
            welcome_delay = 0;
        } else {
            welcome_delay += gFrameTicks;
            if (welcome_delay >= 1) {
                if (gDemoMode != 0) {
                    if (gCurWorldIdx == 0xD) {
                        if (tower_enter_count == 1 && !(opt_force_player & 1)) {
                            ControllerMessageBox(-1, FindStringMessageListSub_8001FC4C(0, "DemoWelcome"), 0, -1);
                            opt_force_player |= 1;
                        }
                    } else if (gCurWorldIdx != 0xC && (opt_force_player & 2)) {
                        ControllerMessageBox(-1, FindStringMessageListSub_8001FC4C(0, "DemoLevel"), 0, -1);
                        opt_force_player &= ~2;
                    }
                } else {
                    if (gCurWorldIdx == 0xD) {
                        if (gSumnerReady != 0) {
                            ControllerMessageBox(-1, FindStringMessageListSub_8001FC4C(0, "WelcomeMessage"), -1, -1);
                            sumner_anim_idx = 6;
                            sumner_anim_oneshot = 1;
                            sumner_appear_time = gGameTime;
                            CrystalCamActivate();
                        }
                        if (gLevelBeatenWorld == 6 && gLevelBeatenLevel == 1) {
                            ControllerMessageBox(-1, FindStringMessageListSub_8001FC4C(0, "GarmMessage"), -1, -1);
                        }
                    }
                    opt_force_player = 0xFFFFFFFF;
                }
            }
        }
    }
    if (gGameMode != MG_SHOP && gGameMode != MG_WORLD_SELECT && gGameMode != MG_MAPSCREEN &&
        gGameMode != MG_STATS) {
        msgUpdate();
        for (i = 0, p = PT(0); i < 4; i++, p++) {
            if (p->state != 0) {
                s32 sel;

                if (PT(i)->state == 2 || PT(i)->state == 3) {
                    sel = 1;
                } else {
                    sel = 0;
                }

                if (!sel) {
                    GetObjWorldMat(p->mat, p->anchor_fwd, p->anchor_pos);
                    if (p->atree_root != NULL && *p->atree_root != 0) {
                        WorldVector((f32*)((u8*)*p->atree_root + 0x30), p->beacon_pos,
                                    p->mat);
                        p->beacon_pos[1] = 0.0f;
                        p->beacon_pos[0] = p->pos[0] + p->beacon_pos[0];
                        p->beacon_pos[1] = p->pos[1] + p->beacon_pos[1];
                        p->beacon_pos[2] = p->pos[2] + p->beacon_pos[2];
                    }
                }
            }
        }
        if (gGameBusy | gGameplayPauseTimer) {
            WritePlayerInfo(-1);
            return 0;
        }
        if (gTriggerCameraState == 1) {
            WritePlayerInfo(-1);
            for (k = 0, p = PT(0); k < 4; k++, p++) {
                p->atree_starttime = p->atree_starttime + gClockFrameStep;
            }
            return 0;
        }
        if (gGameMode == MG_PLAY) {
            TowerCheckMessages(0);
        }
        if (gScriptedCameraState != 0) {
            if (level_intro_state != 0) {
                for (m = 0, r = PT(0); m < 4; m++, r++) {
                    if (r->come_to_see != 0) {
                        r->come_to_see = r->come_to_see - 1;
                    }
                    if (r->state == 1 && r->atree_root != NULL) {
                        if (gGameMode == MG_PLAY) {
                            r->intower = 1;
                        }
                        DoPlayerAction(r);
                    }
                    r->daction = 0;
                    if (!(r->hud_flags & 0x20)) {
                        UpdateObjWorldMat((void *)r->mat);
                    }
                }
            }
            WritePlayerInfo(-1);
            if (level_exit_code == 0 && opt_restart_request == 0) {
                loaded = 0;
            }
        }
        if (level_intro_state == 0 || level_exit_code != 0 || opt_restart_request != 0) {
            players_must_stop = 0;
            for (i = 0, q = PT(0); i < 4; i++, q++) {
                f32 mag;
                f32 len;

                mag = (f32)(0.5 * q->light_range);
                len = NormalVector2D(q->light_vel);
                if (len > mag) {
                    len = mag;
                }
                q->light_vec[0] = q->light_vel[0] * len;
                q->light_vec[1] = q->light_vel[1] * len;
                q->light_vec[2] = q->light_vel[2] * len;
                len *= 0.667;
                if (len < 0.01) {
                    len = 0.0f;
                }
                q->light_vel[0] = q->light_vel[0] * len;
                q->light_vel[1] = q->light_vel[1] * len;
                q->light_vel[2] = q->light_vel[2] * len;
                if (q->hud_flags & 4) {
                    q->hud_flags |= 8;
                    q->hud_flags &= ~4;
                } else {
                    q->hud_flags &= ~8;
                }
                if (q->state == 1 && q->health < best) {
                    it = i;
                    best = q->health;
                }
                if ((q->state == 4 && !(PlayerControl[i].levels & 0xFF)) ||
                    level_exit_code >= 3) {
                    players_must_stop = 1;
                }
            }
            need_camreset = 0;
            lock_zoom_in = 1;
            ignore_cam_limit = 0;
            exit_level = all_players_go_to_same_level();
            if (!(gControllerButtons & 4)) {
                dbgTextPrintfCol(2, 2, "TRANSMITTER: CT=%02X, C1=%02X, C2=%02X, RATIO=%4.2f",
                                 lock_transmitter, closest_trans1, closest_trans2, trans_ratio);
            }
        }
    }
    for (i = 0, p = PT(0); i < 4; i++, p++) {
        /* `it` round-trips through it_idx here. No code: the target keeps
         * the IT index used by the main loop (it_idx) as its own register
         * node, separate from the `it` that is set at the top and in the
         * light loop; both get r19 and the copies vanish after RA. A single
         * copy at the join would be propagated away by the backend
         * (propagatecopyinstructions @0x5200e0); this loop-carried pair
         * kills the copy's availability (it is redefined after it inside
         * the loop) while staying in one web, so it survives to RA. */
        it_idx = it;
        it = it_idx;
        get_actual_screen_pos(0, &p->floor_hi, &p->floor_lo, p->col_pos);
        if (p->floor_hi < -2000.0) {
            p->floor_hi = -2000.0f;
        } else if (p->floor_hi > 2000.0) {
            p->floor_hi = 2000.0f;
        }
        if (p->floor_lo < -2000.0) {
            p->floor_lo = -2000.0f;
        } else if (p->floor_lo > 2000.0) {
            p->floor_lo = 2000.0f;
        }
    }
    for (i = 0, r = PT(0); i < 4; i++, r++) {
        s32 selected;

        if (gGameMode == MG_PLAYER_SELECT || gGameMode == MG_MAPSCREEN) {
            continue;
        }
        if (PT(i)->state == 2 || 3 == PT(i)->state) {
            selected = 1;
        } else {
            selected = 0;
        }
        if (selected == 0) {
            if (gGameMode == MG_SHOP || gGameMode == MG_WORLD_SELECT || gGameMode == MG_MAPSCREEN ||
                gGameMode == MG_STATS) {
                continue;
            }
            if (level_intro_state != 0 && level_exit_code == 0 && opt_restart_request == 0) {
                if (r->state == 1) {
                    PlayerProcessPowerups((void *)r);
                    PlayerMotion_SetAnimState(r);
                    PlayerProcessScale((u8 *)r);
                    PlayerDoWeapTrail(r);
                    if (!(r->hud_flags & 0x20)) {
                        UpdateObjWorldMat((void *)r->mat);
                    }
                    ((mbnode*)r->shadow)->mat[3][0] = r->pos[0];
                    ((mbnode*)r->shadow)->mat[3][1] = r->pos[1];
                    ((mbnode*)r->shadow)->mat[3][2] = r->pos[2];
                }
                continue;
            }
        }
            if (r->come_to_see != 0) {
                r->come_to_see = r->come_to_see - 1;
            }
            {
                s32 t = r->timer_pain;
                if (t > 0) {
                    r->timer_pain = t - gFrameTicks;
                }
            }
            {
                s32 t = r->timer_move;
                if (t > 0) {
                    r->timer_move = t - gFrameTicks;
                }
            }
            {
                s32 t = r->timer_reflect;
                if (t > 0) {
                    r->timer_reflect = t - gFrameTicks;
                }
            }
            {
                s32 t = r->timer_block;
                if (t > 0) {
                    r->timer_block = t - gFrameTicks;
                }
            }
            if (r->pmotion == 1) {
                s32 t2 = r->timer_idle2;
                if (t2 == 0) {
                    r->timer_idle1 = r->timer_idle1 + gFrameTicks;
                } else {
                    r->timer_idle2 = t2 + gFrameTicks;
                }
            } else {
                r->timer_idle1 = 0;
                r->timer_idle2 = 0;
            }
            state = r->state;
            switch (state) {
            case 0:
            {
                s32 t = r->respawn_timer;

                if (t > 0) {
                    s16 timer = t - gFrameTicks;

                    r->respawn_timer = timer;
                    if (timer <= 0) {
                        setup_player_display(i);
                    }
                }
                break;
            }
            case 0xB:
                if (gGameMode == MG_PLAY && r->motion_state == 1) {
                    if (PlayerControl[i].edges & 0x8000000) {
                        abort_player(i);
                    }
                    if (PlayerControl[i].edges & 0x2000000) {
                        r->motion_state = 0;
                    }
                }
                break;
            case 4:
                if (good_wiz_exit_now == 0) {
                    loaded = 0;
                }
                if (r->prev_state != 4) {
                    MBTreeClearFlags((void *)r->node, 2, 0);
                    if (r->shadow != NULL) {
                        MBTreeSetFlags((void *)r->shadow, 2, 0);
                    }
                }
                if (exit_level != 0 || wave_end_state != 0) {
                    s32 any;

                    if (wave_end_state != 0) {
                        any = 0;
                    } else {
                        any = any_player_walking();
                    }
                    if (!any) {
                        PlayerProcessScale((u8 *)r);
                        PlayerDoWeapTrail(r);
                        do_exit((u8 *)r, exit_level);
                        break;
                    }
                }
                if (r->idle_timer >= 600) {
                    r->idle_timer = r->idle_timer - 540;
                    AudioWaitToExit(i);
                }
                /* fallthrough */
            case 1:
                if (gGameMode == MG_PLAY) {
                    f32 light_pos[4];

                    r->intower = 1;
                    r->save.stats[r->character].total_playtime +=
                        (f32)(u32)gFrameTicks;
                    if (gCurLevel->flags & 8) {
                        light_pos[0] = r->col_pos[0];
                        light_pos[1] = r->col_pos[1];
                        light_pos[2] = r->col_pos[2];
                        light_pos[1] += player_lightdy;
                        MBPosLightNew(light_pos, player_light_color[r->class_id],
                                   player_lightrad, player_lightattn);
                    }
                }
                if ((u32)(gBossRuneState - 2) <= 1) {
                    if (r->quest_state != 0) {
                        if (r->quest_state == 1) {
                            r->quest_state = 2;
                            towerClearRuneNear(i, gCurWorldIdx);
                        }
                        r->ambientadd = 2.0f;
                    } else {
                        r->ambientadd = 0.8f;
                    }
                }
                add_target((void *)r->mat);
                {
                    s32 nt;

                    if ((gCurWorldIdx != 0xD || sumnerSpeechActive() == 0) &&
                        gTriggerCameraState == 0 && gModalRenderDepth == 0 &&
                        gMessageActive == 0 && (nt = r->name_timer) > 0 &&
                        !(gGameBusy | gGameplayPauseTimer)) {
                        s16 name_timer = nt - gFrameTicks;

                        r->name_timer = name_timer;
                        if (name_timer <= 0) {
                            r->name_timer = 0;
                        }
                        WriteName(r);
                    }
                }
                if (r->prev_state != 1) {
                    MBTreeClearFlags((void *)r->node, 2, 0);
                    if (r->shadow != NULL) {
                        if (gCurWorldIdx == 0xC && gCurLevelIdx == 8) {
                            MBTreeSetFlags((void *)r->shadow, 2, 1);
                        } else {
                            MBTreeSetFlags((void *)r->shadow, 2, 0);
                        }
                    }
                }
                update_player_milestone(r);
                PlayerProcessPowerups((void *)r);
                if ((gControllerButtons & 0x10) && gGameOptions.showpos != 0 &&
                    i == 0 && gBossType < 0) {
                    print_item_info(r->pos);
                }
                PlayerMotion(r);
                if (r->fall_time > 0.0 && gGameTime > r->fall_time + 2.0) {
                    if (r->fall_frames >= 0x2D) {
                        AudioSuchBravery(i);
                    } else if (r->fall_frames >= 0x1E) {
                        AudioHeroicEffort(i);
                    }
                    r->fall_time = 0.0f;
                    r->fall_frames = 0;
                }
                PlayerProcessScale((u8 *)r);
                PlayerDoWeapTrail(r);
                do_weakening((u8 *)r, i == it_idx);
                if (good_wiz_exit_now == 0) {
                    loaded = 0;
                }
                break;
            case 5:
                if (gGameMode == MG_LEVEL_ADVANCE || gGameMode == MG_GWIZ_SPEECH) {
                    if (r->node != NULL) {
                        MBTreeClearFlags((void *)r->node, 2, 0);
                        DoPlayerAction(r);
                        ((mbnode*)r->shadow)->mat[3][0] = r->pos[0];
                        ((mbnode*)r->shadow)->mat[3][1] = r->pos[1];
                        ((mbnode*)r->shadow)->mat[3][2] = r->pos[2];
                        PlayerProcessSkinFX((void *)r);
                        if (r->character == 0xC) {
                            MBTreeSetScale(r->node, 1.6f, 1.6f, 1.6f);
                        } else if (r->level >= 99) {
                            MBTreeSetScale(r->node, 1.2f, 1.2f, 1.2f);
                        } else {
                            MBTreeClearFlags((void *)r->node, 8, 0);
                            *(f32*)(r->node + 0x40) = 1.0f;
                            *(f32*)(r->node + 0x44) = 1.0f;
                            *(f32*)(r->node + 0x48) = 1.0f;
                        }
                    }
                    loaded = 0;
                } else {
                    if (r->node != NULL) {
                        MBTreeSetFlags((void *)r->node, 2, 0);
                    }
                    if (wave_end_state < 2 && level_exit_code == 0 &&
                        opt_restart_request == 0) {
                        loaded = 0;
                    }
                }
                break;
            case 8:
                PlayerProcessPowerups((void *)r);
                PlayerCheckMovingFloor_80088688(r);
                if (r->just_killed > 0) {
                    r->daction = 0x7E;
                    if (r->action == 0x7E) {
                        r->just_killed = r->just_killed - 1;
                    }
                }
                DoPlayerAction(r);
                if (r->just_killed <= 0 && r->action == 0x7E) {
                    r->daction = 0;
                }
                ((mbnode*)r->shadow)->mat[3][0] = r->beacon_pos[0];
                ((mbnode*)r->shadow)->mat[3][1] = r->beacon_pos[1];
                ((mbnode*)r->shadow)->mat[3][2] = r->beacon_pos[2];
                ((mbnode*)r->shadow)->mat[3][1] = r->pos[1];
                PlayerProcessScale((u8 *)r);
                PlayerDoWeapTrail(r);
                if (r->just_killed <= 0 && r->action != 0x7E) {
                    inactivate_player(i);
                }
                loaded = 0;
                break;
            case 2:
            {
                PlayerCheckMovingFloor_80088688(r);
                if (advance_ok(i) == 0) {
                    loaded = 0;
                }
                break;
            }
            case 3:
            {
                PlayerCheckMovingFloor_80088688(r);
                if (MBBackgroundLoading() == 0 && gGameMode != MG_LEVEL_ADVANCE &&
                    gGameMode != MG_GWIZ_SPEECH) {
                    activate_player(i);
                } else if (gGameOptions.skip == 0 ||
                           (gGameMode != MG_PLAYER_SELECT && gGameMode != MG_WORLD_SELECT &&
                            gGameMode != MG_MAPSCREEN && gGameMode != MG_STATS)) {
                    update_class_spec(i);
                    WritePlayerInfo(i);
                }
                if (advance_ok(i) == 0) {
                    loaded = 0;
                }
                break;
            }
            }
            r->prev_state = state;
    }
    if (gGameMode != MG_PLAYER_SELECT && gGameMode != MG_WORLD_SELECT && gGameMode != MG_SHOP &&
        gGameMode != MG_MAPSCREEN && gGameMode != MG_STATS) {
        for (i = 0, p = PT(0); i < 4; i++, p++) {
            if (p->state != 0 && (p->hud_flags & 1) &&
                !(p->hud_flags & 0x20)) {
                UpdateObjWorldMat((void *)p->mat);
            }
        }
    }
    j = firstgetidx++ % 4;
    for (i = 0; i < 4; i++) {
        s32 k = (j + i) % 4;
        Player* speaker = PT(k);

        new_var = speaker;
        if (speaker->speech_req != NULL) {
            if (speaker->state == 1 && gGameMode == MG_PLAY) {
                GrabPowerup(speaker, new_var->speech_req);
                {
                    s32 peer;

                    for (peer = 0; peer < 4; peer++) {
                        if (peer != k && PT(peer)->speech_req == speaker->speech_req) {
                            PT(peer)->speech_req = NULL;
                        }
                    }
                }
            }
            speaker->speech_req = NULL;
        }
    }
    for (i = 0, p = PT(0); i < 4; i++, p++) {
        if ((p->state == 1 || p->state == 4) && p->idle_timer != 0) {
            break;
        }
    }
    if (i < 4 && gGameMode != MG_SHOP) {
        AudioExitAnim(0, PT(i)->col_pos);
    } else {
        AudioExitAnim(2, NULL);
    }
    if (gGameMode != MG_WORLD_SELECT && gGameMode != MG_SHOP && gGameMode != MG_STATS &&
        level_intro_state == 0) {
        if (need_camreset == 0 && camreset_timer <= 0) {
            camreset_mode = 0;
        }
        WritePlayerInfo(-1);
        do_got_it_8007FC80();
        AudioAmbientUpdate();
    }
    return loaded;
}
#pragma pop

/* ===== auto/text_80077BF0.c ===== */
#pragma push
#pragma exceptions on

static inline f32 fabsf_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

extern void MBTreeSetAmbientAdd(void *, s32, s32);
extern void MBTreeSetAltTex(void *, s32, s32, s32);
void PlayerProcessScale(u8 *arg0) {
    f32 rate;

    if (0.0 != *(f32 *)(arg0 + 0x7FC)) {
        rate = *(f32 *)(arg0 + 0x7FC);
        *(f32 *)(arg0 + 0x7FC) *= 0.9;
        if (fabsf_inline(*(f32 *)(arg0 + 0x7FC)) < 0.05) {
            rate = *(f32 *)(arg0 + 0x7FC) = 0.0f;
        }
        MBTreeSetAmbientAdd(*(void **)(arg0 + 0x74), (s32)(255.0 * rate), 1);
    }
    if (*(f32 *)(arg0 + 0x7DC) > 0.0f) {
        *(s16 *)(arg0 + 0x95A) = 1;
    } else if (*(s16 *)(arg0 + 0x95A) != 0) {
        *(s16 *)(arg0 + 0x95A) = 0;
    }
    if (ProcessSkinFX(arg0 + 0x7DC, *(void **)(arg0 + 0x74), 0) == 0 && *(s16 *)(*(u8 **)(arg0 + 0x74) + 0x5C) <= -2) {
        MBTreeSetAltTex(*(void **)(arg0 + 0x74), -1, 0, 1);
        MBTreeSetAmbientAdd(*(void **)(arg0 + 0x74), 0, 1);
    }
}
#pragma pop

/* ===== auto/text_80077D04.c ===== */
#pragma push
/* Functions from 0x80077D04 to 0x80077D38, found by decomp-toolkit. */


BOOL PlayerSelecting(s32 arg0) {
    if (gPlayers[arg0].state == 2 || gPlayers[arg0].state == 3) {
        return TRUE;
    }
    return FALSE;
}
#pragma pop

/* ===== auto/text_80077D38.c ===== */
#pragma push


extern s32 FireScrollActive(void);
extern void DoWaveEndAudio(void);

#pragma exceptions on
#pragma optimize_for_size on
void do_exit(u8 *arg0, s32 arg1) {
    f32 x;
    f32 y;
    f32 z;
    u8 pad[0xC];
    f32 *pos;

    if (FireScrollActive() != 0) {
        return;
    }
    if (*(s16 *)(arg0 + 0x1F2) == 0 && arg1 != 0) {
        *(s16 *)(arg0 + 0x1F2) = level_exit_code != 0 ? 0 : 50;
        if (wave_end_state == 0) {
            AudioPlayerExit(arg0 + 0x44);
            DoWaveEndAudio();
            wave_end_state = 1;
        }
        *(f32 *)(arg0 + 0x8B8) = *(f32 *)(arg0 + 0x8B4);
        if (level_exit_code >= 0x10000) {
            *(s32 *)(arg0 + 0x830) = level_exit_code - 0x10000;
        } else if (level_exit_code >= 13) {
            *(s32 *)(arg0 + 0x830) = gRecordWorldLevel;
        } else if (level_exit_code >= 12) {
            *(s32 *)(arg0 + 0x830) = sWorldDataConst;
        } else if (level_exit_code >= 3) {
            *(s32 *)(arg0 + 0x830) = (u8)(level_exit_code - 3) | 0xC00;
        } else if (level_exit_code == 2) {
            if (arg1 < 0) {
                *(s32 *)(arg0 + 0x830) = sLastWorldLevel;
            } else {
                *(s32 *)(arg0 + 0x830) = arg1;
            }
        } else if (level_exit_code == 1) {
            if (arg1 < 0) {
                *(s32 *)(arg0 + 0x830) = NextWorldLevel(1);
            } else {
                *(s32 *)(arg0 + 0x830) = arg1;
            }
        } else if (level_exit_code == -1) {
            if (arg1 < 0) {
                *(s32 *)(arg0 + 0x830) = PrevWorldLevel(1);
            } else {
                *(s32 *)(arg0 + 0x830) = arg1;
            }
        } else {
            *(s32 *)(arg0 + 0x830) = arg1;
        }
        SetSkinFX(arg0 + 0x7DC, gDeathLightFx, 10, 1, 0.4f);
    }
    if ((*(s16 *)(arg0 + 0x1F2) -= gFrameTicks) <= 0) {
        *(s16 *)(arg0 + 0x1F2) = 0;
        if (*(s32 *)(arg0 + 0xE8) != 5) {
            *(s32 *)(arg0 + 0xE8) = 5;
            del_target(arg0 + 0x14);
        }
    } else if (1.0 + (2.0 * *(f32 *)(arg0 + 0x854) + *(f32 *)(arg0 + 0x48)) > *(f32 *)(arg0 + 0x8B8)) {
        z = x = 0.0f;
        y = (-0.12f);
        x *= (u32)gFrameTicks;
        y *= (u32)gFrameTicks;
        z *= (u32)gFrameTicks;
        pos = (f32 *)(arg0 + 0x44);
        pos[0] += x;
        pos[1] += y;
        pos[2] += z;
        YawMat3(arg0 + 0x14, 9.424777962 * gClockFrameStep);
        *(s16 *)(arg0 + 0x964) |= 1;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80077FBC.c ===== */
#pragma push
#pragma exceptions on

extern void AudioHeartBeat(s32);
s32 do_weakening(u8 *obj, s32 arg1) {
    s32 id = *(s32 *)obj;

    if (*(s32 *)(obj + 0xA30) != 0 && *(s32 *)(obj + 0xE8) == 1 && !(gControllerButtons & 4) && gCurWorldIdx != 0xC) {
        if ((*(s32 *)(obj + 0xA2C) += gFrameTicks) >= *(s32 *)(obj + 0xA30)) {
            *(s32 *)(obj + 0xA2C) -= *(s32 *)(obj + 0xA30);
        }
    }
    if (*(f32 *)(obj + 0x1EB4) < 1.0) {
        return -1;
    }
    if (arg1 != 0 && *(f32 *)(obj + 0x1EB4) <= 200.0f) {
        if ((*(s16 *)(obj + 0x1F6) -= gFrameTicks) <= 0) {
            if (gCurWorldIdx != 0xD && !(*(u32 *)(obj + 0x120) & 0x110000)) {
                AudioHeartBeat(id);
            }
            if (*(f32 *)(obj + 0x1EB4) >= 100.0f) {
                *(s16 *)(obj + 0x1F6) = 0x78;
            } else if (*(f32 *)(obj + 0x1EB4) >= 25.0f) {
                *(s16 *)(obj + 0x1F6) = 0x3C;
            } else {
                *(s16 *)(obj + 0x1F6) = 0x1E;
            }
        }
    }
    return 0;
}
#pragma pop

/* ===== auto/text_80078108.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
s32 all_players_go_to_same_level(void) {
    u8 *p = ((u8 *)gPlayers);
    s32 i;
    s32 ret = 0;

    if (exit_progress < 0xE && level_exit_code == 0) {
        return 0;
    }
    for (i = 0; i < 4; i++, p += 0x335C) {
        s32 state = *(s32 *)(p + 0xE8);
        if (state == 1) {
            return 0;
        }
        if (state == 4) {
            if (ret == 0) {
                ret = player_collis_exit(p);
            } else if (ret != player_collis_exit(p)) {
                return 0;
            }
        }
    }
    return ret;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800781C0.c ===== */
#pragma push
/* Functions from 0x800781C0 to 0x800782D8, found by decomp-toolkit. */


typedef struct PlayerFloorObjView {
    u8 pad_0x0[0xE8];
    s32 state;
    u8 pad_0xEC[0x8C4 - 0xEC];
    WorldObj *floor_wobj;
    u8 pad_0x8C8[0x335C - 0x8C8];
} PlayerFloorObjView;


#pragma optimize_for_size on
s32 PlayerOnMovingObject(void) {
    s32 i;

    if (gGameMode != 0x4010) {
        return 0;
    }
    for (i = 0; i < 4; i++) {
        PlayerFloorObjView *p = ((PlayerFloorObjView *)gPlayers + (i));
        if (p->state == 1) {
            WorldObj *obj = p->floor_wobj;
            if (obj != NULL && obj->nodeptr != NULL) {
                WorldObj *sub = obj->parent;
                u32 flags = obj->flags;
                if (sub != NULL) {
                    flags |= sub->flags;
                }
                if ((flags & 0x1000) && (flags & 0x08000000) && (flags & 0x300000)) {
                    return i + 1;
                }
            }
        }
    }
    return 0;
}

BOOL OtherPlayerOnOtherMovingObject(s32 arg0, WorldObj *arg1) {
    s32 i;

    for (i = 0; i < 4; i++) {
        PlayerFloorObjView *p = ((PlayerFloorObjView *)gPlayers + (i));
        if (i != arg0 && p->state == 1) {
            WorldObj *obj = p->floor_wobj;
            if (obj != NULL && obj != arg1 && obj->nodeptr != NULL && (obj->flags & 0x4000)) {
                return TRUE;
            }
        }
    }
    return FALSE;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800782D8.c ===== */
#pragma push
typedef struct PlayerHealView {
    s32 index;
    u8 pad_0x4[0x44 - 0x4];
    f32 pos_x;
    f32 pos_y;
    f32 pos_z;
    u8 pad_0x50[0xE8 - 0x50];
    s32 state;
    u8 pad_0xEC[0x10C - 0xEC];
    f32 magic_power;
    u8 pad_0x110[0x1EB4 - 0x110];
    f32 health;
    u8 pad_0x1EB8[0x3324 - 0x1EB8];
    s32 level;
    u8 pad_0x3328[0x335C - 0x3328];
} PlayerHealView;


f32 fqdist(f32, f32);

static inline f32 fn_8007857C_inline(PlayerHealView *p) {
    f32 max = 100.0 * (p->level - 1) + 500.0;

    if (max > 9999.0f) {
        max = 9999.0f;
    }
    return max;
}

static inline s32 fn_800784E0_inline(PlayerHealView *p, f32 amount) {
    f32 max = fn_8007857C_inline(p);

    if (amount > 0.0f && p->health >= max) {
        return 0;
    }
    p->health += amount;
    if (p->health > max) {
        p->health = max;
        return 1;
    }
    return 2;
}

#pragma optimize_for_size on
void do_heal_players(PlayerHealView *p, s32 arg1, f32 amount) {
    s32 i;
    s32 snd = -1;

    if (p->level >= 0x4B) {
        f32 scale = 0.016 * (p->level - 0x4B) + 0.1;

        fn_800784E0_inline(p, amount * scale);
        snd = 0x32;
        for (i = 0; i < 4; i++) {
            if (i != p->index) {
                PlayerHealView *q = ((PlayerHealView *)gPlayers + (i));

                if (q->state == 1) {
                    if (fqdist(p->pos_x - q->pos_x, p->pos_z - q->pos_z) < p->magic_power) {
                        fn_800784E0_inline((void *)q, 0.5 * (amount * scale));
                    }
                }
            }
        }
        msgPost(0x93, p->index, &p->pos_x);
    }
    if (snd >= 0) {
        StartHealFx(arg1, snd);
    }
}
#pragma pop

/* ===== auto/text_800784E0.c ===== */
#pragma push
/* Functions from 0x800784E0 to 0x800785CC, found by decomp-toolkit. */

s32 heal_player(u8 *arg0, f32 amount) {
    f32 max = 100.0 * (*(s32 *)(arg0 + 0x3324) - 1) + 500.0;

    if (max > 9999.0f) {
        max = 9999.0f;
    }
    if (amount > 0.0f && *(f32 *)(arg0 + 0x1EB4) >= max) {
        return 0;
    }
    *(f32 *)(arg0 + 0x1EB4) += amount;
    if (*(f32 *)(arg0 + 0x1EB4) > max) {
        *(f32 *)(arg0 + 0x1EB4) = max;
        return 1;
    }
    return 2;
}

f32 player_max_health(u8 *arg0) {
    s32 n = *(s32 *)(arg0 + 0x3324) - 1;
    f32 max = 100.0 * n + 500.0;

    if (max > 9999.0f) {
        max = 9999.0f;
    }
    return max;
}
#pragma pop

/* ===== auto/text_800785CC.c ===== */
#pragma push





static inline f32 fn_800785CC_angle(f32 x, f32 z) {
    return atan2(x, z);
}

#define WRAP_ANGLE_800785CC(a) (((a) > 3.141592654) ? (a) - 6.283185308 : ((a) <= (-3.141592654)) ? 6.283185308 + (a) : (a))
#define CLAMP_800785CC(x) (((x) < 0.333) ? 0.333 : ((x) > 1.0) ? 1.0 : (x))

static inline s32 fn_800785CC_canHit(Player *p) {
    if ((p->action >= 0x58 && p->action <= 0x5A) || p->attack_type >= 0xB || (p->hud_flags & 0x10) || p->grab_partner != NULL) {
        return 0;
    }
    return 1;
}

static inline f32 fn_800785CC_wrapAngle(f32 a) {
    if (a > 3.141592654) {
        return a - 6.283185308;
    } else if (a <= (-3.141592654)) {
        return 6.283185308 + a;
    }
    return a;
}

static inline f32 fn_800785CC_clamp(f32 x) {
    if (x < 0.333) {
        return 0.333;
    } else if (x > 1.0) {
        return 1.0;
    }
    return x;
}

void AudioPlayerDies(s32);
void AudioPlayerSeverePain(s32);
void AudioPlayerPoison(s32);
void AudioPlayerPain(s32);
void AudioNeedFood(s32, s32);
#pragma optimize_for_size on
s32 damage_player(s32 idx, f32 damage, s32 type, s32 flags, f32 *dir) {
    Player *p = ((Player *)gPlayers + (idx));
    s32 result = 0;
    s32 mode;
    f32 oldHealth;
    f32 health;
    f32 d;
    f32 reduced;
    s32 oldInt;
    s32 newInt;

    if (p->state != 1) {
        return 0;
    }
    if (gTriggerCameraState != 0) {
        return 0;
    }
    if (flags & 0x200) {
        return 0;
    }
    if (!fn_800785CC_canHit(p)) {
        return 0;
    }
    if (((s32 *)&gGameOptions)[0] >= 2) {
        mode = ((s32 *)&gGameOptions)[0];
    } else if (((s32 *)&gGameOptions)[0] >= 1 && (-1.0f) != damage) {
        mode = 1;
    } else {
        mode = 0;
    }
    if (!(flags & 0x8000)) {
        if (mode > 2 || gPlayers[idx].state == 4) {
            return 0;
        }
        if (good_wiz_state != 0) {
            return 0;
        }
        if (gBossType >= 0 && gBoss398 >= 0 && gEnemies[gBoss398].state != 1) {
            return 0;
        }
        if (damage > 1.0) {
            damage *= (*(level_data * *)&gCurLevel)->damagemul;
        }
    }
    ModifyDamage(&damage, &flags, p->shield_flags, p->stat_armor);
    if ((flags & 0x40000000) && (p->flags & 1)) {
        damage = 0.0f;
    }
    d = damage;
    if (d > 1.0f) {
        if (p->hud_flags & 0x600) {
            if (p->hud_flags & 0x200) {
                if (dir != NULL) {
                    f32 a = fn_800785CC_angle(dir[0], dir[2]) - p->move_yaw;
                    a = WRAP_ANGLE_800785CC(a);
                    if (a > 1.570796327 && a < (-1.570796327)) {
                        reduced = 0.0f;
                    } else {
                        reduced = d;
                        reduced *= 0.5;
                    }
                } else {
                    reduced = 0.0f;
                }
            } else {
                reduced = d;
                reduced *= 0.5;
            }
            if (damage - reduced > 2.0 && p->timer_block <= 0) {
                s32 frames;
                f32 x = 0.01 * reduced;
                d = CLAMP_800785CC(x);
                StartBlockFX(p->index, d);
                frames = (s16)(60.0 * d);
                p->timer_block = frames;
                p->hud_flags |= 0x2000;
            }
            if (flags & 0x10160) {
                flags &= ~0x10160;
                flags |= 0x10;
            } else {
                flags &= ~0x10;
            }
            damage = reduced;
        } else if (d > 15.0f && (flags & 0x10160) && !(p->hud_flags & 0x2000) && gGameTime > 60.0) {
            msgPost(0x7D, p->index, p->col_pos);
        }
    }
    oldHealth = p->health;
    if (damage < 0.0) {
        p->health = oldHealth - damage;
        if (flags & 0x8000) {
            if (flags & 0xF) {
                p->damagetype &= ~0xF;
            }
            p->damagetype |= flags;
            if (dir != NULL) {
                p->hit_force[0] = dir[0] + p->hit_force[0];
                p->hit_force[1] = dir[1] + p->hit_force[1];
                p->hit_force[2] = dir[2] + p->hit_force[2];
            }
        }
    } else {
        if (mode == 0 && !(flags & 0x8000)) {
            p->health = oldHealth - damage;
        }
        p->hit_damage += damage;
        if (mode < 2) {
            if (flags & 0xF) {
                p->damagetype &= ~0xF;
            }
            if (damage <= 2.0f) {
                flags &= ~0x10170;
            }
            p->damagetype |= flags;
            if (dir != NULL) {
                p->hit_force[0] = dir[0] + p->hit_force[0];
                p->hit_force[1] = dir[1] + p->hit_force[1];
                p->hit_force[2] = dir[2] + p->hit_force[2];
            }
            if (damage > 0.0f) {
                if (flags & 0x800) {
                    p->stuntime = 1.0 + gGameTime;
                }
                if (flags & 0x1000) {
                    p->stuntime = 0.0666666666 + gGameTime;
                }
                if (flags & 0x10040) {
                    do_vibe(idx, 3, 0x1E);
                } else if (flags & 0x120) {
                    do_vibe(idx, 2, 0x14);
                } else if (flags & 0x90) {
                    do_vibe(idx, 1, 0xF);
                } else {
                    do_vibe(idx, 0, 0xA);
                }
            }
        }
    }
    health = p->health;
    if (health < 1.0) {
        AudioPlayerDies(idx);
        p->state = 8;
        p->just_killed = 4;
        p->health = 0.0f;
        p->power_target = 0.0f;
        kill_got_it(idx);
        if (it_player == idx) {
            it_player = -1;
            if (it_blit != NULL) {
                MBRemoveBlit((void *)it_blit);
                it_blit = NULL;
            }
        }
        result = 1;
    } else {
        oldInt = 0.5 + oldHealth;
        newInt = 0.5 + health;
        if (damage > 0.0f) {
            p->pain_accum += damage;
        }
        if (oldInt > 0x96 && newInt <= 0x96) {
            if (msgPost(0xD, idx, p->col_pos) == 0) {
                AudioNeedFood(1, idx);
            }
        } else if (oldInt > 0x32 && newInt <= 0x32) {
            if (gClockFrameNumber % 2 == 0) {
                AudioNeedFood(2, idx);
            } else {
                AudioNeedFood(3, idx);
            }
        } else if (type == 2) {
            if (damage > 0.0f) {
                AudioPlayerPain(idx);
            }
            p->pain_accum = 0.0f;
        } else if (type == 3) {
            AudioPlayerPoison(idx);
            p->pain_accum = 0.0f;
        } else if (type != 0) {
            if (oldInt - newInt > 0x3C) {
                if (damage > 0.0f) {
                    AudioPlayerPain(idx);
                }
                type = 0;
                p->pain_accum = 0.0f;
            } else if (p->pain_accum >= 30.0) {
                p->pain_accum = p->pain_accum - 30.0;
                if (damage > 0.0f) {
                    AudioPlayerPain(idx);
                }
                type = 0;
            }
        }
        if (type == 1) {
            if (flags & 0x800) {
                if (damage > 0.0f) {
                    AudioPlayerSeverePain(idx);
                }
            } else if (p->timer_pain <= 0) {
                s32 kind = 0;
                if (flags & 0x20000) {
                    kind = 1;
                } else if (flags & 0x40000) {
                    kind = 2;
                }
                if (damage > 0.0f) {
                    AudioPlayerHit(idx, kind);
                }
                p->timer_pain = 0x1E;
            }
        }
    }
    return result;
}
#pragma pop

/* ===== auto/text_80078E0C.c ===== */
#pragma push
/* Functions from 0x80078E0C to 0x80078E54, found by decomp-toolkit. */

s32 player_can_be_damaged(void *arg0) {
    s32 temp_r0;

    temp_r0 = M2C_FIELD(arg0, s32 *, 0x208);
    if (((temp_r0 >= 0x58) && (temp_r0 <= 0x5A)) || ((s32) M2C_FIELD(arg0, s32 *, 0x8F0) >= 0xB) || (M2C_FIELD(arg0, s16 *, 0x964) & 0x10) || ((u32) M2C_FIELD(arg0, u32 *, 0x6B8) != 0U)) {
        return 0;
    }
    return 1;
}
#pragma pop

/* ===== auto/text_80078E54.c ===== */
#pragma push


typedef struct {
    u8 pad0[0x694];
    GotIt got_it[24];
    f32 default_pos[3];
    u8 pad940[0xC40 - 0x940];
    Player players[4];
} PotionBlitBaseView;

typedef struct {
    u8 pad0[0x30];
    f32 x;
    f32 y;
    f32 z;
    u8 pad3C[0x4];
} NodePosView;

typedef struct {
    u8 pad0[0x64];
    NodePosView *node;
} ItemNodeView;

typedef struct {
    u8 pad0[0xE0];
    s32 dmgdebug;
} EffectDmgDebugView;


void AudioPlayEvt102(void);

static inline Player *fn_80078E54_player(PotionBlitBaseView *game, s32 idx) {
    Player *p = game->players;

    return p + idx;
}

static inline GotIt *fn_80078E54_slot(PotionBlitBaseView *game, s32 i) {
    GotIt *s = game->got_it;

    return s + i;
}

static inline void fn_80078E54_copy3(f32 *dst, f32 *src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}

static inline void fn_80078E54_free(void **pp) {
    if (*pp != NULL) {
        MBRemoveBlit((void *)*pp);
        *pp = NULL;
    }
}

static inline void **fn_80078E54_slot14(GotIt *s) {
    return &s->blit1;
}

static inline void **fn_80078E54_slot18(GotIt *s) {
    return &s->blit2;
}

static inline void fn_80078E54_clearSlot(GotIt *s, s32 idx) {
    if (idx == s->player) {
        s->state = 0;
        fn_80078E54_free(fn_80078E54_slot14(s));
        fn_80078E54_free(fn_80078E54_slot18(s));
    }
}

static inline void fn_80078E54_clearAll(PotionBlitBaseView *game, s32 idx) {
    s32 i;

    for (i = 0; i < 24; i++) {
        fn_80078E54_clearSlot(fn_80078E54_slot(game, i), idx);
    }
}

static inline void fn_80078E54_clearSlot2(s32 idx, GotIt *s) {
    if (idx == s->player) {
        s->state = 0;
        fn_80078E54_free(fn_80078E54_slot14(s));
        fn_80078E54_free(fn_80078E54_slot18(s));
    }
}


static inline void fn_80078E54_clearSlotsP(GotIt *slots, s32 idx) {
    s32 i;

    for (i = 0; i < 24; i++) {
        fn_80078E54_clearSlot(&slots[i], idx);
    }
}

static inline void fn_80078E54_clearSlotsI(s32 idx) {
    s32 i;

    for (i = 0; i < 24; i++) {
        if (idx == got_it[i].player) {
            got_it[i].state = 0;
            fn_80078E54_free(&got_it[i].blit1);
            fn_80078E54_free(&got_it[i].blit2);
        }
    }
}

static inline void fn_80078E54_clear130(Player *p) {
    s32 i;

    for (i = 0; i < 11; i++) {
        memset(&p->powerup[i], 0, 0x10);
    }
}

static inline void fn_80078E54_restoreModel(s32 idx) {
    if (((ItemNodeView * *)gSeeThruItem)[idx] != NULL && ((ItemNodeView * *)gSeeThruItem)[idx]->node != NULL) {
        MBNodeSetParent(((ItemNodeView * *)gSeeThruItem)[idx]->node, (void *)((s32 *)gSeeThruItemParent)[idx]);
        MBTreeSetAlpha(((ItemNodeView * *)gSeeThruItem)[idx]->node, 0, 1);
        CopyMat3(((NodePosView * *)gSeeThruSavedNode)[idx], ((ItemNodeView * *)gSeeThruItem)[idx]->node);
        ((ItemNodeView * *)gSeeThruItem)[idx]->node->x = ((NodePosView * *)gSeeThruSavedNode)[idx]->x;
        ((ItemNodeView * *)gSeeThruItem)[idx]->node->y = ((NodePosView * *)gSeeThruSavedNode)[idx]->y;
        ((ItemNodeView * *)gSeeThruItem)[idx]->node->z = ((NodePosView * *)gSeeThruSavedNode)[idx]->z;
    }
    ((ItemNodeView * *)gSeeThruItem)[idx] = NULL;
}

#pragma optimize_for_size on
#pragma exceptions on
void kill_player(s32 idx) {
    Player *p = &gPlayers[idx];
    union {
        NodePosView o;
        f64 d;
    } obj;

    if (p->state != 0) {
        if (p->node != 0) {
            del_target((void *)p->mat);
            if (((u32 (*)[0x12])gSeeThruAtree)[idx][0] != 0) {
                AtreeDelete(((u32 (*)[0x12])gSeeThruAtree)[idx]);
            }
            MBTreeSetFlags((void *)((s32 *)gSeeThruObj)[idx], 1, 0);
            if (((ItemNodeView * *)gSeeThruItem)[idx] != NULL && ((ItemNodeView * *)gSeeThruItem)[idx]->node != NULL) {
                MBNodeSetParent(((ItemNodeView * *)gSeeThruItem)[idx]->node, (void *)((s32 *)gSeeThruItemParent)[idx]);
                MBTreeSetAlpha(((ItemNodeView * *)gSeeThruItem)[idx]->node, 0, 1);
                CopyMat3(((NodePosView * *)gSeeThruSavedNode)[idx], ((ItemNodeView * *)gSeeThruItem)[idx]->node);
                ((ItemNodeView * *)gSeeThruItem)[idx]->node->x = ((NodePosView * *)gSeeThruSavedNode)[idx]->x;
                ((ItemNodeView * *)gSeeThruItem)[idx]->node->y = ((NodePosView * *)gSeeThruSavedNode)[idx]->y;
                ((ItemNodeView * *)gSeeThruItem)[idx]->node->z = ((NodePosView * *)gSeeThruSavedNode)[idx]->z;
            }
            ((ItemNodeView * *)gSeeThruItem)[idx] = NULL;
            fn_80078E54_clearSlotsI(idx);
            if (p->keys > 0 && gCurWorldIdx != 13) {
                CopyMat4((f32 *)gIdentityMatrix, &obj);
                fn_80078E54_copy3(&obj.o.x, gDefaultPlayerPosition);
                CopyMat4((f32 *)p->mat, &obj);
                if (gBossType < 0) {
                    EffectDmgDebugView *fx = (EffectDmgDebugView *)PlaceItem(1, 2, (char *)(p->keys == 1 ? "KEY" : "KEYRING"), &obj);

                    if (fx != NULL) {
                        fx->dmgdebug = p->keys;
                    }
                }
            }
            p->keys = 0;
            remove_player_geo(idx);
            AudioPlayEvt102();
            fn_80078E54_clear130(p);
            p->npowerups = 0;
            p->flags = 0;
        }
        p->quest_state = 0;
        p->health = 0.0f;
        p->state = 11;
        p->motion_state = 1;
        setup_player_display(idx);
    }
}
#pragma pop

/* ===== auto/text_80079100.c ===== */
#pragma push
#pragma opt_common_subs reset


/* WriteName_80079100 is also a local helper in the Xbox/PS2 builds. The GC caller
 * places its eight-character buffer after the four-float screen vector.
 * MBWorldToScreen writes all four components, not only displayed X/Y. */
static inline void WriteName_80079100(Player* p) {
    char name[8];
    f32 screen[4];
    s32 j;

    for (j = 0; j < 8; j++) {
        name[j] = p->save.name[j];
        if (name[j] == '_') {
            name[j] = ' ';
        }
    }
    name[6] = 0;
    MBWorldToScreen(screen, p->col_pos);
    DrawTextKeepScale(0.5f, -(s32)screen[0], (s32)screen[1], 7,
                      0xFFFFFF, name);
}



/* ================================================================== */
/* BACK SLICE (0x80077BF0..0x8008091C) -- wired 2026-07-27.            */
/* Faithful Ghidra transcriptions pending match passes; giants noted.  */
/* ================================================================== */

/* extern data (back slice) */
/* .sdata2 placeholders whose literal form is NOT codegen-neutral, measured
 * one conversion at a time against the object built before it: 0x803477AC
 * (0.0f), 0x803478B0 (0.5) and 0x80347A40 (3.0) each rewrite ClosestChest
 * from +0xb, and 0x80347A54 (95.0f) rewrites PlayerProcessPowerups from
 * +0x443 and drops three of its instructions. The DOL values are known and
 * are stated here; only the source form is unrecovered.
 *
 * 0x80347A40 is 3.0 and the three PlayerProcessPowerups comparisons below
 * DO take the literal neutrally, so they were converted; the one remaining
 * reference is ClosestChest's `three = 3.0`, which does not. One
 * target datum therefore has two source spellings until that site is
 * recovered. */
extern f64 __frsqrte(f64 value);
extern f64 __sin(f64 value);
extern s32 SandglassBlit[4];   /* per-player targeting state cleared at init */
extern s32 good_wiz_state;      /* cutscene/no-damage global */
extern s32 gBoss398;      /* boss floor index */
extern s32 gNumEnemies;      /* enemy count */
/* sItems (Item*, stride 0xF0) -- game/item.h; gWorldInfo -- game/worldinfo.h */
extern s32 gSeeThruAnim[4];   /* see-thru: active floor id, -1 none */
extern s32 hidden_chars_allowed;      /* hidden-characters-allowed count */
extern void* sWeaponsBuf;    /* weapons-in-hand enabled */
extern s32 got_max_player_sizes;      /* got_max_player_sizes once-flag */
extern s32 inventory_model;      /* INVENTORY file handle */
extern void* sPowerupsBuf;    /* global atree bank */
extern s32 gDeathLightFx;      /* exit FX color */
extern s32 sLastWorldLevel;      /* secret-exit destination */
extern s32 sWorldDataConst;      /* town level id */
extern s32 gRecordWorldLevel;      /* battle-tower level id */
extern s32 gClockFrameNumber; /* frame parity counter */
extern u32 loaded_world;      /* world loaded */
extern s32 exit_progress;      /* level-clear/exit progress state */
extern s32 ThermBlit[];   /* cleared at init_players (2 elems; unsized = absolute addr) */
extern f32 xray_time_total;      /* x-ray range (mask & 8 powerup strength) */
extern s32 lbl_803447C0;      /* widescreen/mode flag (rune13 blit) */


/* extern functions (back slice) */
extern f64 __fabs(f64 x);
extern s32 BytesFree(void);

extern void MBTreeSetAmbientAdd(void* node, s32 frame, s32 mode);
extern void MBTreeSetAltTex(void* node, s32 a, s32 b, s32 c);
extern void MBRemoveNode(void* node, s32 a);
extern s32 FireScrollActive(void);
extern void DoWaveEndAudio(void);
extern void AudioHeartBeat(s32 player);
extern f32 fqdist(f32 dx, f32 dz);
extern void AudioNeedFood(s32 kind, s32 player);
extern void AudioPlayerPain(s32 player);
extern void AudioPlayerPoison(s32 player);
extern void AudioPlayerSeverePain(s32 player);
extern void AudioPlayerDies(s32 player);
/* Signatures from the animation-tree owner. Consumers outside the two
 * typed Player trees still use explicit adapters for unrecovered records. */
extern s32 DeleteEffect(s32 effect, s32 mode);
extern void AudioLevitatedown(s32 player);
extern void AudioUngrow(s32 player);
extern void AudioUnpojo(s32 player);
/* PlaceItem: game/item.h (items.c defines Item* PlaceItem(s32, s32, char*,
 * void*); this TU's old `s32* PlaceItem(..., f32*)` was a wrong redeclaration). */
/* AddItem: game/item.h (items.c defines Item* AddItem(void*, void*)). */
extern void AudioPlayEvt102(void);
extern void playerGiveGargItem(s32 player, s32 track, s32 sub);
extern void sel_set_inactive(s32 player);
extern s32 other_players_next_level(s32 player);
extern void controls_remove_active_player(s32 player);
extern void InitPlayerMissiles(void* p);
extern void* MBCreateBlit(s32 a, u32 tex, s32 x, s32 y, s32 w, s32 h);
extern s32 MBBlitGetTex(void* blit);
extern void mbBlitCalcY(void* blit, s32 y);
extern void AudioCursorH(void);
extern void AudioCursorSelect(void);
extern void AudioCursorV(void);
extern void StartEnemyGrid(f32* pos, f32 pad);
extern s32 NextGridEnemy(void);
extern s32 saveLoad(s32 a, s32 b, s32 c, void* buf, s32* size);
extern s32 saveSave(s32 a, s32 b, s32 c, void* buf, s32 size);
extern s32 InitPreferences(s32 a, s32 b);
extern void ControlsUpdate(void);
extern void ReadControls(void);
extern s32 any_level(u32 button);
extern s32 any(u32 button);
extern void AudioPlayerXray(s32 player);
extern void get_player_pos(s32 player, s32 mode);
extern void CreateYPRMatrix(f32* out, const f32* angles);
extern u32 MBOX_FindTexture2(char* name, s32* out); /* MBOX_FindTexture */
extern void DelSpecialTexmod(s32 sfx);
extern void ClearPlyrData(s32 player);

/* per-char save-stat block view: p + 0xA90 + character*0x18 */
#define CHAR_STATS(p, t) ((s32*)((u8*)(p) + 0xA90 + (t) * 0x18))
/* [0]=exp [1]=health [2]=fight [3]=armor [4]=magic [5]=speed (f32 bits) */

/* per-char item block view: p + 0xDD0 + character*0xF0 */
#define CHAR_ITEMS(p, t) ((u8*)(p) + 0xDD0 + (t) * 0xF0)
/* +0 keys(s16) +2 potions(s16) +4 runes(u16) +6 shards(u16) +0xA pottypes +0x30 gold */

/* powerup slot view: p + 0x130 + i*0x10 (11 slots) */
#define PUP_TIMELEFT(p, i)     (p)->powerup[i].timeleft
#define PUP_TYPE(p, i)         (p)->powerup[i].type
#define PUP_ATTRIBUTEADD(p, i) (p)->powerup[i].attributeadd
#define PUP_SPECIALFLAGS(p, i) (p)->powerup[i].specialflags
#define PUP_DIRTY(p, i)    (p)->powerup_state[i]

/* attribute norms / derived stats */
#define ATT_FIGHT(p)   p->att_fight
#define ATT_ARMOR(p)   p->att_armor
#define ATT_MAGIC(p)   p->att_magic
#define ATT_SPEED(p)   p->att_speed
#define STAT_DMG(p)    p->stat_damage
#define STAT_ARMOR(p)  p->stat_armor
#define STAT_MAGIC(p)  p->magic_power
#define STAT_SPEED(p)  p->light_range
#define STAT_MDMG(p)   p->stat_missile_dmg
#define STAT_MSPD(p)   p->stat_missile_spd
#define HIDDEN_CODE(p) p->hidden_code

/* ------------------------------------------------------------------ */
/* per-frame processors                                                */
/* ------------------------------------------------------------------ */



static inline f64 PlayerScaleMultiply(f32 value, const f64* factor)
{
    return (f64)value * *factor;
}

/* Decay the shrink/grow potion scale back toward 1 and clamp tiny.    */
#pragma opt_common_subs off
#pragma opt_propagation off

#pragma opt_propagation reset
#pragma opt_common_subs reset










/* Player index+1 if someone is riding a moving lift/platform.         */
#pragma opt_propagation off

#pragma opt_propagation reset












/* ------------------------------------------------------------------ */
/* damage / death / lifecycle                                          */
/* ------------------------------------------------------------------ */


/*
 * player_dies teardown -- static on Xbox, auto-inlined on GC into
 * kill_player / inactivate_player / abort_player (inlined-shared-helper
 * law; the standalone copy deadstrips).  Stops motion, unhooks the
 * grab proxy, clears got-it entries, and drops the keyring item.
 */

static inline void player_dies(s32 i) {
    Player* p = PT(i);
    f32 pos[3];
    f32 m[16];
    s32 k;
    s32* chest;
    s32 j;

    del_target((void *)p->mat);
    if (gSeeThruAtree[i][0] != NULL) {
        AtreeDelete((anode**)&gSeeThruAtree[i][0]);
    }
    MBTreeSetFlags((void*)gSeeThruObj[i], 1, 0);
    /* restore the see-thru chest proxy to its tree */
    if (gSeeThruItem[i] != NULL && gSeeThruItem[i]->objgrp.node != NULL) {
        MBNodeSetParent((void *)gSeeThruItem[i]->objgrp.node, (void*)gSeeThruItemParent[i]);
        MBTreeSetAlpha((void *)gSeeThruItem[i]->objgrp.node, 0, 1);
        CopyMat3((f32*)gSeeThruSavedNode[i], (f32*)gSeeThruItem[i]->objgrp.node);
        gSeeThruItem[i]->objgrp.node->mat[3][0] = gSeeThruSavedNode[i]->mat[3][0];
        gSeeThruItem[i]->objgrp.node->mat[3][1] = gSeeThruSavedNode[i]->mat[3][1];
        gSeeThruItem[i]->objgrp.node->mat[3][2] = gSeeThruSavedNode[i]->mat[3][2];
    }
    gSeeThruItem[i] = NULL;
    for (j = 0; j < 24; j++) {
        if (got_it[j].player == i) {
            got_it[j].state = 0;
            if (got_it[j].blit1 != NULL) {
                MBRemoveBlit((void *)got_it[j].blit1);
                got_it[j].blit1 = NULL;
            }
            if (got_it[j].blit2 != NULL) {
                MBRemoveBlit((void *)got_it[j].blit2);
                got_it[j].blit2 = NULL;
            }
        }
    }
    if (p->keys > 0 && gCurWorldIdx != 0xD) {
        CopyMat4((void *)gIdentityMatrix, m);
        get_death_pos(&m[12], pos);
        CopyMat4((void *)p->mat, m);
        if (gBossType < 0) {
            chest = (s32*)PlaceItem(1, 2,
                                    (p->keys == 1) ? "KEY" : "KEYRING",
                                    m);
            if (chest != NULL) {
                chest[0x38] = p->keys;
            }
        }
    }
    p->keys = 0;
    remove_player_geo(i);
    AudioPlayEvt102();
    for (k = 0; k < 11; k++) {
        memset(&p->powerup[k], 0, sizeof(PlayerPowerup));
    }
    p->npowerups = 0;
    p->flags = 0;
}



static inline void restore_inactive_player(s32 i) {
    Player* p = PT(i);
    f32 cap;

    if (p->character == 2 && HIDDEN_CODE(p) == player_sumner_desc) {
        cap = 100.0 * (p->level - 1) + 500.0;
        if (cap > 9999.0f) {
            cap = 9999.0f;
        }
        p->health = cap;
    } else {
        p->save = p->save_backup;
        player_get_from_save((void *)p, -1);
    }
}

/* Park player i (level change / joined-late slot). In the tower the   */
/* slot just goes back to selecting with saved-health restore.         */
void inactivate_player(s32 i) {
    Player* p = P(i);

    if (gCurWorldIdx == 0xD) {
        p->state = 1;
        restore_inactive_player(i);
        return;
    }
    playerGiveGargItem(i, gCurWorldIdx, gCurLevelIdx);
    p->state = 0xB;
    p->motion_state = 1;
    setup_player_display(i);
    p->health = 0.0f;
    if (p->node != NULL) {
        vec_copy(gDefaultPlayerPosition, p->pos);
        player_dies(i);
    }
    setup_player_display(i);
}
#pragma pop

/* ===== auto/text_80079484.c ===== */
#pragma push
typedef struct {
    u8 pad0[0x14];
    u8 objgrp[0x60];
    u32 node;
    u8 pad78[0xE8 - 0x78];
    s32 state;
    u8 padEC[0x124 - 0xEC];
    s32 flags;
    u8 pad128[0x130 - 0x128];
    u8 powerup[11][0x10];
    u8 pad1E0[0x1EC - 0x1E0];
    s32 npowerups;
    u8 pad1F0[0x1F4 - 0x1F0];
    s16 respawn_timer;
    u8 pad1F6[0x1EB8 - 0x1F6];
    s32 keys;
    u8 pad1EBC[0x3328 - 0x1EBC];
    s32 intower;
    u8 pad332C[0x3338 - 0x332C];
    s32 motion_state;
    s32 motion_state_save;
    u8 pad3340[0x335C - 0x3340];
} PlayerInactivateView;








void controls_remove_active_player(s32);
void AudioPlayEvt102(void);

static inline void fn_80079484_free(void** pp) {
    if (*pp != NULL) {
        MBRemoveBlit((void *)*pp);
        *pp = NULL;
    }
}

static inline void fn_80079484_copy3(f32* dst, f32* src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}

static inline void fn_80079484_clearSlotsI(s32 idx) {
    s32 i;

    for (i = 0; i < 24; i++) {
        if (idx == got_it[i].player) {
            got_it[i].state = 0;
            fn_80079484_free(&got_it[i].blit1);
            fn_80079484_free(&got_it[i].blit2);
        }
    }
}

static inline void fn_80079484_showLists(s32 idx) {
    s32 i;

    for (i = 0; i < 7; i++) {
        mbBlitInit3414(pm_blit[idx][i], 1);
    }
}

static inline void fn_80079484_clear130(Player* p) {
    s32 i;

    for (i = 0; i < 11; i++) {
        memset(&p->powerup[i], 0, 0x10);
    }
}

static inline GotIt* fn_80079484_slotAt(PotionBlitBaseView* base, s32 i) {
    u8* p = (u8*)base + i * sizeof(GotIt);

    p += 0x694;
    return (GotIt*)p;
}

static inline void fn_80079484_clearAll(PotionBlitBaseView* base, s32 arg0) {
    s32 i;

    for (i = 0; i < 24; i++) {
        GotIt* slot = fn_80079484_slotAt(base, i);

        if (arg0 == slot->player) {
            slot->state = 0;
            fn_80079484_free(&slot->blit1);
            fn_80079484_free(&slot->blit2);
        }
    }
}

static inline void fn_80079484_reset(PlayerInactivateView* q, s32 arg0) {
    s32 i;

    q->keys = 0;
    remove_player_geo(arg0);
    AudioPlayEvt102();
    for (i = 0; i < 11; i++) {
        memset(q->powerup[0] + i * 0x10u, 0, 0x10);
    }
    q->npowerups = 0;
    q->flags = 0;
}

static inline void** fn_80079484_listAt(PotionBlitBaseView* base, s32 arg0) {
    u8* p = (u8*)base + arg0 * 0x1C;

    p += 0x9F0;
    return (void**)p;
}

static inline void fn_80079484_showList(void* list) {
    s32 i;

    for (i = 0; i < 7; i++) {
        mbBlitInit3414(*(void**)((u8*)list + i * sizeof(void*)), 1);
    }
}

#pragma optimize_for_size on
#pragma exceptions on
void abort_player(s32 arg0) {
    Player* p = &gPlayers[arg0];
    f32 mtx[16];

    p->intower = 0;
    p->state = 0;
    p->motion_state = 0;
    p->motion_state_save = 0;
    controls_remove_active_player(arg0);
    p->respawn_timer = 0xB4;
    if (p->node != 0) {
        del_target((void *)p->mat);
        if (((u32 (*)[0x12])gSeeThruAtree)[arg0][0] != 0) {
            AtreeDelete(&((u32 (*)[0x12])gSeeThruAtree)[arg0][0]);
        }
        MBTreeSetFlags((void *)((s32 *)gSeeThruObj)[arg0], 1, 0);
        if (((ItemNodeView * *)gSeeThruItem)[arg0] != NULL && ((ItemNodeView * *)gSeeThruItem)[arg0]->node != NULL) {
            MBNodeSetParent(((ItemNodeView * *)gSeeThruItem)[arg0]->node, (void *)((s32 *)gSeeThruItemParent)[arg0]);
            MBTreeSetAlpha(((ItemNodeView * *)gSeeThruItem)[arg0]->node, 0, 1);
            CopyMat3(((NodePosView * *)gSeeThruSavedNode)[arg0], ((ItemNodeView * *)gSeeThruItem)[arg0]->node);
            ((ItemNodeView * *)gSeeThruItem)[arg0]->node->x = ((NodePosView * *)gSeeThruSavedNode)[arg0]->x;
            ((ItemNodeView * *)gSeeThruItem)[arg0]->node->y = ((NodePosView * *)gSeeThruSavedNode)[arg0]->y;
            ((ItemNodeView * *)gSeeThruItem)[arg0]->node->z = ((NodePosView * *)gSeeThruSavedNode)[arg0]->z;
        }
        ((ItemNodeView * *)gSeeThruItem)[arg0] = NULL;
        fn_80079484_clearSlotsI(arg0);
        if (p->keys > 0 && gCurWorldIdx != 13) {
            CopyMat4((void *)gIdentityMatrix, mtx);
            fn_80079484_copy3(&mtx[12], gDefaultPlayerPosition);
            CopyMat4((f32 *)p->mat, mtx);
            if (gBossType < 0) {
                EffectDmgDebugView* fx = (void *)PlaceItem(1, 2, (char *)(p->keys == 1 ? "KEY" : "KEYRING"), mtx);

                if (fx != NULL) {
                    fx->dmgdebug = p->keys;
                }
            }
        }
        p->keys = 0;
        remove_player_geo(arg0);
        AudioPlayEvt102();
        fn_80079484_clear130(p);
        p->npowerups = 0;
        p->flags = 0;
    }
    if (gGameMode & 0x4000) {
        setup_player_display(arg0);
        fn_80079484_showLists(arg0);
    }
    clear_player(arg0, 1);
}
#pragma pop

/* ===== auto/text_80079770.c ===== */
#pragma push
/* Functions from 0x80079770 to 0x800797C8, found by decomp-toolkit. */



void GetPlayerColPos(s32 arg0, f32 *arg1) {
    arg1[0] = gPlayers[arg0].effectpos[0];
    arg1[1] = gPlayers[arg0].effectpos[1];
    arg1[2] = gPlayers[arg0].effectpos[2];
}

void GetPlayerPos(s32 arg0, f32 *arg1) {
    arg1[0] = gPlayers[arg0].pos[0];
    arg1[1] = gPlayers[arg0].pos[1];
    arg1[2] = gPlayers[arg0].pos[2];
}
#pragma pop

/* ===== auto/text_800797C8.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on

void DelSpecialTexmod(s32 arg0);
void MBRemoveNode(void *arg0, s32 arg1);
void ClearPlyrData(s32 arg0);
void remove_player_geo(s32 arg0) {
    u8 *p = (u8 *)((u8 *)gPlayers) + arg0 * 0x335C;

    if (*(void **)(p + 0x6D0) != NULL) {
        MBPsysSetDebugNode(*(void **)(p + 0x6D0), 1);
    }
    if (*(void **)(p + 0x6CC) != NULL) {
        MBPsysSetDebugNode(*(void **)(p + 0x6CC), 1);
    }
    if (*(void **)(p + 0x6D4) != NULL) {
        MBPsysSetDebugNode(*(void **)(p + 0x6D4), 1);
    }
    if (*(s32 *)(p + 0x7F8) >= 0) {
        DelSpecialTexmod(*(s32 *)(p + 0x7F8));
    }
    if (*(void **)(p + 0x6E0) != NULL) {
        MBRemoveNode(*(void **)(p + 0x6E0), 0);
        *(void **)(p + 0x6E0) = NULL;
    }
    if (*(void **)(p + 0x748) != NULL) {
        AtreeDelete(p + 0x748);
    }
    if (*(void **)(p + 0x790) != NULL) {
        AtreeDelete(p + 0x790);
    }
    if (*(void **)(p + 0x6E4) != NULL) {
        AtreeDelete(p + 0x6E4);
    }
    if (*(void **)(p + 0x730) != NULL) {
        MBRemoveNode(*(void **)(p + 0x730), 0);
        *(void **)(p + 0x730) = NULL;
    }
    if (*(void **)(p + 0x72C) != NULL) {
        MBRemoveNode(*(void **)(p + 0x72C), 0);
        *(void **)(p + 0x72C) = NULL;
    }
    if (*(void **)(p + 0x734) != NULL) {
        MBRemoveNode(*(void **)(p + 0x734), 0);
        *(void **)(p + 0x734) = NULL;
    }
    if (*(void **)(p + 0x73C) != NULL) {
        MBRemoveNode(*(void **)(p + 0x73C), 0);
        *(void **)(p + 0x73C) = NULL;
    }
    if (*(void **)(p + 0x740) != NULL) {
        MBRemoveNode(*(void **)(p + 0x740), 0);
        *(void **)(p + 0x740) = NULL;
    }
    if (*(void **)(p + 0x968) != NULL) {
        MBRemoveNode(*(void **)(p + 0x968), 0);
        *(void **)(p + 0x968) = NULL;
    }
    if (*(void **)(p + 0x96C) != NULL) {
        AtreeDelete(p + 0x96C);
    }
    *(s16 *)(p + 0xA1C) = 0;
    if (*(void **)(p + 0x96C) != NULL) {
        AtreeDelete(p + 0x96C);
    }
    if (*(void **)(p + 0xA14) != NULL) {
        MBRemoveNode(*(void **)(p + 0xA14), 1);
        *(void **)(p + 0xA14) = NULL;
    }
    if (*(u8 **)(p + 0xA14) != NULL && *(void **)(*(u8 **)(p + 0xA14) + 0x78) != NULL) {
        ErrorPrintf("mikey_objgrp OBJ NODE HAS KIDS AFTER ATREEDELETE");
    }
    if (*(u8 **)(p + 0x74) != NULL && *(void **)(*(u8 **)(p + 0x74) + 0x78) != NULL) {
        while (*(void **)(*(u8 **)(*(u8 **)(p + 0x74) + 0x78) + 0x7C) != NULL) {
            MBNodeSetParent(*(void **)(*(u8 **)(*(u8 **)(p + 0x74) + 0x78) + 0x7C), *(void **)(*(u8 **)(p + 0x74) + 0x74));
        }
    }
    SfxDeleteParented(*(void **)(p + 0x74), 1, arg0);
    AtreeDelete(p + 0x7C);
    if (*(u8 **)(p + 0x74) != NULL) {
        if (*(u8 **)(p + 0x74) != NULL && *(void **)(*(u8 **)(p + 0x74) + 0x78) != NULL) {
            ErrorPrintf("PLAYER OBJ NODE HAS KIDS AFTER ATREEDELETE");
        }
        MBRemoveNode(*(void **)(p + 0x74), 1);
        *(void **)(p + 0x74) = NULL;
    }
    MBRemoveNode(*(void **)(p + 0x6C8), 0);
    *(void **)(p + 0x6C8) = NULL;
    ClearPlyrData(arg0);
}
#pragma pop

/* ===== auto/text_80079A6C.c ===== */
#pragma push
#pragma exceptions on
typedef struct PlayerChangeView {
    s32 index;
    s32 class_id;
    s32 char_type;
    s32 character;
    u8 pad_0x10[0x74 - 0x10];
    u32 node;
    u8 pad_0x78[0xF0 - 0x78];
    s32 hidden_code;
    u8 pad_0xF4[0x335C - 0xF4];
} PlayerChangeView;



static inline void fn_80079A6C_SetType(PlayerChangeView *p, s32 type) {
    p->character = type;
    p->char_type = type;
    if (p->char_type >= 8) {
        p->char_type -= 8;
    }
}

static inline void fn_80079A6C_Refresh(s32 idx) {
    PlayerChangeView *p = ((PlayerChangeView *)gPlayers + (idx));

    if ((gGameMode == 0x4010 || gGameMode == 0x400B) && p->node != 0) {
        remove_player_geo(idx);
        load_player(idx);
    }
}

#pragma optimize_for_size on
void change_player(s32 arg0, s32 arg1) {
    PlayerChangeView *p = ((PlayerChangeView *)gPlayers + (arg0));

    player_store_in_save((void *)p);
    if (arg1 == 0x10) {
        arg1 = 2;
        p->hidden_code = (s32)(*(s32 *)&player_sumner_desc);
    } else {
        p->hidden_code = 0;
    }
    fn_80079A6C_SetType(p, arg1);
    LoadPlyrData(arg0, arg1, 0);
    player_get_from_save((void *)p, arg1);
    fn_80079A6C_Refresh(arg0);
}
#pragma pop

/* ===== auto/text_80079B38.c ===== */
#pragma push
typedef struct PlayerNewView {
    u8 pad_0x0[0xE8];
    s32 state;
    u8 pad_0xEC[0xA8B - 0xEC];
    s8 save_saved;
    u8 pad_0xA8C[0x3338 - 0xA8C];
    s32 motion_state;
    u8 pad_0x333C[0x3358 - 0x333C];
    s32 sel_file_cursor;
} PlayerNewView;


void sel_set_inactive(s32 arg0);
#pragma optimize_for_size on
void new_player(s32 arg0) {
    PlayerNewView *p = ((PlayerNewView *)gPlayers + (arg0));

    clear_player(arg0, 1);
    p->state = 2;
    p->motion_state = 0;
    p->save_saved = -1;
    p->sel_file_cursor = -1;
    sel_set_inactive(arg0);
}
#pragma pop

/* ===== auto/text_80079BA0.c ===== */
#pragma push
#pragma exceptions on


typedef struct {
    u8 data[0x10];
} PlayerPowerupRaw;

typedef struct {
    f32 fight_add, armor_add, magic_add, speed_add;
    u8 pad10[8];
} PlayerAttAddsView;

typedef struct {
    /* 0x0000 */ s32 index;
    u8 pad4[4];
    /* 0x0008 */ s32 char_type;
    /* 0x000C */ s32 character;
    u8 pad10[0xE8 - 0x10];
    /* 0x00E8 */ s32 state;
    u8 padEC[4];
    /* 0x00F0 */ s32 hidden_code;
    u8 padF4[0x124 - 0xF4];
    /* 0x0124 */ s32 flags;
    u8 pad128[8];
    /* 0x0130 */ PlayerPowerupRaw powerup[11];
    u8 pad1E0[0x1EC - 0x1E0];
    /* 0x01EC */ s32 npowerups;
    u8 pad1F0[0x828 - 0x1F0];
    /* 0x0828 */ f32 power_target;
    /* 0x082C */ f32 power_level;
    u8 pad830[0xA80 - 0x830];
    /* 0x0A80 */ u8 save_head[0x18];
    /* 0x0A98 */ PlayerAttAddsView save_att_adds[16];
    u8 padC18[0x1EB4 - 0xC18];
    /* 0x1EB4 */ f32 health;
    /* 0x1EB8 */ s32 keys;
    /* 0x1EBC */ s32 numpotions;
    /* 0x1EC0 */ s32 exp;
    /* 0x1EC4 */ s32 gold;
    /* 0x1EC8 */ u16 runes;
    /* 0x1ECA */ u16 shards;
    /* 0x1ECC */ u8 save_backup[0x1434];
    /* 0x3300 */ s32 potion_type[9];
    /* 0x3324 */ s32 level;
    /* 0x3328 */ s32 intower;
    u8 pad332C[4];
    /* 0x3330 */ s32 world_name_len;
    u8 pad3334[4];
    /* 0x3338 */ s32 motion_state;
    /* 0x333C */ s32 motion_state_save;
    u8 pad3340[0x334C - 0x3340];
    /* 0x334C */ s32 sel_card_chan;
    /* 0x3350 */ s32 sel_card_slot;
    /* 0x3354 */ s32 sel_save_file;
    /* 0x3358 */ s32 sel_file_cursor;
} PlayerClearView;

static inline void fn_80079BA0_clearSlots(PlayerClearView *p) {
    s32 i;

    for (i = 0; i < 11; i++) {
        memset(&p->powerup[i], 0, sizeof(PlayerPowerupRaw));
    }
}

static inline s32 fn_80079BA0_getType(s32 num) {
    switch (num) {
    case 0:
    default:
        return 6;
    case 1:
        return 5;
    case 2:
        return 4;
    case 3:
        return 7;
    }
}

static inline void fn_80079BA0_clearAnim(PlayerClearView *p, s32 i, f32 v) {
    p->save_att_adds[i].fight_add = v;
    p->save_att_adds[i].armor_add = v;
    p->save_att_adds[i].magic_add = v;
    p->save_att_adds[i].speed_add = v;
}

static inline void fn_80079BA0_resetAnims(PlayerClearView *p) {
    s32 i;
    s32 id;
    s32 type;

    id = p->index;
    type = p->character;
    for (i = 0; i < 16; i++) {
        LoadPlyrData(id, i, 0);
        fn_80079BA0_clearAnim(p, i, 0.0f);
    }
    PlayerUpdateAtts((void *)p, type, 0);
}

#pragma optimize_for_size on
void clear_player(s32 arg0, s32 arg1) {
    PlayerClearView *p = &((PlayerClearView *)((u8 *)gPlayers))[arg0];
    s32 i;

    p->numpotions = 0;
    for (i = 0; i < 9; i++) {
        p->potion_type[i] = i & 3;
    }
    if (gDemoMode != 0) {
        p->gold = 0x9C4;
    } else {
        p->gold = 0;
    }
    p->health = 500.0f;
    p->runes = 0;
    p->shards = 0;
    p->sel_card_chan = 0;
    p->sel_card_slot = 0;
    p->sel_save_file = 0;
    p->sel_file_cursor = -1;
    p->hidden_code = 0;
    fn_80079BA0_clearSlots(p);
    p->npowerups = 0;
    p->flags = 0;
    p->level = 1;
    p->exp = 0;
    p->char_type = fn_80079BA0_getType(i);
    p->character = p->char_type;
    p->keys = 0;
    p->power_target = 0.0f;
    p->power_level = 0.0f;
    p->world_name_len = 0;
    p->intower = 0;
    if (arg1 != 0) {
        memset(p->save_head, 0, 0x1434);
        memset(p->save_backup, 0, 0x1434);
        p->state = 0;
        p->motion_state = 0;
        p->motion_state_save = 0;
    }
    fn_80079BA0_resetAnims(p);
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80079D94.c ===== */
#pragma push







s32 other_players_next_level(s32);

s32 activate_player(s32 arg0) {
    Player *p = &gPlayers[arg0];
    s32 i;

    p->state = 1;
    p->exit_dest = other_players_next_level(arg0);
    del_player_blits(arg0);
    LoadPlyrData(arg0, gPlayers[arg0].character, 1);
    if (gGameMode != 0x4010) {
        return 1;
    }
    load_player(arg0);
    if (level_intro_state == 0) {
        PlayerAddPowerup((void *)p, 9, 4, 0.0f, 5.0f);
    }
    for (i = 0; i < gNumEnemies; i++) {
        gEnemies[i].skip_itemcol = 0;
    }
    if (wave_end_state != 0 || exit_progress >= 10 || gGameMode == 0x4016) {
        for (i = 0; i < 4; i++) {
            s32 state = gPlayers[i].state;
            if (wave_end_state != 0 || state == 5) {
                if (state == 4 || state == 5) {
                    p->exit_dest = gPlayers[i].exit_dest;
                }
                p->state = 5;
            }
        }
    }
    if (exit_progress < 10 && gGameMode != 0x400B && gGameMode != 0x400D) {
        add_target(p->mat);
    } else {
        MBTreeSetFlags((void *)gPlayers[arg0].node, 2, 0);
    }
    PlayerControl[arg0].edges &= ~0x40000;
    return 1;
}
#pragma pop

/* ===== auto/text_80079F44.c ===== */
#pragma push
#pragma opt_common_subs reset


/* WriteName_80079F44 is also a local helper in the Xbox/PS2 builds. The GC caller
 * places its eight-character buffer after the four-float screen vector.
 * MBWorldToScreen writes all four components, not only displayed X/Y. */
static inline void WriteName_80079F44(Player* p) {
    char name[8];
    f32 screen[4];
    s32 j;

    for (j = 0; j < 8; j++) {
        name[j] = p->save.name[j];
        if (name[j] == '_') {
            name[j] = ' ';
        }
    }
    name[6] = 0;
    MBWorldToScreen(screen, p->col_pos);
    DrawTextKeepScale(0.5f, -(s32)screen[0], (s32)screen[1], 7,
                      0xFFFFFF, name);
}



/* ================================================================== */
/* BACK SLICE (0x80077BF0..0x8008091C) -- wired 2026-07-27.            */
/* Faithful Ghidra transcriptions pending match passes; giants noted.  */
/* ================================================================== */

/* extern data (back slice) */
/* .sdata2 placeholders whose literal form is NOT codegen-neutral, measured
 * one conversion at a time against the object built before it: 0x803477AC
 * (0.0f), 0x803478B0 (0.5) and 0x80347A40 (3.0) each rewrite ClosestChest
 * from +0xb, and 0x80347A54 (95.0f) rewrites PlayerProcessPowerups from
 * +0x443 and drops three of its instructions. The DOL values are known and
 * are stated here; only the source form is unrecovered.
 *
 * 0x80347A40 is 3.0 and the three PlayerProcessPowerups comparisons below
 * DO take the literal neutrally, so they were converted; the one remaining
 * reference is ClosestChest's `three = 3.0`, which does not. One
 * target datum therefore has two source spellings until that site is
 * recovered. */
extern f64 __frsqrte(f64 value);
extern f64 __sin(f64 value);
extern s32 SandglassBlit[4];   /* per-player targeting state cleared at init */
extern s32 good_wiz_state;      /* cutscene/no-damage global */
extern s32 gBoss398;      /* boss floor index */
extern s32 gNumEnemies;      /* enemy count */
/* sItems (Item*, stride 0xF0) -- game/item.h; gWorldInfo -- game/worldinfo.h */
extern s32 gSeeThruAnim[4];   /* see-thru: active floor id, -1 none */
extern s32 hidden_chars_allowed;      /* hidden-characters-allowed count */
extern void* sWeaponsBuf;    /* weapons-in-hand enabled */
extern s32 got_max_player_sizes;      /* got_max_player_sizes once-flag */
extern s32 inventory_model;      /* INVENTORY file handle */
extern void* sPowerupsBuf;    /* global atree bank */
extern s32 gDeathLightFx;      /* exit FX color */
extern s32 sLastWorldLevel;      /* secret-exit destination */
extern s32 sWorldDataConst;      /* town level id */
extern s32 gRecordWorldLevel;      /* battle-tower level id */
extern s32 gClockFrameNumber; /* frame parity counter */
extern u32 loaded_world;      /* world loaded */
extern s32 exit_progress;      /* level-clear/exit progress state */
extern s32 ThermBlit[];   /* cleared at init_players (2 elems; unsized = absolute addr) */
extern f32 xray_time_total;      /* x-ray range (mask & 8 powerup strength) */
extern s32 lbl_803447C0;      /* widescreen/mode flag (rune13 blit) */


/* extern functions (back slice) */
extern f64 __fabs(f64 x);
extern s32 BytesFree(void);

extern void MBTreeSetAmbientAdd(void* node, s32 frame, s32 mode);
extern void MBTreeSetAltTex(void* node, s32 a, s32 b, s32 c);
extern void MBRemoveNode(void* node, s32 a);
extern s32 FireScrollActive(void);
extern void DoWaveEndAudio(void);
extern void AudioHeartBeat(s32 player);
extern f32 fqdist(f32 dx, f32 dz);
extern void AudioNeedFood(s32 kind, s32 player);
extern void AudioPlayerPain(s32 player);
extern void AudioPlayerPoison(s32 player);
extern void AudioPlayerSeverePain(s32 player);
extern void AudioPlayerDies(s32 player);
/* Signatures from the animation-tree owner. Consumers outside the two
 * typed Player trees still use explicit adapters for unrecovered records. */
extern s32 DeleteEffect(s32 effect, s32 mode);
extern void AudioLevitatedown(s32 player);
extern void AudioUngrow(s32 player);
extern void AudioUnpojo(s32 player);
/* PlaceItem: game/item.h (items.c defines Item* PlaceItem(s32, s32, char*,
 * void*); this TU's old `s32* PlaceItem(..., f32*)` was a wrong redeclaration). */
/* AddItem: game/item.h (items.c defines Item* AddItem(void*, void*)). */
extern void AudioPlayEvt102(void);
extern void playerGiveGargItem(s32 player, s32 track, s32 sub);
extern void sel_set_inactive(s32 player);
extern s32 other_players_next_level(s32 player);
extern void controls_remove_active_player(s32 player);
extern void InitPlayerMissiles(void* p);
extern void* MBCreateBlit(s32 a, u32 tex, s32 x, s32 y, s32 w, s32 h);
extern s32 MBBlitGetTex(void* blit);
extern void mbBlitCalcY(void* blit, s32 y);
extern void AudioCursorH(void);
extern void AudioCursorSelect(void);
extern void AudioCursorV(void);
extern void StartEnemyGrid(f32* pos, f32 pad);
extern s32 NextGridEnemy(void);
extern s32 saveLoad(s32 a, s32 b, s32 c, void* buf, s32* size);
extern s32 saveSave(s32 a, s32 b, s32 c, void* buf, s32 size);
extern s32 InitPreferences(s32 a, s32 b);
extern void ControlsUpdate(void);
extern void ReadControls(void);
extern s32 any_level(u32 button);
extern s32 any(u32 button);
extern void AudioPlayerXray(s32 player);
extern void get_player_pos(s32 player, s32 mode);
extern void CreateYPRMatrix(f32* out, const f32* angles);
extern u32 MBOX_FindTexture2(char* name, s32* out); /* MBOX_FindTexture */
extern void DelSpecialTexmod(s32 sfx);
extern void ClearPlyrData(s32 player);

/* per-char save-stat block view: p + 0xA90 + character*0x18 */
#define CHAR_STATS(p, t) ((s32*)((u8*)(p) + 0xA90 + (t) * 0x18))
/* [0]=exp [1]=health [2]=fight [3]=armor [4]=magic [5]=speed (f32 bits) */

/* per-char item block view: p + 0xDD0 + character*0xF0 */
#define CHAR_ITEMS(p, t) ((u8*)(p) + 0xDD0 + (t) * 0xF0)
/* +0 keys(s16) +2 potions(s16) +4 runes(u16) +6 shards(u16) +0xA pottypes +0x30 gold */

/* powerup slot view: p + 0x130 + i*0x10 (11 slots) */
#define PUP_TIMELEFT(p, i)     (p)->powerup[i].timeleft
#define PUP_TYPE(p, i)         (p)->powerup[i].type
#define PUP_ATTRIBUTEADD(p, i) (p)->powerup[i].attributeadd
#define PUP_SPECIALFLAGS(p, i) (p)->powerup[i].specialflags
#define PUP_DIRTY(p, i)    (p)->powerup_state[i]

/* attribute norms / derived stats */
#define ATT_FIGHT(p)   p->att_fight
#define ATT_ARMOR(p)   p->att_armor
#define ATT_MAGIC(p)   p->att_magic
#define ATT_SPEED(p)   p->att_speed
#define STAT_DMG(p)    p->stat_damage
#define STAT_ARMOR(p)  p->stat_armor
#define STAT_MAGIC(p)  p->magic_power
#define STAT_SPEED(p)  p->light_range
#define STAT_MDMG(p)   p->stat_missile_dmg
#define STAT_MSPD(p)   p->stat_missile_spd
#define HIDDEN_CODE(p) p->hidden_code


/* Decay the shrink/grow potion scale back toward 1 and clamp tiny.    */
#pragma opt_common_subs off
#pragma opt_propagation off

#pragma opt_propagation reset
#pragma opt_common_subs reset








/* Player index+1 if someone is riding a moving lift/platform.         */
#pragma opt_propagation off

#pragma opt_propagation reset












/* ------------------------------------------------------------------ */
/* damage / death / lifecycle                                          */
/* ------------------------------------------------------------------ */


/*
 * player_dies_80079F44 teardown -- static on Xbox, auto-inlined on GC into
 * kill_player / inactivate_player / abort_player (inlined-shared-helper
 * law; the standalone copy deadstrips).  Stops motion, unhooks the
 * grab proxy, clears got-it entries, and drops the keyring item.
 */
static inline void player_dies_80079F44(s32 i) {
    Player* p = PT(i);
    s32* chest;
    s32 j;
    f32 m[16];

    del_target((void *)p->mat);
    if (gSeeThruAtree[i][0] != NULL) {
        AtreeDelete((anode**)&gSeeThruAtree[i][0]);
    }
    MBTreeSetFlags((void*)gSeeThruObj[i], 1, 0);
    /* restore the see-thru chest proxy to its tree */
    if (gSeeThruItem[i] != NULL && gSeeThruItem[i]->objgrp.node != NULL) {
        MBNodeSetParent((void *)gSeeThruItem[i]->objgrp.node, (void*)gSeeThruItemParent[i]);
        MBTreeSetAlpha((void *)gSeeThruItem[i]->objgrp.node, 0, 1);
        CopyMat3((f32*)gSeeThruSavedNode[i], (f32*)gSeeThruItem[i]->objgrp.node);
        gSeeThruItem[i]->objgrp.node->mat[3][0] = gSeeThruSavedNode[i]->mat[3][0];
        gSeeThruItem[i]->objgrp.node->mat[3][1] = gSeeThruSavedNode[i]->mat[3][1];
        gSeeThruItem[i]->objgrp.node->mat[3][2] = gSeeThruSavedNode[i]->mat[3][2];
    }
    gSeeThruItem[i] = NULL;
    for (j = 0; j < 24; j++) {
        if (got_it[j].player == i) {
            got_it[j].state = 0;
            if (got_it[j].blit1 != NULL) {
                MBRemoveBlit((void *)got_it[j].blit1);
                got_it[j].blit1 = NULL;
            }
            if (got_it[j].blit2 != NULL) {
                MBRemoveBlit((void *)got_it[j].blit2);
                got_it[j].blit2 = NULL;
            }
        }
    }
    if (p->keys > 0 && gCurWorldIdx != 0xD) {
        CopyMat4((void *)gIdentityMatrix, m);
        m[12] = gDefaultPlayerPosition[0];
        m[13] = gDefaultPlayerPosition[1];
        m[14] = gDefaultPlayerPosition[2];
        CopyMat4((void *)p->mat, m);
        if (gBossType < 0) {
            chest = (s32*)PlaceItem(1, 2,
                                    (p->keys == 1) ? "KEY" : "KEYRING",
                                    m);
            if (chest != NULL) {
                chest[0x38] = p->keys;
            }
        }
    }
    p->keys = 0;
    remove_player_geo(i);
    AudioPlayEvt102();
    for (j = 0; j < 11; j++) {
        memset(&p->powerup[j], 0, sizeof(PlayerPowerup));
    }
    p->npowerups = 0;
    p->flags = 0;
}
















/* The live-gameplay block reset of load_player (only ever inlined). */
static inline void ResetPlayerState(s32 i, Player* p) {
    s32 j;
    s32 zero;
    struct {
        f32 pad[1];
        f32 matrix[16];
        f32 pad2[2];
    } scratch;

    zero = 0;
    p->node = NULL;
    p->objgrp_flags = zero;
    load_player_geo(i, (void *)p);
    p->weap_trail_max = 0;
    p->weap_trail_flag = 0;
    for (j = 0; j < 8; j++) {
        p->weap_trail_node[j] = zero;
    }
    p->action = 0;
    p->daction = 0;
    p->pmotion = 0;
    p->powsub = 0.0f;
    p->grab_partner = NULL;
    p->grab_pending = NULL;
    p->anchor_pos[0] = 0.0f;
    p->anchor_pos[1] = gPlyrData[i]->attny;
    p->anchor_pos[2] = 0.0f;
    p->anchor_fwd[0] = 0.0f;
    p->anchor_fwd[1] = gPlyrData[i]->coly;
    p->anchor_fwd[2] = 0.0f;
    p->light_vec[0] = 0.0f;
    p->light_vec[1] = 0.0f;
    p->light_vec[2] = 0.0f;
    p->vel[0] = 0.0f;
    p->vel[1] = 0.0f;
    p->vel[2] = 0.0f;
    p->dpos[0] = 0.0f;
    p->dpos[1] = 0.0f;
    p->dpos[2] = 0.0f;
    p->stuntime = 0.0f;
    p->movetime = 0.0f;
    p->hit_damage = 0.0f;
    p->damagetype = 0;
    p->pdamagetype = 0;
    p->hit_force[0] = 0.0f;
    p->hit_force[1] = 0.0f;
    p->hit_force[2] = 0.0f;
    p->fxhittime = 0.0f;
    p->floor_fx_time = 0.0f;
    p->floor_hi = 256.0f;
    p->floor_lo = 192.0f;
    p->skinfx_timer = 0.0f;
    p->skinfx_on = 0;
    p->col_radius = gPlyrData[i]->width;
    p->col_height = gPlyrData[i]->height * 0.5;
    p->timer_pain = 0;
    p->timer_move = 0;
    p->timer_reflect = 0;
    p->timer_block = 0;
    p->name_timer = 0xF0;
    p->timer_idle1 = 0;
    p->timer_idle2 = 0;
    p->attack_btn_held = 0;
    p->attack_btn_hit = 0;
    p->act_bits = 0;
    p->combo_fade = 0.0f;
    p->melee_yaw = 0.0f;
    p->attack_count = 0;
    p->coll_flags = 0;
    p->bossdamage = 0.0f;
    p->hit_streak = 0;
    p->speed_mul = 1.0f;
    p->turn_mul = 1.0f;
    p->joy_mul = 1.0f;
    p->kb_mul = 1.0f;
    p->start_magic = 0x10;
    p->throw_str = 0;
    p->is_it = 0;
    p->speak_kind = 0;
    p->idle_timer = 0;
    p->weakening_elapsed = 0;
    p->weakening_period = heart_rate[0];
    p->need_food = 0;
    p->come_to_see = p->just_killed;
    p->collision_item = NULL;
    p->num_approaching = 0;
    p->dist_offset = 0.0f;
    p->shop_y = 0;
    p->trans_away = 0;
    p->trans_count = 0;
    p->speech_req = NULL;
    p->combo_cd = 0.0f;
    p->camera_limit = 0;
    p->speak_done = 0;
    p->hourglass_flag = 0;
    p->grab_flags = 0;
    p->hud_flags = 0;
    p->mikey_dropped_flag = 0;
    p->hand_of_death_flag = 0;
    p->health_vamp_flag = 0;
    p->pain_accum = 0.0f;
    p->got_timer = -1.0f;
    p->got_count = 0;
    for (j = 0; j < 5; j++) {
        p->milestone[j] = -1;
    }
    p->atts_damagetype = 0;
    p->shield_flags = 0;
    p->flags = 0;
    p->powerused = 0;
    p->oldpowerused = 0;
    for (j = 0; j < 11; j++) {
        if (PUP_TYPE(p, j) == 9 && (PUP_SPECIALFLAGS(p, j) & 8)) {
            PUP_TIMELEFT(p, j) = 0.0f;
        }
    }
    p->floor_wobj = NULL;
    if ((gGameOptions.skip & 1) == 0 || gGameMode != MG_PLAYER_SELECT) {
        setup_player_display(i);
    }
    if (loaded_world != 0) {
        get_player_pos(i, 1);
        CreateYPRMatrix(scratch.matrix, p->angles);
        CopyMat3((f32*)((u8*)&scratch + sizeof(scratch.pad)), p->mat);
        p->move_yaw = p->angles[1];
        p->floor_base = p->pos[1];
        p->prev_pos[0] = p->pos[0];
        p->prev_pos[1] = p->pos[1];
        p->prev_pos[2] = p->pos[2];
        if ((p->hud_flags & 0x20) == 0) {
            UpdateObjWorldMat((void *)p->mat);
            UpdateObjOffsets(p->mat, p->anchor_fwd, p->anchor_pos);
        }
        ((mbnode*)p->shadow)->mat[3][0] = ((mbnode*)p->node)->mat[3][0];
        ((mbnode*)p->shadow)->mat[3][1] = ((mbnode*)p->node)->mat[3][1];
        ((mbnode*)p->shadow)->mat[3][2] = ((mbnode*)p->node)->mat[3][2];
    }
}

/*
 * Rebuild the player world state after select/level load: cheat-level
 * bump (AllChars), geo load, and the big live-gameplay block reset.
 * Xbox analogue: load_player.
 */
void load_player(s32 i) {
    Player* cp;
    Player* p;

    p = P(i);
    cp = P(i);
    if (gDemoMode != 0 && gCurWorldIdx != 0xD) {
        /* cheat build: force the level stamped on the current level */
        if ((f32)p->level != gCurLevel->plevel) {
            opt_force_player |= 2;
        }
        SetPlayerLevel(cp, gCurLevel->plevel);
    }
    ResetPlayerState(i, p);
}
#pragma pop

/* ===== auto/text_8007A3B8.c ===== */
#pragma push
#pragma exceptions on



s32 saveLoad(s32, s32, s32, void *, s32 *);
s32 InitPreferences(s32, s32);



#pragma optimize_for_size on
s32 PlayerLoadSaveFile(s32 arg0, s32 arg1) {
    Player *p = &gPlayers[arg0];
    s32 ret;
    s32 size = 0x1434;
    s32 i;
    p->sel_file_cursor = arg1;
    do {
        ret = saveLoad(p->sel_card_chan, p->sel_card_slot, p->sel_file_cursor, &p->save, &size);
        if (ret == 0 && !memCardErrorPrompt("Game load failed !!")) {
            break;
        }
    } while (ret == 0);
    if (ret != 0 && InitPreferences(p->sel_card_chan, p->sel_card_slot) != 0) {
        OptionsSetup();
    }
    player_get_from_save((void *)p, -1);
    p->save.saved = 1;
    p->save_backup = p->save;
    for (i = 0; i < 0x100; i++) {
        p->save.help_disp[i] &= 0xF0;
    }
    change_player(arg0, p->character);
    return ret;
}
#pragma pop

/* ===== auto/text_8007A4D4.c ===== */
#pragma push
s32 saveSave(s32, s32, s32, void *, s32);
#pragma push
#pragma optimize_for_size on
s32 PlayerWriteSaveFile(s32 arg0, s32 arg1) {
    u8 *p;
    s32 ret;

    p = (u8 *)((u8 *)gPlayers) + arg0 * 0x335C;
    *(s32 *)(p + 0x3358) = arg1;
    player_store_in_save((void *)p);
    do {
        ret = saveSave(*(s32 *)(p + 0x334C), *(s32 *)(p + 0x3350), *(s32 *)(p + 0x3358), p + 0xA80, 0x1434);
        if (ret == 0 && !memCardErrorPrompt("Game save failed !!")) {
            break;
        }
    } while (ret == 0);
    p[0xA8B] = 1;
    return ret;
}
#pragma pop
#pragma pop

/* ===== auto/text_8007A560.c ===== */
#pragma push
/* Functions from 0x8007A560 to 0x8007A614, found by decomp-toolkit. */

#pragma optimize_for_size on
void PlayersRestoreHealth(void) {
    s32 unused[2];
    f32 f;
    s32 type;
    u8 *p;
    s32 i;

    p = ((u8 *)gPlayers);
    for (i = 0; i < 4; i++) {
        if (*(s32 *)(p + 0xE8) == 8) {
            *(s32 *)(p + 0xE8) = 1;
        }
        type = *(s32 *)(p + 0xC);
        if (type == 2 && *(u32 *)(p + 0xF0) == (*(u32 *)&player_sumner_desc)) {
            f = 100.0 * (*(s32 *)(p + 0x3324) - 1) + 500.0;
            if (f > 9999.0f) {
                f = 9999.0f;
            }
            *(f32 *)(p + 0x1EB4) = f;
        } else {
            *(f32 *)(p + 0x1EB4) = *(f32 *)(p + type * 0x18 + 0xA94);
        }
        p += 0x335C;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007A614.c ===== */
#pragma push
#pragma exceptions on

typedef struct PlayerSaveRaw {
    u8 data[0x1434];
} PlayerSaveRaw;

typedef struct PlayerRestoreStateView {
    u8 pad0[0xC];
    s32 character;
    u8 pad10[0xE0];
    u32 hidden_code;
    u8 padF4[0xA80 - 0xF4];
    PlayerSaveRaw save;
    f32 health;
    u8 pad1EB8[0x1ECC - 0x1EB8];
    PlayerSaveRaw save_backup;
    u8 pad3300[0x3324 - (0x1ECC + 0x1434)];
    s32 level;
    u8 pad3328[0x335C - 0x3328];
} PlayerRestoreStateView;


void PlayerRestoreState(s32 arg0) {
    PlayerRestoreStateView *p = ((PlayerRestoreStateView *)gPlayers + (arg0));
    f32 f;

    if (p->character == 2 && p->hidden_code == (*(u32 *)&player_sumner_desc)) {
        f = 100.0 * (p->level - 1) + 500.0;
        if (f > 9999.0f) {
            f = 9999.0f;
        }
        p->health = f;
        return;
    }
    p->save = p->save_backup;
    player_get_from_save((void *)p, -1);
}
#pragma pop

/* ===== auto/text_8007A6DC.c ===== */
#pragma push
#pragma exceptions on


typedef struct PlayerSaveStateView {
    u8 pad0[0xC];
    s32 character;
    u8 pad10[0xE0];
    u32 hidden_code;
    u8 padF4[0xA80 - 0xF4];
    PlayerSaveRaw save;
    u8 pad1EB4[0x1ECC - 0x1EB4];
    PlayerSaveRaw save_backup;
    u8 pad3300[0x335C - (0x1ECC + 0x1434)];
} PlayerSaveStateView;

#pragma optimize_for_size on
void PlayerSaveState(s32 arg0, s32 arg1) {
    PlayerSaveStateView *p = ((PlayerSaveStateView *)gPlayers + (arg0));

    if (p->character == 2 && p->hidden_code == (*(u32 *)&player_sumner_desc)) {
        return;
    }
    player_store_in_save((void *)p);
    if (arg1 != 0 && !(gCurWorldIdx == 5 && gCurLevelIdx == 1) && !(gCurWorldIdx == 6 && gCurLevelIdx == 1)) {
        p->save_backup = p->save;
    }
    p->save.data[0xB] = 0;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007A7A4.c ===== */
#pragma push
typedef struct {
    u8 pad0[0x8];
    s16 last_alttype;
    s8 last_color;
    u8 padB[0x5];
    PlayerSaveAttributes atts[16];
    u8 pad190[0x1C0];
    PlayerCharSave stuff[16];
    u8 pad1250[0xE0];
    u8 controls[4];
    u8 pad1334[0x100];
} PlayerSaveLoadView;
typedef struct PlayerGetFromSaveView {
    s32 index;
    s32 class_id;
    s32 char_type;
    s32 character;
    u8 pad10[0xE0];
    u32 hidden_code;
    f32 att_fight;
    f32 att_armor;
    f32 att_magic;
    f32 att_speed;
    u8 pad104[0x18];
    s32 atts_damagetype;
    s32 shield_flags;
    s32 flags;
    u8 pad128[0x8];
    u8 powerup[11][0x10];
    u8 pad1E0[0xC];
    s32 npowerups;
    u8 pad1F0[0x890];
    PlayerSaveLoadView save;
    f32 health;
    s32 keys;
    s32 numpotions;
    s32 exp;
    s32 gold;
    u16 runes;
    u16 shards;
    PlayerSaveLoadView save_backup;
    u8 pad3300[0x24];
    s32 level;
    u8 pad3328[0x34];
} PlayerGetFromSaveView;

#pragma optimize_for_size on
static inline s32 fn_8007A7A4_GetLevel(s32 xp) {
    s32 lvl;

    for (lvl = 99; lvl > 0; lvl--) {
        if (xp >= LevelToExp(lvl)) {
            return lvl;
        }
    }
    return 1;
}

static inline f32 fn_8007A7A4_Min(f32 a, f32 b) {
    if (a > b) {
        a = b;
    }
    return a;
}

static inline f32 fn_8007A7A4_LevelScale(s32 lvl) {
    s32 n = lvl - 1;
    f32 f;

    f = 100.0 * n + 500.0;
    if (f > 9999.0f) {
        f = 9999.0f;
    }
    return f;
}

static inline void fn_8007A7A4_LoadClass(PlayerGetFromSaveView *p, s32 cls) {
    check_player_atts((void *)p);
    p->exp = p->save.atts[cls].exp;
    p->level = fn_8007A7A4_GetLevel(p->exp);
    p->health = p->save.atts[cls].health;
}

static inline void fn_8007A7A4_MaxOut(PlayerGetFromSaveView *p) {
    s32 i;
    f32 f;

    p->save_backup = p->save;
    p->class_id = 0;
    f = 999.0f;
    p->att_fight = f;
    p->att_armor = f;
    p->att_magic = f;
    p->att_speed = f;
    check_player_atts((void *)p);
    p->level = 99;
    p->exp = 0x54218;
    p->health = fn_8007A7A4_LevelScale(p->level);
    p->gold = 5000;
    p->numpotions = 9;
    p->keys = 9;
    p->runes = 0x7FE;
    p->shards = 0x1FFF;
    for (i = 0; i < 11; i++) {
        memset(p->powerup[i], 0, 0x10);
    }
    p->npowerups = 0;
    p->flags = 0;
}

void player_get_from_save(PlayerGetFromSaveView *p, s32 arg1) {
    s32 idx;

    idx = p->index;
    if (p->character == 2 && p->hidden_code == (*(u32 *)&player_sumner_desc)) {
        fn_8007A7A4_MaxOut(p);
        return;
    }
    if (arg1 < 0) {
        arg1 = p->save.last_alttype;
    }
    p->character = arg1;
    p->class_id = p->save.last_color;
    fn_8007A7A4_LoadClass(p, p->character);
    p->gold = p->save.stuff[arg1].gold;
    p->numpotions = p->save.stuff[arg1].potions;
    p->keys = p->save.stuff[arg1].keys;
    p->runes = p->save.stuff[arg1].rune_stones;
    p->shards = p->save.stuff[arg1].rune_stones2;
    if (0.0f == p->save.atts[arg1].health) {
        clear_player(p->index, 0);
    }
    p->character = arg1;
    p->char_type = arg1;
    if (p->char_type >= 8) {
        p->char_type -= 8;
    }
    PlayerUpdateAtts((void *)p, arg1, 0);
    memcpy(p->powerup, p->save.stuff[arg1].powerups, 0xB0);
    p->npowerups = p->save.stuff[arg1].npowerups;
    p->atts_damagetype = 0;
    p->shield_flags = 0;
    p->flags = 0;
    PlayerControl[idx].scheme = p->save.controls[0];
    PlayerControl[idx].rumble = p->save.controls[1];
    PlayerControl[idx].autoattack = p->save.controls[2];
    PlayerControl[idx].autoaim = p->save.controls[3];
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007AA4C.c ===== */
#pragma push
#pragma exceptions on



typedef struct PlayerSaveStoreView {
    /* 0x0000 */ s32 name_w0;
    /* 0x0004 */ s32 name_w1;
    /* 0x0008 */ s16 last_alttype;
    /* 0x000A */ s8 last_color;
    /* 0x000C */ s16 class_unlock;
    /* 0x000E */ u16 leveltot;
    /* 0x0010 */ PlayerSaveAttributes atts[16];
    /* 0x0190 */ u8 pad_0x190[0x1C0];
    /* 0x0350 */ PlayerCharSave stuff[16];
    /* 0x1250 */ u8 pad_0x1250[0xE0];
    /* 0x1330 */ u8 controls[4];
    /* 0x1334 */ u8 pad_0x1334[0x100];
} PlayerSaveStoreView; /* size 0x1434 */

typedef struct PlayerStoreInSaveView {
    /* 0x0000 */ s32 index;
    /* 0x0004 */ s32 class_id;
    /* 0x0008 */ s32 char_type;
    /* 0x000C */ s32 character;
    /* 0x0010 */ u8 pad_0x10[0xE0];
    /* 0x00F0 */ u32 hidden_code;
    /* 0x00F4 */ u8 pad_0xF4[0x3C];
    /* 0x0130 */ u8 powerup[0xB0];
    /* 0x01E0 */ u8 pad_0x1E0[0xC];
    /* 0x01EC */ s32 npowerups;
    /* 0x01F0 */ u8 pad_0x1F0[0x890];
    /* 0x0A80 */ PlayerSaveStoreView save;
    /* 0x1EB4 */ f32 health;
    /* 0x1EB8 */ s32 keys;
    /* 0x1EBC */ s32 numpotions;
    /* 0x1EC0 */ s32 exp;
    /* 0x1EC4 */ s32 gold;
    /* 0x1EC8 */ u16 runes;
    /* 0x1ECA */ u16 shards;
    /* 0x1ECC */ PlayerSaveStoreView save_backup;
} PlayerStoreInSaveView;

static inline s32 fn_8007AA4C_ExpForLevel(s32 level) {
    s32 exp;

    if (level <= 60) {
        exp = (level - 1) * (level * 30 + 1000);
    } else {
        exp = 165200;
        exp += (level - 60) * 4600;
    }
    return exp;
}

static inline s32 fn_8007AA4C_LevelForExp(s32 exp) {
    s32 level;

    for (level = 99; level > 0; level--) {
        if (exp >= fn_8007AA4C_ExpForLevel(level)) {
            return level;
        }
    }
    return 1;
}

#pragma optimize_for_size on
void player_store_in_save(PlayerStoreInSaveView *p) {
    s32 type = p->character;
    s32 total = 0;
    s32 idx = p->index;
    s32 i;
    s32 cur;

    if (type == 2 && p->hidden_code == (*(u32 *)&player_sumner_desc)) {
        p->save = p->save_backup;
        p->hidden_code = 0;
        player_get_from_save((void *)p, -1);
        p->hidden_code = (s32)(*(u32 *)&player_sumner_desc);
    }

    cur = p->character;
    p->save.atts[cur].exp = p->exp;
    p->save.atts[cur].health = p->health;
    p->save.stuff[type].gold = p->gold;
    p->save.stuff[type].potions = p->numpotions;
    p->save.stuff[type].keys = p->keys;
    p->save.stuff[type].rune_stones |= p->runes;
    p->save.stuff[type].rune_stones2 |= p->shards;
    p->save.last_alttype = p->character;
    p->save.last_color = p->class_id;

    for (i = 0; i < 16; i++) {
        total += fn_8007AA4C_LevelForExp(p->save.atts[i].exp);
    }
    p->save.leveltot = total;

    memcpy(p->save.stuff[type].powerups, p->powerup, 0xB0);
    p->save.stuff[type].npowerups = p->npowerups;
    p->save.controls[0] = PlayerControl[idx].scheme;
    p->save.controls[1] = PlayerControl[idx].rumble;
    p->save.controls[2] = PlayerControl[idx].autoattack;
    p->save.controls[3] = PlayerControl[idx].autoaim;

    if (p->character == 2 && p->hidden_code == (*(u32 *)&player_sumner_desc)) {
        player_get_from_save((void *)p, -1);
    }
}
#pragma pop

/* ===== auto/text_8007AC58.c ===== */
#pragma push
/* Functions from 0x8007AC58 to 0x8007ACC8, found by decomp-toolkit. */



void player_save_controls(s32 arg0) {
    Player *p = ((Player *)gPlayers + (arg0));
    p->save.control_scheme = PlayerControl[arg0].scheme;
    p->save.control_rumble = PlayerControl[arg0].rumble;
    p->save.control_autoattack = PlayerControl[arg0].autoattack;
    p->save.control_autoaim = PlayerControl[arg0].autoaim;
    p->save_backup.control_scheme = PlayerControl[arg0].scheme;
    p->save_backup.control_rumble = PlayerControl[arg0].rumble;
    p->save_backup.control_autoattack = PlayerControl[arg0].autoattack;
    p->save_backup.control_autoaim = PlayerControl[arg0].autoaim;
}
#pragma pop

/* ===== auto/text_8007ACC8.c ===== */
#pragma push
#pragma exceptions on
typedef struct StatRange {
    f32 min;
    f32 max;
} StatRange;

typedef struct PlayerAttsView {
    s32 index;
    u8 pad4[4];
    s32 char_type;
    s32 character;
    u8 pad10[0xE0];
    u32 hidden_code;
    f32 att_fight;
    f32 att_armor;
    f32 att_magic;
    f32 att_speed;
    f32 stat_damage;
    f32 stat_armor;
    f32 magic_power;
    f32 light_range;
    f32 stat_missile_dmg;
    f32 stat_missile_spd;
} PlayerAttsView;


static inline f32 fn_8007ACC8_Lerp(StatRange *r, f32 t) {
    f32 v = 0.001 * t * (r->max - r->min) + r->min;
    return v;
}

void check_player_atts(PlayerAttsView *p) {
    s32 type;

    LoadPlyrData(p->index, p->character, 0);
    type = p->character;
    if (type != 2 || p->hidden_code != (*(u32 *)&player_sumner_desc)) {
        PlayerUpdateAtts((void *)p, type, 0);
    }
    p->stat_damage = fn_8007ACC8_Lerp(((StatRange *)&(*(StatRange *)&stat_damage_range)), p->att_fight);
    p->stat_armor = fn_8007ACC8_Lerp(((StatRange *)&(*(StatRange *)&stat_armor_range)), p->att_armor);
    p->magic_power = fn_8007ACC8_Lerp(((StatRange *)&(*(StatRange *)&stat_magic_range)), p->att_magic);
    p->light_range = fn_8007ACC8_Lerp(((StatRange *)&(*(StatRange *)&stat_speed_range)), p->att_speed);
    if (p->char_type == 2 || p->char_type == 6) {
        p->stat_missile_dmg = fn_8007ACC8_Lerp(((StatRange *)&(*(StatRange *)&stat_missile_damage_range)), p->att_magic);
        p->stat_missile_spd = fn_8007ACC8_Lerp(((StatRange *)&(*(StatRange *)&stat_missile_speed_range)), p->att_magic);
    } else {
        p->stat_missile_dmg = fn_8007ACC8_Lerp(((StatRange *)&(*(StatRange *)&stat_missile_damage_range)), p->att_fight);
        p->stat_missile_spd = fn_8007ACC8_Lerp(((StatRange *)&(*(StatRange *)&stat_missile_speed_range)), p->att_fight);
    }
}
#pragma pop

/* ===== auto/text_8007AE68.c ===== */
#pragma push
#pragma push
#pragma optimize_for_size on
void set_player_default_atts(s32 *arg0) {
    s32 i;
    s32 p0;
    s32 pc;
    f32 zero;
    f32 *e;

    zero = 0.0f;
    p0 = arg0[0];
    pc = arg0[3];
    for (i = 0; i < 16; i++) {
        LoadPlyrData(p0, i, 0);
        e = (f32 *)((u8 *)arg0 + i * 0x18);
        e[0xa98 / 4] = zero;
        e[0xa9c / 4] = zero;
        e[0xaa0 / 4] = zero;
        e[0xaa4 / 4] = zero;
    }
    PlayerUpdateAtts((void *)arg0, pc, 0);
}
#pragma pop
#pragma pop

/* ===== auto/text_8007AEF0.c ===== */
#pragma push
#define F(p, o, t) (*(t *)((u8 *)(p) + (o)))
extern void InitPlayerMissiles(void *);
typedef struct PlayerGeoView {
    u8 pad0[4];
    s32 class_id;
    s32 char_type;
    s32 character;
    u8 pad10[0x74 - 0x10];
    u32 node;
    s32 objgrp_flags;
    u32 atree_root;
    u8 pad80[0xF0 - 0x80];
    u32 hidden_code;
    u8 padF4[0x210 - 0xF4];
    u8 actionlist[0x6C0 - 0x210];
    u8 prefix[8];
    u32 shadow, lhand, hand_node, weapon_node, glow, grab_node, weaphold_node, weaphold_tree_root;
    u8 pad6E8[0x72C - 0x6E8];
    s32 pup_object, shield_object, wand_object, death_effect, cloak, marker_object, dmgdbgnode, familiar;
    u8 pad74C[0x790 - 0x74C];
    s32 special_anim_root;
    u8 pad794[0x7F4 - 0x794];
    s32 geo_handle, texmod_id;
    f32 ambientadd;
    u8 pad800[0x968 - 0x800];
    s32 gem_object, mikey_obj_atree;
    u8 pad970[0xA14 - 0x970];
    s32 mikey_objgrp_node;
    u8 padA18[4];
    s16 mikey_dropped_flag, hand_of_death_flag, health_vamp_flag;
    u8 padA22[0x3324 - 0xA22];
    s32 level;
} PlayerGeoView;
// Stand-in for tb_info: the code reaches it as a file static.
// Stand-in for lbl_80113AE0 (strings), also reached as a file static.

static inline void Lower7AEF0(char *s) {
    while (*s != 0) {
        s8 c = toupper(*s);
        *s = c;
        s++;
    }
}
#pragma optimize_for_size on

#pragma optimize_for_size on
#pragma exceptions on
void load_player_geo(s32 arg0, PlayerGeoView *o)
{
  s32 a;
  char *s;
  s32 *p;
  s32 i;
  s32 b;
  char buf[0x10];
  PlayerGeoView *new_var;
  u8 pad[0xC];
  if (o->node != 0)
  {
    FatalError("PLAYER OBJ NODE EXISTS BEFORE LOAD_PLAYER", 0x800000);
  }
  if (hidden_chars_allowed > 0)
  {
    set_hidden_player((void *)o);
  }
  if (o->hidden_code != 0)
  {
    o->geo_handle = load_player_model(arg0, (s32 *)o, arg0, o->hidden_code);
  }
  else
    if ((((o->character != player_model_slots[arg0].cur_class) || (o->class_id != player_model_slots[arg0].cur_pad)) || (player_model_slots[arg0].cur_override != 0)) || ((o->level / 10) != player_model_slots[arg0].cur_tier))
  {
    o->geo_handle = load_player_model(arg0, (s32 *)o, -1, 0);
  }
  else
  {
    o->geo_handle = (s32)player_model_slots[arg0].arena;
  }
  a = o->class_id;
  LoadPlyrData(arg0, o->character, 0);
  if (sWeaponsBuf != 0)
  {
    InitPlayerMissiles(o);
  }
  b = o->character;
  if (o->hidden_code != 0)
  {
    strcpy(buf, (char *)o->hidden_code);
    for (s = buf; (*s) != 0; s++)
    {
      *s = (s8) toupper(*s);
    }

  }
  else
  {
    strcpy(buf, player_color_uc[a]);
  }
  sprintf(tbuf, "%s_%s", player_desc_uc[b], buf);
  strncpy((char *)o->prefix, tbuf, 8);
  o->node = (u32)MBNewNode(player_root_node, (f32 *)gIdentityMatrix, 1);
  o->objgrp_flags = 0;
  new_var = o;
  new_var->atree_root = (u32)AtreeListInit(player_model_slots[arg0].model_buf, player_desc_uc[new_var->char_type], &new_var->atree_root, tbuf, 0x800);
  if (o->atree_root == 0)
  {
    FatalErrorf("Player Atree %s not found", player_desc_uc[new_var->char_type]);
  }
  MBNodeSetParent((void *)*((s32 *) o->atree_root), (void *)new_var->node);
  InitActions(&new_var->atree_root, new_var->actionlist, (s32)p_actnames);
  if ((((gGameMode != 0x4012) && (gGameMode != 0x400d)) && (gGameMode != 0x400f)) && (gGameMode != 0x4016))
  {
    LoadPlyrData(arg0, new_var->character, 1);
  }
  new_var->dmgdbgnode = 0;
  sprintf(tbuf, "%s%s", new_var->prefix, player_rhand[b]);
  i = MBOX_ReallyFindObject(tbuf, o->geo_handle, new_var->geo_handle, 1);
  p = AtreeFindMbidxNode((void *)new_var->atree_root, i);
  if (p != 0)
  {
    new_var->hand_node = *p;
  }
  else
  {
    o->hand_node = 0;
  }
  sprintf(tbuf, "%s%s", o->prefix, player_lhand[b]);
  p = AtreeFindMbidxNode((void *)o->atree_root, MBOX_ReallyFindObject(tbuf, new_var->geo_handle, o->geo_handle, 1));
  if (p != 0)
  {
    o->lhand = *p;
  }
  else
  {
    new_var->lhand = 0;
  }
  sprintf(tbuf, "%sCFGLOW", o->prefix);
  i = MBOX_ReallyFindObject(tbuf, o->geo_handle, new_var->geo_handle, -1);
  p = (i < 0) ? (0) : (AtreeFindMbidxNode((void *)new_var->atree_root, i));
  if (p)
  {
    new_var->glow = *p;
    MBTreeSetFlags((void *)*p, 0x800810, 0);
  }
  else
  {
    o->glow = 0;
  }
  sprintf(tbuf, "%sHEAD", o->prefix);
  p = AtreeFindMbidxNode((void *)o->atree_root, MBOX_ReallyFindObject(tbuf, new_var->geo_handle, new_var->geo_handle, 1));
  if (p != 0)
  {
    new_var->weapon_node = *p;
  }
  else
  {
    o->weapon_node = 0;
  }
  sprintf(tbuf, "%sDUMMY", new_var->prefix);
  p = AtreeFindMbidxNode((void *)o->atree_root, MBOX_ReallyFindObject(tbuf, o->geo_handle, o->geo_handle, 1));
  if (p != 0)
  {
    new_var->grab_node = *p;
  }
  else
  {
    new_var->grab_node = 0;
  }
  if (sWeaponsBuf != 0)
  {
    s32 v = o->level;
    s32 k;
    s32 m;
    if (v >= 0x32)
    {
      k = 2;
    }
    else
      if (v >= 10)
    {
      k = 1;
    }
    else
    {
      k = 0;
    }
    m = new_var->character;
    if (((player_multiple_models[m] != 0) || (m >= 8)) || (new_var->hidden_code != 0))
    {
      sprintf(tbuf, "WEAP_HOLD");
    }
    else
    {
      sprintf(tbuf, "WEAP_%s_HD%d", player_color_uc[a], k + 1);
    }
    new_var->weaphold_node = (u32)MBNewObject(MBOX_ReallyFindObject(tbuf, o->geo_handle, new_var->geo_handle, 1), 0, (void *)new_var->hand_node, 0x810);
    new_var->texmod_id = -1;
    if (o->char_type == 7)
    {
      *((u32 *) (((u8 *) new_var->weaphold_node) + 0x60)) |= 0x4000000;
      new_var->texmod_id = AddSpecialTexmod(new_var->geo_handle, "BOMB", (char *)player_model_slots[arg0].sfx_arena, "BOMB00", 5, 1);
    }
  }
  new_var->shield_object = 0;
  o->pup_object = 0;
  new_var->wand_object = 0;
  new_var->familiar = 0;
  o->special_anim_root = 0;
  new_var->weaphold_tree_root = 0;
  o->cloak = 0;
  o->death_effect = -1;
  o->marker_object = 0;
  o->gem_object = 0;
  new_var->health_vamp_flag = 0;
  new_var->mikey_dropped_flag = 0;
  o->hand_of_death_flag = 0;
  o->mikey_obj_atree = 0;
  new_var->mikey_objgrp_node = 0;
  o->shadow = (u32)MBNewObject(MBOX_ReallyFindObject("SHADOWL1", new_var->geo_handle, o->geo_handle, 1), (f32 *)gIdentityMatrix, 0, 0x880);
  *((s16 *) (((u8 *) new_var->shadow) + 0x68)) = -0x24;
  new_var->ambientadd = 0.0f;
  if (new_var->hand_node != 0)
  {
    MBPsysSetDebugNode((void *)new_var->hand_node, 0);
  }
  else
    if (o->lhand != 0)
  {
    MBPsysSetDebugNode((void *)o->lhand, 0);
  }
  else
    if (new_var->weapon_node != 0)
  {
    MBPsysSetDebugNode((void *)new_var->weapon_node, 0);
  }
  MBTreeSetFlags((void *)o->node, 2, 0);
  if (o->shadow != 0)
  {
    if ((gCurWorldIdx == 0xc) && (gCurLevelIdx == 8))
    {
      MBTreeSetFlags((void *)new_var->shadow, 2, 1);
    }
    else
    {
      MBTreeSetFlags((void *)o->shadow, 2, 0);
    }
  }
}
#pragma pop

/* ===== auto/text_8007B558.c ===== */
#pragma push



typedef struct {
    u16 rune_near;
    u8 pad2[0x10 - 0x2];
    s16 completion1[3];
    s16 completion2[16];
    u8 pad36[0xF0 - 0x36];
} PlayerCharSaveTailView;

typedef struct PlayerHiddenView {
    u8 pad0[0x4];
    s32 class_id;
    s32 char_type;
    s32 character;
    u8 pad10[0xF0 - 0x10];
    char *hidden_code;
    u8 padF4[0x124 - 0xF4];
    s32 flags;
    u8 pad128[0xA80 - 0x128];
    char name[0xDD8 - 0xA80];
    PlayerCharSaveTailView slots[15];
    u8 pad_1BE8[0x1CD0 - 0x1BE8];
    u8 save_waves[16][14];
    u8 pad1DB0[0x1EB8 - 0x1DB0];
    s32 keys;
    s32 numpotions;
    s32 exp;
    s32 gold;
    u16 runes;
    u16 shards;
} PlayerHiddenView;

s32 any_level(u32);
s32 any(u32);
void ControlsUpdate(void);
void ReadControls(void);

static inline BOOL fn_8007B558_ask(char *msg) {
    char *opts[2];
    opts[0] = (char *)opt_yes;
    opts[1] = (char *)opt_no;
    return saveMenuPrompt(msg, opts, 2) == 0 ? TRUE : FALSE;
}

#pragma optimize_for_size on
#pragma opt_propagation off
#pragma readonly_strings on
s32 set_hidden_player(PlayerHiddenView *p) {
    char *ok[1];
    u32 mask;
    s32 forced;
    s32 idx;
    s32 i;
    s32 j;
    s16 m;

    mask = 0;
    forced = FALSE;
    idx = -1;
    if (strncmp(p->name, "DBRNKR", 6) == 0) {
        forced = TRUE;
        idx = 16;
    }
    if ((strncmp(p->name, "MNTHRX", 6) == 0 || strncmp(p->name, "ARIENT", 6) == 0 ||
         strncmp(p->name, "AAAAAA", 6) == 0) &&
        any_level(0x100000) && any_level(0x400000)) {
        ok[0] = opt_ok;
        if (fn_8007B558_ask("Access?")) {
            forced = TRUE;
        } else {
            forced = FALSE;
        }
        if (forced) {
            if (fn_8007B558_ask("Fly?")) {
                ((s32 *)&gGameOptions)[6] = 1;
            }
            if (fn_8007B558_ask("Unlimited?")) {
                ((s32 *)&gGameOptions)[1] = 3;
            }
            if (fn_8007B558_ask("NoDamage?")) {
                ((s32 *)&gGameOptions)[0] = 1;
            }
            if (fn_8007B558_ask("Shards?")) {
                p->runes = 0xFFFF;
            }
            if (fn_8007B558_ask("Runes?")) {
                p->shards = 0xFFFF;
            }
            if (fn_8007B558_ask("Cheats?")) {
                mask = -1;
            }
            if (fn_8007B558_ask("Select a character ?")) {
                while (!any(0x80000000)) {
                    if (any(0x40000000)) {
                        idx++;
                        if (idx >= 0 && idx < 27U) {
                            saveMenuPrompt(Hidden[idx].name, ok, 1);
                        }
                        if (idx >= 27U) {
                            idx = (u8)rand() % 27U;
                            saveMenuPrompt("Rand !!", ok, 1);
                            break;
                        }
                    }
                    ControlsUpdate();
                    ReadControls();
                }
            }
            if (fn_8007B558_ask("Worlds ?")) {
                for (i = 0; i < 16; i++) {
                    for (j = 0; j < 14; j++) {
                        p->save_waves[p->character][j] = 0xFF;
                    }
                    for (j = 0; j < 16; j++) {
                        p->slots[i].completion2[j] = -1;
                    }
                    m = -1;
                    p->slots[p->character].rune_near = 0xFFFF;
                    for (j = 0; j < 3; j++) {
                        p->slots[p->character].completion1[j] = m & 0xFFFFFFFFFFFFFFFFu;
                    }
                }
            }
            saveMenuPrompt("Mike and Bob say,\nThank You for Playing!!", ok, 1);
        }
    }
    if (any_level(0x100000) && any_level(0x400000)) {
        if (strncmp(p->name, "ADMBLY", 6) == 0) {
            forced = TRUE;
            idx = (u8)rand() % 27U;
            mask = rand();
        }
        if (strncmp(p->name, "ZANZI", 6) == 0) {
            forced = TRUE;
            idx = 5;
            mask = rand();
        }
        if (strncmp(p->name, "NICO", 6) == 0) {
            forced = TRUE;
            idx = 1;
            mask = rand();
            if (fn_8007B558_ask("Fly?")) {
                ((s32 *)&gGameOptions)[6] = 1;
            }
            if (fn_8007B558_ask("Unlimited?")) {
                ((s32 *)&gGameOptions)[1] = 3;
            }
            if (fn_8007B558_ask("NoDamage?")) {
                ((s32 *)&gGameOptions)[0] = 1;
            }
            if (fn_8007B558_ask("Shards?")) {
                p->runes = 0xFFFF;
            }
            if (fn_8007B558_ask("Runes?")) {
                p->shards = 0xFFFF;
            }
            if (fn_8007B558_ask("Cheats?")) {
                mask = -1;
            }
            for (i = 0; i < 16; i++) {
                for (j = 0; j < 14; j++) {
                    p->save_waves[p->character][j] = 0xFF;
                }
                for (j = 0; j < 16; j++) {
                    p->slots[i].completion2[j] = -1;
                }
                for (j = 0; j < 3; j++) {
                    p->slots[p->character].completion1[j] = -1;
                }
                p->slots[p->character].rune_near = 0xFFFF;
            }
        }
        if (strncmp(p->name, "SAHARA", 6) == 0) {
            forced = TRUE;
            idx = 23;
            mask = rand();
        }
    }
    if (p->hidden_code != NULL) {
        if (p->hidden_code == player_sumner_desc) {
            p->char_type = 2;
            p->character = 2;
            return 0;
        }
        return 1;
    }
    for (i = 0; i < 27U; i++) {
        if ((strncmp(p->name, Hidden[i].name, 6) == 0 &&
             (Hidden[i].disable == 0 || hidden_chars_allowed > 1)) ||
            (forced && idx == i)) {
            p->class_id = Hidden[i].color;
            p->character = Hidden[i].type;
            p->hidden_code = Hidden[i].dir;
            return 1;
        }
    }
    for (i = 0; i < 27U; i++) {
        if (strncmp(p->name, Cheats[i].name, 6) == 0 || (mask & (1 << i))) {
            switch (Cheats[i].type) {
            case 1:
                p->gold = Cheats[i].add;
                break;
            case 2:
                p->keys = Cheats[i].add;
                break;
            case 4:
                p->numpotions = Cheats[i].add;
                break;
            case 3:
            default:
                PlayerAddPowerup((void *)p, Cheats[i].type, Cheats[i].flags, Cheats[i].add, (-1.0f));
                if (Cheats[i].type == 9) {
                    p->flags |= Cheats[i].flags;
                }
                break;
            }
        }
    }
    return 0;
}
#pragma pop

/* ===== auto/text_8007BEC8.c ===== */
#pragma push
#pragma exceptions on


static inline void fn_8007BEC8_sync(PlayerModelSlot *e) {
    InitTexMods(e->model_buf, (u32)e->arena);
    InitTexMods(e->anim_buf, (u32)e->arena);
    InitTexMods(e->sfx_buf, (u32)e->sfx_arena);
}
static inline s32 fn_8007BEC8_type(s32 i) {
    return gPlayers[i].class_id;
}
#pragma optimize_for_size on
s32 load_player_model(s32 arg0, s32 *arg1, s32 arg2, s32 arg3) {
    s32 h;
    s32 type;
    s32 idx;
    s32 v;
    s32 ret;
    type = fn_8007BEC8_type(arg0);
    ret = load_player_model_sub(arg0, (Player *)arg1, type, arg3, &player_model_slots[arg0]);
    v = arg1[3];
    idx = v;
    if (v >= 8) {
        idx -= 8;
    }
    if (type < 0 || type >= 4) {
        type = arg0;
    }
    sprintf(tbuf, "players/%s/sfx%s", player_desc[idx], player_color[type]);
    h = MBOX_LoadModelFixed(tbuf, player_model_slots[arg0].sfx_max, 0, 0, (u32)player_model_slots[arg0].sfx_arena);
    player_model_slots[arg0].sfx_arena = (void *)h;
    MLMReadFile(tbuf, "anim", player_model_slots[arg0].sfx_buf_max, player_model_slots[arg0].sfx_buf);
    player_model_slots[arg0].sfx_remap = SetupAtreeList(player_model_slots[arg0].sfx_buf, h, player_model_slots[arg0].sfx_remap);
    fn_8007BEC8_sync(&player_model_slots[arg0]);
    return ret;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007C008.c ===== */
#pragma push





static inline void fn_8007C008_load(char *buf, s32 n, char **res, s32 *anim, s32 h) {
    if (n > 0) {
        MLMReadFile(buf, "anim", n, *res);
    } else {
        *res = AllocFile(buf, "anim");
    }
    *anim = SetupAtreeList(*res, h, *anim);
}
#pragma optimize_for_size on
s32 load_player_model_sub(s32 arg0, Player *p, s32 type, u32 arg3, PlayerModelSlot *e) {
    s32 h;
    s32 d;
    s32 a;
    s32 c;

    a = p->character;
    c = p->level / 10;
    type = gPlayers[arg0].class_id;
    d = a;
    if (a >= 8) {
        d -= 8;
    }
    if (arg3 != 0) {
        sprintf(tbuf, "players/%s/%s", player_desc[a], arg3);
    } else if (player_multiple_models[a] != 0) {
        sprintf(tbuf, "players/%s/%s%d0", player_desc[a], player_color[type], c);
    } else {
        sprintf(tbuf, "players/%s/%s", player_desc[a], player_color[type]);
    }
    h = MBOX_LoadModelFixed(tbuf, e->model_max, 0, 0, (u32)e->arena);
    fn_8007C008_load(tbuf, e->anim_max, &e->anim_buf, &e->anim_remap2, h);
    e->arena = (void *)h;
    e->cur_class = a;
    e->cur_pad = type;
    e->cur_tier = c;
    e->cur_override = arg3;
    sprintf(tbuf, "players/%s/anim", player_desc[d]);
    fn_8007C008_load(tbuf, e->model_buf_max, &e->model_buf, &e->anim_remap, h);
    return h;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007C1D8.c ===== */
#pragma push
void SetupPlayerTexMods(s32 arg0) {
    if (player_model_slots[arg0].cur_class >= 0) {
        DoTexMods(player_model_slots[arg0].model_buf);
        DoTexMods(player_model_slots[arg0].anim_buf);
        DoTexMods(player_model_slots[arg0].sfx_buf);
    }
}
#pragma pop

/* ===== auto/text_8007C230.c ===== */
#pragma push
#pragma optimize_for_size on
void DoPlayerTexMods(s32 arg0) {
    if (player_model_slots[arg0].cur_class >= 0) {
        InitTexMods(player_model_slots[arg0].model_buf, (u32)player_model_slots[arg0].arena);
        InitTexMods(player_model_slots[arg0].anim_buf, (u32)player_model_slots[arg0].arena);
        InitTexMods(player_model_slots[arg0].sfx_buf, (u32)player_model_slots[arg0].sfx_arena);
    }
}
#pragma pop

/* ===== auto/text_8007C298.c ===== */
#pragma push

#pragma optimize_for_size on
#pragma exceptions on


static inline void ClearEntries8007C298(void) {
    GotIt *p = ((GotIt *)got_it);
    s32 i;

    for (i = 0; i < 24; i++, p++) {
        p->state = 0;
        if (p->blit2 != NULL) {
            MBRemoveBlit((void *)p->blit2);
            p->blit2 = NULL;
        }
        if (p->blit1 != NULL) {
            MBRemoveBlit((void *)p->blit1);
            p->blit1 = NULL;
        }
    }
}

static void create_player_blits(s32 i);
extern s32 SandglassBlit[];
void init_players(void) {
    s32 i;

    it_player = -1;
    it_blit = 0;
    for (i = 0; i < 4; i++) {
        create_player_blits(i);
    }
    for (i = 0; i < 4; i++) {
        SandglassBlit[i] = 0;
    }
    for (i = 0; i < 2; i++) {
        ThermBlit[i] = 0;
    }
    player_root_node = MBNewNode(gSceneRoot, (f32 *)gIdentityMatrix, 1);
    ClearEntries8007C298();
    welcome_timer = 0;
    player_windows_on = 0;
    key_blit_idx = (s32)MBOX_FindTexture("KEY_ICON", 0);
    for (i = 0; i < 5; i++) {
        potion_blit_idx[i] = MBOX_FindTexture(potionicon_tab[i], 0);
    }
}
#pragma pop

/* ===== auto/text_8007C3FC.c ===== */
#pragma push
#pragma opt_common_subs reset


/* WriteName_8007C3FC is also a local helper in the Xbox/PS2 builds. The GC caller
 * places its eight-character buffer after the four-float screen vector.
 * MBWorldToScreen writes all four components, not only displayed X/Y. */
static inline void WriteName_8007C3FC(Player* p) {
    char name[8];
    f32 screen[4];
    s32 j;

    for (j = 0; j < 8; j++) {
        name[j] = p->save.name[j];
        if (name[j] == '_') {
            name[j] = ' ';
        }
    }
    name[6] = 0;
    MBWorldToScreen(screen, p->col_pos);
    DrawTextKeepScale(0.5f, -(s32)screen[0], (s32)screen[1], 7,
                      0xFFFFFF, name);
}



/* ================================================================== */
/* BACK SLICE (0x80077BF0..0x8008091C) -- wired 2026-07-27.            */
/* Faithful Ghidra transcriptions pending match passes; giants noted.  */
/* ================================================================== */

/* extern data (back slice) */
/* .sdata2 placeholders whose literal form is NOT codegen-neutral, measured
 * one conversion at a time against the object built before it: 0x803477AC
 * (0.0f), 0x803478B0 (0.5) and 0x80347A40 (3.0) each rewrite ClosestChest
 * from +0xb, and 0x80347A54 (95.0f) rewrites PlayerProcessPowerups from
 * +0x443 and drops three of its instructions. The DOL values are known and
 * are stated here; only the source form is unrecovered.
 *
 * 0x80347A40 is 3.0 and the three PlayerProcessPowerups comparisons below
 * DO take the literal neutrally, so they were converted; the one remaining
 * reference is ClosestChest's `three = 3.0`, which does not. One
 * target datum therefore has two source spellings until that site is
 * recovered. */
extern f64 __frsqrte(f64 value);
extern f64 __sin(f64 value);
extern s32 SandglassBlit[4];   /* per-player targeting state cleared at init */
extern s32 good_wiz_state;      /* cutscene/no-damage global */
extern s32 gBoss398;      /* boss floor index */
extern s32 gNumEnemies;      /* enemy count */
/* sItems (Item*, stride 0xF0) -- game/item.h; gWorldInfo -- game/worldinfo.h */
extern s32 gSeeThruAnim[4];   /* see-thru: active floor id, -1 none */
extern s32 hidden_chars_allowed;      /* hidden-characters-allowed count */
extern void* sWeaponsBuf;    /* weapons-in-hand enabled */
extern s32 got_max_player_sizes;      /* got_max_player_sizes once-flag */
extern s32 inventory_model;      /* INVENTORY file handle */
extern void* sPowerupsBuf;    /* global atree bank */
extern s32 gDeathLightFx;      /* exit FX color */
extern s32 sLastWorldLevel;      /* secret-exit destination */
extern s32 sWorldDataConst;      /* town level id */
extern s32 gRecordWorldLevel;      /* battle-tower level id */
extern s32 gClockFrameNumber; /* frame parity counter */
extern u32 loaded_world;      /* world loaded */
extern s32 exit_progress;      /* level-clear/exit progress state */
extern s32 ThermBlit[];   /* cleared at init_players (2 elems; unsized = absolute addr) */
extern f32 xray_time_total;      /* x-ray range (mask & 8 powerup strength) */
extern s32 lbl_803447C0;      /* widescreen/mode flag (rune13 blit) */


/* extern functions (back slice) */
extern f64 __fabs(f64 x);
extern s32 BytesFree(void);

extern void MBTreeSetAmbientAdd(void* node, s32 frame, s32 mode);
extern void MBTreeSetAltTex(void* node, s32 a, s32 b, s32 c);
extern void MBRemoveNode(void* node, s32 a);
extern s32 FireScrollActive(void);
extern void DoWaveEndAudio(void);
extern void AudioHeartBeat(s32 player);
extern f32 fqdist(f32 dx, f32 dz);
extern void AudioNeedFood(s32 kind, s32 player);
extern void AudioPlayerPain(s32 player);
extern void AudioPlayerPoison(s32 player);
extern void AudioPlayerSeverePain(s32 player);
extern void AudioPlayerDies(s32 player);
/* Signatures from the animation-tree owner. Consumers outside the two
 * typed Player trees still use explicit adapters for unrecovered records. */
extern s32 DeleteEffect(s32 effect, s32 mode);
extern void AudioLevitatedown(s32 player);
extern void AudioUngrow(s32 player);
extern void AudioUnpojo(s32 player);
/* PlaceItem: game/item.h (items.c defines Item* PlaceItem(s32, s32, char*,
 * void*); this TU's old `s32* PlaceItem(..., f32*)` was a wrong redeclaration). */
/* AddItem: game/item.h (items.c defines Item* AddItem(void*, void*)). */
extern void AudioPlayEvt102(void);
extern void playerGiveGargItem(s32 player, s32 track, s32 sub);
extern void sel_set_inactive(s32 player);
extern s32 other_players_next_level(s32 player);
extern void controls_remove_active_player(s32 player);
extern void InitPlayerMissiles(void* p);
extern void* MBCreateBlit(s32 a, u32 tex, s32 x, s32 y, s32 w, s32 h);
extern s32 MBBlitGetTex(void* blit);
extern void mbBlitCalcY(void* blit, s32 y);
extern void AudioCursorH(void);
extern void AudioCursorSelect(void);
extern void AudioCursorV(void);
extern void StartEnemyGrid(f32* pos, f32 pad);
extern s32 NextGridEnemy(void);
extern s32 saveLoad(s32 a, s32 b, s32 c, void* buf, s32* size);
extern s32 saveSave(s32 a, s32 b, s32 c, void* buf, s32 size);
extern s32 InitPreferences(s32 a, s32 b);
extern void ControlsUpdate(void);
extern void ReadControls(void);
extern s32 any_level(u32 button);
extern s32 any(u32 button);
extern void AudioPlayerXray(s32 player);
extern void get_player_pos(s32 player, s32 mode);
extern void CreateYPRMatrix(f32* out, const f32* angles);
extern u32 MBOX_FindTexture2(char* name, s32* out); /* MBOX_FindTexture */
extern void DelSpecialTexmod(s32 sfx);
extern void ClearPlyrData(s32 player);

/* per-char save-stat block view: p + 0xA90 + character*0x18 */
#define CHAR_STATS(p, t) ((s32*)((u8*)(p) + 0xA90 + (t) * 0x18))
/* [0]=exp [1]=health [2]=fight [3]=armor [4]=magic [5]=speed (f32 bits) */

/* per-char item block view: p + 0xDD0 + character*0xF0 */
#define CHAR_ITEMS(p, t) ((u8*)(p) + 0xDD0 + (t) * 0xF0)
/* +0 keys(s16) +2 potions(s16) +4 runes(u16) +6 shards(u16) +0xA pottypes +0x30 gold */

/* powerup slot view: p + 0x130 + i*0x10 (11 slots) */
#define PUP_TIMELEFT(p, i)     (p)->powerup[i].timeleft
#define PUP_TYPE(p, i)         (p)->powerup[i].type
#define PUP_ATTRIBUTEADD(p, i) (p)->powerup[i].attributeadd
#define PUP_SPECIALFLAGS(p, i) (p)->powerup[i].specialflags
#define PUP_DIRTY(p, i)    (p)->powerup_state[i]

/* attribute norms / derived stats */
#define ATT_FIGHT(p)   p->att_fight
#define ATT_ARMOR(p)   p->att_armor
#define ATT_MAGIC(p)   p->att_magic
#define ATT_SPEED(p)   p->att_speed
#define STAT_DMG(p)    p->stat_damage
#define STAT_ARMOR(p)  p->stat_armor
#define STAT_MAGIC(p)  p->magic_power
#define STAT_SPEED(p)  p->light_range
#define STAT_MDMG(p)   p->stat_missile_dmg
#define STAT_MSPD(p)   p->stat_missile_spd
#define HIDDEN_CODE(p) p->hidden_code


/* Decay the shrink/grow potion scale back toward 1 and clamp tiny.    */
#pragma opt_common_subs off
#pragma opt_propagation off

#pragma opt_propagation reset
#pragma opt_common_subs reset








/* Player index+1 if someone is riding a moving lift/platform.         */
#pragma opt_propagation off

#pragma opt_propagation reset












/* ------------------------------------------------------------------ */
/* damage / death / lifecycle                                          */
/* ------------------------------------------------------------------ */


/*
 * player_dies_8007C3FC teardown -- static on Xbox, auto-inlined on GC into
 * kill_player / inactivate_player / abort_player (inlined-shared-helper
 * law; the standalone copy deadstrips).  Stops motion, unhooks the
 * grab proxy, clears got-it entries, and drops the keyring item.
 */
static inline void player_dies_8007C3FC(s32 i) {
    Player* p = PT(i);
    s32* chest;
    s32 j;
    f32 m[16];

    del_target((void *)p->mat);
    if (gSeeThruAtree[i][0] != NULL) {
        AtreeDelete((anode**)&gSeeThruAtree[i][0]);
    }
    MBTreeSetFlags((void*)gSeeThruObj[i], 1, 0);
    /* restore the see-thru chest proxy to its tree */
    if (gSeeThruItem[i] != NULL && gSeeThruItem[i]->objgrp.node != NULL) {
        MBNodeSetParent((void *)gSeeThruItem[i]->objgrp.node, (void*)gSeeThruItemParent[i]);
        MBTreeSetAlpha((void *)gSeeThruItem[i]->objgrp.node, 0, 1);
        CopyMat3((f32*)gSeeThruSavedNode[i], (f32*)gSeeThruItem[i]->objgrp.node);
        gSeeThruItem[i]->objgrp.node->mat[3][0] = gSeeThruSavedNode[i]->mat[3][0];
        gSeeThruItem[i]->objgrp.node->mat[3][1] = gSeeThruSavedNode[i]->mat[3][1];
        gSeeThruItem[i]->objgrp.node->mat[3][2] = gSeeThruSavedNode[i]->mat[3][2];
    }
    gSeeThruItem[i] = NULL;
    for (j = 0; j < 24; j++) {
        if (got_it[j].player == i) {
            got_it[j].state = 0;
            if (got_it[j].blit1 != NULL) {
                MBRemoveBlit((void *)got_it[j].blit1);
                got_it[j].blit1 = NULL;
            }
            if (got_it[j].blit2 != NULL) {
                MBRemoveBlit((void *)got_it[j].blit2);
                got_it[j].blit2 = NULL;
            }
        }
    }
    if (p->keys > 0 && gCurWorldIdx != 0xD) {
        CopyMat4((void *)gIdentityMatrix, m);
        m[12] = gDefaultPlayerPosition[0];
        m[13] = gDefaultPlayerPosition[1];
        m[14] = gDefaultPlayerPosition[2];
        CopyMat4((void *)p->mat, m);
        if (gBossType < 0) {
            chest = (s32*)PlaceItem(1, 2,
                                    (p->keys == 1) ? "KEY" : "KEYRING",
                                    m);
            if (chest != NULL) {
                chest[0x38] = p->keys;
            }
        }
    }
    p->keys = 0;
    remove_player_geo(i);
    AudioPlayEvt102();
    for (j = 0; j < 11; j++) {
        memset(&p->powerup[j], 0, sizeof(PlayerPowerup));
    }
    p->npowerups = 0;
    p->flags = 0;
}































/* Unpack the per-character slots into the live fields.  type < 0      */
/* re-reads the character stamped in the image.  The active hidden     */
/* character instead gets the fixed lv99 loadout.                      */
#pragma dont_inline on

#pragma dont_inline off





#pragma opt_propagation off

#pragma opt_propagation reset







/* Load the class model + sfx model set into player slot i.            */
#pragma opt_common_subs off



#pragma opt_common_subs reset







/* Stand-in for the 0x2C4 bytes of the TU's .rodata pool that precede this unit's literals (target addresses them as lbl_80113AE0+0x60C..). */
#pragma auto_inline on
static f32 sqrtf_8007F32C(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        x = y;
    }
    return x;
}
#pragma auto_inline off

static inline u16 bxat(u16* a, s32 k) { return a[k]; }
/* Create every per-player HUD blit set (portrait frames, runes,       */
/* crystals, keys, power meter, rune13, HOD, quest, mini_inv).          */
static void create_player_blits(s32 i) {
    s32 j;
    s32 frame_y;
    s32 lx;
    s32 box_cy;
    MiniInvState* tb;

    frame_blit[i][0] = MBCreateBlit(0, 0, bxat(box_lx, i), 0x130, 0x80, -1);
    frame_blit[i][1] = MBCreateBlit(0, 0, bxat(box_lx, i), 0x140, 0x80, -1);
    frame_blit[i][2] = MBCreateBlit(0, 0, bxat(box_lx, i), 0x140, 0x80, -1);
    frame_blit[i][3] = MBCreateBlit(0, 0, bxat(box_lx, i), 0x158, 0x94, -1);
    frame_blit[i][4] = MBCreateBlit(0, 0, box_lx[i] + 8, 0x148, 0x14, 0x14);
    frame_blit[i][5] = MBCreateBlit(0, 0, box_lx[i], 0x148, 0x14, 0x14);
    for (j = 0; j < 6; j++) {
        mbBlitInit3414((void *)frame_blit[i][j], 1);
        mbBlitCvtCoord((void *)frame_blit[i][j], 64000.0f);
    }
    for (j = 0; j < 12; j++) {
        sprintf(tbuf, "SM_RUNE_%s_%02d", rune_color[j / 3], j % 3 + 1);
        rune_blit[i][j] = MBCreateBlit(0, (u32)MBOX_FindTexture_Err(tbuf, NULL, 1), box_lx[i] + 0xF + j * 8 + j / 3, 0x132, -1, -1);
        mbBlitInit3414((void *)rune_blit[i][j], 1);
        mbBlitCvtCoord((void *)rune_blit[i][j], 64000.0f);
    }
    for (j = 0; j < 8; j++) {
        sprintf(tbuf, "SM_KEY_%s", key_color[j]);
        crystal_blit[i][j] = MBCreateBlit(0, (u32)MBOX_FindTexture_Err(tbuf, NULL, 1), box_lx[i] + 0xC + j * 12, 300, -1, -1);
        mbBlitInit3414((void *)crystal_blit[i][j], 1);
        mbBlitCvtCoord((void *)crystal_blit[i][j], 64000.0f);
    }
    /* Key icons hang 2 px below the frame top (y 0x140), 3 px apart. The
     * base held in a local is what makes MWCC reassociate the y argument
     * ((base + 2) + j*3 -> (base + j*3) + 2), scheduling its addi after the
     * constant arguments as in the target. */
    frame_y = 0x140;
    for (j = 0; j < 4; j++) {
        key_blit[i][j] = MBCreateBlit(0, 0, box_lx[i] + 0x1A, frame_y + 2 + j * 3, -1, -1);
        mbBlitInit3414((void *)key_blit[i][j], 1);
        mbBlitCvtCoord((void *)key_blit[i][j], 64000.0f);
    }
    for (j = 0; j < 7; j++) {
        pm_blit[i][j] = MBNewBlit(tb_info[j].name, i * 0x80 + tb_info[j].x,
                                    tb_info[j].y);
        tb_info[j].tex = MBBlitGetTex(pm_blit[i][j]);
        mbBlitInit3414((void *)pm_blit[i][j], 1);
        mbBlitCvtCoord((void *)pm_blit[i][j], (f32)tb_info[j].z);
    }
    gPlayers[i].power_bar_mode = 0;
    lx = box_cx[i] - 0x40;
    tb = &mini_inv[i];
    tb->selection = -1;
    tb->transition_counter = -1;
    tb->state = 0;
    mini_inv[i].center_x[0] = lx + 12;
    mini_inv[i].center_y[0] = 0x14F;
    mini_inv[i].center_x[1] = lx;
    box_cy = mini_inv[i].center_y[1] = 0x143;
    mini_inv[i].depth_z[0] = 0xF9F1;
    mini_inv[i].depth_z[1] = 0xF9F2;
    mini_inv[i].label_string = NULL;
    rune13_blit[i] = MBCreateBlit(0, 0, box_cx[i] - 0xE, -box_cy, -1, -1);
    mbInitBlitEntry((void *)rune13_blit[i], (u32)MBOX_FindTexture_Err("BTMBK_LEVL", NULL, 1), 0);
    mbBlitInit3414((void *)rune13_blit[i], 1);
    mbBlitCvtCoord((void *)rune13_blit[i], 64000.0f);
    if (lbl_803447C0 != 0) {
        mbBlitUpdateEntry((void *)rune13_blit[i], -1, 0x100);
    }
    gPlayers[i].is_it = 0;
    hod_blit[i] = MBCreateBlit(0, 0, box_lx[i] + 8, 0x154, 0x10, 0x10);
    mbInitBlitEntry((void *)hod_blit[i], (u32)MBOX_FindTexture_Err("RUNE13", NULL, 1), 0);
    mbBlitInit3414((void *)hod_blit[i], 1);
    mbBlitCvtCoord((void *)hod_blit[i], 64000.0f);
    quest_blit[i] = MBCreateBlit(0, 0, box_lx[i] + 0x68, 0x152, 0x10, 0x10);
    mbBlitInit3414((void *)quest_blit[i], 1);
    mbBlitCvtCoord((void *)quest_blit[i], 64000.0f);
    gPlayers[i].node = NULL;
    gPlayers[i].index = i;
}
#pragma pop

/* ===== auto/text_8007C938.c ===== */
#pragma push

#pragma optimize_for_size on
void reset_players(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        memset(&gPlayers[i], 0, sizeof(Player));
        gPlayers[i].class_id = i;
        gPlayers[i].index = i;
    }
}
#pragma pop

/* ===== auto/text_8007C998.c ===== */
#pragma push

s32 BytesFree(void);



static inline void initEntry(s32 i) {
    s32 r = (s32)MBOX_AllocModelMem(player_model_slots[i].model_max, player_model_slots[i].arena_max, tbuf);
    PlayerModelSlot *e = getEntry(i);
    e->cur_class = -1;
    e->cur_override = 0;
    e->arena = (void *)r;
    e->model_buf = AllocMem(e->model_buf_max);
    e->anim_remap = -1;
    e->anim_buf = AllocMem(e->anim_max);
    e->anim_remap2 = -1;
    e->sfx_arena = MBOX_AllocModelMem(e->sfx_max, e->sfx_arena_max, tbuf);
    e->sfx_buf = AllocMem(e->sfx_buf_max);
    e->sfx_remap = -1;
}

#pragma optimize_for_size on
void setup_player_models(void) {
    s32 i;

    GetMaxPlayerModelSize();
    for (i = 0; i < 4; i++) {
        bulletproof_printf("    Player %d... MEM=%d\n", i, BytesFree());
        sprintf(tbuf, "PLAYER %d", i);
        initEntry(i);
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007CA8C.c ===== */
#pragma push
/* Functions from 0x8007CA8C to 0x8007CC48, found by decomp-toolkit. */






#pragma optimize_for_size on
void GetMaxPlayerModelSize(void) {
    PlayerModelSlot *s;
    s32 i;
    u8 unused[16];

    if (got_max_player_sizes != 0) {
        return;
    }
    for (i = 0; i < 4; i++) {
        s = &player_model_slots[i];
        s->model_max = 0xB800;
        s->model_buf_max = 0x4D800;
        s->arena_max = 0xB000;
        s->anim_max = 0x1000;
        s->sfx_max = 0x2BC00;
        s->sfx_buf_max = 0xC000;
        s->sfx_arena_max = 0x18000;
    }
    for (i = 1; i < 4; i++) {
        s = &player_model_slots[i];
        player_model_slots[0].model_max = player_model_slots[0].model_max;
        if ((s32)s->model_max > (s32)player_model_slots[0].model_max) {
            player_model_slots[0].model_max = s->model_max;
        }
        if ((s32)s->model_buf_max > (s32)player_model_slots[0].model_buf_max) {
            player_model_slots[0].model_buf_max = s->model_buf_max;
        }
        if ((s32)s->arena_max > (s32)player_model_slots[0].arena_max) {
            player_model_slots[0].arena_max = s->arena_max;
        }
        if ((s32)s->anim_max > (s32)player_model_slots[0].anim_max) {
            player_model_slots[0].anim_max = s->anim_max;
        }
        if ((s32)s->sfx_max > (s32)player_model_slots[0].sfx_max) {
            player_model_slots[0].sfx_max = s->sfx_max;
        }
        if ((s32)s->sfx_buf_max > (s32)player_model_slots[0].sfx_buf_max) {
            player_model_slots[0].sfx_buf_max = s->sfx_buf_max;
        }
        if ((s32)s->sfx_arena_max > (s32)player_model_slots[0].sfx_arena_max) {
            player_model_slots[0].sfx_arena_max = s->sfx_arena_max;
        }
    }
    for (i = 1; i < 4; i++) {
        s = &player_model_slots[i];
        s->model_max = player_model_slots[0].model_max;
        s->model_buf_max = player_model_slots[0].model_buf_max;
        s->arena_max = player_model_slots[0].arena_max;
        s->anim_max = player_model_slots[0].anim_max;
        s->sfx_max = player_model_slots[0].sfx_max;
        s->sfx_buf_max = player_model_slots[0].sfx_buf_max;
        s->sfx_arena_max = player_model_slots[0].sfx_arena_max;
    }
    got_max_player_sizes = 1;
}
s32 PlayerModel(s32 arg0) {
    return (s32)player_model_slots[arg0].arena;
}
#pragma pop

/* ===== auto/text_8007CC48.c ===== */
#pragma push
#pragma exceptions on

typedef struct PowerupNodeView {
    u8 pad0[0x30];
    f32 pos[3];
    u8 pad3C[0x4];
    f32 scale[3];
    u8 pad4C[0x14];
    u32 flags;
    u8 pad64[0x10];
    struct PowerupNodeView *child;
    struct PowerupNodeView *parent;
} PowerupNodeView;

typedef struct {
    PowerupNodeView *obj;
} PowerupAnodeView;


typedef struct {
    PowerupAnodeView *root;
    s32 pad4;
    void *animheader;
} PowerupAtreeView;



typedef struct {
    PowerupAnodeView *node;
    u8 pad4[0x44];
} PowerupAtreeSlot;

typedef struct {
    u8 pad0[0x64];
    PowerupNodeView *obj;
} PowerupItemView;


typedef struct PlayerPowerupsView {
    s32 index;
    u8 pad4[0x4];
    s32 char_type;
    s32 character;
    u8 pad10[0x34];
    u8 pos[0x20];
    u8 effectpos[0x10];
    PowerupNodeView *node;
    u8 pad78[0x4];
    PowerupAnodeView *atree_root;
    u8 pad80[0x74];
    f32 att_fight;
    f32 att_armor;
    f32 att_magic;
    f32 att_speed;
    f32 stat_damage;
    f32 stat_armor;
    f32 magic_power;
    f32 light_range;
    f32 stat_missile_dmg;
    f32 stat_missile_spd;
    u32 atts_damagetype;
    u32 shield_flags;
    u32 flags;
    u32 powerused;
    u32 oldpowerused;
    PlayerPowerup powerup[11];
    u8 powerup_state[11];
    u8 pad1EB[0x1D];
    s32 action;
    u8 pad20C[0x4C0];
    PowerupNodeView *lhand;
    PowerupNodeView *hand_node;
    PowerupNodeView *weapon_node;
    u8 pad6D8[0x8];
    PowerupNodeView *weaphold_node;
    PowerupAtreeView weaphold_tree;
    u8 pad6F0[0x3C];
    void *pup_object;
    void *shield_object;
    void *wand_object;
    s32 death_effect;
    u8 pad73C[0x4];
    void *marker_object;
    u8 pad744[0x4C];
    PowerupAtreeView special_anim;
    u8 pad79C[0x4];
    s16 special_anim_numseqs;
    s16 special_anim_animseq;
    u8 pad7A4[0x38];
    u8 skinfx[0x4C];
    f32 power_target;
    u8 pad82C[0x8];
    s32 quest_state;
    u8 pad838[0xC8];
    u32 act_bits;
    u8 pad904[0x50];
    u16 is_it;
    u8 pad956[0x8];
    s16 speak_done;
    s16 hourglass_flag;
    u8 pad962[0x2];
    s16 hud_flags;
    u8 pad966[0x2];
    void *gem_object;
    u8 pad96C[0xB0];
    s16 mikey_dropped_flag;
    s16 hand_of_death_flag;
    s16 health_vamp_flag;
    u8 padA22[0x2902];
    s32 level;
} PlayerPowerupsView;


s32 DeleteEffect(s32 handle, s32 arg1);
void AudioLevitatedown(s32 player);
void AudioUngrow(s32 player);
void AudioUnpojo(s32 player);
void AudioPlayEvt102(void);
void MBRemoveNode(void *handle, s32 arg1);
f64 __sin(f64 x);

static inline f32 lerp8007CC48(StatRange *r, f32 t) {
    return 0.001 * t * (r->max - r->min) + r->min;
}

static inline f32 clamp8007CC48(f32 v, StatRange *r) {
    return v < r->min ? r->min : (v > r->max ? r->max : v);
}

static inline void detach8007CC48(s32 player) {
    if (((PowerupItemView * *)gSeeThruItem)[player] != NULL && ((PowerupItemView * *)gSeeThruItem)[player]->obj != NULL) {
        MBNodeSetParent(((PowerupItemView * *)gSeeThruItem)[player]->obj, ((PowerupNodeView * *)gSeeThruItemParent)[player]);
        MBTreeSetAlpha(((PowerupItemView * *)gSeeThruItem)[player]->obj, 0, 1);
        CopyMat3(((PowerupNodeView * *)gSeeThruSavedNode)[player], ((PowerupItemView * *)gSeeThruItem)[player]->obj);
        ((PowerupItemView * *)gSeeThruItem)[player]->obj->pos[0] = ((PowerupNodeView * *)gSeeThruSavedNode)[player]->pos[0];
        ((PowerupItemView * *)gSeeThruItem)[player]->obj->pos[1] = ((PowerupNodeView * *)gSeeThruSavedNode)[player]->pos[1];
        ((PowerupItemView * *)gSeeThruItem)[player]->obj->pos[2] = ((PowerupNodeView * *)gSeeThruSavedNode)[player]->pos[2];
    }
}

static inline void playFx8007CC48(void **fx, char *id, PowerupNodeView **parent, s32 flags) {
    char *name = (char *)MBOX_FindObject(id);
    if (*fx == NULL) {
        *fx = MBNewObject((s32)name, 0, *parent, flags);
    } else {
        MBSetObject((void *)*fx, (s32)name);
    }
}

static inline void stopFx8007CC48(void **fx) {
    if (*fx != NULL) {
        MBRemoveNode(*fx, 0);
    }
    *fx = NULL;
}

static inline s32 attach8007CC48(PowerupAtreeView *model, AtreeDefinition *def, PowerupNodeView *parent, s32 flags) {
    if (model->root != NULL && (def == NULL || model->animheader != def->animheader)) {
        AtreeDelete((void *)model);
    }
    if (model->root == NULL && def != NULL) {
        model->root = (void *)AtreeInit((void *)def, (void *)model, 0, flags);
        MBTreeSetFlags((void *)model->root->obj, 0x10, 0);
        MBNodeSetParent((void *)model->root->obj, parent);
        MBTreeSetAlpha((void *)model->root->obj, 0, 1);
        return 1;
    }
    return 0;
}

static inline void startSound8007CC48(PlayerPowerupsView *p, u32 value) {
    s32 mode = value;
    if (p->death_effect < 0) {
        p->death_effect = StartDeathFX(p->node, mode, 0x10);
    }
}

#pragma optimize_for_size on
void PlayerProcessPowerups(PlayerPowerupsView *p) {
    s32 player = p->index;
    u32 old;
    f32 blink = 0.0f;
    f32 glow = blink;
    f32 rumble = -1.0f;
    f32 shine = rumble;
    s32 i;

    p->stat_damage = lerp8007CC48(((StatRange *)&(*(StatRange *)&stat_damage_range)), p->att_fight);
    p->stat_armor = lerp8007CC48(((StatRange *)&(*(StatRange *)&stat_armor_range)), p->att_armor);
    p->magic_power = lerp8007CC48(((StatRange *)&(*(StatRange *)&stat_magic_range)), p->att_magic);
    p->light_range = lerp8007CC48(((StatRange *)&(*(StatRange *)&stat_speed_range)), p->att_speed);
    if (p->char_type == 2 || p->char_type == 6) {
        p->stat_missile_dmg = lerp8007CC48(((StatRange *)&(*(StatRange *)&stat_missile_damage_range)), p->att_magic);
        p->stat_missile_spd = lerp8007CC48(((StatRange *)&(*(StatRange *)&stat_missile_speed_range)), p->att_magic);
    } else {
        p->stat_missile_dmg = lerp8007CC48(((StatRange *)&(*(StatRange *)&stat_missile_damage_range)), p->att_fight);
        p->stat_missile_spd = lerp8007CC48(((StatRange *)&(*(StatRange *)&stat_missile_speed_range)), p->att_fight);
    }
    p->atts_damagetype = 0;
    p->shield_flags = 0;
    old = p->flags;
    p->flags = 0;

    for (i = 0; i < 11; i++) {
        if (0.0 != p->powerup[i].timeleft && p->powerup_state[i] == 2) {
            f32 t;
            if (gCurWorldIdx != 0xD && gTriggerCameraState == 0 && level_intro_state == 0 && p->powerup[i].timeleft > 0.0) {
                if (gBossType >= 0) {
                    if (gBossActive != 0 && gBossDead == 0) {
                        p->powerup[i].timeleft -= 3.0 * gClockFrameStep;
                    }
                } else {
                    p->powerup[i].timeleft -= gClockFrameStep;
                }
                if (p->powerup[i].timeleft < 0.0) {
                    p->powerup[i].timeleft = 0.0f;
                }
            }
            t = p->powerup[i].timeleft;
            switch (p->powerup[i].type) {
            case 5:
                if (p->powerup[i].specialflags & 0xF) {
                    if (rumble < 0.0f || (t > 0.0f && t > rumble)) {
                        rumble = t;
                        p->atts_damagetype &= ~0xF;
                        p->atts_damagetype |= p->powerup[i].specialflags;
                    }
                    p->atts_damagetype |= p->powerup[i].specialflags & ~0xF;
                } else {
                    p->atts_damagetype |= p->powerup[i].specialflags;
                }
                break;
            case 6:
                p->shield_flags |= p->powerup[i].specialflags;
                if ((p->powerup[i].specialflags & 0x10000) && (t < 0.0f || t > glow)) {
                    glow = t;
                }
                if ((p->powerup[i].specialflags & 0x200000) && t > shine) {
                    shine = t;
                }
                break;
            case 8:
                p->magic_power += p->powerup[i].attributeadd;
                break;
            case 7:
                p->light_range += p->powerup[i].attributeadd;
                p->flags |= 0x10000;
                break;
            case 9:
                p->flags |= p->powerup[i].specialflags;
                if (p->powerup[i].specialflags & 0x80000) {
                    p->power_target += 100.0;
                    if (p->power_target > 100.0) {
                        p->power_target = 100.0f;
                    }
                    if (p->powerup[i].timeleft >= 0.0) {
                        p->powerup[i].timeleft = 0.0f;
                    }
                }
                if ((p->powerup[i].specialflags & 4) && (t < 0.0f || t > blink)) {
                    blink = t;
                }
                if (p->powerup[i].specialflags & 0x7004F1) {
                    if (t < 0.0) {
                        shine = 99999.0f;
                    } else if (t > shine) {
                        shine = t;
                    }
                }
                break;
            }
            if (0.0 == p->powerup[i].timeleft) {
                p->powerup_state[i] = 3;
            }
        }
    }

    if (p->node != NULL) {
        s32 had;

        if (p->flags & 2) {
            do_see_thru((u8 *)p);
        } else if (old & 2) {
            if (gSeeThruAtree[player][0] != NULL) {
                AtreeDelete(&((PowerupAtreeSlot *)gSeeThruAtree + (player))->node);
            }
            MBTreeSetFlags(((PowerupNodeView * *)gSeeThruObj)[player], 1, 0);
            detach8007CC48(player);
            ((PowerupItemView * *)gSeeThruItem)[player] = NULL;
        }
        if (p->action == 0x92) {
            f32 alpha = 95.0f;
            MBTreeSetAlpha((void *)p->node, alpha, 1);
        } else if (p->flags & 4) {
            f32 alpha;
            if (blink < 0.0f || blink > 3.0 || ((s32)(8.0 * blink) & 1)) {
                alpha = (s32)(16.0 * __sin(6.283185308 * blink)) + 0xA0;
            } else {
                alpha = 0.0f;
            }
            MBTreeSetAlpha((void *)p->node, alpha, 1);
        } else if (p->node != NULL) {
            MBTreeSetAlpha((void *)p->node, 0, 1);
        }
        if (p->shield_flags & 0x100000) {
            if (glow < 0.0f || glow > 3.0 || ((s32)(8.0 * glow) & 1)) {
                SetSkinFX((void *)p->skinfx, gChromeGoldTex, 1, 1, 1.0f);
            }
        } else if (p->shield_flags & 0x10000) {
            if (glow < 0.0f || glow > 3.0 || ((s32)(8.0 * glow) & 1)) {
                SetSkinFX((void *)p->skinfx, gChromeSilverTex, 1, 1, 1.0f);
            }
        }

        if (p->pup_object != NULL) {
            had = 1;
        } else {
            had = 0;
        }
        if (p->flags & 0x8000) {
            playFx8007CC48(&p->pup_object, "BOSSGAUNTL", &p->lhand, 0x9010);
        } else if (p->shield_flags & 0x20000) {
            playFx8007CC48(&p->pup_object, "RF_SHLD", &p->lhand, 0x810);
        } else if (p->shield_flags & 0x200000) {
            playFx8007CC48(&p->pup_object, "FW_SHLD", &p->lhand, 0x810);
        } else if (p->shield_flags & 0x400000) {
            playFx8007CC48(&p->pup_object, "L_SHLD", &p->lhand, 0x810);
        } else {
            stopFx8007CC48(&p->pup_object);
        }
        if (p->pup_object != NULL && had == 0) {
            if (p->char_type == 1 || p->char_type == 5) {
                p->lhand->child->flags |= 1;
            } else if (p->char_type == 7) {
                p->lhand->flags |= 1;
            }
        } else if (p->pup_object == NULL && had != 0) {
            if (p->char_type == 1 || p->char_type == 5) {
                p->lhand->child->flags &= ~1;
            } else if (p->char_type == 7) {
                p->lhand->flags &= ~1;
            }
        }
        if ((p->flags & 0x100000) && p->mikey_dropped_flag == 0) {
            p->mikey_dropped_flag = 1;
        }
        if (p->flags & 0x200000) {
            if (p->hand_of_death_flag == 0) {
                playFx8007CC48(&p->gem_object, "HEAD_HANDOFDEATH", &p->weapon_node, 0x810);
                p->hand_of_death_flag = 1;
                StartGemFX(p->effectpos, 1);
            }
        } else if (p->flags & 0x400000) {
            if (p->health_vamp_flag == 0) {
                playFx8007CC48(&p->gem_object, "HEAD_HEALTHVAMP", &p->weapon_node, 0x810);
                p->health_vamp_flag = 1;
                StartGemFX(p->effectpos, 1);
            }
        } else {
            if (p->gem_object != NULL) {
                MBRemoveNode(p->gem_object, 0);
            }
            p->health_vamp_flag = 0;
            p->hand_of_death_flag = 0;
            p->gem_object = NULL;
        }
        if (p->flags & 0x1000) {
            playFx8007CC48(&p->wand_object, "BOSSHORNS", &p->weapon_node, 0x9010);
        } else if (p->flags & 0x2000) {
            playFx8007CC48(&p->wand_object, "BOSSMASK", &p->weapon_node, 0x9010);
        } else if (p->shield_flags & 0x80000) {
            playFx8007CC48(&p->wand_object, "HEAD_HALO", &p->weapon_node, 0x810);
        } else if (p->shield_flags & 0x2000) {
            playFx8007CC48(&p->wand_object, "HEAD_GAS", &p->weapon_node, 0x810);
        } else if (p->flags & 2) {
            playFx8007CC48(&p->wand_object, "HEAD_XRAY", &p->weapon_node, 0x810);
        } else {
            stopFx8007CC48(&p->wand_object);
        }
        if (gBossRuneState == 0 || p->quest_state == 0) {
            if (p->flags & 0x4000) {
                playFx8007CC48(&p->shield_object, "BOSSGAUNTR", &p->hand_node, 0x9010);
            } else if (p->atts_damagetype & 0x100000) {
                playFx8007CC48(&p->shield_object, "SUPERXBOW", &p->hand_node, 0x810);
            } else if (p->atts_damagetype & 0x10000000) {
                playFx8007CC48(&p->shield_object, "HAMMER_HD", &p->hand_node, 0x10);
            } else {
                stopFx8007CC48(&p->shield_object);
            }
        }

        if (p->shield_object != NULL) {
            if (p->weaphold_node != NULL) {
                MBTreeSetFlags((void *)p->weaphold_node, 2, 0);
            }
            AtreeDelete(&p->weaphold_tree);
        } else {
            s32 type = p->atts_damagetype & 0xF;
            if (type != 0) {
                s32 flags = 0x81880;
                if (attach8007CC48(&p->weaphold_tree, ((AtreeDefinition * (*)[5])WeapHoldFxTree)[player][type], p->hand_node, flags) && p->weaphold_tree.root != NULL) {
                    s32 n = p->level / 10;
                    p->weaphold_tree.root->obj->pos[0] = ((plyr_data * *)gPlyrData)[p->index]->weapon_fx_offset[n][0];
                    p->weaphold_tree.root->obj->pos[1] = ((plyr_data * *)gPlyrData)[p->index]->weapon_fx_offset[n][1];
                    p->weaphold_tree.root->obj->pos[2] = ((plyr_data * *)gPlyrData)[p->index]->weapon_fx_offset[n][2];
                    if (((plyr_data * *)gPlyrData)[p->index]->weapon_fx_scale[n][0]) {
                        p->weaphold_tree.root->obj->flags |= 8;
                        p->weaphold_tree.root->obj->scale[0] = ((plyr_data * *)gPlyrData)[p->index]->weapon_fx_scale[n][0];
                        p->weaphold_tree.root->obj->scale[1] = ((plyr_data * *)gPlyrData)[p->index]->weapon_fx_scale[n][1];
                        p->weaphold_tree.root->obj->scale[2] = ((plyr_data * *)gPlyrData)[p->index]->weapon_fx_scale[n][2];
                    }
                }
            } else if (p->weaphold_tree.root != NULL) {
                AtreeDelete(&p->weaphold_tree);
            }
            if (p->weaphold_tree.root != NULL) {
                AnimateATree(&p->weaphold_tree, 0, 0);
            }
            if (p->weaphold_node != NULL) {
                MBTreeClearFlags((void *)p->weaphold_node, 2, 0);
            }
        }

        if (p->flags & 0x400) {
            attach8007CC48(&p->special_anim, (*(AtreeDefinition * *)&PojoTree), p->node, 0x800);
        } else if ((p->shield_flags & 0x200000) && p->action == 0x16) {
            attach8007CC48(&p->special_anim, (*(AtreeDefinition * *)&FireShieldTree), p->node, 0x800);
        } else if (p->flags & 0x80) {
            attach8007CC48(&p->special_anim, (*(AtreeDefinition * *)&PhoenixTree), p->node, 0x800);
        } else if (p->flags & 0x10) {
            attach8007CC48(&p->special_anim, (*(AtreeDefinition * *)&BreatheFireTree), p->weapon_node, 0x800);
        } else if (p->flags & 0x20) {
            attach8007CC48(&p->special_anim, (*(AtreeDefinition * *)&BreatheAcidTree), p->weapon_node, 0x800);
        } else if (p->flags & 0x40) {
            attach8007CC48(&p->special_anim, (*(AtreeDefinition * *)&BreatheElecTree), p->weapon_node, 0x800);
        } else if (p->flags & 1) {
            attach8007CC48(&p->special_anim, (*(AtreeDefinition * *)&WingsTree), p->node->parent->parent, 0x800);
        } else if (p->special_anim.root != NULL) {
            AtreeDelete(&p->special_anim);
        }

        if (p->special_anim.root != NULL) {
            s32 a = 0;
            s32 b = 0;
            if (p->flags & 0x400) {
                switch (p->action) {
                case 8:
                case 0x11:
                case 0x12:
                case 0x13:
                case 0x14:
                case 0x16:
                case 0x19:
                case 0x1A:
                    a = 1;
                    break;
                case 0x6E:
                    a = 3;
                    b = 2;
                    break;
                case 0x1B:
                case 0x7F:
                case 0x80:
                case 0x81:
                case 0x82:
                case 0x83:
                case 0x85:
                case 0x87:
                case 0x94:
                    a = 4;
                    b = 2;
                    break;
                case 0x7E:
                    a = 5;
                    b = 2;
                    break;
                case 0x84:
                case 0x86:
                    break;
                }
                if (p->act_bits & 0x20000000) {
                    a = 2;
                    b = 2;
                }
                p->act_bits &= ~0x20000000;
            } else if ((p->act_bits & 0x10000000) && p->special_anim_numseqs > 1) {
                a = 1;
                b = 2;
            }
            if (p->special_anim_animseq == 0) {
                b = 2;
            }
            AnimateATree(&p->special_anim, a, b);
            if (shine >= 0.0 && shine < 1.0) {
                MBTreeSetAlpha((void *)p->special_anim.root->obj, 255.0 * (1.0 - shine), 1);
            }
        }

        PlayerProcessSkinFX((void *)p);
        PlayerProcessMikeyPUP((u8 *)p);
        if (p->powerused & 1) {
            {
                s32 mode;
                if (p->powerused & 2) {
                    mode = 2;
                } else {
                    mode = 1;
                }
                startSound8007CC48(p, mode);
            }
            AudioPlayEvt102Follow(p->pos, player);
        } else {
            if (p->death_effect >= 0) {
                p->death_effect = DeleteEffect(p->death_effect, 0);
            }
            if (p->oldpowerused & 1) {
                AudioPlayEvt102();
            }
        }
        if (p->is_it != 0 && !(p->hud_flags & 2)) {
            if (p->marker_object == NULL) {
                p->marker_object = MBOX_NewObject("IT_SIGN", 0, p->node, 0x10);
            }
        } else {
            stopFx8007CC48(&p->marker_object);
        }
        if (p->flags & 0x400) {
            MBTreeSetFlags((void *)p->atree_root->obj, 2, 0);
        } else {
            MBTreeClearFlags((void *)p->atree_root->obj, 2, 0);
            if (old & 0x400) {
                AudioUnpojo(player);
            }
        }
        if (p->character == 0xC) {
            MBTreeSetScale((void *)p->node, 1.6f, 1.6f, 1.6f);
        } else if (p->flags & 0x100) {
            MBTreeSetScale((void *)p->node, 1.3f, 1.3f, 1.3f);
        } else if (p->level >= 99) {
            MBTreeSetScale((void *)p->node, 1.2f, 1.2f, 1.2f);
        } else {
            MBTreeClearFlags((void *)p->node, 8, 0);
            p->node->scale[0] = 1.0f;
            p->node->scale[1] = 1.0f;
            p->node->scale[2] = 1.0f;
            if (old & 0x100) {
                AudioUngrow(p->index);
            }
        }
        if (!(p->flags & 1) && (old & 1)) {
            AudioLevitatedown(player);
        }
        if (p->level >= 99) {
            MBTreeSetFlags((void *)p->weapon_node, 8, 0);
            p->weapon_node->scale[0] = 1.5f;
            p->weapon_node->scale[1] = 1.5f;
            p->weapon_node->scale[2] = 1.5f;
        }
    }

    p->oldpowerused = p->powerused;
    p->powerused = 0;
    if (!(p->shield_flags & 0x80000)) {
        p->speak_done = 0;
    }
    if (!(p->flags & 8)) {
        p->hourglass_flag = 0;
    } else {
        p->hourglass_flag = 1;
    }
    p->stat_damage = clamp8007CC48(p->stat_damage, ((StatRange *)&(*(StatRange *)&stat_damage_range)));
    p->stat_armor = clamp8007CC48(p->stat_armor, ((StatRange *)&(*(StatRange *)&stat_armor_range)));
    p->magic_power = clamp8007CC48(p->magic_power, ((StatRange *)&(*(StatRange *)&stat_magic_range)));
    p->light_range = clamp8007CC48(p->light_range, ((StatRange *)&(*(StatRange *)&stat_speed_range)));
    p->stat_missile_dmg = clamp8007CC48(p->stat_missile_dmg, ((StatRange *)&(*(StatRange *)&stat_missile_damage_range)));
    p->stat_missile_spd = clamp8007CC48(p->stat_missile_spd, ((StatRange *)&(*(StatRange *)&stat_missile_speed_range)));
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007E540.c ===== */
#pragma push
#pragma exceptions on

typedef struct {
    u8 pad0[0x30];
    f32 scale[3];
} SkinFXNodeView;

typedef struct {
    SkinFXNodeView *node;
    u8 pad4[0xC];
    f32 scale[3];
} SkinFXAnodeView;




typedef struct PlayerSkinFXView {
    s32 index;
    u8 pad4[0x70];
    void *node;
    u8 pad78[0xAC];
    u32 flags;
    u8 pad128[0x620];
    SkinFXAnodeView *familiar;
    u8 pad74C[4];
    void *familiar_animheader;
    u8 pad754[0x1AC];
    u32 act_bits;
    u8 pad904[0x2A20];
    s32 level;
} PlayerSkinFXView;


static inline s32 AttachModel8007E540(PlayerSkinFXView *obj, AtreeDefinition *def, void *parent) {
    if (obj->familiar != NULL && (def == NULL || obj->familiar_animheader != def->animheader)) {
        AtreeDelete(&obj->familiar);
    }
    if (obj->familiar == NULL && def != NULL) {
        obj->familiar = AtreeInit(def, &obj->familiar, 0, 0x800);
        MBTreeSetFlags((void *)obj->familiar->node, 0x10, 0);
        MBNodeSetParent((void *)obj->familiar->node, parent);
        MBTreeSetAlpha((void *)obj->familiar->node, 0, 1);
        return 1;
    }
    return 0;
}

#pragma optimize_for_size on
void PlayerProcessSkinFX(PlayerSkinFXView *obj) {
    s32 created = 0;
    s32 a;
    s32 b;

    if (obj->level >= 80) {
        created = AttachModel8007E540(obj, FamiliarTree[obj->index][1], obj->node);
    } else if (obj->level >= 30) {
        created = AttachModel8007E540(obj, FamiliarTree[obj->index][0], obj->node);
    } else if (obj->familiar != NULL) {
        AtreeDelete(&obj->familiar);
    }
    if (created != 0 && obj->familiar != NULL) {
        if (obj->level >= 99) {
            obj->familiar->scale[0] = 1.2 * ((plyr_data * *)gPlyrData)[obj->index]->familiar_offset[0];
            obj->familiar->scale[1] = 1.2 * ((plyr_data * *)gPlyrData)[obj->index]->familiar_offset[1];
            obj->familiar->scale[2] = 1.2 * ((plyr_data * *)gPlyrData)[obj->index]->familiar_offset[2];
            obj->familiar->node->scale[0] = 1.2 * ((plyr_data * *)gPlyrData)[obj->index]->familiar_offset[0];
            obj->familiar->node->scale[1] = 1.2 * ((plyr_data * *)gPlyrData)[obj->index]->familiar_offset[1];
            obj->familiar->node->scale[2] = 1.2 * ((plyr_data * *)gPlyrData)[obj->index]->familiar_offset[2];
        } else {
            obj->familiar->scale[0] = ((plyr_data * *)gPlyrData)[obj->index]->familiar_offset[0];
            obj->familiar->scale[1] = ((plyr_data * *)gPlyrData)[obj->index]->familiar_offset[1];
            obj->familiar->scale[2] = ((plyr_data * *)gPlyrData)[obj->index]->familiar_offset[2];
            obj->familiar->node->scale[0] = ((plyr_data * *)gPlyrData)[obj->index]->familiar_offset[0];
            obj->familiar->node->scale[1] = ((plyr_data * *)gPlyrData)[obj->index]->familiar_offset[1];
            obj->familiar->node->scale[2] = ((plyr_data * *)gPlyrData)[obj->index]->familiar_offset[2];
        }
    }
    if (obj->familiar != NULL) {
        a = 0;
        b = 0;
        if (gGameMode == 0x4010 && (obj->flags & 0x80)) {
            MBTreeSetFlags((void *)obj->familiar->node, 2, 0);
        } else {
            MBTreeClearFlags((void *)obj->familiar->node, 2, 0);
            if (obj->act_bits & 0x10000000) {
                a = 1;
                b = 2;
            }
            AnimateATree(&obj->familiar, a, b);
        }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007E950.c ===== */
#pragma push
static inline s32 fn_8007E950_findSlot(u8 *obj) {
    s32 i;

    for (i = 0; i < 11; i++) {
        if (*(s32 *)(obj + i * 0x10 + 0x134) == 9 && *(u32 *)(obj + i * 0x10 + 0x13C) == 0x100000) {
            return i;
        }
    }
    return -1;
}

void MBRemoveNode(void *, s32);
static inline void fn_8007E950_open(u8 *obj, s32 slot) {
    f32 v[3];

    if (obj[slot + 0x1E0] == 2) {
        *(void **)(obj + 0x96C) = AtreeInit(AtreeMatch(sPowerupsBuf, "MIKEYPUP_ON", 1), obj + 0x96C, 0, 0);
        *(s16 *)(obj + 0x9A4) = 1;
        *(u8 **)(obj + 0xA14) = MBNewNode(gFxNodeRoot, gIdentityMatrix, 1);
        *(s32 *)(obj + 0xA18) = 0;
        MBNodeSetParent(**(void ***)(obj + 0x96C), *(u8 **)(obj + 0xA14));
        v[0] = *(f32 *)(obj + 0x64);
        v[1] = *(f32 *)(obj + 0x68);
        v[2] = *(f32 *)(obj + 0x6C);
        *(f32 *)(*(u8 **)(obj + 0xA14) + 0x30) = v[0];
        *(f32 *)(*(u8 **)(obj + 0xA14) + 0x34) = v[1];
        *(f32 *)(*(u8 **)(obj + 0xA14) + 0x38) = v[2];
        CopyMat4(*(u8 **)(obj + 0xA14), obj + 0x9B4);
        *(f32 *)(obj + 0x9F4) = *(f32 *)(*(u8 **)(obj + 0xA14) + 0x30);
        *(f32 *)(obj + 0x9F8) = *(f32 *)(*(u8 **)(obj + 0xA14) + 0x34);
        *(f32 *)(obj + 0x9FC) = *(f32 *)(*(u8 **)(obj + 0xA14) + 0x38);
        *(f32 *)(obj + 0xA04) = *(f32 *)(obj + 0x9F4);
        *(f32 *)(obj + 0xA08) = *(f32 *)(obj + 0x9F8);
        *(f32 *)(obj + 0xA0C) = *(f32 *)(obj + 0x9FC);
        *(s16 *)(obj + 0xA1C) = 2;
        obj[slot + 0x1E0] = 1;
    }
}

#pragma optimize_for_size on
void PlayerProcessMikeyPUP(u8 *obj) {
    u8 unused[8];
    s32 t = *(s16 *)(obj + 0xA1C);
    void *atree;
    s32 slot;
    s32 one;

    if (t == 2) {
        goto live;
    }
    if (t < 2) {
        if (t == 0) {
            return;
        }
        if (t >= 0) {
            goto hatch;
        }
        goto live;
    }
    if (t == 300) {
        goto despawn;
    }
    goto live;

hatch:
    slot = fn_8007E950_findSlot(obj);
    if (slot < 0) {
        return;
    }
    if (obj[slot + 0x1E0] != 2) {
        return;
    }
    atree = (void *)AtreeMatch(sPowerupsBuf, "MIKEYPUP_ON", 1);
    *(void **)(obj + 0x96C) = AtreeInit((void *)atree, obj + 0x96C, 0, 0);
    one = 1;
    *(s16 *)(obj + 0x9A4) = one;
    *(u8 **)(obj + 0xA14) = MBNewNode(gFxNodeRoot, gIdentityMatrix, 1);
    *(s32 *)(obj + 0xA18) = 0;
    MBNodeSetParent(**(void ***)(obj + 0x96C), *(u8 **)(obj + 0xA14));
    {
        f32 x = *(f32 *)(obj + 0x64);
        f32 y = *(f32 *)(obj + 0x68);
        f32 z = *(f32 *)(obj + 0x6C);
        *(f32 *)(*(u8 **)(obj + 0xA14) + 0x30) = x;
        *(f32 *)(*(u8 **)(obj + 0xA14) + 0x34) = y;
        *(f32 *)(*(u8 **)(obj + 0xA14) + 0x38) = z;
    }
    CopyMat4(*(u8 **)(obj + 0xA14), obj + 0x9B4);
    *(f32 *)(obj + 0x9F4) = *(f32 *)(*(u8 **)(obj + 0xA14) + 0x30);
    *(f32 *)(obj + 0x9F8) = *(f32 *)(*(u8 **)(obj + 0xA14) + 0x34);
    *(f32 *)(obj + 0x9FC) = *(f32 *)(*(u8 **)(obj + 0xA14) + 0x38);
    *(f32 *)(obj + 0xA04) = *(f32 *)(obj + 0x9F4);
    *(f32 *)(obj + 0xA08) = *(f32 *)(obj + 0x9F8);
    *(f32 *)(obj + 0xA0C) = *(f32 *)(obj + 0x9FC);
    *(s16 *)(obj + 0xA1C) = 2;
    obj[slot + 0x1E0] = one;
    return;

despawn:
    slot = fn_8007E950_findSlot(obj);
    AtreeDelete(obj + 0x96C);
    MBRemoveNode(*(u8 **)(obj + 0xA14), 1);
    *(u8 **)(obj + 0xA14) = NULL;
    *(s16 *)(obj + 0xA1C) = 0;
    obj[slot + 0x1E0] = 1;
    return;

live:
    MBTreeClearFlags(**(void ***)(obj + 0x96C), 2, 0);
    AnimateATree(obj + 0x96C, 0, 0);
    {
        s32 timer = *(s16 *)(obj + 0xA1C);
        if (timer < 0x3C && timer % 10 == 0) {
            StartGemFX(obj + 0xA04, rand() % 4 + 1);
        }
    }
    (*(s16 *)(obj + 0xA1C))++;
    slot = fn_8007E950_findSlot(obj);
    if (slot >= 0 && obj[slot + 0x1E0] == 2) {
        *(s16 *)(obj + 0xA1C) = 300;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007EC24.c ===== */
#pragma push
static inline void fn_8007EC24_spawn(BigapePowerupSpawn *e) {
    f32 pos[3];
    BigapePowerupInfo *t = &gOverlayPUPParams[e->type];
    pos[0] = e->x;
    pos[1] = e->y;
    pos[2] = e->z;
    AppendItemToLevel(t->name, t->flags, pos[0], pos[1], pos[2]);
}

#pragma push
#pragma optimize_for_size on
void AppendBigapePowerupsToScene(void) {
    BigapePowerupSpawn *e;
    s32 i;

    for (i = 0; i < giOverlayPUPCount; i++) {
        e = &fNewPUPDescs[i];
        if (InLevel(e->level) != 0) {
            fn_8007EC24_spawn(e);
        }
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_8007ECB0.c ===== */
#pragma push
#pragma exceptions on



typedef struct AppendedItemView {
    s32 *info;
    u8 pad4[0x30];
    f32 pos_x;
    f32 pos_y;
    f32 pos_z;
    u8 pad40[0x24];
    s32 node;
    u8 pad68[0x65];
    u8 minoff;
    u8 padCE[0x1E];
    s16 powerup_nograb;
} AppendedItemView;

#pragma optimize_for_size on
void AppendItemToLevel(const char *name, s32 arg1, f32 x, f32 y, f32 z) {
    char *buf;
    AppendedItemView *obj;
    f32 unused[6];

    appended_item_template.type = 1;
    appended_item_template.item.subtype = 9;
    appended_item_template.item.coltype = 1;
    buf = appended_item_template.item.desc;
    appended_item_template.item.colflags = 0;
    appended_item_template.item.radius = 0.5f;
    appended_item_template.item.height = 2.0f;
    appended_item_template.item.coloffset[0] = appended_item_template.item.coloffset[1] = appended_item_template.item.coloffset[2] = appended_item_template.item.zdim = appended_item_template.item.xdim = 0.0f;
    sprintf(buf, (char *)name);
    appended_item_template.item.mbflags = 0;
    appended_item_template.item.properties = arg1;
    appended_item_template.item.value = 0;
    appended_item_template.item.armor = -1;
    appended_item_template.item.hitpoints = 0;
    appended_item_template.item.activetype = 0x10;
    appended_item_template.item.activeoff = 0;
    appended_item_template.item.activeon = 0x1E;
    appended_item_template.item.atreeheader = (void *)AtreeMatch(sPowerupsBuf, buf, 0);
    obj = (void *)AddItem(&appended_item_template, 0);
    obj->minoff = 0;
    MBTreeClearFlags((void *)obj->node, 2, 0);
    if (*obj->info == 1) {
        obj->powerup_nograb = 0x3C;
    }
    obj->pos_x = x;
    obj->pos_y = y;
    obj->pos_z = z;
    AddItemSub(obj);
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007EDE8.c ===== */
#pragma push
#pragma exceptions on

typedef struct SeeThruNodeView {
    u8 pad_0x0[0x30];
    f32 pos[3];
    u8 pad_0x3C[0x4];
    f32 scale[3];
    u8 pad_0x4C[0x28];
    struct SeeThruNodeView *parent;
} SeeThruNodeView;

typedef struct SeeThruAnodeView {
    SeeThruNodeView *obj;
} SeeThruAnodeView;

typedef struct {
    SeeThruAnodeView *node;
    u8 pad_0x4[0x44];
} SeeThruAtreeSlot;

typedef struct {
    u8 pad_0x0[0xC];
    f32 radius;
} SeeThruItemInfoView;

typedef struct {
    SeeThruItemInfoView *info;
    u8 pad_0x4[0x40];
    f32 pos[3];
    u8 pad_0x50[0x14];
    SeeThruNodeView *obj;
    u8 pad_0x68[0x74];
    s16 anim;
    u8 pad_0xDE[0xE];
    s16 count;
    u8 pad_0xEE[0x2];
} SeeThruItemView;

typedef struct {
    s32 type;
    s32 arg;
    s16 list[34];
    char *name;
} SeeThruItemDef;

typedef struct {
    u8 pad_0x0[0x68];
    SeeThruItemDef *defs;
} SeeThruWorldInfoView;


void AudioPlayerXray(s32 player);

static inline void setDef_8007EDE8(s32 n, s32 *anim, SeeThruItemDef **def) {
    *anim = n;
    *def = &(*(SeeThruWorldInfoView *)&gWorldInfo).defs[n];
}

static inline void detach_8007EDE8(s32 player) {
    if (((SeeThruItemView * *)gSeeThruItem)[player] != NULL && ((SeeThruItemView * *)gSeeThruItem)[player]->obj != NULL) {
        MBNodeSetParent(((SeeThruItemView * *)gSeeThruItem)[player]->obj, ((SeeThruNodeView * *)gSeeThruItemParent)[player]);
        MBTreeSetAlpha(((SeeThruItemView * *)gSeeThruItem)[player]->obj, 0, 1);
        CopyMat3(((SeeThruNodeView * *)gSeeThruSavedNode)[player], ((SeeThruItemView * *)gSeeThruItem)[player]->obj);
        ((SeeThruItemView * *)gSeeThruItem)[player]->obj->pos[0] = ((SeeThruNodeView * *)gSeeThruSavedNode)[player]->pos[0];
        ((SeeThruItemView * *)gSeeThruItem)[player]->obj->pos[1] = ((SeeThruNodeView * *)gSeeThruSavedNode)[player]->pos[1];
        ((SeeThruItemView * *)gSeeThruItem)[player]->obj->pos[2] = ((SeeThruNodeView * *)gSeeThruSavedNode)[player]->pos[2];
    }
}

#pragma optimize_for_size on
void do_see_thru(u8 *obj) {
    SeeThruItemView *ent = NULL;
    s32 player = *(s32 *)obj;
    s32 idx;
    char *name;
    s32 anim;
    SeeThruItemDef *def;
    s32 changed;
    s32 i;
    s32 unused[4]; /* the original's frame has 16 more bytes */

    if ((*(SeeThruItemView * *)&sItems) == NULL)
        return;

    idx = ClosestChest(obj);
    if (idx >= 0) {
        ent = &(*(SeeThruItemView * *)&sItems)[idx];
        if (PointVisible(2.0f * ent->info->radius, ent->pos) == 0)
            ent = NULL;
    }

    if (ent != NULL) {
        setDef_8007EDE8(ent->anim, &anim, &def);
        while (def->type == -1) {
            setDef_8007EDE8(def->list[RandItemIdx(idx, def->arg, 0)], &anim, &def);
        }
        if (def->type == 4)
            name = (*(char * *)&sDeathIconAtree);
        else if (def->type == 1 && def->arg == 2 && ent->count > 1)
            name = (*(char * *)&sKeyringAtree);
        else
            name = def->name;

        for (i = 0; i < 4; i++) {
            if (i != player && ((SeeThruItemView * *)gSeeThruItem)[i] == ent)
                name = NULL;
        }

        if (name != NULL) {
            changed = 0;
            if (((SeeThruItemView * *)gSeeThruItem)[player] != ent) {
                detach_8007EDE8(player);
                MBTreeSetAlpha((void *)ent->obj, 0xC0, 1);
                ((SeeThruNodeView * *)gSeeThruItemParent)[player] = ent->obj->parent;
                MBNodeSetParent(((SeeThruNodeView * *)gSeeThruSavedNode)[player], ((SeeThruNodeView * *)gSeeThruItemParent)[player]);
                CopyMat3((void *)ent->obj, ((SeeThruNodeView * *)gSeeThruSavedNode)[player]);
                ((SeeThruNodeView * *)gSeeThruSavedNode)[player]->pos[0] = ent->obj->pos[0];
                ((SeeThruNodeView * *)gSeeThruSavedNode)[player]->pos[1] = ent->obj->pos[1];
                ((SeeThruNodeView * *)gSeeThruSavedNode)[player]->pos[2] = ent->obj->pos[2];
                CopyMat4((void *)gIdentityMatrix, ent->obj);
                ((SeeThruItemView * *)gSeeThruItem)[player] = ent;
                changed = 1;
            }
            if ((changed && ((SeeThruAtreeSlot *)gSeeThruAtree)[player].node == NULL) || anim != gSeeThruAnim[player]) {
                gSeeThruAnim[player] = anim;
                if (((SeeThruAtreeSlot *)gSeeThruAtree)[player].node != NULL)
                    AtreeDelete(&((SeeThruAtreeSlot *)gSeeThruAtree + (player))->node);
                ((SeeThruAtreeSlot *)gSeeThruAtree)[player].node = AtreeInit(name, &((SeeThruAtreeSlot *)gSeeThruAtree + (player))->node, 0, 0x80);
                MBTreeSetFlags(((SeeThruAtreeSlot *)gSeeThruAtree)[player].node->obj, 8, 0);
                ((SeeThruAtreeSlot *)gSeeThruAtree)[player].node->obj->scale[0] = 0.65f;
                ((SeeThruAtreeSlot *)gSeeThruAtree)[player].node->obj->scale[1] = 0.65f;
                ((SeeThruAtreeSlot *)gSeeThruAtree)[player].node->obj->scale[2] = 0.65f;
                changed = 1;
            }
            if (changed) {
                MBNodeSetParent(((SeeThruNodeView * *)gSeeThruObj)[player], NULL);
                MBNodeSetParent(((SeeThruItemView * *)gSeeThruItem)[player]->obj, NULL);
                MBNodeSetParent(((SeeThruAtreeSlot *)gSeeThruAtree)[player].node->obj, ((SeeThruNodeView * *)gSeeThruSavedNode)[player]);
                MBNodeSetParent(((SeeThruNodeView * *)gSeeThruObj)[player], ((SeeThruNodeView * *)gSeeThruSavedNode)[player]);
                MBNodeSetParent(((SeeThruItemView * *)gSeeThruItem)[player]->obj, ((SeeThruNodeView * *)gSeeThruSavedNode)[player]);
                AudioPlayerXray(player);
            }
            MBTreeClearFlags(((SeeThruNodeView * *)gSeeThruObj)[player], 1, 0);
        } else {
            gSeeThruAnim[player] = -1;
        }
    } else {
        gSeeThruAnim[player] = -1;
    }

    if (gSeeThruAnim[player] == -1) {
        if (((SeeThruAtreeSlot *)gSeeThruAtree)[player].node != NULL)
            AtreeDelete(&((SeeThruAtreeSlot *)gSeeThruAtree + (player))->node);
        MBTreeSetFlags(((SeeThruNodeView * *)gSeeThruObj)[player], 1, 0);
        detach_8007EDE8(player);
        ((SeeThruItemView * *)gSeeThruItem)[player] = NULL;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007F32C.c ===== */
#pragma push
#pragma exceptions on
typedef struct ChestItemView {
    s32 *info;
    u8 pad_0x4[0x30];
    f32 pos_x;
    f32 pos_y;
    f32 pos_z;
    u8 pad_0x40[0x84];
    s16 active;
    u8 pad_0xC6[0x2];
    s8 action;
    u8 pad_0xC9[0x4];
    s8 minoff;
    u8 pad_0xCE[0xE];
    s16 container_index;
    u8 pad_0xDE[0x12];
} ChestItemView;


s32 NextGridEnemy(void);
void StartEnemyGrid(f32 *pos, f32 r);


static inline void sub_8007F32C(f32 *out, f32 *a, f32 *b) {
    out[0] = a[0] - b[0];
    out[1] = a[1] - b[1];
    out[2] = a[2] - b[2];
}

static inline f32 len_8007F32C(f32 *v) {
    return sqrtf_8007F32C(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

#pragma optimize_for_size on
s32 ClosestChest(u8 *obj) {
    f32 best = 10.0f;
    s32 result = -1;
    s32 i;
    ChestItemView *p;
    s32 *s;
    s32 *t;
    f32 d;
    f32 v[3];
    f32 pos[3];

    StartEnemyGrid((f32 *)(obj + 0x44), best);
    while ((i = NextGridEnemy()) >= 0) {
        p = &(*(ChestItemView * *)&sItems)[i];
        s = p->info;
        if (p->active != -1 && *s == 2 && p->minoff == 0 && p->action == 0) {
            t = (s32 *)((u8 *)(*(WorldInfo *)&gWorldInfo).iteminfo + p->container_index * 0x50);
            if (*t == -1 || *t == 4 || *t == 1) {
                sub_8007F32C(v, &p->pos_x, (f32 *)(obj + 0x44));
                d = len_8007F32C(v);
                if (d < best) {
                    best = d;
                    result = i;
                }
            }
        }
    }
    return result;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007F4A8.c ===== */
#pragma push
/* Functions from 0x8007F4A8 to 0x8007F704, found by decomp-toolkit. */
typedef struct PlayerPowerupSlotView {
    f32 timeleft;
    s32 type;
    f32 attributeadd;
    s32 specialflags;
} PlayerPowerupSlotView;

typedef struct PlayerPowerupStateView {
    s32 index;
    u8 pad_0x4[0x12C];
    PlayerPowerupSlotView powerup[11];
    u8 powerup_state[11];
} PlayerPowerupStateView;


#pragma optimize_for_size on
s32 player_get_powerup_state(PlayerPowerupStateView *p, s32 type, s32 mask, f32 amount) {
    s32 i;
    s32 ret = 0;

    for (i = 0; i < 11; i++) {
        if (0.0 != p->powerup[i].timeleft && p->powerup[i].type == type &&
            (p->powerup[i].specialflags & mask)) {
            break;
        }
    }
    if (i < 11) {
        ret = (s32)p->powerup[i].attributeadd;
        if ((s32)p->powerup[i].attributeadd < 0) {
            ret = 1;
        } else if (gCurWorldIdx != 0xD) {
            if (amount < 0.0f) {
                p->powerup[i].attributeadd = 0.0f;
            } else {
                p->powerup[i].attributeadd -= amount;
            }
            if (p->powerup[i].attributeadd <= 0.0f) {
                p->powerup[i].timeleft = 0.0f;
            }
        }
    }
    return ret;
}
#pragma optimize_for_size reset
#pragma optimize_for_size on
#pragma opt_strength_reduction off
void PlayerAddPowerup(PlayerPowerupStateView *p, s32 type, s32 mask, f32 amount, f32 scale) {
    f32 best = -2.0f;
    s32 bestIdx = 0;
    f32 value = scale * ((plyr_data * *)gPlyrData)[*(s32 *)p]->powerup_time;
    s32 i;
    f32 t;

    for (i = 0; i < 11; i++) {
        if (p->powerup[i].type == type && p->powerup[i].specialflags == mask) {
            if (amount > 0.0) {
                p->powerup[i].attributeadd += amount;
            }
            if (p->powerup[i].timeleft >= 0.0f && value > 0.0) {
                p->powerup[i].timeleft = 0.5 * value + p->powerup[i].timeleft;
            } else if (value < 0.0) {
                p->powerup[i].timeleft = value;
            }
            if (mask & 8) {
                xray_time_total = p->powerup[i].timeleft;
            }
            return;
        }
    }
    for (i = 0; i < 11; i++) {
        t = p->powerup[i].timeleft;
        if (t < 0.0f) {
            if (p->powerup[i].type == type) {
                t = -1.0f;
            } else {
                t = -2.0f;
            }
        }
        if (-2.0 == best || 0.0 == t || (t >= 0.0 && t < best)) {
            best = t;
            bestIdx = i;
        }
        if (0.0 == best) {
            break;
        }
    }
    p->powerup[bestIdx].timeleft = value;
    p->powerup[bestIdx].type = type;
    p->powerup[bestIdx].attributeadd = amount;
    p->powerup[bestIdx].specialflags = mask;
    if (mask & 8) {
        xray_time_total = value;
    }
    p->powerup_state[bestIdx] = 1;
}
#pragma opt_strength_reduction reset
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007F704.c ===== */
#pragma push
typedef struct SpeedAddEntry {
    /* 0x00 */ f32 speed_add;
    /* 0x04 */ u8 pad_0x4[0x14];
} SpeedAddEntry;

typedef struct PlayerIncSpeedView {
    /* 0x000 */ u8 pad_0x0[0xC];
    /* 0x00C */ s32 character;
    /* 0x010 */ u8 pad_0x10[0xA94];
    /* 0xAA4 */ SpeedAddEntry save_speed_add[1];
} PlayerIncSpeedView;


void PlayerIncSpeed(PlayerIncSpeedView *arg0, s32 arg1) {
    arg0->save_speed_add[arg0->character].speed_add += arg1;
    PlayerUpdateAtts((void *)arg0, arg0->character, 0);
}
#pragma pop

/* ===== auto/text_8007F760.c ===== */
#pragma push
typedef struct {
    f32 magic_add;
    u8 pad[0x14];
} MagicAddEntry;

typedef struct PlayerIncMagicView {
    u8 pad0[0xC];
    s32 character;
    u8 pad10[0xAA0 - 0x10];
    MagicAddEntry save_magic_add[1];
} PlayerIncMagicView;

void PlayerIncMagic(PlayerIncMagicView *arg0, s32 arg1) {
    arg0->save_magic_add[arg0->character].magic_add += arg1;
    PlayerUpdateAtts((void *)arg0, arg0->character, 0);
}
#pragma pop

/* ===== auto/text_8007F7BC.c ===== */
#pragma push
typedef struct {
    f32 armor_add;
    f32 magic_add;
    u8 pad[0x10];
} ArmorAddEntry;

typedef struct PlayerIncArmorView {
    u8 pad0[0xC];
    s32 character;
    u8 pad10[0xA9C - 0x10];
    ArmorAddEntry save_armor_add[1];
} PlayerIncArmorView;

void PlayerIncArmor(PlayerIncArmorView *arg0, s32 arg1) {
    arg0->save_armor_add[arg0->character].armor_add += arg1;
    PlayerUpdateAtts((void *)arg0, arg0->character, 0);
}
#pragma pop

/* ===== auto/text_8007F818.c ===== */
#pragma push
typedef struct {
    f32 fight_add;
    f32 armor_add;
    u8 pad[0x10];
} FightAddEntry;

typedef struct PlayerIncFightView {
    u8 pad0[0xC];
    s32 character;
    u8 pad10[0xA98 - 0x10];
    FightAddEntry save_fight_add[1];
} PlayerIncFightView;

void PlayerIncFight(PlayerIncFightView *arg0, s32 arg1) {
    arg0->save_fight_add[arg0->character].fight_add += arg1;
    PlayerUpdateAtts((void *)arg0, arg0->character, 0);
}
#pragma pop

/* ===== auto/text_8007F874.c ===== */
#pragma push
typedef struct PlayerAttAddsEntry {
    u8 pad_0x0[0x8];
    f32 fight_add;
    f32 armor_add;
    f32 magic_add;
    f32 speed_add;
} PlayerAttAddsEntry;

typedef struct PlayerUpdateAttsView {
    s32 index;
    u8 pad_0x4[0x8];
    s32 character;
    u8 pad_0x10[0xE0];
    u32 hidden_code;
    f32 att_fight;
    f32 att_armor;
    f32 att_magic;
    f32 att_speed;
    u8 pad_0x104[0xA90 - 0x104];
    PlayerAttAddsEntry save_atts[1];
    u8 pad_0xAA8[0x3324 - 0xAA8];
    s32 level;
} PlayerUpdateAttsView;



#define MIN(a, b) ((a) < (b) ? (a) : (b))

#pragma optimize_for_size on
void PlayerUpdateAtts(PlayerUpdateAttsView *p, s32 idx, PlayerAttAddsEntry *e) {
    s32 type = p->index;
    f32 v;

    if (p->character == 2 && p->hidden_code == (*(u32 *)&player_sumner_desc)) {
        p->att_speed = p->att_magic = p->att_armor = p->att_fight = 999.0f;
        return;
    }
    if (e == NULL) {
        e = &p->save_atts[idx];
    }
    LoadPlyrData(type, idx, 0);
    v = ((plyr_data * *)gPlyrData)[type]->fight_min + (f32)((p->level - 1) * 5);
    v = MIN(v, ((plyr_data * *)gPlyrData)[type]->fight_max);
    p->att_fight = MIN(v + e->fight_add, 999.0);
    v = ((plyr_data * *)gPlyrData)[type]->armor_min + (f32)((p->level - 1) * 5);
    v = MIN(v, ((plyr_data * *)gPlyrData)[type]->armor_max);
    p->att_armor = MIN(v + e->armor_add, 999.0);
    v = ((plyr_data * *)gPlyrData)[type]->magic_min + (f32)((p->level - 1) * 5);
    v = MIN(v, ((plyr_data * *)gPlyrData)[type]->magic_max);
    p->att_magic = MIN(v + e->magic_add, 999.0);
    v = ((plyr_data * *)gPlyrData)[type]->speed_min + (f32)((p->level - 1) * 5);
    v = MIN(v, ((plyr_data * *)gPlyrData)[type]->speed_max);
    p->att_speed = MIN(v + e->speed_add, 999.0);
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007FAB4.c ===== */
#pragma push

#pragma exceptions on
#pragma optimize_for_size on
void SetPlayerWindows(s32 arg0) {
    s32 i;
    s32 alpha;
    s32 j;

    alpha = arg0 ? 0xFF : 0;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 6; j++) {
            if (frame_blit[i][j] != NULL) {
                MBBlitSetAlpha((void *)frame_blit[i][j], alpha);
            }
        }
        for (j = 0; j < 12; j++) {
            if (rune_blit[i][j] != NULL) {
                MBBlitSetAlpha((void *)rune_blit[i][j], alpha);
            }
        }
        for (j = 0; j < 8; j++) {
            if (crystal_blit[i][j] != NULL) {
                MBBlitSetAlpha((void *)crystal_blit[i][j], alpha);
            }
        }
        for (j = 0; j < 4; j++) {
            if (key_blit[i][j] != NULL) {
                MBBlitSetAlpha((void *)key_blit[i][j], alpha);
            }
        }
        if (rune13_blit[i] != NULL) {
            MBBlitSetAlpha((void *)rune13_blit[i], alpha);
        }
        if (hod_blit[i] != NULL) {
            MBBlitSetAlpha((void *)hod_blit[i], alpha);
        }
        if (quest_blit[i] != NULL) {
            MBBlitSetAlpha((void *)quest_blit[i], alpha);
        }
        for (j = 0; j < 7; j++) {
            MBBlitSetAlpha((void *)pm_blit[i][j], alpha);
        }
    }
    player_windows_on = arg0;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8007FC80.c ===== */
#pragma push
#pragma optimize_for_size on
#pragma exceptions on



void mbBlitCalcY(void *, s32);

static inline void **fn_8007FC80_icon(GotIt *e) {
    return &e->blit1;
}

static inline void **fn_8007FC80_label(GotIt *e) {
    return &e->blit2;
}

void do_got_it_8007FC80(void) {
    GotIt *e;
    s32 i;
    s32 x;
    void **p;
    s32 y;
    char buf[36];
    s32 unused[1];
    s32 type;
    s32 t;

    for (i = 0; i < 24; i++) {
        e = ((GotIt *)got_it + (i));
        type = e->player;
        switch (e->state) {
        case -1:
            e->state = 0;
            p = fn_8007FC80_icon(e);
            if (*p) {
                MBRemoveBlit((void *)*p);
                *p = NULL;
                p = fn_8007FC80_label(e);
                MBRemoveBlit((void *)*p);
                *p = NULL;
            }
            break;
        case 0:
            break;
        case 4:
            p = fn_8007FC80_icon(e);
            if (*p) {
                mbBlitCalcRect(*p, NULL, &y, NULL);
                y += gFrameTicks;
                t = y;
                if (t >= 400) {
                    e->state = -1;
                }
                mbBlitCalcY(*p, t);
                mbBlitCalcY(e->blit2, y + 16);
            }
            break;
        case 3:
            if ((e->timer -= gFrameTicks) <= 0) {
                e->state++;
            }
            break;
        case 2:
            p = fn_8007FC80_icon(e);
            if (*p) {
                mbBlitCalcRect(*p, NULL, &y, NULL);
                y -= gFrameTicks;
                if (y <= 0x130) {
                    y = 0x130;
                    e->state++;
                    e->timer = 90;
                }
                mbBlitCalcY(*p, y);
                mbBlitCalcY(e->blit2, y + 16);
            }
            break;
        case 1:
            x = box_lx[type];
            sprintf(buf, "S3");
            switch (e->type) {
            case 2:
                e->blit1 = MBNewBlit(buf, x, 0);
                if (e->count > 1) {
                    e->blit2 = MBNewBlit("KEY_RING", x, 0);
                } else {
                    e->blit2 = MBNewBlit("KEY", x, 0);
                }
                break;
            case 3:
                e->blit1 = MBNewBlit(buf, x, 0);
                if (e->count >= 100) {
                    e->blit2 = MBNewBlit("MEAT", x, 0);
                } else if (e->count <= -100) {
                    e->blit2 = MBNewBlit("BADMEAT", x, 0);
                } else if (e->count >= 0) {
                    e->blit2 = MBNewBlit("FRUIT", x, 0);
                } else {
                    e->blit2 = MBNewBlit("BADFRUIT", x, 0);
                }
                break;
            case 4:
                e->blit1 = MBNewBlit(buf, x, 0);
                e->blit2 = MBNewBlit("MAGIC", x, 0);
                break;
            case 1:
                e->blit1 = MBNewBlit(buf, x, 0);
                if (gCurWorldIdx == 12) {
                    e->blit2 = MBNewBlit("COINHUD", x, 0);
                } else if (e->count > 10) {
                    e->blit2 = MBNewBlit("GOLD", x, 0);
                } else {
                    e->blit2 = MBNewBlit("JUNK", x, 0);
                }
                break;
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
                e->blit1 = MBNewBlit(buf, x, 0);
                e->blit2 = MBNewBlit("SPECIALS", x, 0);
                break;
            case 10:
                e->blit1 = MBNewBlit(buf, x, 0);
                e->blit2 = MBNewBlit("RUNESTONE", x, 0);
                break;
            case 15:
                e->blit1 = MBNewBlit(buf, x, 0);
                e->blit2 = MBNewBlit("CRYSTAL", x, 0);
                break;
            case 16:
                e->blit1 = MBNewBlit(buf, x, 0);
                e->blit2 = MBNewBlit("GOLDNICON", x, 0);
                break;
            case 13:
                e->blit1 = MBNewBlit(buf, x, 0);
                e->blit2 = MBNewBlit("LEGEND", x, 0);
                break;
            default:
                e->state = 0;
                return;
            }
            p = fn_8007FC80_icon(e);
            if (*p) {
                mbBlitProject((void *)*p, 0x80, 0);
                mbBlitCalcWidth((void *)*p, x, 0x180, 63980.0f);
            }
            p = fn_8007FC80_label(e);
            if (*p) {
                mbBlitProject((void *)*p, 0x80, 0);
                mbBlitCalcWidth((void *)*p, x, 0x190, 63979.0f);
            }
            e->state++;
            break;
        }
    }
}
#pragma pop

/* ===== auto/text_80080158.c ===== */
#pragma push
#pragma exceptions on



static inline void freeHandle(void **p) {
    if (*p != NULL) {
        MBRemoveBlit((void *)*p);
        *p = NULL;
    }
}

#pragma push
#pragma optimize_for_size on
void kill_got_it(s32 arg0) {
    s32 i;

    for (i = 0; i < 0x18; i++) {
        if (arg0 == got_it[i].player) {
            got_it[i].state = 0;
            freeHandle(&got_it[i].blit1);
            freeHandle(&got_it[i].blit2);
        }
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_800801EC.c ===== */
#pragma push
/* Functions from 0x800801EC to 0x80080270, found by decomp-toolkit. */



#pragma push
#pragma optimize_for_size on
void add_got_it(s32 arg0, s32 arg1, s32 arg2) {
    GotIt *p;
    s32 i;

    p = ((GotIt *)got_it);
    for (i = 0; i < 0x18; i++, p++) {
        if (p->state == 0) {
            break;
        }
    }
    if (i >= 0x18) {
        return;
    }
    switch (arg1) {
    case 1: case 2: case 3: case 4: case 5:
    case 6: case 7: case 8: case 9: case 10:
    case 13:
    case 15: case 16:
        p->state = 1;
        p->player = arg0;
        p->type = arg1;
        p->count = arg2;
        p->timer = 0;
        break;
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_80080270.c ===== */
#pragma push

#pragma push
#pragma optimize_for_size on
void init_got_it(void) {
    GotIt *p;
    s32 i;

    p = ((GotIt *)got_it);
    for (i = 0; i < 0x18; i++, p++) {
        p->state = 0;
        if (p->blit2 != NULL) {
            MBRemoveBlit((void *)p->blit2);
            p->blit2 = NULL;
        }
        if (p->blit1 != NULL) {
            MBRemoveBlit((void *)p->blit1);
            p->blit1 = NULL;
        }
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_800802E4.c ===== */
#pragma push
#pragma optimize_for_size on
void UpdatePlayerWorldMat(u8 *arg0, s32 arg1) {
    if (!(*(s16 *)(arg0 + 0x964) & 0x20)) {
        UpdateObjWorldMat(arg0 + 0x14);
        if (arg1 != 0) {
            UpdateObjOffsets(arg0 + 0x14, arg0 + 0x844, arg0 + 0x838);
        }
    }
}
#pragma pop

/* ===== auto/text_8008033C.c ===== */
#pragma push





// the file's .data and .bss have to be defined here for mwcc to address each from
// one base; only the layout is right so far, not the values


// stores the name of the first item the selected entry qualifies for
static inline void fn_8008033C_update(s32 arg0, s32 n) {
    Player *p = &gPlayers[arg0];
    MiniInvState *sel = &mini_inv[arg0];
    s32 idx = sel->selection;
    s32 j;
    s32 last;
    char *name;

    for (j = 0; j < n; j++) {
        sel->label_string = mini_inv_items[j].name;
        if ((mini_inv_items[j].specialflags & (s32)p->powerup[idx].specialflags) == mini_inv_items[j].specialflags && p->powerup[idx].type == mini_inv_items[j].type) {
            break;
        }
    }
    if (j >= mini_inv_item_count) {
        last = mini_inv_item_count - 1;
        name = mini_inv_items[last].name;
        mini_inv[arg0].label_string = name;
    }
}

#pragma optimize_for_size on
void AudioCursorSelect(void);
void AudioCursorH(void);
void AudioCursorV(void);
#pragma exceptions on
void mini_inventory_update(s32 arg0) {
    Player *p = &gPlayers[arg0];
    MiniInvState *sel;
    u8 changed;
    s32 r;

    if (gGameMode != 0x4010 || gGameBusy != 0) {
        return;
    }
    sel = &mini_inv[arg0];
    changed = 0;
    if (sel->state == 1) {
        if (0.0 == p->powerup[sel->selection].timeleft || (PlayerControl[arg0].edges & 0x10000000)) {
            AudioCursorH();
            changed = 1;
            r = mini_inventory_find_previous_selectable_item(arg0);
            if (r == -1) {
                sel->state = 3;
                sel->transition_counter = 0;
            } else {
                sel->selection = r;
            }
        }
        if (PlayerControl[arg0].edges & 0x20000000) {
            AudioCursorH();
            changed = 1;
            r = mini_inventory_find_next_selectable_item(arg0);
            if (r == -1) {
                sel->selection = -1;
                sel->state = 3;
                sel->transition_counter = 0;
            } else {
                sel->selection = r;
            }
        }
        if (PlayerControl[arg0].edges & 0x40000000) {
            AudioCursorSelect();
            if (p->powerup_state[sel->selection] != 2) {
                p->powerup_state[sel->selection] = 2;
            } else {
                p->powerup_state[sel->selection] = 3;
            }
        }
        if ((PlayerControl[arg0].edges & 0x80000000) && sel->state == 1) {
            AudioCursorV();
            sel->state = 3;
            changed = 1;
            sel->transition_counter = 0;
        }
    } else if (PlayerControl[arg0].edges & 0x40000000) {
        AudioCursorV();
        if (sel->state == 0) {
            if (sel->selection == -1) {
                r = mini_inventory_find_previous_selectable_item(arg0);
                if (r >= 0) {
                    sel->selection = r;
                    fn_8008033C_update(arg0, mini_inv_item_count);
                }
            }
            if (sel->selection >= 0) {
                sel->state = 2;
                changed = 1;
                sel->transition_counter = 0;
            }
        }
    }
    switch (sel->state) {
    case 0:
        break;
    case 2:
        if (sel->transition_counter < 0x80) {
            sel->transition_counter += gFrameTicks * 4;
            if (sel->transition_counter > 0x80) {
                sel->transition_counter = 0x80;
            }
        } else {
            sel->state = 1;
        }
        break;
    case 1:
        mini_inventory_draw_label(arg0);
        if (changed) {
            fn_8008033C_update(arg0, mini_inv_item_count);
        }
        break;
    case 3:
        if (sel->transition_counter < 0x80) {
            sel->transition_counter += gFrameTicks * 4;
            if (sel->transition_counter > 0x80) {
                sel->transition_counter = 0x80;
            }
        } else {
            sel->state = 0;
        }
        break;
    }
}
#pragma pop

/* ===== auto/text_80080718.c ===== */
#pragma push





#pragma exceptions on
#pragma opt_propagation off
void mini_inventory_draw_label(s32 arg0) {
    MiniInvState *e = &mini_inv[arg0];
    char *str = mini_inv[arg0].label_string;
    if (str != NULL) {
        s32 x = mini_inv[arg0].center_x[0] + 0xC;
        s32 y = mini_inv[arg0].center_y[0] - 0x19;
        y += 0x80 - e->transition_counter;
        switch (gPlayers[arg0].powerup_state[e->selection]) {
        case 1:
        case 3:
            DrawTextKeepScale(0.45f, x, y, 6, 0xFFFFFF, str);
            break;
        case 2:
            DrawGlowText(0.45f, x, y, str);
            break;
        }
    }
}
#pragma pop

/* ===== auto/text_800807CC.c ===== */
#pragma push
/* Functions from 0x800807CC to 0x800808D4, found by decomp-toolkit. */





#pragma optimize_for_size on
s32 mini_inventory_find_previous_selectable_item(s32 arg0) {
    s32 cur = mini_inv[arg0].selection;
    Player *p = ((Player *)gPlayers + (arg0));
    s32 n = 0;
    s32 i = cur;

    if (cur >= 0) {
        i--;
    }
    if (i == -1) {
        i = 9;
    }
    while (0.0 == p->powerup[i].timeleft) {
        i--;
        n++;
        if (i == -1) {
            i = 9;
        }
        if (n >= 10) {
            return -1;
        }
    }
    return i;
}
s32 mini_inventory_find_next_selectable_item(s32 arg0) {
    s32 cur = mini_inv[arg0].selection;
    Player *p = ((Player *)gPlayers + (arg0));
    s32 n = 0;
    s32 i = cur;

    i++;
    if (i >= 10) {
        i = 0;
    }
    while (0.0 == p->powerup[i].timeleft) {
        i++;
        n++;
        if (i >= 10) {
            i = 0;
        }
        if (n >= 10) {
            return -1;
        }
    }
    return i;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800808D4.c ===== */
#pragma push
void mini_inventory_setup(void) {
    inventory_model = 0;
    inventory_model = MBOX_LoadModelFixed("INVENTORY", 0, 0, 0, -1);
    ShopLoadData();
}
#pragma pop

