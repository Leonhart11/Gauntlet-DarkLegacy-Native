#include "common.h"
#include "code/game/items.h"

#include "code/mb/ml_text.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/ml_mem.h"
#include "code/game/recorder.h"
#include "code/game/main.h"
#include "code/mb/mb_util.h"
#include "code/mb/mb_struct.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_particle.h"
#include "code/mb/mb_blit.h"
#include "code/mb/pb_utils.h"
#include "code/mb/pb_attribute.h"
#include "code/game/auxanim.h"
#include "code/game/action.h"
#include "code/game/atree.h"
#include "code/game/sounds.h"
#include "code/game/glue.h"
#include "code/game/dyngrid.h"
#include "code/game/world.h"
#include "code/game/tower.h"
#include "code/game/camera.h"
#include "code/game/gauntworld.h"
#include "code/mb/vsprintf.h"
#include "code/game/memcard.h"
#include "game/libc.h"
/*
 * player.c: Xbox PLAYER.OBJ. Per-player game logic and the in-game player HUD:
 * parent/grab attachment, the HUD writers (health, gold, items, rune stones,
 * power meter, "IT" tag), experience and level math, potion magic, the
 * per-frame driver do_players, damage/death/lifecycle, the save image, model
 * loading, powerups, see-thru, the got-it ticker and the mini-inventory.
 * Sections: config/GUNE5D/splits.txt (.text 0x800745D0..0x8008091C, 92
 * functions); get_player_pos at 0x8008091C starts PMOTION.OBJ.
 *
 * Every GC function name is in the Xbox PLAYER.OBJ list (do_got_it is
 * static there, global here). The GC order differs from the Xbox order:
 * PlayerIncSpeed/Magic/Armor/Fight are in reverse.
 * Xbox PLAYER.OBJ functions without a GC symbol: some are inline helpers
 * here (advance_ok, WriteName, hide_power_meter, def_char_type, UserYes,
 * player_dies, anybody_playing, SetDebugNode, clearDebugNode, end_see_thru,
 * PlayerProcessScale, replace_player_geo, load_player_atts; ExpToLevel,
 * LevelToExp and player_max_health also have inline Copy versions; SetPlayerLevel
 * is static and inlined into load_player_geo); the
 * rest (CopyPlayer, DropMikey, GetArmor/Fight/Magic/MissileDmg/MissileSpd/
 * Speed, IncAtt, IncLevel, LevelDeltaExp,
 * ReplaceTree,
 * del_item_blits, drop_keys, init_player_powerups,
 * save_player_atts, mini_inventory_hide/setup/
 * set_all_blithides/set_alpha/set_blithide/set_selection_info/setup_display,
 * player_find_powerup_from_typemask, player_max_att, player_set_continue,
 * player_set_intower, power_bar_state,
 * reset_player_powerups, write_health) are not
 * reconstructed as separate functions.
 */

#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/pmotion.h"
#include "code/game/combat.h"
#include "code/game/boss.h"
#include "code/game/bosscam.h"
#include "code/game/shop.h"
#include "code/game/btext.h"
#include "code/game/tutorial.h"
#include "code/game/message.h"
#include "code/game/menu.h"
#include "code/game/options.h"
#include "code/game/attract.h"
#include "code/game/auxscreen.h"
#include "code/game/select.h"
#include "code/game/gamemain.h"
#include "code/game/player.h"
#include "code/game/sfx.h"
#include "game/mbobject.h"
#include "code/game/enemy.h"
#include "code/game/psfx.h"
#include "game/vec3f.h"
#ifdef PLATFORM_PC
#include "../../../port/host/coop.h"
#include "../../../port/host/net_game.h"
#include "../../../port/host/spectate.h"
#include "../../../port/host/cols.h"
#include "../../../port/host/recolor.h"
#include "../../../port/host/items_pc.h"

/* Players 5 to 8 bring four more colours: teal, Tyrian purple, orange-red and white. The disc has no art for them, so
   each borrows the files, names and voices of one of the four old colours and its pictures are recoloured as they
   load (port/host/recolor.c). */
const u8 pc_base_color[NUM_COLORS] = { 0, 1, 2, 3, 3 /* teal: green */, 1 /* purple: blue */, 2 /* orange-red: red */, 0 /* white: yellow */ };

/* The order the colors are chosen in: the disc's own order, each followed by the new color made from it. Only the order:
   the color numbers are in the hero files and the online messages and stay as they are. */
static const u8 pc_color_order[NUM_COLORS] = { 0, 7 /* white */, 1, 5 /* purple */, 2, 6 /* orange-red */, 3, 4 /* teal */ };

int pc_color_step(int color, int by) {
    int i;
    for (i = 0; i < NUM_COLORS - 1 && pc_color_order[i] != color; i++) {}
    return pc_color_order[(i + by + NUM_COLORS) % NUM_COLORS];
}
#endif

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

#define P(i)          (&players[i])
#define PT(i)         P(i)

/*
 * This TU's .bss, 0x80274EA0..0x80282850 (splits.txt): the HUD block
 * (0xC40 bytes) then players. Declaration order is address order.
 */
static void* potion_blit_idx[5];    /* 0x000 (0x80274EA0) potion type -> texture */
static void* rune13_blit[MAX_PLAYERS];       /* 0x014 RUNE13 icons */
static void* quest_blit[MAX_PLAYERS];        /* 0x024 QUEST_ICON blits */
static u8 hud_pad_034[0x4C0];      /* 0x034 (0x80274ED4) unknown; no code here uses it */
static char tbuf[0x20];            /* 0x4F4 (0x80275394) sprintf/path scratch */

s32 PlayerAttacking(s32 pidx, s32 level) {
    Player *p = &players[pidx];
    s32 v = p->attack_type;
    if (v >= 0xB) {
        return 1;
    }
    if (level <= 1 && (v == 2 || v == 5 || v == 0xA)) {
        return 1;
    }
    if (level <= 0 && p->attack_type > 1) {
        return 1;
    }
    return 0;
}

PlayerModelSlot PlayerModelData[MAX_PLAYERS]; /* 0x514 (0x802753B4) */
static PlayerModelSlot *getEntry(s32 i) {
    return &PlayerModelData[i];
}


/* AppendItemToLevel's item template (0x50 bytes) */
static iteminfo appended_item_template; /* 0x644 (0x802754E4) */

/* got-it ticker entries */
typedef struct GotIt {
    /* 0x00 */ s32 state;          /* 0 free, 1 fade-in, 2 hold, 3 wait, 4 out */
    /* 0x04 */ s32 player;
    /* 0x08 */ s32 type;           /* item class (1..10, 0xD, 0xF, 0x10) */
    /* 0x0C */ s32 count;
    /* 0x10 */ s32 timer;          /* hold countdown (0x5A) */
    /* 0x14 */ void* blit1;        /* count text blit */
    /* 0x18 */ void* blit2;        /* item icon blit */
} GotIt;
#ifdef PLATFORM_PC
#define GOT_ITS 64                 /* a crystal shows above every hero, and there can be eight */
#else
#define GOT_ITS 24
#endif
static GotIt got_it[GOT_ITS];      /* 0x694 (0x80275534) */

f32 PlayerStartPos[3]; /* 0x934 (0x802757D4) kill_player stores
                                * the leaving player's pos here; six other TUs
                                * use it */

static inline void vec_copy(f32* dst, f32* src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}

static void get_death_pos(f32* dst, f32* tmp) {
    vec_copy(dst, PlayerStartPos);
}


/* mini-inventory per-player state: Xbox struct _mini_inv_state (0x28 bytes,
 * same field names; the code indexes it with `mulli 40`). */
typedef struct MiniInvState {
    /* 0x00 */ s32 selection;           /* selected powerup slot, -1 none */
    /* 0x04 */ s32 state;               /* 0 closed, 1 open, 2 sliding in, 3 out */
    /* 0x08 */ s32 transition_counter;  /* slide position 0..0x80 */
    /* 0x0C */ s32 center_x[2];         /* {label x (right anchor - 0x34), box x (right anchor - 0x40)} */
    /* 0x14 */ s32 center_y[2];         /* {0x14F, 0x143} */
    /* 0x1C */ s32 depth_z[2];          /* blit tex ids 0xF9F1, 0xF9F2 */
    /* 0x24 */ char* label_string;      /* current powerup label */
} MiniInvState;
static MiniInvState mini_inv[MAX_PLAYERS];    /* 0x940 (0x802757E0) */

static void* level_blit[MAX_PLAYERS];        /* 0x9E0 (0x80275880) BTMBK_LEVL level backdrop */
static MBBlit* turbo_blits[MAX_PLAYERS][7];        /* 0x9F0 (0x80275890) power-meter septet */
static void* ability_blit[MAX_PLAYERS][4];       /* 0xA60 (0x80275900) key icons */
static void* bkg_key[MAX_PLAYERS][8];   /* 0xAA0 (0x80275940) crystal icons */
static void* bkg_rune[MAX_PLAYERS][12];     /* 0xB20 (0x802759C0) rune-stone icons */
static void* bkg_blit[MAX_PLAYERS][6];     /* 0xBE0 (0x80275A80) portrait frame set */
Player players[MAX_PLAYERS];            /* 0xC40 (0x80275AE0), ends at 0x80282850 */


/*
 * This TU's .data, 0x8011FC48..0x80120B4C, then three compiler jump tables
 * up to 0x80120BEC (splits.txt). Declaration order below is address order.
 * Names found in the Xbox PLAYER.OBJ data list: tb_info, potionicon_tab,
 * player_light_color, player_multiple_models, rune_color, key_color, Hidden,
 * Cheats. The others are Xbox PDB globals with these sizes: mini_inv_items
 * (75 x mini_inv_item), gOverlayPUPParams (3 x tPUPType), fNewPUPDescs
 * (39 x tPUPDesc), heart_rate (u8[4]), box_lx and box_cx (u16[4]); the retail
 * Xbox XBE has heart_rate's bytes 00 5A 3C 1E 0x84 bytes before box_lx's
 * values, the same spacing as the PDB addresses.
 */

/* 0x8011FC48, tb_info, 7 x 20 bytes: power-meter blit setups; reset_players_sub
 * and draw_power_meter use name, x, y, z and store the texture in tex. */
typedef struct BlitSetup {
    /* 0x00 */ s32 tex;
    /* 0x04 */ char* name;
    /* 0x08 */ s32 x;
    /* 0x0C */ s32 y;
    /* 0x10 */ s32 z;
} BlitSetup;

/* 0x8011FCE8, mini_inv_items, 75 x 12 bytes; Xbox struct mini_inv_item
 * (type, specialflags, name). */
typedef struct MiniInvItem {
    /* 0x00 */ s32 type;
    /* 0x04 */ s32 specialflags;
    /* 0x08 */ char* name;
} MiniInvItem;

/* 0x80120274, gOverlayPUPParams: Xbox struct tPUPType {pNameString, iFlags}, [3]. */
typedef struct BigapePowerupInfo {
    char* name;
    u32 flags;
} BigapePowerupInfo;

/* 0x8012028C, fNewPUPDescs: Xbox struct tPUPDesc {cLevel[3], iType, fPX/PY/PZ}, [39]. */
typedef struct BigapePowerupSpawn {
    char level[4];
    s32 type;
    f32 x;
    f32 y;
    f32 z;
} BigapePowerupSpawn;

/* 0x80120618, Hidden, 27 x 0x24; field names from the Xbox PDB (anonymous
 * struct, misc.h). */
typedef struct HiddenChar {
    /* 0x00 */ s32 color;      /* class_id given to the player */
    /* 0x04 */ s32 type;       /* character given to the player */
    /* 0x08 */ char name[8];   /* 6-char cheat name ("ICE600"..) */
    /* 0x10 */ char dir[16];   /* model/dir override tag */
    /* 0x20 */ s32 disable;    /* 0 = available without the cheat */
} HiddenChar;

/* 0x801209E4, Cheats, 18 x 0x14; field names from the Xbox PDB (anonymous
 * struct, misc.h). */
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

static char* player_color[NUM_COLORS] = {
    "yel",
    "blu",
    "red",
    "gre",
#ifdef PLATFORM_PC
    "gre", "blu", "red", "yel", /* pc_base_color */
#endif
};

char* player_color_uc[NUM_COLORS] = {
    "YEL",
    "BLU",
    "RED",
    "GRE",
#ifdef PLATFORM_PC
    "GRE", "BLU", "RED", "YEL", /* pc_base_color */
#endif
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

/* This TU's .sdata, 0x80343D68..0x80343DB0: the 12 objects from
 * mini_inv_item_count to giOverlayPUPCount. player_lightattn/lightrad/lightdy
 * are Xbox PLAYER.OBJ names; the others are not in the Xbox lists. */
static s32 mini_inv_item_count = 75;          /* = mini_inv_items[75] */
char* player_sumner_desc = "sum";             /* select.c and tower.c read it */
/* the answer lists the cheat prompts pass to saveMenuPrompt, in .sdata2:
 * "Yes"/"No" at 0x8034772C, opt_yes/opt_no at 0x80347734, opt_ok at
 * 0x80347740. No Xbox names. */
static const char str_yes[] = "Yes";
static const char str_no[] = "No";
static const char* const opt_yes = str_yes;
static const char* const opt_no = str_no;
static char* const opt_ok = "Ok!";
static f32 player_lightattn = 10.0f;
static f32 player_lightrad = 20.0f;
static f32 player_lightdy = 10.0f;
static f32 fight_range[2] = { 5.0f, 20.0f };    /* damage range */
static f32 armor_range[2] = { 0.0f, 5.0f };     /* armor range */
static f32 magic_range[2] = { 8.0f, 32.0f };    /* magic range */
static f32 speed_range[2] = { 5.0f, 12.5f };    /* speed range */
static f32 missiledmg_range[2] = { 5.0f, 20.0f };    /* missile damage range */
static f32 missilespd_range[2] = { 20.0f, 60.0f };   /* missile speed range */
static s32 giOverlayPUPCount = 39;            /* = fNewPUPDescs[39] */

/* Nothing references these two. gMikeyPUPName's pointer is stripped, but its
 * string "MIKEYPUP" stays at .rodata 0x80113E0C, and lbl_80113E18 is .rodata
 * 0x80113E18; deleting either fails the build. Neither name is in the Xbox
 * lists (gMikeyPUPName is from the sibling project). On PS2 the four words
 * {1, 15, 37, 51} are the initializer of an int[4] local of debug_player_pos
 * that is written and never read (its frame slot is GC's `unused[4]` there);
 * written that way on GC the initializer lands after "IN TOWER" (0x37C in
 * this object) instead of here (0x338), so GC's source differs and the
 * array stays a named file-scope object. */
static char* gMikeyPUPName = "MIKEYPUP";
static const s32 lbl_80113E18[4] = { 1, 15, 37, 51 };

/* heart_rate, box_lx and box_cx: player.h declares them unsized before these
 * definitions, which keeps them in .data; declared with their size, MWCC
 * puts objects of 8 bytes or less in .sdata. */
u8 heart_rate[4] = { 0x00, 0x5A, 0x3C, 0x1E };
#ifdef PLATFORM_PC
static u32 player_pal[NUM_COLORS] = { 0x00FFFF80, 0x0087CEEB, 0x00FFC0E0, 0x0080FF80, 0x0060F0E0, 0x00E090FF, 0x00FFA060, 0x00FFFFFF };
static u32 player_rgb[NUM_COLORS] = { 0x00787800, 0x001E1E78, 0x00780000, 0x00006400, 0x00006464, 0x005A0064, 0x008C3200, 0x00787878 };
static u32 player_inactive_rgb[NUM_COLORS] = { 0x005A5A1E, 0x001E1E69, 0x00642828, 0x001E4B1E, 0x001E4B4B, 0x00461E4B, 0x00643C1E, 0x00505050 };
#else
static u32 player_pal[4] = { 0x00FFFF80, 0x0087CEEB, 0x00FFC0E0, 0x0080FF80 };
static u32 player_rgb[4] = { 0x00787800, 0x001E1E78, 0x00780000, 0x00006400 };
static u32 player_inactive_rgb[4] = { 0x005A5A1E, 0x001E1E69, 0x00642828, 0x001E4B1E };
#endif

static f32 player_light_color[NUM_COLORS][4] = {
    { 2.0f, 2.0f, 1.5f, 0.0f },
    { 1.5f, 1.5f, 2.0f, 0.0f },
    { 2.0f, 1.5f, 1.5f, 0.0f },
    { 1.5f, 2.0f, 1.5f, 0.0f },
#ifdef PLATFORM_PC
    { 1.5f, 2.0f, 2.0f, 0.0f },
    { 1.9f, 1.4f, 2.0f, 0.0f },
    { 2.0f, 1.7f, 1.3f, 0.0f },
    { 2.0f, 2.0f, 2.0f, 0.0f },
#endif
};

/* box_lx 0x80120238, box_cx 0x80120240 (tutorial.c reads box_cx) */
#ifdef PLATFORM_PC
u16 box_lx[MAX_PLAYERS] = { 0x0, 0x80, 0x100, 0x180, 0x200, 0x280, 0x300, 0x380 };
u16 box_cx[MAX_PLAYERS] = { 0x40, 0xC0, 0x140, 0x1C0, 0x240, 0x2C0, 0x340, 0x3C0 };
#else
u16 box_lx[4] = { 0x0, 0x80, 0x100, 0x180 };
u16 box_cx[4] = { 0x40, 0xC0, 0x140, 0x1C0 };
#endif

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

/* .sbss 0x80344AF8..0x80344B30; MWCC places these in reverse declaration order */
void* PlayerRootNode; /* parent node of the player models, under MBObjectParentNode */
s32 inventory_model; /* "INVENTORY" model slot (MBOX_LoadModelFixed) */
s32 It;
f32 MaxStopTime;
s32 RuneDispTimer;
f32 PlayerStartYaw;
s32 randpottype; /* start_magic: round-robin channel 1..4 when flags have none */
s32 welcome_timer; /* welcome-speech delay */
s32 firstgetidx; /* do_players: first player served in the speech_req loop */
s32 got_max_player_sizes;
void* it_blit;
s32 PlayerWindowsHidden;
s32 key_blit_idx;
u32 WelcomeFlag;

/* MSL functions game/libc.h does not declare. */
f64 __sin(f64 x);


void PlayerUnsetGrabbed(Player *pp) {
    pp->node->mat[3][0] = pp->pos[0];
    pp->node->mat[3][1] = pp->pos[1];
    pp->node->mat[3][2] = pp->pos[2];
    MBNodeSetParent(pp->node, PlayerRootNode);
    pp->hud_flags = (s16) (pp->hud_flags & 0xFFFFFFDF);
    pp->damagetype = (s32) (pp->damagetype & 0xFFFFBFFF);
}


void PlayerUnsetParent(Player *pp, s32 restorepos) {
    f32 pad[16];
    if (restorepos == 1) {
        pp->pos[0] = pp->saved_pos[0];
        pp->pos[1] = pp->saved_pos[1];
        pp->pos[2] = pp->saved_pos[2];
    }
    pp->node->mat[3][0] = pp->pos[0];
    pp->node->mat[3][1] = pp->pos[1];
    pp->node->mat[3][2] = pp->pos[2];
    MBNodeSetParent(pp->node, PlayerRootNode);
    pp->hud_flags = (s16) (pp->hud_flags & 0xFFFFFFDF);
}


static inline void Vec3f_Sub(Vec3f *out, Vec3f *a, Vec3f *b) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}


/* The node is read by offset: with ((Player *)obj)->node->mat[3][i] PlayerSetGrabbed grows by one instruction (0xE4 -> 0xE8 bytes). */
static inline void attachToParentAt(u8 *obj, sptr parent, f32 *pos) {
    ((Player *)obj)->saved_pos[0] = ((Player *)obj)->pos[0];
    ((Player *)obj)->saved_pos[1] = ((Player *)obj)->pos[1];
    ((Player *)obj)->saved_pos[2] = ((Player *)obj)->pos[2];
    MBNodeSetParent((void *)((Player *)obj)->node, (void *)parent);
    CopyMat4(unitmat, *(void **)(obj + offsetof(Player, node)));
    *(f32 *)(*(u8 **)(obj + offsetof(Player, node)) + 0x30) = pos[0];
    *(f32 *)(*(u8 **)(obj + offsetof(Player, node)) + 0x34) = pos[1];
    *(f32 *)(*(u8 **)(obj + offsetof(Player, node)) + 0x38) = pos[2];
    GetObjWorldMat((OBJGRP*)((Player *)obj)->mat, ((Player *)obj)->anchor_fwd, ((Player *)obj)->anchor_pos);
    ((Player *)obj)->hud_flags |= 0x20;
}

void PlayerSetGrabbed(Player *pp, void *node, f32 *offset) {
    u8 *obj = (u8 *)pp;
    f32 toffset[3];

    if (offset == NULL) {
        offset = zerovector;
    }
    Vec3f_Sub((Vec3f *)toffset, (Vec3f *)offset, (Vec3f *)(obj + offsetof(Player, anchor_pos)));
    attachToParentAt(obj, (sptr)node, toffset);
    ((Player *)obj)->damagetype |= 0x4000;
}


void PlayerSetParent(Player *pp, void *node, f32 *offset) {
    Player *p = pp;
    p->saved_pos[0] = p->pos[0];
    p->saved_pos[1] = p->pos[1];
    p->saved_pos[2] = p->pos[2];
    MBNodeSetParent(p->node, node);
    CopyMat4((f32 *)unitmat, (void *)p->node);
    if (offset != NULL) {
        p->node->mat[3][0] = offset[0];
        p->node->mat[3][1] = offset[1];
        p->node->mat[3][2] = offset[2];
    }
    GetObjWorldMat((OBJGRP*)p->mat, p->anchor_fwd, p->anchor_pos);
    p->hud_flags |= 0x20;
}


void del_player_blits(s32 num) {
    s32 i;

    for (i = 0; i < 6; i++) {
        MBBlitSetHide(bkg_blit[num][i], 1);
    }
    for (i = 0; i < 12; i++) {
        MBBlitSetHide(bkg_rune[num][i], 1);
    }
    for (i = 0; i < 8; i++) {
        MBBlitSetHide(bkg_key[num][i], 1);
    }
    for (i = 0; i < 4; i++) {
        MBBlitSetHide(ability_blit[num][i], 1);
    }
    MBBlitSetHide(rune13_blit[num], 1);
    MBBlitSetHide(quest_blit[num], 1);
    MBBlitSetHide(level_blit[num], 1);
}


void WritePlayerInfo(s32 num) {
    Player *p;
    s32 i;
    s32 start;
    s32 end;
    s32 idx;
    s32 unused[2];
#ifdef PLATFORM_PC
    PC_COLS(PC_COLS_PANEL);
    if (game_mode == MG_MAPSCREEN && pc_loading_picture()) {
        return;   /* it covers the panels, but their text would stand on it */
    }
#endif

    if ((game_mode & 0x8000) && exit_attract != 0) {
        return;
    }
    if (num >= 0 && !(active_players & (1 << num))) {
        return;
    }
    if (num >= 0) {
        start = num;
        end = num + 1;
    } else {
        start = 0;
        end = MAX_PLAYERS;
    }
    p = &players[start];
    for (i = start; i < end; i++, p++) {
        if (!(active_players & (1 << i))) {
            continue;
        }
        if (p->hud_flags2 & 1) {
            continue;
        }
        p->hud_flags2 |= 1;
        switch ((u32)p->display_mode) {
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
    if (num < 0) {
        ShowRuneStones();
        if (it_blit != NULL) {
            MBRemoveBlit(it_blit);
            it_blit = NULL;
        }
        idx = It;
        if (idx >= 0 && (active_players & (1 << idx))) {
            it_blit = MBOX_NewBlit("IT", box_lx[idx] + 0x22, -0x15D);
            MBBlitSetSize(it_blit, 0x20, 0x20);
            MBBlitSetZ(it_blit, 64000.0f);
        }
    }
}


void show_crystals(Player *pp) {
    s32 i;
    s32 cnt;
    s32 total;
    s32 type;
    void *tex;

    if (RuneDispTimer > 0) {
        return;
    }
    if (optmenu_active != 0) {
        return;
    }
    switch (game_mode) {
    case 0x4010:
        break;
    default:
        return;
    }

#ifdef PLATFORM_PC
    if (pc_cutscene()) {   /* found right before it: the count shows afterwards, for the time it has left */
        if (skip_wave != 0 || quit_level != 0) {
            pp->got_timer = 0.0f;   /* the level ends with it */
        }
        return;
    }
#endif
    if ((f64)pp->got_timer > 0.0) {
        i = pp->index;
        pp->got_timer = pp->got_timer - SPF;
        type = pp->got_type;
        if (type >= 0x200) {
            cnt = pp->got_count;
            total = MaxLevelCoins;
            if (type - 0x200 < 0x10) {
                sprintf(tbuf, "16_%sCOIN", player_desc_uc[type - 0x200]);
            } else {
                sprintf(tbuf, "16_SUM");
            }
        } else if (type >= 0x100) {
            cnt = PlayerNumGargItems(i, type -= 0x100);
            total = MAX_GARG_ITEMS[type];
            sprintf(tbuf, "SM_%s", GargItemDesc[type]);
        } else {
            cnt = PlayerNumCrystals(i, type);
            total = MAX_CRYSTALS[type];
            sprintf(tbuf, "SM_CRYSTAL_%s", CrystalDesc[type]);
        }
        tbuf[14] = 0;
        tex = (void *)MBOX_FindTexture(tbuf, 0);
        MBNewTempBlit((s32)tex, box_lx[i] + 0x1C, 0x120, 0x10, 0x10);
        if (cnt < 0) {
            cnt = total;
        }
        sprintf(tbuf, "%d/%d", cnt, total);
        DrawTextScaled(box_lx[i] + 0x30, 0x124, 1, 0xFFFFFF, 1.5f, tbuf);
    }
}


static inline s32 BitIsClear(s32 mask, s32 bit) {
    if (mask & (1 << bit)) {
        return 0;
    }
    return 1;
}

static inline void HideBlitRow(void *(*objs)[8], s32 player) {
    s32 j;
    void **row = objs[player];

    for (j = 0; j < 8; j++) {
        if (row[j] != NULL) {
            MBBlitSetHide(row[j], 1);
        }
    }
}
void ShowRuneStones(void) {
    s32 i;
    s32 j;
    Player *p;
    s32 s;
    s32 t;

    if (RuneDispTimer > 0 && optmenu_active == 0) {
        t = RuneDispTimer - vb_elapsed;
#ifdef PLATFORM_PC
        if (pc_cutscene()) {
            t = RuneDispTimer;   /* the panels are not seen now */
        }
#endif
        RuneDispTimer = t;
        if (t < 0) {
            RuneDispTimer = 0;
        }
        for (i = 0; i < MAX_PLAYERS; i++) {
            p = (Player *)((u8 *)&players[i]);
            s = p->state;
            if (!(p->hud_flags2 & 2)) {
                p->hud_flags2 |= 2;
                if (s == 1 || s == 2 || s == 4 || s == 5) {
                    for (j = 0; j < 8; j++) {
                        if (bkg_key[i][j] != NULL) {
#ifdef PLATFORM_PC
                            /* the bosses are bits 1 to 8; the original tests 0 to 7 and never shows the eighth key */
                            s32 on = BitIsClear(p->save.stuff[p->character].shards, j + 1);
#else
                            s32 on = BitIsClear(p->save.stuff[p->character].shards, j);
#endif
                            MBBlitSetHide(bkg_key[i][j], on);
                        }
                    }
                } else {
                    HideBlitRow(bkg_key, i);
                }
                if (!(game_mode & 0x8000) && (s == 1 || s == 5)) {
                    for (j = 0; j < 12; j++) {
                        if (bkg_rune[i][j] != NULL) {
                            s32 on = BitIsClear(p->runes, j);
                            MBBlitSetHide(bkg_rune[i][j], on);
                        }
                    }
                }
            }
        }
    } else {
        s32 k;
        s32 n;

        for (k = 0; k < MAX_PLAYERS; k++) {
            for (n = 0; n < 8; n++) {
                if (bkg_key[k][n] != NULL) {
                    MBBlitSetHide(bkg_key[k][n], 1);
                }
            }
        }
    }
}


/* PS2 hide_power_meter (write_health_and_items calls it); a copy of the
 * inline defined below. */
static inline void hide_power_meterCopy(s32 idx) {
    s32 i;

    for (i = 0; i < 7; i++) {
        MBBlitSetHide(turbo_blits[idx][i], 1);
    }
}

#ifdef PLATFORM_PC
/* a status panel's coin or heart, in the normal or the compact panel */
static void pc_panel_place(MBBlit *blit, s32 left, s32 x, s32 y, s32 size, s32 cx, s32 cy, s32 csize) {
    s32 compact = pc_cols_compact();
    /* the compact places are given in the narrow panel; PC_COLS_PANEL narrows what it draws, and keeps an icon's size */
    MBBlitSetPos(blit, left + (compact ? (cx + csize / 2) * 128 / PC_PANEL_W - csize / 2 : x), compact ? cy : y, 63990.0f);
    MBBlitSetSize(blit, compact ? csize : size, compact ? csize : size);
}

/* a line of a panel whose hero has fallen, after its button (tex -1: none) */
static void pc_panel_line(s32 num, s32 y, s32 tex, char *text) {
    s32 x = box_lx[num] + 6;
    f32 scale = 1.2f, wide;
    if (pc_cutscene()) {
        return;
    }
    if (!pc_cols_compact()) {
        if (tex != -1) {
            MBNewTempBlit(tex, x, y - 4, 0xE, 0xE)->prompt_player = num + 1;
            x += 0xE;
        }
        DrawTextScaled(x, y, 1, 0xFFFFFF, scale, text);
        return;
    }
    PC_COLS(PC_COLS_COMPACT);
    x -= 1;
    if (tex != -1) {
        MBNewTempBlit(tex, x, y - 3, 11, 11)->prompt_player = num + 1;
        x += 12;
    }
    wide = FontStringWidth(text, 1, scale);
    if (wide > box_lx[num] + 92 - x) {
        scale *= (box_lx[num] + 92 - x) / wide;
    }
    DrawTextScaled(x, y, 1, 0xFFFFFF, scale, text);
}

/* latejoin.c: a line in the panel of a new player who picks a hero; without a button it stands in the middle */
void pc_late_panel(int num, int y, int icon, u32 color, const char *text) {
    s32 compact = pc_cols_compact();
    s32 room = compact ? 86 : 116, size = compact ? 11 : 14;
    s32 left = icon != -1 ? size + 1 : 0;
    f32 scale = 1.2f, wide = FontStringWidth((char *)text, 1, scale);
    PC_COLS(compact ? PC_COLS_COMPACT : PC_COLS_PANEL);
    if (pc_cutscene()) {
        return;
    }
    if (wide > room - left) {
        scale *= (room - left) / wide;
    }
    if (icon != -1) {
        MBNewTempBlit(icon, box_lx[num] + 5, y - (compact ? 3 : 4), size, size)->prompt_player = num + 1;   /* their own device's button */
        DrawTextScaled(box_lx[num] + 5 + left, y, 1, color, scale, (char *)text);
    } else {
        DrawTextScaled(-(compact ? box_lx[num] + PC_PANEL_W / 2 : box_cx[num]), y, 1, color, scale, (char *)text);
    }
}
/* net_game.c: the panel of another PC's player whose hero is not here: who it is and what they do; color -1: not known */
void pc_away_panel(int num, int color, const char *name, const char *what) {
    s32 compact = pc_cols_compact();
    s32 mid = compact ? box_lx[num] + PC_PANEL_W / 2 : box_cx[num];
    f32 scale = compact ? 0.6f : 0.667f, room = compact ? 84.0f : 114.0f, wide, oldz;
    PC_COLS(compact ? PC_COLS_COMPACT : PC_COLS_PANEL);
    if (PlayerWindowsHidden != 0) {
        return;
    }
    oldz = MBSetFontZ(63990.0f);
    wide = FontStringWidth((char *)name, 7, scale);
    if (wide > room) {
        scale *= room / wide;
    }
    DrawTextScaled(-mid, 0x14C, 7, color < 0 ? 0xFFFFFF : player_pal[color & (NUM_COLORS - 1)], scale, (char *)name);
    scale = 1.2f;
    wide = FontStringWidth((char *)what, 1, scale);
    if (wide > room) {
        scale *= room / wide;
    }
    DrawTextScaled(-mid, 0x161, 1, 0xD0D0D0, scale, (char *)what);
    MBSetFontZ(oldz);
}
u32 pc_late_color(int color) { return player_pal[color & (NUM_COLORS - 1)]; }

static void pc_panel_name(s32 num, u32 color, char *name) {
    if (pc_cols_compact()) {
        f32 scale = 0.6f, wide = FontStringWidth(name, 7, 0.6f);
        PC_COLS(PC_COLS_COMPACT);
        if (wide > 84.0f) {
            scale *= 84.0f / wide;
        }
        DrawTextScaled(-(box_lx[num] + PC_PANEL_W / 2), 0x154, 7, color, scale, name);
    } else {
        DrawTextScaled(-box_cx[num], 0x153, 7, color, 0.667f, name);
    }
}

/* keys and potions beside the level */
static void pc_compact_counts(s32 num, u32 color) {
    Player *p = &players[num];
    s32 x = box_lx[num];
    char text[16];
    PC_COLS(PC_COLS_COMPACT);
    if (p->keys > 0) {
        MBBlitSetZ(MBNewTempBlit(key_blit_idx, x + 5, 0x145, 14, 14), 64000.0f);
        sprintf(text, "%d", p->keys);
        DrawTextScaled(x + 19, 0x148, 4, color, 0.65f, text);
    }
    if (p->numpotions > 0) {
        MBBlitSetZ(MBNewTempBlit((s32)potion_blit_idx[p->potion_type[p->numpotions - 1]], x + 77, 0x145, 14, 14), 64000.0f);
        sprintf(text, "%d", p->numpotions);
        DrawTextScaled(x + 77 - (s32)FontStringWidth(text, 4, 0.65f), 0x148, 4, color, 0.65f, text);
    }
}
#endif

void write_health_and_items(s32 num) {
    Player *p = &players[num];
    s32 hidename = 0;
    s32 timer = 1;
    s32 color = player_pal[p->class_id];
    f32 oldz;
    char tbuf[44];
    char time[16];
    s32 unused[8];
    s32 x;

    mini_inventory_update(num);
    oldz = MBSetFontZ(63990.0f);
    if (menu_on != 0 || Options.showpos != 0) {
        hidename = 1;
    }
#ifdef PLATFORM_PC
    {
        const char *fallen; /* co-op Revive: the hero can come back here; B still quits, A is not needed */
        const char *play;
        if (game_mode == 0x4010 && p->state == 0xB && pc_spectate_text(num, &fallen, &play)) {
            hidename = 1;
            pc_late_panel(num, 0x150, -1, player_pal[p->class_id], fallen);
            pc_late_panel(num, 0x164, button_x_tex, 0xFFFFFF, play);
            timer = 0;
        } else if (game_mode == 0x4010 && p->state == 0xB && coop_fallen_text(num, &fallen)) {
            hidename = 1;
            pc_panel_line(num, 0x150, -1, (char *)fallen);
            if (p->motion_state == 1) {
                pc_panel_line(num, 0x164, button_tri_tex, "Quit Game");
            }
            timer = 0;
        } else
#endif
    if (game_mode == 0x4010 && NumLivePlayers > 0 && p->state == 0xB && p->motion_state == 1) {
        hidename = 1;
#ifdef PLATFORM_PC
        pc_panel_line(num, 0x150, button_x_tex, "Wait In Tower");
        pc_panel_line(num, 0x164, button_tri_tex, "Quit Game");
#else
        x = box_lx[num] + 6;
        MBNewTempBlit(button_x_tex, x, 0x14C, 0xE, 0xE);
        MBNewTempBlit(button_tri_tex, x, 0x160, 0xE, 0xE);
        DrawTextScaled(x + 0xE, 0x150, 1, 0xFFFFFF, 1.2f, "Wait In Tower");
        DrawTextScaled(x + 0xE, 0x164, 1, 0xFFFFFF, 1.2f, "Quit Game");
#endif
        timer = 0;
    }
#ifdef PLATFORM_PC
    }
#endif
    if ((p->state == 5 || p->state == 0xB) && game_mode != 0x400D && game_mode != 0x4013 && game_mode != 0x4017 && hidename == 0) {
        hidename = 1;
        setup_player_display(num);
        if (p->state == 0xB) {
#ifdef PLATFORM_PC
            if (pc_cols_compact()) {
                PC_COLS(PC_COLS_COMPACT);
                DrawTextScaled(-(box_lx[num] + PC_PANEL_W / 2), 0x154, 1, color, 1.2f, "IN TOWER");
            } else
#endif
            DrawTextScaled(-box_cx[num], 0x154, 1, color, 1.2f, "IN TOWER");
        } else {
            hidename = 0;
        }
    }
    if (timer != 0 && PlayerWindowsHidden == 0) {
        write_gold(num, 1);
        if (bkg_blit[num][5] != NULL) {
            if (p->health > 9999.0) {
                p->health = 9999.0f;
            }
            sprintf(time, "%d", (s32)p->health);
#ifdef PLATFORM_PC
            pc_panel_place(bkg_blit[num][5], box_lx[num], 0x3D, 0x165, 0x14, 45, 0x168, 14);
            if (pc_cols_compact()) {
                PC_COLS(PC_COLS_COMPACT);
                DrawTextScaled(box_lx[num] + 92 - (s32)FontStringWidth(time, 4, 0.9f), 0x168, 4, player_pal[p->class_id], 0.9f, time);
            } else
#endif
            DrawText(box_lx[num] + 0x74 - FontStringWidth(time, 4, 1.0f), 0x167, 4, player_pal[p->class_id], time);
            MBBlitSetHide(bkg_blit[num][5], 0);
        }
    } else {
        write_gold(num, 0);
        if (bkg_blit[num][5] != NULL) {
            if (p->health > 9999.0) {
                p->health = 9999.0f;
            }
            MBBlitSetHide(bkg_blit[num][5], 1);
        }
    }
    switch (p->display_mode) {
    case 6:
        if (hidename == 0) {
#ifdef PLATFORM_PC
            pc_panel_name(num, color, p->save.name);
#else
            DrawTextScaled(-box_cx[num], 0x153, 7, color, 0.667f, p->save.name);
#endif
        }
        break;
    case 1:
    case 2:
        if (Options.showpos != 0 && p->state == 1) {
            hidename = 1;
            if (Options.showpos == 1) {
                debug_player_pos(num);
            } else {
                DrawText(box_lx[num] + 8, 0x154, 1, 0xFFFFFF, "XP: %d", p->exp);
            }
        }
    case 5:
        if (hidename == 0) {
#ifdef PLATFORM_PC
            pc_panel_name(num, color, p->save.name);
#else
            DrawTextScaled(-box_cx[num], 0x153, 7, color, 0.667f, p->save.name);
#endif
        }
        if (menu_on != 0 || hidename == 0) {
            sprintf(tbuf, "LV %d", p->level);
#ifdef PLATFORM_PC
            if (pc_cols_compact()) {
                PC_COLS(PC_COLS_COMPACT);
                DrawText(-(box_lx[num] + PC_PANEL_W / 2), 0x146, 1, 0xFFFFFF, tbuf);
            } else
#endif
            DrawText(-box_cx[num], 0x146, 1, 0xFFFFFF, tbuf);
        }
        break;
    case 3:
    case 4:
    case 10:
        break;
    }
    if (p->state != 2 && p->display_mode != 0 && PlayerWindowsHidden == 0) {
#ifdef PLATFORM_PC
        if (pc_cols_compact()) {
            pc_compact_counts(num, color);
        } else {
#endif
        if (p->keys > 0) {
            MBBlitSetZ(MBNewTempBlit(key_blit_idx, box_lx[num] + 8, 0x143, -1, -1), 64000.0f);
            sprintf(tbuf, "%d", p->keys);
            DrawTextScaled(box_lx[num] + 0x1A, 0x147, 4, color, 0.8f, tbuf);
        }
        if (p->numpotions > 0) {
            MBBlitSetZ(MBNewTempBlit((s32)potion_blit_idx[p->potion_type[p->numpotions - 1]], box_lx[num] + 0x66, 0x143, -1, -1), 64000.0f);
            sprintf(tbuf, "%d", p->numpotions);
            DrawTextScaled(box_lx[num] + 0x5C, 0x147, 4, color, 0.8f, tbuf);
        }
#ifdef PLATFORM_PC
        }
#endif
    }
    if (p->health > 0.0f && full_screen_inventory_up == 0) {
        if (game_mode == 0x4010 && p->quest_state != 0 && CurWorld != 0xD) {
            MBBlitSetHide(quest_blit[num], 0);
        } else {
            MBBlitSetHide(quest_blit[num], 1);
        }
        if ((game_mode == 0x400F || game_mode == 0x4010) && (p->runes & 0x1000)) {
            MBBlitSetHide(rune13_blit[num], 0);
        } else {
            MBBlitSetHide(rune13_blit[num], 1);
        }
        if (game_mode == 0x4010) {
            draw_power_meter(num);
        }
    } else {
        hide_power_meterCopy(num);
    }
    MBSetFontZ(oldz);
}


void debug_player_pos(s32 num) {
    /* PS2 debug_player_pos also has an unused 16-byte local, initialised to
     * {1, 15, 37, 51}; the GC object has no such data (with that initialiser
     * MWCC keeps it in .data), so only the frame space is kept here. */
    s32 unused[4];
    s32 oldflags;
    f32 x;
    f32 y;
    f32 screen[4];
    s32 pad;
    Player *p = &players[num];
    char *name;
    name = "NO FLOOR";

    if (game_mode == 0x4010) {
        text_set_color(0x80FF80);
        get_screen_pos(0, &x, &y, p->col_pos);
        XYPrintBlackBG = 1;
        if ((char *)p->wall_wobj && PlayerControl[num].joymag) {
            name = (char *)p->wall_wobj;
        } else if ((char *)p->floor_wobj) {
            name = (char *)p->floor_wobj;
        }
        oldflags = MBSetFontFlags(0x40000);
        y = 330.0f;
        DrawText(box_lx[num] + 8, y, 1, 0xFFFFFF, name);
        y += 10.0f;
        sprintf(tbuf, "%.1Lf %.1Lf %.1Lf", p->pos[0], p->pos[1], p->pos[2]);
        DrawText(box_lx[num] + 8, y, 1, 0xFFFFFF, tbuf);
        y += 10.0f;
        MBWorldToScreen(screen, p->pos);
        sprintf(tbuf, "%.0Lf %.0Lf", screen[0], screen[1]);
        DrawText(box_lx[num] + 8, y, 1, 0xFFFFFF, tbuf);
        MBSetFontFlags(oldflags);
    }
}

/* one player's row of bkg_blit: [0] rune stone, [1] portrait, [2] frame,
 * [3] unused here, [4] coin, [5] heart (setup_player_display) */
typedef struct FrameBlitEntry {
    u8 blits0_3[0x10];
    u32 coin_blit;
    u8 heart_blit[0x4];
} FrameBlitEntry;
void write_gold(s32 i, s32 show) {
    char tbuf[16];
    void **h = (void **)((FrameBlitEntry *)bkg_blit);
    Player *p;

    h += i * 6;
    p = &players[i];
    if (*(h += 4) != 0) {
        if (p->gold > 99999) {
            p->gold = 99999;
        }
        if (show != 0) {
            sprintf(tbuf, "%d", p->gold);
#ifdef PLATFORM_PC
            pc_panel_place(bkg_blit[i][4], box_lx[i], 6, 0x165, 0x14, 4, 0x169, 12);
            if (pc_cols_compact()) {
                PC_COLS(PC_COLS_COMPACT);
                DrawTextScaled(box_lx[i] + 44 - (s32)FontStringWidth(tbuf, 4, 0.65f), 0x16B, 4, player_pal[p->class_id], 0.65f, tbuf);
            } else
#endif
            DrawText(box_lx[i] + 0x3C - FontStringWidth(tbuf, 4, 1.0f), 0x167, 4,
                        player_pal[p->class_id], tbuf);
            MBBlitSetHide((void *)*h, 0);
        } else {
            MBBlitSetHide((void *)*h, 1);
        }
    }
}


static inline MBBlit **getRow(MBBlit *(*objs)[7], s32 player) {
    MBBlit **row = objs[player];
    return row;
}

void draw_power_meter(s32 i) {
    s32 frame;
    s32 state;
    s32 oldState;
    f32 hp;
    f32 frac;
    Player *p = &players[i];
    MBBlit **row = getRow(turbo_blits, i);
    s32 bi;

    for (bi = 0; bi < 7; bi++) {
        MBBlitSetHide(row[bi], 1);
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
        if ((p->power_level += (u32)vb_elapsed_ctl) > p->power_target) {
            p->power_level = p->power_target;
        }
    } else {
        if ((p->power_level -= (u32)vb_elapsed_ctl * 2) < p->power_target) {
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

    MBBlitSetHide(turbo_blits[i][1], 0);
    MBBlitSetHide(row[0], 0);
    MBBlitSetHide(turbo_blits[i][2], 0);

    switch (p->power_bar_mode) {
    case 0: {
        s32 color = 0;
        s32 clr_under = 0;
        s32 c = 127.0 * frac + 128.0;
        s32 wd;
        s32 half;
        s32 w;

        switch (state) {
        case 0:
            color = (u8)c << 8;
            clr_under = 0;
            break;
        case 1:
            color = ((u8)c << 16) | ((u8)c << 8);
            clr_under = 0;
            break;
        case 2:
        case 3:
            color = (u8)c << 16;
            clr_under = 0xFFFF00;
            break;
        }
        wd = MBRomTexPtr(getRow(turbo_blits, i)[0]->tex_idx)->width;
        w = (s32)(wd * frac) >> 1;
        half = w;
        if (w < 1) {
            half = 1;
        }
        MBBlitSetPos(getRow(turbo_blits, i)[0], tb_info[0].x + (i << 7) + wd / 2 - half, tb_info[0].y, tb_info[0].z);
        MBBlitSetSize(getRow(turbo_blits, i)[0], half * 2, 0);
        MBBlitSetPos(turbo_blits[i][1], tb_info[1].x + (i << 7), tb_info[1].y, tb_info[1].z);
        MBBlitSetColor(getRow(turbo_blits, i)[0], color);
        MBBlitSetColor(turbo_blits[i][1], clr_under);
        break;
    }
    case 1: {
        frame = p->meter_timer >> 2;
        if (frame >= 5 && frame < 10) {
            frame = 4 - (frame - 5);
        }
        if (frame < 5) {
            MBBlitSetHide(turbo_blits[i][6], 0);
            MBBlitSetTex(turbo_blits[i][6], tb_info[6].tex, frame);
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
            MBBlitSetHide(turbo_blits[i][3], 0);
            MBBlitSetAlpha(turbo_blits[i][3], 0xFF - alpha);
        } else {
            p->meter_timer = 0;
        }
        MBBlitSetColor(getRow(turbo_blits, i)[0], 0xFF0000);
        MBBlitSetColor(turbo_blits[i][1], 0xFF0000);
        break;
    }
    }
    p->meter_timer += vb_elapsed;
}


static inline s32 getStr(char *s) { return (s32)MBOX_FindTexture_Err(s, 0, 1); }
void setup_player_display(s32 num) {
    Player *p = &players[num];
    u16 x = box_lx[num];
    s32 type = get_display_mode(num);
    void *coinBlit;
    s32 cidx = p->class_id;
    s32 alttype;
    s32 i;
    char desc[0x20];
    // Dead int->float conversions: no code is emitted for them, but each keeps
    // an 8-byte conversion slot in the frame (without one: 112 -> 104 bytes).
    f32 dead0 = (f32)x;
    f32 dead1 = (f32)cidx;
#ifdef PLATFORM_PC
    PC_COLS(PC_COLS_PANEL);
#endif

    del_player_blits(num);
    alttype = p->character;
    p->display_mode = type;
    MBBlitSetTex(bkg_blit[num][0], getStr("S3"), 0);
    MBBlitSetHide(bkg_blit[num][0], 0);
    MBBlitSetTex(bkg_blit[num][1], getStr("S4"), 0);
    MBBlitSetHide(bkg_blit[num][1], 0);
    if (p->state == 0) {
        MBBlitSetColor(bkg_blit[num][1], player_inactive_rgb[cidx]);
    } else {
        MBBlitSetColor(bkg_blit[num][1], player_rgb[cidx]);
    }
    MBBlitSetTex(bkg_blit[num][2], getStr("S4_FRAME"), 0);
    MBBlitSetHide(bkg_blit[num][2], 0);
    MBBlitSetTex(bkg_blit[num][4], getStr("coin"), 0);
    MBBlitSetHide(bkg_blit[num][4], 0);
    MBBlitSetPos(bkg_blit[num][4], x + 6, 0x165, 63990.0f);
    MBBlitSetTex(bkg_blit[num][5], getStr("heart"), 0);
    MBBlitSetHide(bkg_blit[num][5], 0);
    MBBlitSetPos(bkg_blit[num][5], x + 0x3D, 0x165, 63990.0f);
    switch (type) {
    case 0:
    case 3:
        MBBlitSetHide(bkg_blit[num][4], 1);
        MBBlitSetHide(bkg_blit[num][5], 1);
        break;
    case 6:
        alttype = p->respawn_char;
    case 1:
    case 2:
    case 5:
        coinBlit = bkg_blit[num][4];
        MBBlitSetHide(coinBlit, 0);
        MBBlitSetHide(bkg_blit[num][5], 0);
        sprintf(desc, "BK_RUNE_STONE_02");
        MBBlitSetTex(bkg_blit[num][0], (u32)MBOX_FindTexture_Sub(desc, 0, 0, 0, 1), 0);
        sprintf(desc, "S4_%s", player_desc_uc[alttype]);
        MBBlitSetTex(bkg_blit[num][1], getStr(desc), 0);
        if (!(game_mode & 0x8000)) {
            for (i = 0; i < 12; i++) {
                s32 hide = (p->runes & (1 << i)) ? 0 : 1;
                MBBlitSetHide(bkg_rune[num][i], hide);
            }
        }
        if (active_players & (1 << num)) {
            MBBlitSetHide(level_blit[num], 0);
        }
        MBBlitSetTex(quest_blit[num], (u32)MBOX_FindTexture_Err("QUEST_ICON", 0, 0), 0);
        break;
    }
    if (game_mode == 0x400B || game_mode == 0x4012) {
        MBBlitSetFlags(bkg_blit[num][0], -1, 0x4010);
        MBBlitSetFlags(bkg_blit[num][2], -1, 0x4010);
    } else {
        MBBlitSetFlags(bkg_blit[num][0], -0x4011, 0);
        MBBlitSetFlags(bkg_blit[num][2], -0x4011, 0);
    }
}

s32 get_display_mode(s32 player) {
    Player *p = &players[player];

    switch (p->state) {
    case 1:
    case 4:
    case 5:
        if (game_mode == 0x4012) {
            return 5;
        }
        if ((uptr)p->node != 0) {
            return 1;
        }
        return 1;
    case 2:
        switch (p->motion_state) {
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

/* Derive one combat stat from an attribute norm x its class range. Nothing
 * calls it and mwld strips it, but deleting it moves its 0.001 literal in
 * .sdata2 and fails the build. */
static f32 player_scale_att(f32* att, f32* range)
{
    return 0.001 * *att * (range[1] - range[0]) + range[0];
}

/* Stamp a level on p: its exp, the class norms and full health.  Not
 * called out of line in the shipped build (load_player_geo inlines it). */
static void SetPlayerLevel(Player* pp, f32 lv) {
    s32 level = (s32)lv;
    s32 exp;
    s32 product;

    if ((s32)lv <= 60) {
        exp = (level - 1) * (level * 30 + 1000);
    } else {
        product = (level - 60) * 4600;
        exp = 0x28550;
        exp += product;
    }
    pp->exp = exp;
    pp->level = level;
    set_player_default_atts((s32 *)pp);
    PlayerUpdateAtts(pp, pp->character, NULL);
    pp->health = 100.0 * (level - 1) + 500.0;
}
/* needs #pragma auto_inline off: stops PlayerLoadSaveFile from inlining change_player and player_get_from_save from inlining LevelToExp ; no pragma-free source found */
#pragma auto_inline off


static inline s32 levelDeltaExpPercent(u8 *p) {
    s32 time;
    if (((Player *)p)->level <= 60) {
        time = (*(s32 *)(p + offsetof(Player, level)) - 1) * 60 + 1000;
    } else {
        time = 4600;
    }
    return 0.01 * (f32)time;
}

s32 AddExp(s32 player, s32 xp, s32 close) {
    u8 *p = (u8 *)players + player * sizeof(Player);
    s32 result;
    s32 value;
    f32 lvl;
    f32 scale;
    s32 secs; /* 1% of the exp step into the current level (levelDeltaExpPercent) */

    if (close == -2) {
        if (xp < 0 && ((Player *)p)->level == 99) {
            return 0;
        }
        secs = levelDeltaExpPercent(p);
        value = xp * secs;
    } else {
        lvl = level_data->plevel;
        scale = level_data->xpmul;
        if (lvl > 0.0f && (f32)((Player *)p)->level > lvl) {
            scale = scale * (1.0 / (0.1 * ((f32)((Player *)p)->level - lvl) + 1.0));
        }
        value = (f32)xp * scale;
        if (AuxLevels & 0x10) {
            value *= 5.0;
        }
    }
    result = ModifyExp(p, value);
    if (close == 1) {
        if (((Player *)p)->attack_type < 11) {
            ((Player *)p)->power_target += 0.025 * (f32)value;
        }
        if (((Player *)p)->power_target > 100.0) {
            *(f32 *)(p + offsetof(Player, power_target)) = 100.0f;
        }
    }
    if (result != 0) {
        if (value < 0) {
            AudioGainedLevel(player, -1);
        } else if (value > 0) {
            NewHelp(0x22, player, p + offsetof(Player, col_pos));
            SfxSetParent(StartLevelUpFX(0, ((Player *)p)->class_id), (void *)((Player *)p)->node);
            ((Player *)p)->health += 100.0;
        }
    }
#ifdef PLATFORM_PC
    if (close >= 0 && ((Player *)p)->grab_partner != NULL && net_combo_xp(player, ((Player *)p)->grab_partner->index, value)) {
        return result;   /* online: the partner's own PC gives them their part */
    }
#endif
    if (close >= 0 && ((Player *)p)->grab_partner != NULL) {
        AddExp(*(s32 *)((Player *)p)->grab_partner, value, -1);
    }
    return result;
}


static inline s32 LevelToExpCopy(s32 level) {
    s32 exp;

    if (level <= 60) {
        return (level - 1) * (level * 30 + 1000);
    }
    exp = 165200;
    exp += (level - 60) * 4600;
    return exp;
}

/* getLevel, ModifyExp, AddExp and levelDeltaExpPercent reach level, exp and
 * power_target by offset. Each of the three as a field changes the code; all
 * three make AddExp 2 and ModifyExp 3 instructions longer. */
static inline s32 getLevel(u8 *p) {
    s32 level = *(s32 *)(p + offsetof(Player, level));
    return level;
}

s32 ModifyExp(u8 *pp, s32 xp) {
    s32 result = 0;
    s32 next;
    s32 level;

    ((Player *)pp)->exp += xp;
    if (*(s32 *)(pp + offsetof(Player, exp)) < 0) {
        *(s32 *)(pp + offsetof(Player, exp)) = 0;
    }
    if (xp > 0) {
        for (next = LevelToExpCopy(getLevel(pp) + 1); *(s32 *)(pp + offsetof(Player, exp)) >= next && ((Player *)pp)->level < 99; next = LevelToExpCopy(getLevel(pp) + 1)) {
            result = 1;
            *(s32 *)(pp + offsetof(Player, level)) += 1;
            PlayerUpdateAtts((void *)pp, ((Player *)pp)->character, 0);
        }
    } else if (xp < 0) {
        while ((level = ((Player *)pp)->level) > 1) {
            if (*(s32 *)(pp + offsetof(Player, exp)) >= LevelToExpCopy(level)) {
                break;
            }
            result = -1;
            *(s32 *)(pp + offsetof(Player, level)) -= 1;
            PlayerUpdateAtts((void *)pp, ((Player *)pp)->character, 0);
        }
    }
    return result;
}


s32 ExpToLevel(s32 xp) {
    s32 level;

    for (level = 99; level > 0; level--) {
        if (xp >= LevelToExpCopy(level)) {
            return level;
        }
    }
    return 1;
}
s32 LevelToExp(s32 lv) {
    s32 exp;

    if (lv <= 60) {
        return (lv - 1) * (lv * 30 + 1000);
    }
    exp = 165200;
    exp += (lv - 60) * 4600;
    return exp;
}

void PlayerGiveGold(s32 player, s32 gold) {
    Player *p = &players[player];

    p->gold += gold;
    if (p->gold > 99999) {
        p->gold = 99999;
    }
}


typedef struct MagicVec3 {
    f32 x, y, z;
} MagicVec3;


static inline void leadByVelocity(MagicVec3 *dst, MagicVec3 *vel) {
    dst->x = 2.0 * vel->x + dst->x;
    dst->y = 2.0 * vel->y + dst->y;
    dst->z = 2.0 * vel->z + dst->z;
}

static inline sptr effectNode(s32 idx) {
    return (sptr)Effects[idx].node;
}


static inline void liftAbovePos(MagicVec3 *dst) {
    dst->y += 4.0;
}


void start_magic(f32 rangemod, s32 num, f32 *pos, u32 dmgtype, s32 type) {
    f32 dmgmul = 1.0f;
    f32 range;
    Player *p = NULL;
    s32 chan;
    MagicVec3 handpos;
    MagicVec3 vel;
    f32 scale;
    s32 idx;

    if (num >= 0) {
        p = &players[num];
        range = p->magic_power * rangemod;
        if (num == DamageColor(dmgtype)) {
            range *= 1.1;
            dmgmul += 0.1;
        }
        if (p->level >= 0x19) {
            dmgtype |= 0x800000;
        }
    } else {
        dmgmul = 0.8f;
        range = 20.0 * rangemod;
    }
    chan = dmgtype & 0xF;
    if ((dmgtype & 0xF) == 0) {
        chan = randpottype++ % 4 + 1;
        dmgtype |= chan;
    }
    dmgtype |= 0x200;
    if (num < 0) {
        type = 0;
    }
    if (type >= 2) {
        scale = 1.5 * p->throw_str + 5.0;
        vel.x = p->mat[8];
        vel.y = p->mat[9];
        vel.z = p->mat[10];
        handpos.x = pos[0];
        handpos.y = pos[1];
        handpos.z = pos[2];
        leadByVelocity(&handpos, &vel);
        liftAbovePos(&handpos);
        vel.x *= 0.707;
        vel.y = 0.707f;
        vel.z *= 0.707;
        vel.x *= scale;
        vel.y *= scale;
        vel.z *= scale;
        StartThrowMagicFX((f32 *)&handpos, (struct ThrowMagicFxVec *)&vel, dmgtype, num, chan + 7, 100.0f, 40.0 * dmgmul, 0.75 * range);
    } else if (type == 1) {
        idx = StartShieldFX(0, dmgtype, num, 25.0 * dmgmul, 0.25 * range);
        MBNodeSetParent((void *)effectNode(idx), p->node);
        if (num >= 0) {
            AudioPotion(chan, pos, 1);
        }
    } else {
        PlaceEffectOnFloor(StartMagicFX(pos, dmgtype, num, 40.0 * dmgmul, range), 0);
        if (num >= 0) {
            AudioPotion(chan, pos, 0);
        }
    }
    if (p != NULL && p->level >= 0x4B && type != 1) {
        SfxSetParent(StartMagicHealFX(0, range), p->node);
    }
}

#pragma push

/* Xbox advance_ok; inlined in both waiting-player states of do_players. */
static inline s32 advance_ok(s32 me) {
    s32 j;

    for (j = 0; j < MAX_PLAYERS; j++) {
        s32 state;
        if (me != j && (state = PT(j)->state) != 0 && state != 2 && state != 3) {
            break;
        }
    }
    if (j >= MAX_PLAYERS) {
        return 0;
    }
    return -1;
}

/* Xbox WriteName (a local function there). screen has 4 floats because
 * MBWorldToScreen writes a vec4, and it is declared before name: screen[3],
 * or name declared first, fails the build. */
static inline void WriteName(Player* p) {
#ifndef PLATFORM_PC
    f32 screen[4];
#endif
    char name[8];
    s32 j;

    for (j = 0; j < 8; j++) {
        name[j] = p->save.name[j];
        if (name[j] == '_') {
            name[j] = ' ';
        }
    }
    name[6] = 0;
#ifdef PLATFORM_PC
    pc_draw_world_label((OBJGRP*)p->mat, p->anchor_pos, NULL, 0, 0.0f, 7, 0.5f, name, 0);
#else
    MBWorldToScreen(screen, p->col_pos);
    DrawTextScaled(-(s32)screen[0], (s32)screen[1], 7,
                      0xFFFFFF, 0.5f, name);
#endif
}

/* Xbox PLAYER.OBJ anybody_playing (0x31 bytes, no GC symbol): 1 if any
 * player is in state 1 (active) or 8. Xbox places it beside do_exit, and its
 * only GC use guards the do_exit call; 0x31 bytes fits this 4-player loop.
 * Inlined into do_players: `li 1; b <join>` at do_players+0x970 and `li 0` at
 * +0x980 are its two returns, and the walked `q` is its own induction
 * variable. */
static inline s32 anybody_playing(void) {
    s32 j;
    Player* q;

    for (j = 0, q = PT(0); j < MAX_PLAYERS; j++, q++) {
        s32 st = q->state;

        if (st == 1 || st == 8) {
            return 1;
        }
    }
    return 0;
}

/* Per-frame driver for all four players: demo welcome message, light vector
 * decay, the per-player state machine, action + motion, picking the "IT"
 * player (lowest health) for do_weakening, the speech_req round-robin and
 * ambient audio. */
/* needs #pragma opt_propagation off: without it do_players colors its locals one register lower (r28 for the -1 sentinel instead of r19, r19-r25 instead of r20-r26) ; no pragma-free source found */
#pragma opt_propagation off
/* Xbox/PS2 PLAYER.OBJ PlayerProcessScale (PDB `(pp, powerupsok, oldspecial)`; no GC
 * symbol). PS2 do_players calls it with powerupsok 0 (and no third argument),
 * PS2 PlayerProcessPowerups with 1 and its oldspecial. */
static inline void PlayerProcessScale(Player *pp, s32 powerupsok, s32 oldspecial) {
    if (pp->character == 0xC) {
        MBTreeSetScale(pp->node, 1.6f, 1.6f, 1.6f);
    } else if (powerupsok && (pp->flags & 0x100)) {
        MBTreeSetScale(pp->node, 1.3f, 1.3f, 1.3f);
    } else if (pp->level >= 99) {
        MBTreeSetScale(pp->node, 1.2f, 1.2f, 1.2f);
    } else {
        MBTreeClearFlags(pp->node, 8, 0);
        pp->node->scale[0] = 1.0f;
        pp->node->scale[1] = 1.0f;
        pp->node->scale[2] = 1.0f;
        if (oldspecial & 0x100) {
            AudioUngrow(pp->index);
        }
    }
}

/* Word-for-word copy of PlayerSelecting (defined later in this file); PS2
 * do_players calls PlayerSelecting(i) at these two places. */
static inline BOOL PlayerSelectingCopy(s32 idx) {
    if (players[idx].state == 2 || players[idx].state == 3) {
        return TRUE;
    }
    return FALSE;
}

/* Word-for-word copy of UpdatePlayerWorldMat (defined later in this file);
 * PS2 do_players calls UpdatePlayerWorldMat(pp, 0) at these three places. */
static inline void UpdatePlayerWorldMatCopy(Player *pp, s32 offsets) {
    u8 *obj = (u8 *)pp;
    if (!(((Player *)obj)->hud_flags & 0x20)) {
        UpdateObjWorldMat((OBJGRP*)(obj + offsetof(Player, mat)));
        if (offsets != 0) {
            UpdateObjOffsets((OBJGRP*)(obj + offsetof(Player, mat)), ((Player *)obj)->anchor_fwd, ((Player *)obj)->anchor_pos);
        }
    }
}

s32 do_players(void) {
    Player* p;
    s32 advance_flag;
    s32 k;
    s32 state;
    s32 i;
    s32 m;
    s32 nextwave;
    f32 least_health;
    Player* r;
    Player* q;
    Player* speakerCopy;
    s32 j;
    s32 least_healthy;
    s32 it_idx;
    u8 unused[0x48];

    nextwave = 0;
    advance_flag = active_players != 0 ? 1 : 0;
    least_healthy = -1;
    least_health = 9999.0f;
    if (AuxLevels & 0x10) {
        WelcomeFlag = 0xFFFFFFFF;
    }
    if (game_mode == MG_PLAY && (s32)WelcomeFlag >= 0) {
        if (cam_wait != 0 || start_of_stage != 0) {
            welcome_timer = 0;
        } else {
            welcome_timer += vb_elapsed;
            if (welcome_timer >= 1) {
                if (DemoMode != 0) {
                    if (CurWorld == 0xD) {
                        if (TowerCounter == 1 && !(WelcomeFlag & 1)) {
                            ScrollMessageBox(-1, FindScrollMessage(0, "DemoWelcome"), 0, -1);
                            WelcomeFlag |= 1;
                        }
                    } else if (CurWorld != 0xC && (WelcomeFlag & 2)) {
                        ScrollMessageBox(-1, FindScrollMessage(0, "DemoLevel"), 0, -1);
                        WelcomeFlag &= ~2;
                    }
                } else {
                    if (CurWorld == 0xD) {
                        if (TowerNewPlayer != 0) {
                            ScrollMessageBox(-1, FindScrollMessage(0, "WelcomeMessage"), -1, -1);
                            sumner_anim_idx = 6;
                            SumnerAnimNow = 1;
                            CrystalActiveTime = Time;
                            CrystalCamActivate();
                        }
                        if (LastFinishedWorld == 6 && LastFinishedLevel == 1) {
                            ScrollMessageBox(-1, FindScrollMessage(0, "GarmMessage"), -1, -1);
                        }
                    }
                    WelcomeFlag = 0xFFFFFFFF;
                }
            }
        }
    }
    if (game_mode != MG_SHOP && game_mode != MG_WORLD_SELECT && game_mode != MG_MAPSCREEN &&
        game_mode != MG_STATS) {
        DoHelp();
        for (i = 0, p = PT(0); i < MAX_PLAYERS; i++, p++) {
            if (p->state != 0) {
                if (!PlayerSelectingCopy(i)) {
                    GetObjWorldMat((OBJGRP*)p->mat, p->anchor_fwd, p->anchor_pos);
                    if (p->atree.root != NULL && p->atree.root->node != 0) {
                        WorldVector(((mbnode *)p->atree.root->node)->mat[3], p->beacon_pos,
                                    p->mat);
                        p->beacon_pos[1] = 0.0f;
                        p->beacon_pos[0] = p->pos[0] + p->beacon_pos[0];
                        p->beacon_pos[1] = p->pos[1] + p->beacon_pos[1];
                        p->beacon_pos[2] = p->pos[2] + p->beacon_pos[2];
                    }
                }
            }
        }
        if (paused | help) {
            WritePlayerInfo(-1);
            return 0;
        }
        if (trig_cam_active == 1) {
            WritePlayerInfo(-1);
            for (k = 0, p = PT(0); k < MAX_PLAYERS; k++, p++) {
                p->atree.animinfo.starttime = p->atree.animinfo.starttime + SPF;
            }
            return 0;
        }
        if (game_mode == MG_PLAY) {
            TowerCheckMessages(0);
        }
        if (cam_wait != 0) {
            if (start_of_stage != 0) {
                for (m = 0, r = PT(0); m < MAX_PLAYERS; m++, r++) {
                    if (r->come_to_see != 0) {
                        r->come_to_see = r->come_to_see - 1;
                    }
                    if (r->state == 1 && r->atree.root != NULL) {
                        if (game_mode == MG_PLAY) {
                            r->intower = 1;
                        }
                        DoPlayerAction(r);
                    }
                    r->daction = 0;
                    UpdatePlayerWorldMatCopy(r, 0);
                }
            }
            WritePlayerInfo(-1);
            if (skip_wave == 0 && quit_level == 0) {
                advance_flag = 0;
            }
        }
        if (start_of_stage == 0 || skip_wave != 0 || quit_level != 0) {
            someone_wants_to_exit = 0;
            for (i = 0, q = PT(0); i < MAX_PLAYERS; i++, q++) {
                f32 maxspeed;
                f32 len;

                maxspeed = (f32)(0.5 * q->light_range);
                len = NormalVector2D(q->light_vel);
                if (len > maxspeed) {
                    len = maxspeed;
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
                if (q->state == 1 && q->health < least_health) {
                    least_healthy = i;
                    least_health = q->health;
                }
                if ((q->state == 4 && !(PlayerControl[i].levels & 0xFF)) ||
                    skip_wave >= 3) {
                    someone_wants_to_exit = 1;
                }
            }
            lock_this_time = 0;
            PreCamOK = 1;
            TargetOffScreen = 0;
            nextwave = all_players_go_to_same_level();
#ifdef PLATFORM_PC
            nextwave = net_next_level(nextwave);
#endif
            if (!(AuxLevels & 4)) {
                xyprintf(2, 2, "TRANSMITTER: CT=%02X, C1=%02X, C2=%02X, RATIO=%4.2f",
                                 current_transmitter, transmitter1, transmitter2, current_ratio);
            }
        }
    }
    for (i = 0, p = PT(0); i < MAX_PLAYERS; i++, p++) {
        /* `least_healthy` round-trips through it_idx here. The copies emit no code
         * (least_healthy and it_idx both live in r19), but they change register
         * allocation: dropping the second copy, or both with do_weakening
         * reading `least_healthy`, fails the build. */
        it_idx = least_healthy;
        least_healthy = it_idx;
        get_screen_pos(0, &p->scrnHX, &p->scrnHY, p->col_pos);
        if (p->scrnHX < -2000.0) {
            p->scrnHX = -2000.0f;
        } else if (p->scrnHX > 2000.0) {
            p->scrnHX = 2000.0f;
        }
        if (p->scrnHY < -2000.0) {
            p->scrnHY = -2000.0f;
        } else if (p->scrnHY > 2000.0) {
            p->scrnHY = 2000.0f;
        }
    }
#ifdef PLATFORM_PC
    coop_frame();
#endif
    for (i = 0, r = PT(0); i < MAX_PLAYERS; i++, r++) {
        if (game_mode == MG_PLAYER_SELECT || game_mode == MG_MAPSCREEN) {
            continue;
        }
        if (!PlayerSelectingCopy(i)) {
            if (game_mode == MG_SHOP || game_mode == MG_WORLD_SELECT || game_mode == MG_MAPSCREEN ||
                game_mode == MG_STATS) {
                continue;
            }
            if (start_of_stage != 0 && skip_wave == 0 && quit_level == 0) {
                if (r->state == 1) {
                    PlayerProcessPowerups(r);
                    DoPlayerStart(r);
                    PlayerProcessSkinFX(r);
                    PlayerDoWeapTrail(r);
                    UpdatePlayerWorldMatCopy(r, 0);
                    r->shadow->mat[3][0] = r->pos[0];
                    r->shadow->mat[3][1] = r->pos[1];
                    r->shadow->mat[3][2] = r->pos[2];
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
                    r->timer_pain = t - vb_elapsed;
                }
            }
            {
                s32 t = r->timer_move;
                if (t > 0) {
                    r->timer_move = t - vb_elapsed;
                }
            }
            {
                s32 t = r->timer_reflect;
                if (t > 0) {
                    r->timer_reflect = t - vb_elapsed;
                }
            }
            {
                s32 t = r->timer_block;
                if (t > 0) {
                    r->timer_block = t - vb_elapsed;
                }
            }
            if (r->pmotion == 1) {
                s32 t2 = r->timer_idle2;
                if (t2 == 0) {
                    r->timer_idle1 = r->timer_idle1 + vb_elapsed;
                } else {
                    r->timer_idle2 = t2 + vb_elapsed;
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
                    s16 timer = t - vb_elapsed;

                    r->respawn_timer = timer;
                    if (timer <= 0) {
                        setup_player_display(i);
                    }
                }
                break;
            }
            case 0xB:
                if (game_mode == MG_PLAY && r->motion_state == 1) {
                    if (PlayerControl[i].edges & 0x8000000) {
                        inactivate_player(i);
                    }
                    if (PlayerControl[i].edges & 0x2000000) {
                        r->motion_state = 0;
                    }
                }
                break;
            case 4:
                if (auto_exit_flag == 0) {
                    advance_flag = 0;
                }
                if (r->prev_state != 4) {
                    MBTreeClearFlags(r->node, 2, 0);
                    if (r->shadow != NULL) {
                        MBTreeSetFlags(r->shadow, 2, 0);
                    }
                }
                if (nextwave != 0 || end_of_stage != 0) {
                    s32 any;

                    if (end_of_stage != 0) {
                        any = 0;
                    } else {
                        any = anybody_playing();
                    }
                    if (!any) {
                        PlayerProcessSkinFX(r);
                        PlayerDoWeapTrail(r);
                        do_exit(r, nextwave);
                        break;
                    }
                }
                if (r->idle_timer >= 600) {
                    r->idle_timer = r->idle_timer - 540;
                    AudioWaitToExit(i);
                }
                /* fallthrough */
            case 1:
                if (game_mode == MG_PLAY) {
                    f32 tpos[4];

                    r->intower = 1;
                    r->save.stats[r->character].total_playtime +=
                        (f32)VB_SMOOTH(vb_elapsed);
                    if (level_data->flags & 8) {
                        tpos[0] = r->col_pos[0];
                        tpos[1] = r->col_pos[1];
                        tpos[2] = r->col_pos[2];
                        tpos[1] += player_lightdy;
                        MBPosLightNew(tpos, player_light_color[r->class_id],
                                   player_lightrad, player_lightattn);
                    }
                }
                if ((u32)(QuestItemState - 2) <= 1) {
                    if (r->quest_state != 0) {
                        if (r->quest_state == 1) {
                            r->quest_state = 2;
                            PlayerUseLegendItem(i, CurWorld);
                        }
                        r->ambientadd = 2.0f;
                    } else {
                        r->ambientadd = 0.8f;
                    }
                }
                add_target(r->mat);
                {
                    s32 nt;

                    if ((CurWorld != 0xD || SumnerActive() == 0) &&
                        trig_cam_active == 0 && messagebox_state == 0 &&
                        help_flag == 0 && (nt = r->name_timer) > 0 &&
                        !(paused | help)) {
                        s16 name_timer = nt - vb_elapsed;

                        r->name_timer = name_timer;
                        if (name_timer <= 0) {
                            r->name_timer = 0;
                        }
                        WriteName(r);
                    }
                }
                if (r->prev_state != 1) {
                    MBTreeClearFlags(r->node, 2, 0);
                    if (r->shadow != NULL) {
                        if (CurWorld == 0xC && CurLevel == 8) {
                            MBTreeSetFlags(r->shadow, 2, 1);
                        } else {
                            MBTreeSetFlags(r->shadow, 2, 0);
                        }
                    }
                }
                update_player_milestone(r);
                PlayerProcessPowerups(r);
                if ((AuxLevels & 0x10) && Options.showpos != 0 &&
                    i == 0 && BossType < 0) {
                    print_item_info(r->pos);
                }
                PlayerMotion(r);
                if (r->fall_time > 0.0 && Time > r->fall_time + 2.0) {
                    if (r->fall_frames >= 0x2D) {
                        AudioSuchBravery(i);
                    } else if (r->fall_frames >= 0x1E) {
                        AudioHeroicEffort(i);
                    }
                    r->fall_time = 0.0f;
                    r->fall_frames = 0;
                }
                PlayerProcessSkinFX(r);
                PlayerDoWeapTrail(r);
                do_weakening(r, i == it_idx);
                if (auto_exit_flag == 0) {
                    advance_flag = 0;
                }
                break;
            case 5:
                if (game_mode == MG_LEVEL_ADVANCE || game_mode == MG_GWIZ_SPEECH) {
                    if (r->node != NULL) {
                        MBTreeClearFlags(r->node, 2, 0);
                        DoPlayerAction(r);
                        r->shadow->mat[3][0] = r->pos[0];
                        r->shadow->mat[3][1] = r->pos[1];
                        r->shadow->mat[3][2] = r->pos[2];
                        PlayerProcessFamiliar(r);
                        PlayerProcessScale(r, 0, 0);
                    }
                    advance_flag = 0;
                } else {
                    if (r->node != NULL) {
                        MBTreeSetFlags(r->node, 2, 0);
                    }
                    if (end_of_stage < 2 && skip_wave == 0 &&
                        quit_level == 0) {
                        advance_flag = 0;
                    }
                }
                break;
            case 8:
                PlayerProcessPowerups(r);
                PlayerCheckFloor(r);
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
                r->shadow->mat[3][0] = r->beacon_pos[0];
                r->shadow->mat[3][1] = r->beacon_pos[1];
                r->shadow->mat[3][2] = r->beacon_pos[2];
                r->shadow->mat[3][1] = r->pos[1];
                PlayerProcessSkinFX(r);
                PlayerDoWeapTrail(r);
                if (r->just_killed <= 0 && r->action != 0x7E) {
                    kill_player(i);
                }
                advance_flag = 0;
                break;
            case 2:
            {
                PlayerCheckFloor(r);
                if (advance_ok(i) == 0) {
                    advance_flag = 0;
                }
                break;
            }
            case 3:
            {
                PlayerCheckFloor(r);
                if (MBBackgroundLoading() == 0 && game_mode != MG_LEVEL_ADVANCE &&
                    game_mode != MG_GWIZ_SPEECH) {
                    activate_player(i);
                } else if (Options.skip == 0 ||
                           (game_mode != MG_PLAYER_SELECT && game_mode != MG_WORLD_SELECT &&
                            game_mode != MG_MAPSCREEN && game_mode != MG_STATS)) {
                    update_class_spec(i);
                    WritePlayerInfo(i);
                }
                if (advance_ok(i) == 0) {
                    advance_flag = 0;
                }
                break;
            }
            }
            r->prev_state = state;
    }
    if (game_mode != MG_PLAYER_SELECT && game_mode != MG_WORLD_SELECT && game_mode != MG_SHOP &&
        game_mode != MG_MAPSCREEN && game_mode != MG_STATS) {
        for (i = 0, p = PT(0); i < MAX_PLAYERS; i++, p++) {
            if (p->state != 0 && (p->hud_flags & 1)) {
                UpdatePlayerWorldMatCopy(p, 0);
            }
        }
    }
#ifdef PLATFORM_PC
    for (i = 0; i < MAX_PLAYERS; i++) {
        net_puppet_grabs(PT(i));   /* online: what another PC's hero touches is taken there */
    }
#endif
    j = firstgetidx++ % MAX_PLAYERS;
    for (i = 0; i < MAX_PLAYERS; i++) {
        s32 k = (j + i) % MAX_PLAYERS;
        Player* speaker = PT(k);

        speakerCopy = speaker;
        if (speaker->speech_req != NULL) {
            if (speaker->state == 1 && game_mode == MG_PLAY) {
#ifdef PLATFORM_PC
                s32 before = ((Item*)speaker->speech_req)->data.powerup.value;
                s32* what = speaker->speech_req;
#endif
                GrabPowerup(speaker, (Item*)speakerCopy->speech_req);
#ifdef PLATFORM_PC
                net_grabbed((Item*)what, k, before);
#endif
                {
                    s32 peer;

                    for (peer = 0; peer < MAX_PLAYERS; peer++) {
                        if (peer != k && PT(peer)->speech_req == speaker->speech_req) {
                            PT(peer)->speech_req = NULL;
                        }
                    }
                }
            }
            speaker->speech_req = NULL;
        }
    }
    for (i = 0, p = PT(0); i < MAX_PLAYERS; i++, p++) {
        if ((p->state == 1 || p->state == 4) && p->idle_timer != 0) {
            break;
        }
    }
    if (i < MAX_PLAYERS && game_mode != MG_SHOP) {
        AudioExitAnim(0, PT(i)->col_pos);
    } else {
        AudioExitAnim(2, NULL);
    }
    if (game_mode != MG_WORLD_SELECT && game_mode != MG_SHOP && game_mode != MG_STATS &&
        start_of_stage == 0) {
        if (lock_this_time == 0 && LockCamTimer <= 0) {
            LockCamReq = 0;
        }
        WritePlayerInfo(-1);
        do_got_it();
        DoTimestopSound();
    }
#ifdef PLATFORM_PC
    advance_flag = pc_spectate_ends(advance_flag);
#endif
    return advance_flag;
}
#pragma pop


static inline f32 fabsf_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

void PlayerProcessSkinFX(Player *pp) {
    f32 rate;

    if (0.0 != pp->ambientadd) {
        rate = pp->ambientadd;
#ifdef PLATFORM_PC
        pp->ambientadd *= __builtin_powf(0.9f, pc_frames30);   /* fades by time, as long at every frame rate */
#else
        pp->ambientadd *= 0.9;
#endif
        if (fabsf_inline(pp->ambientadd) < 0.05) {
            rate = pp->ambientadd = 0.0f;
        }
        MBTreeSetAmbientAdd(pp->node, (s32)(255.0 * rate), 1);
    }
    if (pp->skinfx.nframes > 0.0f) {
        pp->skinfx_on = 1;
    } else if (pp->skinfx_on != 0) {
        pp->skinfx_on = 0;
    }
    if (ProcessSkinFX(&pp->skinfx, pp->node, 0) == 0 && pp->node->texchangeidx <= -2) {
        MBTreeSetAltTex(pp->node, -1, 0, 1);
        MBTreeSetAmbientAdd(pp->node, 0, 1);
    }
}


BOOL PlayerSelecting(s32 idx) {
    if (players[idx].state == 2 || players[idx].state == 3) {
        return TRUE;
    }
    return FALSE;
}


void do_exit(Player *pp, s32 wave) {
    f32 trans[3];
    f32 *pos;

    if (FireScrollActive() != 0) {
        return;
    }
    if (pp->timer_exit == 0 && wave != 0) {
        pp->timer_exit = skip_wave != 0 ? 0 : 50;
        if (end_of_stage == 0) {
            AudioPlayerExit(pp->pos);
            DoWaveEndAudio();
            end_of_stage = 1;
        }
        pp->exit_y = pp->floor_base;
        if (skip_wave >= 0x10000) {
            pp->exit_dest = skip_wave - 0x10000;
        } else if (skip_wave >= 13) {
            pp->exit_dest = recorded_wave;
        } else if (skip_wave >= 12) {
            pp->exit_dest = TowerWave;
        } else if (skip_wave >= 3) {
            pp->exit_dest = (u8)(skip_wave - 3) | 0xC00;
        } else if (skip_wave == 2) {
            if (wave < 0) {
                pp->exit_dest = game_wave;
            } else {
                pp->exit_dest = wave;
            }
        } else if (skip_wave == 1) {
            if (wave < 0) {
                pp->exit_dest = NextWorldLevel(1);
            } else {
                pp->exit_dest = wave;
            }
        } else if (skip_wave == -1) {
            if (wave < 0) {
                pp->exit_dest = PrevWorldLevel(1);
            } else {
                pp->exit_dest = wave;
            }
        } else {
            pp->exit_dest = wave;
        }
        SetSkinFX(&pp->skinfx, TextureExit, 10, 1, 0.4f);
#ifdef PLATFORM_PC
        net_leaving(pp->exit_dest);
#endif
    }
    if ((pp->timer_exit -= vb_elapsed) <= 0) {
        pp->timer_exit = 0;
        if (pp->state != 5) {
            pp->state = 5;
            del_target(pp->mat);
        }
    } else if (1.0 + (2.0 * pp->col_height + pp->pos[1]) > pp->exit_y) {
        trans[0] = 0.0f;
        trans[1] = (-0.12f);
        trans[2] = 0.0f;
        trans[0] *= VB_SMOOTH(vb_elapsed);
        trans[1] *= VB_SMOOTH(vb_elapsed);
        trans[2] *= VB_SMOOTH(vb_elapsed);
        pos = pp->pos;
        pos[0] += trans[0];
        pos[1] += trans[1];
        pos[2] += trans[2];
        YawMat3(pp->mat, 9.424777962 * SPF);
        pp->hud_flags |= 1;
    }
}


s32 do_weakening(Player *pp, s32 flag) {
    s32 id = pp->index;

    if (pp->weakening_period != 0 && pp->state == 1 && !(AuxLevels & 4) && CurWorld != 0xC) {
        if ((pp->weakening_elapsed += vb_elapsed) >= pp->weakening_period) {
            pp->weakening_elapsed -= pp->weakening_period;
        }
    }
    if (pp->health < 1.0) {
        return -1;
    }
    if (flag != 0 && pp->health <= 200.0f) {
        if ((pp->heartbeat_timer -= vb_elapsed) <= 0) {
            if (CurWorld != 0xD && !(pp->shield_flags & 0x110000)) {
                AudioHeartBeat(id);
            }
            if (pp->health >= 100.0f) {
                pp->heartbeat_timer = 0x78;
            } else if (pp->health >= 25.0f) {
                pp->heartbeat_timer = 0x3C;
            } else {
                pp->heartbeat_timer = 0x1E;
            }
        }
    }
    return 0;
}


s32 all_players_go_to_same_level(void) {
    Player *p = (Player *)(((u8 *)players));
    s32 i;
    s32 ret = 0;

    if (ExitState < 0xE && skip_wave == 0) {
        return 0;
    }
    for (i = 0; i < MAX_PLAYERS; i++, p++) {
        s32 state = p->state;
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


s32 PlayerOnMovingObject(void) {
    s32 i;

    if (game_mode != 0x4010) {
        return 0;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        Player *p = (players + i);
        if (p->state == 1) {
            worldobj *obj = p->floor_wobj;
            if (obj != NULL && obj->nodeptr != NULL) {
                worldobj *sub = obj->parent;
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

BOOL OtherPlayerOnOtherMovingObject(s32 idx, worldobj *wobj0) {
    s32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        Player *p = (players + i);
        if (i != idx && p->state == 1) {
            worldobj *obj = p->floor_wobj;
            if (obj != NULL && obj != wobj0 && obj->nodeptr != NULL && (obj->flags & 0x4000)) {
                return TRUE;
            }
        }
    }
    return FALSE;
}


static inline f32 player_max_healthCopy(Player *p) {
    f32 max = 100.0 * (p->level - 1) + 500.0;

    if (max > 9999.0f) {
        max = 9999.0f;
    }
    return max;
}

static inline s32 addHealthCapped(Player *p, f32 amount) {
    f32 max = player_max_healthCopy(p);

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

void do_heal_players(f32 amount, Player *p, f32 (*mtx)[4]) {
    s32 i;
    s32 snd = -1;

    if (p->level >= 0x4B) {
        f32 scale = 0.016 * (p->level - 0x4B) + 0.1;

        addHealthCapped(p, amount * scale);
        snd = 0x32;
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (i != p->index) {
                Player *q = (players + i);

                if (q->state == 1) {
                    if (fqdist(p->pos[0] - q->pos[0], p->pos[2] - q->pos[2]) < p->magic_power) {
                        /* the (void *) cast: q->health is reached through r3 = r26 + 7860;
                         * passing q typed stores at 7860(r26), one instruction less */
                        addHealthCapped((void *)q, 0.5 * (amount * scale));
#ifdef PLATFORM_PC
                        net_heal(p->index, i, 0.5 * (amount * scale));
#endif
                    }
                }
            }
        }
        NewHelp(0x93, p->index, p->pos);
    }
    if (snd >= 0) {
        StartHealFx((u8 *)mtx, snd);
    }
}

s32 heal_player(Player *pp, f32 amt) {
    Player *p = (Player *)((u8 *)pp);
    f32 max = 100.0 * (p->level - 1) + 500.0;

    if (max > 9999.0f) {
        max = 9999.0f;
    }
    if (amt > 0.0f && p->health >= max) {
        return 0;
    }
    p->health += amt;
    if (p->health > max) {
        p->health = max;
        return 1;
    }
    return 2;
}

f32 player_max_health(Player *pp) {
    s32 n = pp->level - 1;
    f32 max = 100.0 * n + 500.0;

    if (max > 9999.0f) {
        max = 9999.0f;
    }
    return max;
}


static inline f32 dirYaw(f32 x, f32 z) {
    return atan2(x, z);
}

#define WRAP_ANGLE(a) (((a) > 3.141592654) ? (a) - 6.283185308 : ((a) <= (-3.141592654)) ? 6.283185308 + (a) : (a))
#define CLAMP_BLOCK(x) (((x) < 0.333) ? 0.333 : ((x) > 1.0) ? 1.0 : (x))

static inline s32 canBeDamaged(Player *p) {
    if ((p->action >= 0x58 && p->action <= 0x5A) || p->attack_type >= 0xB || (p->hud_flags & 0x10) || p->grab_partner != NULL) {
        return 0;
    }
    return 1;
}

s32 damage_player(s32 player, f32 damage, s32 sound_flag, s32 type, f32 *damagedir) {
    Player *p = ((Player *)players + (player));
    s32 res = 0;
    s32 mode;
    f32 old_health;
    f32 health;
    f32 d;
    f32 dmg;
    s32 oldInt;
    s32 newInt;

#ifdef PLATFORM_PC
    {   /* online: each PC hurts its own heroes */
        s32 done = net_damage_player(player, damage, sound_flag, type, damagedir);
        if (done != -2) {
            return done;
        }
    }
#endif
    if (p->state != 1) {
        return 0;
    }
    if (trig_cam_active != 0) {
        return 0;
    }
    if (type & 0x200) {
        return 0;
    }
    if (!canBeDamaged(p)) {
        return 0;
    }
    if (((s32 *)&Options)[0] >= 2) {
        mode = ((s32 *)&Options)[0];
    } else if (((s32 *)&Options)[0] >= 1 && (-1.0f) != damage) {
        mode = 1;
    } else {
        mode = 0;
    }
    if (!(type & 0x8000)) {
        if (mode > 2 || players[player].state == 4) {
            return 0;
        }
        if (GoodWizard != 0) {
            return 0;
        }
        if (BossType >= 0 && BossIndex >= 0 && enemies[BossIndex].state != 1) {
            return 0;
        }
        if (damage > 1.0) {
            damage *= (*(struct level_data * *)&level_data)->damagemul;
        }
    }
    ModifyDamage(&damage, (u32 *)&type, p->shield_flags, p->stat_armor);
    if ((type & 0x40000000) && (p->flags & 1)) {
        damage = 0.0f;
    }
    d = damage;
    if (d > 1.0f) {
        if (p->hud_flags & 0x600) {
            if (p->hud_flags & 0x200) {
                if (damagedir != NULL) {
                    f32 a = dirYaw(damagedir[0], damagedir[2]) - p->move_yaw;
                    a = WRAP_ANGLE(a);
                    if (a > 1.570796327 && a < (-1.570796327)) {
                        dmg = 0.0f;
                    } else {
                        dmg = d;
                        dmg *= 0.5;
                    }
                } else {
                    dmg = 0.0f;
                }
            } else {
                dmg = d;
                dmg *= 0.5;
            }
            if (damage - dmg > 2.0 && p->timer_block <= 0) {
                s32 frames;
                f32 x = 0.01 * dmg;
                d = CLAMP_BLOCK(x);
                StartBlockFX(p->index, d);
                frames = (s16)(60.0 * d);
                p->timer_block = frames;
                p->hud_flags |= 0x2000;
            }
            if (type & 0x10160) {
                type &= ~0x10160;
                type |= 0x10;
            } else {
                type &= ~0x10;
            }
            damage = dmg;
        } else if (d > 15.0f && (type & 0x10160) && !(p->hud_flags & 0x2000) && Time > 60.0) {
            NewHelp(0x7D, p->index, p->col_pos);
        }
    }
    old_health = p->health;
    if (damage < 0.0) {
        p->health = old_health - damage;
        if (type & 0x8000) {
            if (type & 0xF) {
                p->damagetype &= ~0xF;
            }
            p->damagetype |= type;
            if (damagedir != NULL) {
                p->hit_force[0] = damagedir[0] + p->hit_force[0];
                p->hit_force[1] = damagedir[1] + p->hit_force[1];
                p->hit_force[2] = damagedir[2] + p->hit_force[2];
            }
        }
    } else {
        if (mode == 0 && !(type & 0x8000)) {
            p->health = old_health - damage;
        }
        p->hit_damage += damage;
        if (mode < 2) {
            if (type & 0xF) {
                p->damagetype &= ~0xF;
            }
            if (damage <= 2.0f) {
                type &= ~0x10170;
            }
            p->damagetype |= type;
            if (damagedir != NULL) {
                p->hit_force[0] = damagedir[0] + p->hit_force[0];
                p->hit_force[1] = damagedir[1] + p->hit_force[1];
                p->hit_force[2] = damagedir[2] + p->hit_force[2];
            }
            if (damage > 0.0f) {
                if (type & 0x800) {
                    p->stuntime = 1.0 + Time;
                }
                if (type & 0x1000) {
                    p->stuntime = 0.0666666666 + Time;
                }
                if (type & 0x10040) {
                    do_vibe(player, 3, 0x1E);
                } else if (type & 0x120) {
                    do_vibe(player, 2, 0x14);
                } else if (type & 0x90) {
                    do_vibe(player, 1, 0xF);
                } else {
                    do_vibe(player, 0, 0xA);
                }
            }
        }
    }
    health = p->health;
    if (health < 1.0) {
        AudioPlayerDies(player);
        p->state = 8;
        p->just_killed = 4;
        p->health = 0.0f;
        p->power_target = 0.0f;
        kill_got_it(player);
        if (It == player) {
            It = -1;
            if (it_blit != NULL) {
                MBRemoveBlit(it_blit);
                it_blit = NULL;
            }
        }
        res = 1;
    } else {
        oldInt = 0.5 + old_health;
        newInt = 0.5 + health;
        if (damage > 0.0f) {
            p->pain_accum += damage;
        }
        if (oldInt > 0x96 && newInt <= 0x96) {
            if (NewHelp(0xD, player, p->col_pos) == 0) {
                AudioNeedFood(1, player);
            }
        } else if (oldInt > 0x32 && newInt <= 0x32) {
            if (ITime % 2 == 0) {
                AudioNeedFood(2, player);
            } else {
                AudioNeedFood(3, player);
            }
        } else if (sound_flag == 2) {
            if (damage > 0.0f) {
                AudioPlayerPain(player);
            }
            p->pain_accum = 0.0f;
        } else if (sound_flag == 3) {
            AudioPlayerSeverePain(player);
            p->pain_accum = 0.0f;
        } else if (sound_flag != 0) {
            if (oldInt - newInt > 0x3C) {
                if (damage > 0.0f) {
                    AudioPlayerPain(player);
                }
                sound_flag = 0;
                p->pain_accum = 0.0f;
            } else if (p->pain_accum >= 30.0) {
                p->pain_accum = p->pain_accum - 30.0;
                if (damage > 0.0f) {
                    AudioPlayerPain(player);
                }
                sound_flag = 0;
            }
        }
        if (sound_flag == 1) {
            if (type & 0x800) {
                if (damage > 0.0f) {
                    AudioPlayerPoison(player);
                }
            } else if (p->timer_pain <= 0) {
                s32 kind = 0;
                if (type & 0x20000) {
                    kind = 1;
                } else if (type & 0x40000) {
                    kind = 2;
                }
                if (damage > 0.0f) {
                    AudioPlayerHit(player, kind);
                }
                p->timer_pain = 0x1E;
            }
        }
    }
    return res;
}

s32 player_can_be_damaged(Player *pp) {
    s32 curAction;

    curAction = pp->action;
    if (((curAction >= 0x58) && (curAction <= 0x5A)) || (pp->attack_type >= 0xB) || (pp->hud_flags & 0x10) || ((uptr) (uptr)pp->grab_partner != 0U)) {
        return 0;
    }
    return 1;
}


static inline void copyVec3(f32 *dst, f32 *src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}

static inline void removeGotItBlit(void **pp) {
    if (*pp != NULL) {
        MBRemoveBlit((void *)*pp);
        *pp = NULL;
    }
}

static inline void clearPlayerGotIts(s32 idx) {
    s32 i;

    for (i = 0; i < GOT_ITS; i++) {
        if (idx == got_it[i].player) {
            got_it[i].state = 0;
            removeGotItBlit(&got_it[i].blit1);
            removeGotItBlit(&got_it[i].blit2);
        }
    }
}

static inline void clearPowerups(Player *p) {
    s32 i;

    for (i = 0; i < 11; i++) {
        memset(&p->powerup[i], 0, 0x10);
    }
}

void abort_player(s32 num) {
    Player *p = &players[num];
    union {
        f32 mat[4][4];
        f64 d;
    } obj;

    if (p->state != 0) {
        if (p->node != 0) {
            del_target(p->mat);
            if (seethru_atree[num].root != NULL) {
                AtreeDelete(&seethru_atree[num]);
            }
            MBTreeSetFlags((void *)((sptr *)seethru_frame)[num], 1, 0);
            if (seethru_chest[num] != NULL && seethru_chest[num]->objgrp.node != NULL) {
                MBNodeSetParent(seethru_chest[num]->objgrp.node, (mbnode *)seethru_parent[num]);
                MBTreeSetAlpha(seethru_chest[num]->objgrp.node, 0, 1);
                CopyMat3(seethru_node[num]->mat[0], seethru_chest[num]->objgrp.node->mat[0]);
                seethru_chest[num]->objgrp.node->mat[3][0] = seethru_node[num]->mat[3][0];
                seethru_chest[num]->objgrp.node->mat[3][1] = seethru_node[num]->mat[3][1];
                seethru_chest[num]->objgrp.node->mat[3][2] = seethru_node[num]->mat[3][2];
            }
            seethru_chest[num] = NULL;
            clearPlayerGotIts(num);
            if (p->keys > 0 && CurWorld != 13) {
                CopyMat4(unitmat, (f32 *)&obj);
                copyVec3(obj.mat[3], PlayerStartPos);
                CopyMat4(p->mat, (f32 *)&obj);
                if (BossType < 0) {
                    Item *fx = AddItem(1, 2, (char *)(p->keys == 1 ? "KEY" : "KEYRING"), &obj);

                    if (fx != NULL) {
                        fx->data.powerup.value = p->keys;
                    }
                }
            }
            p->keys = 0;
            remove_player_geo(num);
            kill_death_sound();
            clearPowerups(p);
            p->npowerups = 0;
            p->flags = 0;
        }
        p->quest_state = 0;
        p->health = 0.0f;
        p->state = 11;
        p->motion_state = 1;
        setup_player_display(num);
    }
}



/*
 * Xbox player_dies (a local function there); here inlined into
 * kill_player, its only caller. Drops the target, restores the
 * see-thru chest proxy, clears the player's got-it entries, leaves carried
 * keys as a KEY/KEYRING item (the Xbox drop_keys step), removes the geo and
 * clears the powerups.
 */

static inline void player_dies(s32 i) {
    Player* p = PT(i);
    f32 pos[3];
    f32 m[16];
    s32 k;
    s32* chest;
    s32 j;

    del_target(p->mat);
    if (seethru_atree[i].root != NULL) {
        AtreeDelete(&seethru_atree[i]);
    }
    MBTreeSetFlags((void*)seethru_frame[i], 1, 0);
    /* restore the see-thru chest proxy to its tree */
    if (seethru_chest[i] != NULL && seethru_chest[i]->objgrp.node != NULL) {
        MBNodeSetParent(seethru_chest[i]->objgrp.node, (void*)seethru_parent[i]);
        MBTreeSetAlpha(seethru_chest[i]->objgrp.node, 0, 1);
        CopyMat3((f32*)seethru_node[i], (f32*)seethru_chest[i]->objgrp.node);
        seethru_chest[i]->objgrp.node->mat[3][0] = seethru_node[i]->mat[3][0];
        seethru_chest[i]->objgrp.node->mat[3][1] = seethru_node[i]->mat[3][1];
        seethru_chest[i]->objgrp.node->mat[3][2] = seethru_node[i]->mat[3][2];
    }
    seethru_chest[i] = NULL;
    for (j = 0; j < GOT_ITS; j++) {
        if (got_it[j].player == i) {
            got_it[j].state = 0;
            if (got_it[j].blit1 != NULL) {
                MBRemoveBlit(got_it[j].blit1);
                got_it[j].blit1 = NULL;
            }
            if (got_it[j].blit2 != NULL) {
                MBRemoveBlit(got_it[j].blit2);
                got_it[j].blit2 = NULL;
            }
        }
    }
    if (p->keys > 0 && CurWorld != 0xD) {
        CopyMat4(unitmat, m);
        get_death_pos(&m[12], pos);
        CopyMat4(p->mat, m);
        if (BossType < 0) {
            chest = (s32*)AddItem(1, 2,
                                    (p->keys == 1) ? "KEY" : "KEYRING",
                                    m);
            if (chest != NULL) {
                chest[offsetof(Item, data.powerup.value) / 4] = p->keys;
            }
        }
    }
    p->keys = 0;
    remove_player_geo(i);
    kill_death_sound();
    for (k = 0; k < 11; k++) {
        memset(&p->powerup[k], 0, sizeof(PlayerPowerup));
    }
    p->npowerups = 0;
    p->flags = 0;
}


#ifdef PLATFORM_PC
/* spectate.c: out of the level like a fallen hero, who may come back; nothing is dropped, and what they carry is with spectate.c */
void pc_player_stow(int num) {
    Player* p = PT(num);
    p->state = 0xB;
    p->motion_state = 0;
    p->keys = 0;
    player_dies(num);
    memset(p->powerup_state, 0, sizeof p->powerup_state);
    setup_player_display(num);
}
#endif

static inline void restore_inactive_player(s32 i) {
    Player* p = PT(i);
    f32 cap;

    if (p->character == 2 && p->hidden_code == player_sumner_desc) {
        cap = 100.0 * (p->level - 1) + 500.0;
        if (cap > 9999.0f) {
            cap = 9999.0f;
        }
        p->health = cap;
    } else {
        p->save = p->save_backup;
        player_get_from_save(p, -1);
    }
}

/* do_players calls this when a dying player's death action ends. In the
 * tower (world 0xD) the player goes back to state 1 with its save image (or
 * the hidden character's health) restored; elsewhere it goes to state 0xB
 * with 0 health and player_dies runs. */
void kill_player(s32 num) {
    Player* p = P(num);

    if (CurWorld == 0xD) {
        p->state = 1;
        restore_inactive_player(num);
        return;
    }
    PlayersSetWaveDied(num, CurWorld, CurLevel);
    p->state = 0xB;
    p->motion_state = 1;
    setup_player_display(num);
    p->health = 0.0f;
#ifdef PLATFORM_PC
    coop_player_killed(num);
#endif
    if (p->node != NULL) {
        vec_copy(PlayerStartPos, p->pos);
        player_dies(num);
    }
    setup_player_display(num);
}


static inline void removeGotItBlitAbort(void** pp) {
    if (*pp != NULL) {
        MBRemoveBlit((void *)*pp);
        *pp = NULL;
    }
}

static inline void copyVec3Abort(f32* dst, f32* src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}

static inline void clearPlayerGotItsAbort(s32 idx) {
    s32 i;

    for (i = 0; i < GOT_ITS; i++) {
        if (idx == got_it[i].player) {
            got_it[i].state = 0;
            removeGotItBlitAbort(&got_it[i].blit1);
            removeGotItBlitAbort(&got_it[i].blit2);
        }
    }
}

static inline void hide_power_meter(s32 idx) {
    s32 i;

    for (i = 0; i < 7; i++) {
        MBBlitSetHide(turbo_blits[idx][i], 1);
    }
}

static inline void clearPowerupsAbort(Player* p) {
    s32 i;

    for (i = 0; i < 11; i++) {
        memset(&p->powerup[i], 0, 0x10);
    }
}

void inactivate_player(s32 num) {
    Player* p = &players[num];
    f32 mtx[16];

#ifdef PLATFORM_PC
    net_combo_break(num);   /* a partner would go on hanging on this hero's hand */
#endif
    p->intower = 0;
    p->state = 0;
    p->motion_state = 0;
    p->motion_state_save = 0;
    controls_remove_active_player(num);
    p->respawn_timer = 0xB4;
    if (p->node != 0) {
        del_target(p->mat);
        if (seethru_atree[num].root != NULL) {
            AtreeDelete(&seethru_atree[num]);
        }
        MBTreeSetFlags((void *)((sptr *)seethru_frame)[num], 1, 0);
        if (seethru_chest[num] != NULL && seethru_chest[num]->objgrp.node != NULL) {
            MBNodeSetParent(seethru_chest[num]->objgrp.node, (mbnode *)seethru_parent[num]);
            MBTreeSetAlpha(seethru_chest[num]->objgrp.node, 0, 1);
            CopyMat3(seethru_node[num]->mat[0], seethru_chest[num]->objgrp.node->mat[0]);
            seethru_chest[num]->objgrp.node->mat[3][0] = seethru_node[num]->mat[3][0];
            seethru_chest[num]->objgrp.node->mat[3][1] = seethru_node[num]->mat[3][1];
            seethru_chest[num]->objgrp.node->mat[3][2] = seethru_node[num]->mat[3][2];
        }
        seethru_chest[num] = NULL;
        clearPlayerGotItsAbort(num);
        if (p->keys > 0 && CurWorld != 13) {
            CopyMat4(unitmat, mtx);
            copyVec3Abort(&mtx[12], PlayerStartPos);
            CopyMat4(p->mat, mtx);
            if (BossType < 0) {
                Item *fx = AddItem(1, 2, (char *)(p->keys == 1 ? "KEY" : "KEYRING"), mtx);

                if (fx != NULL) {
                    fx->data.powerup.value = p->keys;
                }
            }
        }
        p->keys = 0;
        remove_player_geo(num);
        kill_death_sound();
        clearPowerupsAbort(p);
        p->npowerups = 0;
        p->flags = 0;
    }
    if (game_mode & 0x4000) {
        setup_player_display(num);
        hide_power_meter(num);
    }
    clear_player(num, 1);
}


void GetPlayerColPos(s32 idx, f32 *pos) {
    pos[0] = players[idx].effectpos[0];
    pos[1] = players[idx].effectpos[1];
    pos[2] = players[idx].effectpos[2];
}

void GetPlayerPos(s32 idx, f32 *pos) {
    pos[0] = players[idx].pos[0];
    pos[1] = players[idx].pos[1];
    pos[2] = players[idx].pos[2];
}


/* Xbox PLAYER.OBJ clearDebugNode (0x40, no GC symbol; PDB `void (struct player *pp)`). */
static inline void clearDebugNode(Player *pp) {
    if (pp->hand_node != NULL) {
        MBPsysSetDebugNode((uptr)pp->hand_node, 1);
    }
    if (pp->lhand != NULL) {
        MBPsysSetDebugNode((uptr)pp->lhand, 1);
    }
    if (pp->weapon_node != NULL) {
        MBPsysSetDebugNode((uptr)pp->weapon_node, 1);
    }
}

void remove_player_geo(s32 num) {
    Player *p = &players[num];

    clearDebugNode(p);
    if (p->texmod_id >= 0) {
        DelSpecialTexmod(p->texmod_id);
    }
    if (p->weaphold_node != NULL) {
        MBRemoveNode(p->weaphold_node, 0);
        p->weaphold_node = NULL;
    }
    if (p->familiar.root != NULL) {
        AtreeDelete(&p->familiar);
    }
    if (p->special_anim.root != NULL) {
        AtreeDelete(&p->special_anim);
    }
    if (p->weaphold_tree.root != NULL) {
        AtreeDelete(&p->weaphold_tree);
    }
    if (p->shield_object != NULL) {
        MBRemoveNode(p->shield_object, 0);
        p->shield_object = NULL;
    }
    if (p->pup_object != NULL) {
        MBRemoveNode(p->pup_object, 0);
        p->pup_object = NULL;
    }
    if (p->wand_object != NULL) {
        MBRemoveNode(p->wand_object, 0);
        p->wand_object = NULL;
    }
    if (p->cloak != NULL) {
        MBRemoveNode(p->cloak, 0);
        p->cloak = NULL;
    }
    if (p->marker_object != NULL) {
        MBRemoveNode(p->marker_object, 0);
        p->marker_object = NULL;
    }
    if (p->gem_object != NULL) {
        MBRemoveNode(p->gem_object, 0);
        p->gem_object = NULL;
    }
    if (p->mikey_obj_atree.root != NULL) {
        AtreeDelete(&p->mikey_obj_atree);
    }
    p->mikey_dropped_flag = 0;
    if (p->mikey_obj_atree.root != NULL) {
        AtreeDelete(&p->mikey_obj_atree);
    }
    if (p->mikey_objgrp.node != NULL) {
        MBRemoveNode(p->mikey_objgrp.node, 1);
        p->mikey_objgrp.node = NULL;
    }
    if (p->mikey_objgrp.node != NULL && p->mikey_objgrp.node->child != NULL) {
        Errorf("mikey_objgrp OBJ NODE HAS KIDS AFTER ATREEDELETE");
    }
    if (p->node != NULL && p->node->child != NULL) {
        while (p->node->child->next != NULL) {
            MBNodeSetParent(p->node->child->next, p->node->parent);
        }
    }
    SfxDeleteParented(p->node, 1, num);
    AtreeDelete(&p->atree);
    if (p->node != NULL) {
        if (p->node != NULL && p->node->child != NULL) {
            Errorf("PLAYER OBJ NODE HAS KIDS AFTER ATREEDELETE");
        }
        MBRemoveNode(p->node, 1);
        p->node = NULL;
    }
    MBRemoveNode(p->shadow, 0);
    p->shadow = NULL;
    ClearPlyrData(num);
}


static inline void setPlayerCharacter(Player *p, s32 type) {
    p->character = type;
    p->char_type = type;
    if (p->char_type >= 8) {
        p->char_type -= 8;
    }
}

/* PS2/Xbox replace_player_geo(num) (PDB parameter num); PS2 change_player
 * calls it in the play and player-select modes. */
static inline void replace_player_geo(s32 num) {
    Player *p = (players + num);

    if (p->node != NULL) {
        remove_player_geo(num);
        load_player_geo(num);
    }
}

void change_player(s32 num, s32 alttype) {
    Player *p = (players + num);

    player_store_in_save(p);
    if (alttype == 0x10) {
        alttype = 2;
        p->hidden_code = player_sumner_desc;
    } else {
        p->hidden_code = NULL;
    }
    setPlayerCharacter(p, alttype);
    LoadPlyrData(num, alttype, 0);
    player_get_from_save(p, alttype);
    if (game_mode == 0x4010 || game_mode == 0x400B) {
        replace_player_geo(num);
    }
}


void new_player(s32 num) {
    Player *p = (players + num);

    clear_player(num, 1);
    p->state = 2;
    p->motion_state = 0;
    p->save.saved = -1;
    p->sel_file_cursor = -1;
#ifdef PLATFORM_PC
    {
        void pc_hero_file_forget(s32 pidx);
        pc_hero_file_forget(num);
    }
#endif
    reset_sel_menu(num);
}


static inline void clearPlayerPowerups(Player *p) {
    s32 i;

    for (i = 0; i < 11; i++) {
        memset(&p->powerup[i], 0, sizeof(PlayerPowerup));
    }
}

static inline s32 def_char_type(s32 num) {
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

static inline void clearAttAdds(Player *p, s32 i, f32 v) {
    p->save.atts[i].fight_add = v;
    p->save.atts[i].armor_add = v;
    p->save.atts[i].magic_add = v;
    p->save.atts[i].speed_add = v;
}

static inline void resetClassAtts(Player *p) {
    s32 i;
    s32 id;
    s32 type;

    id = p->index;
    type = p->character;
    for (i = 0; i < 16; i++) {
        LoadPlyrData(id, i, 0);
        clearAttAdds(p, i, 0.0f);
    }
    PlayerUpdateAtts(p, type, 0);
}

void clear_player(s32 num, s32 clearsave) {
    Player *p = &players[num];
    s32 i;

    p->numpotions = 0;
    for (i = 0; i < 9; i++) {
        p->potion_type[i] = i & 3;
    }
    if (DemoMode != 0) {
        p->gold = 0x9C4;
    } else {
        p->gold = 0;
    }
    p->health = 500.0f;
    p->shards = 0;
    p->runes = 0;
    p->sel_card_chan = 0;
    p->sel_card_slot = 0;
    p->sel_save_file = 0;
    p->sel_file_cursor = -1;
    p->hidden_code = NULL;
    clearPlayerPowerups(p);
#ifdef PLATFORM_PC
    memset(p->powerup_state, 0, sizeof p->powerup_state);   /* the last hero's: what they had on is not on for the next */
#endif
    p->npowerups = 0;
    p->flags = 0;
    p->level = 1;
    p->exp = 0;
    p->char_type = def_char_type(i);
    p->character = p->char_type;
    p->keys = 0;
    p->power_target = 0.0f;
    p->power_level = 0.0f;
    p->world_name_len = 0;
    p->intower = 0;
    if (clearsave != 0) {
        memset(&p->save, 0, sizeof(PlayerSave));
        memset(&p->save_backup, 0, sizeof(PlayerSave));
        p->state = 0;
        p->motion_state = 0;
        p->motion_state_save = 0;
    }
    resetClassAtts(p);
}


s32 activate_player(s32 ii) {
    Player *p = &players[ii];
    s32 i;

    p->state = 1;
    p->exit_dest = other_players_next_level(ii);
    del_player_blits(ii);
    LoadPlyrData(ii, players[ii].character, 1);
    if (game_mode != 0x4010) {
        return 1;
    }
    load_player_geo(ii);
#ifdef PLATFORM_PC
    p->prev_state = 0;   /* the new model is hidden until do_players sees the state change; after a menu screen it was still 1
                            from before, and the hero stayed invisible */
#endif
    if (start_of_stage == 0) {
        PlayerAddPowerup(p, 9, 4, 0.0f, 5.0f);
    }
    for (i = 0; i < NumEnemies; i++) {
        enemies[i].skip_itemcol = 0;
    }
    if (end_of_stage != 0 || ExitState >= 10 || game_mode == 0x4016) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            s32 state = players[i].state;
            if (end_of_stage != 0 || state == 5) {
                if (state == 4 || state == 5) {
                    p->exit_dest = players[i].exit_dest;
                }
                p->state = 5;
            }
        }
    }
    if (ExitState < 10 && game_mode != 0x400B && game_mode != 0x400D) {
        add_target(p->mat);
    } else {
        MBTreeSetFlags(players[ii].node, 2, 0);
    }
    PlayerControl[ii].edges &= ~0x40000;
    return 1;
}


/* load_player_geo's reset of the live gameplay fields (inline; its only caller). */
static inline void ResetPlayerState(s32 i, Player* p) {
    s32 j;
    sptr zero;
    struct {
        f32 pad[1];
        f32 matrix[16];
        f32 pad2[2];
    } scratch;

    zero = 0;
    p->node = NULL;
    p->objgrp_flags = zero;
    load_player(i, p);
    p->weap_trail_max = 0;
    p->weap_trail_flag = 0;
    for (j = 0; j < 8; j++) {
        p->weap_trail_node[j] = (mbnode *)zero;
    }
    p->action = 0;
    p->daction = 0;
    p->pmotion = 0;
    p->powsub = 0.0f;
    p->grab_partner = NULL;
    p->grab_pending = NULL;
    p->anchor_pos[0] = 0.0f;
    p->anchor_pos[1] = PlayerData[i]->attny;
    p->anchor_pos[2] = 0.0f;
    p->anchor_fwd[0] = 0.0f;
    p->anchor_fwd[1] = PlayerData[i]->coly;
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
    p->scrnHX = 256.0f;
    p->scrnHY = 192.0f;
    p->skinfx.nframes = 0.0f;
    p->skinfx_on = 0;
    p->col_radius = PlayerData[i]->width;
    p->col_height = PlayerData[i]->height * 0.5;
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
        if (p->powerup[j].type == 9 && (p->powerup[j].specialflags & 8)) {
            p->powerup[j].timeleft = 0.0f;
        }
    }
    p->floor_wobj = NULL;
    if ((Options.skip & 1) == 0 || game_mode != MG_PLAYER_SELECT) {
        setup_player_display(i);
    }
    if (WorldHeader != 0) {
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
            UpdateObjOffsets((OBJGRP*)p->mat, p->anchor_fwd, p->anchor_pos);
        }
        p->shadow->mat[3][0] = p->node->mat[3][0];
        p->shadow->mat[3][1] = p->node->mat[3][1];
        p->shadow->mat[3][2] = p->node->mat[3][2];
    }
}

/*
 * Xbox load_player_geo. In demo mode outside the tower the player takes the
 * level's plevel; then ResetPlayerState loads the geo and resets the live
 * gameplay fields.
 */
void load_player_geo(s32 num) {
    Player* cp;
    Player* p;

    p = P(num);
    cp = P(num);
    if (DemoMode != 0 && CurWorld != 0xD) {
        /* demo mode: use the level's plevel; WelcomeFlag |= 2 marks a change */
        if ((f32)p->level != level_data->plevel) {
            WelcomeFlag |= 2;
        }
        SetPlayerLevel(cp, level_data->plevel);
    }
    ResetPlayerState(num, p);
}


#ifdef PLATFORM_PC
/* autosave: each hero has a save file: the one it was loaded from or last saved to, or for a new hero the
   first free one (never another hero's); -1: none yet */
static s32 pc_hero_file[MAX_PLAYERS] = {-1, -1, -1, -1, -1, -1, -1, -1};
s32 pc_autosaving; /* message.c: no notice during an autosave (errors still ask) */
void host_log(const char* fmt, ...);
s32 pc_dir_count(void);
SavedFileInfo *pc_dir_entry(s32 i);
s32 pc_hero_file_free_for(s32 i, const char *name);
void pc_pad_hero_binds_load(int port, int file);   /* port/sdk/pad.c: each hero's own button mapping */
void pc_pad_hero_binds_save(int port, int file);
void pc_pad_hero_binds_clear(int port);
#endif

s32 PlayerLoadSaveFile(s32 pidx, s32 file) {
    Player *p = &players[pidx];
    s32 ret;
    s32 size = 0x1434;
    s32 i;
    p->sel_file_cursor = file;
    do {
        ret = saveLoad(p->sel_card_chan, p->sel_card_slot, p->sel_file_cursor, (SaveFileBlock *)&p->save, &size);
        if (ret == 0 && !memCardErrorPrompt("Game load failed !!")) {
            break;
        }
    } while (ret == 0);
    if (ret != 0 && check_prefs_loaded(p->sel_card_chan, p->sel_card_slot) != 0) {
        OptionsSetup();
    }
#ifdef PLATFORM_PC
    for (i = 0; i < 16; i++) {   /* saved while fallen (up to 1.0.0-beta3): without health the class would begin again at level 1 */
        if (p->save.atts[i].exp > 1 && p->save.atts[i].health <= 0.0f) {
            p->save.atts[i].health = 500.0f;
        }
    }
#endif
    player_get_from_save(p, -1);
#ifdef PLATFORM_PC
    if (ret != 0) {
        pc_hero_file[pidx] = file;
        pc_pad_hero_binds_load(pidx, file);
    }
#endif
    p->save.saved = 1;
    p->save_backup = p->save;
    for (i = 0; i < 0x100; i++) {
        p->save.help_disp[i] &= 0xF0;
    }
    change_player(pidx, p->character);
    return ret;
}

s32 PlayerWriteSaveFile(s32 pidx, s32 file) {
    Player *p;
    s32 ret;
#ifdef PLATFORM_PC
    double host_seconds(void);
    double t0;
#endif

    p = &players[pidx];
    p->sel_file_cursor = file;
#ifdef PLATFORM_PC
    t0 = host_seconds();
#endif
    player_store_in_save(p);
    do {
        ret = saveSave(p->sel_card_chan, p->sel_card_slot, p->sel_file_cursor, (SaveFileBlock *)&p->save, 0x1434);
#ifdef PLATFORM_PC
        if (ret == 0 && pc_autosaving) {
            break;   /* a note says so (pc_autosave_told); the game goes on */
        }
#endif
        if (ret == 0 && !memCardErrorPrompt("Game save failed !!")) {
            break;
        }
    } while (ret == 0);
    p->save.saved = 1;
#ifdef PLATFORM_PC
    if (ret != 0) {
        pc_hero_file[pidx] = file;
        pc_pad_hero_binds_save(pidx, file);   /* a new hero's mapping goes with its first save */
    }
    host_log("save: %.8s to file %d: %s, %.1f ms\n", p->save.name, (int)file, ret ? "ok" : "failed",
             (host_seconds() - t0) * 1000.0);
#endif
    return ret;
}

#ifdef PLATFORM_PC
/* a new hero (character select) has no file yet */
void pc_hero_file_forget(s32 pidx) {
    if (pidx >= 0 && pidx < MAX_PLAYERS) {
        pc_hero_file[pidx] = -1;
        pc_pad_hero_binds_clear(pidx);
    }
}

int pc_hero_file_of(int num) { return num >= 0 && num < MAX_PLAYERS ? pc_hero_file[num] : -1; }

/* the Controls page changed this hero's mapping: kept with its save file at once (a new hero's goes with its
   first save) */
void pc_hero_binds_changed(s32 pidx) {
    if (pidx >= 0 && pidx < MAX_PLAYERS && pc_hero_file[pidx] >= 0) {
        pc_pad_hero_binds_save(pidx, pc_hero_file[pidx]);
    }
}

/* the note about it, after every save (one for all heroes saved together) */
static s32 pc_save_note;           /* 1 "Autosaved", 2 it failed: to be shown as soon as there is a picture for it */
static double pc_save_note_until;
static void pc_autosave_told(s32 ok) {
    if (!ok || pc_save_note != 2) {
        pc_save_note = ok ? 1 : 2;
        pc_save_note_until = 0.0;
    }
}

/* A level saves nothing until it is completed. From its start until then no autosave writes (pc_level_open); when everybody fell
   or the level was given up, the heroes are again what they were before it, also without what an online match found in it. */
static s32 pc_fallen_kept[MAX_PLAYERS];         /* fell in a level the others completed: p->save has what they earned there */
static s32 pc_level_open;                       /* in a level, a secret one, or between a temple and the Skorne fight that belongs to it */
static s32 pc_level_failed;                     /* the last level was not completed; until the next one or the tower begins */
static PlayerSave pc_level_from[MAX_PLAYERS];   /* the heroes as the level began */
void net_level_began(void);                     /* net_game.c */
void net_level_failed(void);
s32 pc_in_level(void) { return pc_level_open; }
s32 pc_level_was_failed(void) { return pc_level_failed; }
static s32 pc_boss_second(void)   /* the Skorne fight: whoever falls in it goes back to before the temple, as in the original */
    { return (CurWorld == 5 || CurWorld == 6) && CurLevel == 1; }

/* a hero comes into a level that is already played (latejoin.c) */
void pc_level_enter(s32 pidx) { pc_level_from[pidx] = players[pidx].save_backup; }

/* autosave: called as the tower starts, right after PlayerSaveState stored the hero, and by the functions below; writes the hero's own file at once, with no prompts (gamemain.c) */
static void pc_autosave_now(s32 pidx) {
    Player *p = &players[pidx];
    s32 f = pc_hero_file[pidx], i, k, n;
    if (p->state == 0 || p->save.name[0] == 0 || DemoMode != 0 || pc_level_open || net_remote(pidx) || vmu_exists() < 1) {
        return;
    }
    if (((p->state == 8 || p->state == 0xB) && !pc_fallen_kept[pidx]) || p->health <= 0.0f) {
        return;   /* fallen: what they keep is only known in the tower, and a class saved without health begins again at level 1 */
    }
    if (get_vmu_directory(p->sel_card_chan, p->sel_card_slot) < 0) {   /* the list of files is only read when the load or save menu opens */
        host_log("autosave: player %d: the save list cannot be read\n", (int)pidx);
        return;
    }
    if (f >= 0 && !pc_hero_file_free_for(f, p->save.name)) {
        host_log("autosave: player %d: file %d holds another hero now, left alone\n", (int)pidx, (int)f);
        f = -1;
    }
    if (f < 0) {   /* a new hero: the first free file no other hero here uses (the list always ends with a free one) */
        n = pc_dir_count();
        for (i = 0; i < n + 1000 && f < 0; i++) {
            if (pc_dir_entry(i)->level >= 0 || !pc_hero_file_free_for(i, NULL)) {
                continue;
            }
            for (k = 0; k < MAX_PLAYERS; k++) {
                if (k != pidx && pc_hero_file[k] == i) {
                    break;
                }
            }
            if (k == MAX_PLAYERS) {
                f = i;
            }
        }
    }
    if (f < 0 || PlayerWriteSaveFile(pidx, f) == 0) {
        p->save.saved = 0;
        pc_autosave_told(0);
    } else {
        pc_autosave_told(1);
        p->sel_save_file = f;
        add_vmu_file(p->sel_card_chan, p->sel_card_slot, f, p->save.name, p->save.leveltot, p->character);
        host_log("autosave: player %d %.8s file %d level %d\n", (int)pidx, p->save.name, (int)f, (int)p->save.leveltot);
    }
}

void pc_autosave(s32 pidx) {
    pc_autosaving = 1;
    pc_autosave_now(pidx);
    pc_autosaving = 0;
}

/* saves as soon as something changes in the tower that a hero keeps (a gate opened, another class, a new hero). Every frame of
   the game (gamemain.c) */
static u32 pc_watch_sum[MAX_PLAYERS];
static u32 pc_watch_all[MAX_PLAYERS];   /* with gold, keys and potions, as last saved */
static u8 pc_watch_known[MAX_PLAYERS];
static double pc_watch_at[MAX_PLAYERS];
static u32 pc_watch_add(u32 sum, const void *data, s32 size) {
    const u8 *b = (const u8 *)data;
    while (size-- > 0) {
        sum = (sum ^ *b++) * 16777619u;
    }
    return sum;
}
static u32 pc_watch_hero(const Player *p, s32 all) {   /* all: also what only counts once the tower is left, or a potion thrown in it would save each time */
    const PlayerCharSave *c = &p->save.stuff[p->character];
    s32 now[8];
    u32 sum = 2166136261u;
    now[0] = p->character;   /* the hero as they stand, without health and running powerups */
    now[1] = p->class_id;
    now[2] = all ? p->gold : 0;
    now[3] = all ? p->keys : 0;
    now[4] = all ? p->numpotions : 0;
    now[5] = p->exp;
    now[6] = p->shards | c->shards;
    now[7] = p->runes | c->runes;
    sum = pc_watch_add(sum, now, sizeof(now));
    sum = pc_watch_add(sum, p->save.name, sizeof(p->save.name));
    sum = pc_watch_add(sum, &p->save.class_unlock, sizeof(p->save.class_unlock));
    sum = pc_watch_add(sum, c->crystals, sizeof(c->crystals));
    sum = pc_watch_add(sum, c->garg_items, sizeof(c->garg_items));
    sum = pc_watch_add(sum, &c->legend_items, sizeof(c->legend_items));
    return pc_watch_add(sum, p->save.waves[p->character], sizeof(p->save.waves[0]));
}
static s32 pc_watch_here(s32 pidx) {
    const Player *p = &players[pidx];
    return (p->state == 1 || p->state == 4 || p->state == 5) && !net_remote(pidx) &&
           p->save.name[0] != 0 && !(p->character == 2 && p->hidden_code == player_sumner_desc);
}
/* a level or the tower has just begun (gamemain.c; again: back from a secret level). The tower saves everybody, but not after a
   level that was not completed: their files are as they were, only a new hero has none yet */
void pc_autosave_stage(s32 again) {
    s32 i, was_failed = pc_level_failed;
    pc_level_open = CurWorld != 13;
    pc_level_failed = 0;
    memset(pc_fallen_kept, 0, sizeof(pc_fallen_kept));
    if (CurWorld != 13) {
        if (pc_save_note == 1) {
            pc_save_note = 0;   /* nothing is saved here */
        }
        if (!again && CurWorld != 12 && !pc_boss_second()) {
            for (i = 0; i < MAX_PLAYERS; i++) {
                pc_level_from[i] = players[i].save_backup;
            }
            net_level_began();
        }
        return;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (!was_failed || pc_hero_file[i] < 0) {
            pc_autosave(i);
        }
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        pc_watch_at[i] = 0.0;
        pc_watch_known[i] = pc_watch_here(i);
        if (pc_watch_known[i]) {
            pc_watch_sum[i] = pc_watch_hero(&players[i], 0);
            pc_watch_all[i] = pc_watch_hero(&players[i], 1);
        }
    }
}
void pc_autosave_watch(void) {
    double host_seconds(void);
    double now = host_seconds();
    s32 i;
    if (game_mode != MG_PLAY || CurWorld != 13 || DemoMode != 0 || start_of_stage != 0 || end_of_stage != 0 || optmenu_active != 0) {
        return;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        u32 sum;
        if (!pc_watch_here(i)) {
            if (players[i].state == 0 || players[i].state == 2 || players[i].state == 3) {   /* gone or picking a hero; else back in a moment */
                pc_watch_known[i] = 0;
                pc_watch_at[i] = 0.0;
            }
            continue;
        }
        sum = pc_watch_hero(&players[i], 0);
        if (!pc_watch_known[i] || sum != pc_watch_sum[i]) {
            pc_watch_at[i] = now + 1.0;   /* once it stays as it is */
        }
        pc_watch_known[i] = 1;
        pc_watch_sum[i] = sum;
        if (pc_watch_at[i] != 0.0 && now >= pc_watch_at[i]) {
            pc_watch_at[i] = 0.0;
            pc_autosave(i);
            pc_watch_all[i] = pc_watch_hero(&players[i], 1);
        }
    }
}
/* the tower is left: what changed in its last second */
void pc_autosave_tower_left(void) {
    s32 i;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (pc_watch_here(i) && pc_watch_known[i] && (pc_watch_at[i] != 0.0 || pc_watch_hero(&players[i], 1) != pc_watch_all[i])) {
            pc_autosave(i);
        }
    }
}

/* the shop is left: every hero here who is standing */
void pc_autosave_all(void) {
    s32 i;
    for (i = 0; i < MAX_PLAYERS; i++) {
        Player *p = &players[i];
        if ((p->state == 1 || p->state == 4 || p->state == 5) && !(p->character == 2 && p->hidden_code == player_sumner_desc)) {
            pc_autosave(i);
        }
    }
}

/* a hero who fell in a level the others completed keeps the gold, the experience and the finds of it (Quit Level and everybody
   falling: nothing). Health, items, keys and potions are the ones they came with, as the original gives back in the tower */
static void pc_fallen_keep(s32 pidx) {
    Player *p = &players[pidx];
    s32 c = p->character;
    PlayerCharSave *now = &p->save.stuff[c];
    const PlayerCharSave *was = &p->save_backup.stuff[c];
    if (p->state != 0xB || net_remote(pidx) || (c == 2 && p->hidden_code == player_sumner_desc)) {
        return;
    }
    now->gold = p->gold;
    now->shards |= p->shards;
    now->runes |= p->runes;
    now->potions = was->potions;
    now->keys = was->keys;
    now->npowerups = was->npowerups;
    memcpy(now->powerups, was->powerups, sizeof(now->powerups));
    memcpy(now->powerup_states, was->powerup_states, sizeof(now->powerup_states));
    p->save.atts[c].exp = p->exp;
    p->save.atts[c].health = p->save_backup.atts[c].health;
    p->save.last_alttype = c;
    p->save.last_color = p->class_id;
    player_get_from_save(p, -1);
    pc_fallen_kept[pidx] = 1;
    pc_autosave(pidx);
    p->health = 0.0f;   /* still fallen, until the tower or the next level */
    host_log("autosave: fallen player %d keeps the level: gold %d exp %d\n", (int)pidx, (int)p->gold, (int)p->exp);
}
/* the tower: 1 if they are back with what they earned, 0: as the original, with what they had before the level */
s32 pc_fallen_back(s32 pidx) {
    if (!pc_fallen_kept[pidx]) {
        return 0;
    }
    player_get_from_save(&players[pidx], -1);
    return 1;
}

/* a level is completed (before its results, movie and shop) */
void pc_autosave_level(void) {
    s32 i;
    pc_level_open = 0;
    pc_autosave_all();
    for (i = 0; i < MAX_PLAYERS; i++) {
        pc_fallen_keep(i);
    }
}

/* everybody fell, or the level was given up: nothing of it is kept. The game itself goes back to save_backup in the tower; that has
   what an online match found, for whoever falls in a level the others complete */
void pc_level_given_up(void) {
    s32 i;
    pc_level_open = 0;
    pc_level_failed = 1;
    for (i = 0; i < MAX_PLAYERS; i++) {
        Player *p = &players[i];
        const PlayerCharSave *was = &pc_level_from[i].stuff[p->character];
        PlayerCharSave *b = &p->save_backup.stuff[p->character];
        if (p->state == 0 || net_remote(i) || (p->character == 2 && p->hidden_code == player_sumner_desc)) {
            continue;
        }
        memcpy(b->crystals, was->crystals, sizeof(b->crystals));
        memcpy(b->garg_items, was->garg_items, sizeof(b->garg_items));
        b->shards = was->shards;
        b->runes = was->runes;
        b->legend_items = was->legend_items;
        memcpy(p->save_backup.waves[p->character], pc_level_from[i].waves[p->character], sizeof(p->save_backup.waves[0]));
        p->save = p->save_backup;
        p->shards = b->shards;
        p->runes = b->runes;
        if (p->state != 0xB) {
            PlayerRestoreState(i);   /* still standing: called away by an online host */
        }
    }
    net_level_failed();
    host_log("autosave: the level was not completed, nothing of it is kept\n");
}

/* gamemain.c, every frame of the game: the note, from the first moment there is a picture to show it on */
void pc_autosave_draw(void) {
    double host_seconds(void);
    float gfx_panel_scale(void);
    static double before;
    double now = host_seconds(), gone = now - before;
    s32 y = 290 - (s32)(64.0f * (gfx_panel_scale() > 1.0f ? gfx_panel_scale() - 1.0f : 0.0f));   /* over the status panels, which UI Scale makes taller */
    before = now;
    if (pc_cutscene()) {   /* it waits, and keeps the time it has left */
        if (pc_save_note_until != 0.0) {
            pc_save_note_until += gone;
        }
        return;
    }
    if (pc_save_note == 0 || !(game_mode == MG_PLAY || game_mode == MG_OVER || (game_mode == MG_SHOP && shop_did_setup))) {
        return;
    }
    if (pc_save_note_until == 0.0) {
        pc_save_note_until = now + (pc_save_note == 2 ? 8.0 : 3.5);
        host_log("autosave: note %d\n", (int)pc_save_note);
    } else if (now > pc_save_note_until) {
        pc_save_note = 0;
        return;
    }
    pc_draw_prompt(0.6f, (game_mode == MG_PLAY ? y : 290) - 6, 18, 0, pc_save_note == 2 ? "Could not save. Is the disk full?" : "Autosaved");
}
#endif

void PlayersRestoreHealth(void) {
    s32 type;
    Player *p;
    s32 i;

    p = (Player *)((u8 *)players);
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (p->state == 8) {
            p->state = 1;
        }
        type = p->character;
        if (type == 2 && (uptr)p->hidden_code == (*(uptr *)&player_sumner_desc)) {
            p->health = player_max_healthCopy(p);
        } else {
            p->health = p->save.atts[type].health;
        }
        p++;
    }
}


void PlayerRestoreState(s32 pidx) {
    Player *p = (players + pidx);
    f32 f;

    if (p->character == 2 && p->hidden_code == player_sumner_desc) {
        f = 100.0 * (p->level - 1) + 500.0;
        if (f > 9999.0f) {
            f = 9999.0f;
        }
        p->health = f;
        return;
    }
    p->save = p->save_backup;
    player_get_from_save(p, -1);
}


void PlayerSaveState(s32 pidx, s32 savebackup) {
    Player *p = (players + pidx);

    if (p->character == 2 && p->hidden_code == player_sumner_desc) {
        return;
    }
    player_store_in_save(p);
    if (savebackup != 0 && !(CurWorld == 5 && CurLevel == 1) && !(CurWorld == 6 && CurLevel == 1)) {
        p->save_backup = p->save;
    }
    p->save.saved = 0;
}

static inline s32 ExpToLevelCopy(s32 xp) {
    s32 lvl;

    for (lvl = 99; lvl > 0; lvl--) {
        if (xp >= LevelToExp(lvl)) {
            return lvl;
        }
    }
    return 1;
}

static inline f32 player_max_healthCopy2(Player *pp) {
    s32 n = pp->level - 1;
    f32 f;

    f = 100.0 * n + 500.0;
    if (f > 9999.0f) {
        f = 9999.0f;
    }
    return f;
}

/* PS2/Xbox load_player_atts(pp) (no GC symbol). */
static inline void load_player_atts(Player *pp) {
    s32 cls = pp->character;

    check_player_atts(pp);
    pp->exp = pp->save.atts[cls].exp;
    pp->level = ExpToLevelCopy(pp->exp);
    pp->health = pp->save.atts[cls].health;
}

static inline void setupSumnerMaxStats(Player *p) {
    s32 i;
    f32 f;

    p->save_backup = p->save;
    p->class_id = 0;
    f = 999.0f;
    p->att_fight = f;
    p->att_armor = f;
    p->att_magic = f;
    p->att_speed = f;
    check_player_atts(p);
    p->level = 99;
    p->exp = 0x54218;
    p->health = player_max_healthCopy2(p);
    p->gold = 5000;
    p->numpotions = 9;
    p->keys = 9;
    p->shards = 0x7FE;
    p->runes = 0x1FFF;
    for (i = 0; i < 11; i++) {
        memset(&p->powerup[i], 0, 0x10);
    }
    p->npowerups = 0;
    p->flags = 0;
}

void player_get_from_save(Player *pp, s32 alttype) {
    s32 idx;

    idx = pp->index;
    if (pp->character == 2 && pp->hidden_code == player_sumner_desc) {
        setupSumnerMaxStats(pp);
        return;
    }
    if (alttype < 0) {
        alttype = pp->save.last_alttype;
    }
    pp->character = alttype;
    pp->class_id = pp->save.last_color;
#ifdef PLATFORM_PC
    if (pp->class_id < 0 || pp->class_id >= NUM_COLORS) {
        pp->class_id = 0;   /* a hero file from a later version, or a broken one */
    }
#endif
    load_player_atts(pp);
    pp->gold = pp->save.stuff[alttype].gold;
    pp->numpotions = pp->save.stuff[alttype].potions;
    pp->keys = pp->save.stuff[alttype].keys;
    pp->shards = pp->save.stuff[alttype].shards;
    pp->runes = pp->save.stuff[alttype].runes;
    if (0.0f == pp->save.atts[alttype].health) {
        clear_player(pp->index, 0);
    }
    pp->character = alttype;
    pp->char_type = alttype;
    if (pp->char_type >= 8) {
        pp->char_type -= 8;
    }
    PlayerUpdateAtts(pp, alttype, 0);
    memcpy(pp->powerup, pp->save.stuff[alttype].powerups, 0xB0);
    pp->npowerups = pp->save.stuff[alttype].npowerups;
    pp->atts_damagetype = 0;
    pp->shield_flags = 0;
    pp->flags = 0;
    PlayerControl[idx].scheme = pp->save.control_scheme;
    PlayerControl[idx].rumble = pp->save.control_rumble;
    PlayerControl[idx].autoattack = pp->save.control_autoattack;
    PlayerControl[idx].autoaim = pp->save.control_autoaim;
}


static inline s32 LevelToExpCopy2(s32 level) {
    s32 exp;

    if (level <= 60) {
        exp = (level - 1) * (level * 30 + 1000);
    } else {
        exp = 165200;
        exp += (level - 60) * 4600;
    }
    return exp;
}

static inline s32 ExpToLevelCopy2(s32 exp) {
    s32 level;

    for (level = 99; level > 0; level--) {
        if (exp >= LevelToExpCopy2(level)) {
            return level;
        }
    }
    return 1;
}

void player_store_in_save(Player *pp) {
    s32 type = pp->character;
    s32 leveltot = 0;
    s32 idx = pp->index;
    s32 i;
    s32 cur;

    if (type == 2 && pp->hidden_code == player_sumner_desc) {
        pp->save = pp->save_backup;
        pp->hidden_code = NULL;
        player_get_from_save(pp, -1);
        pp->hidden_code = player_sumner_desc;
    }

    cur = pp->character;
    pp->save.atts[cur].exp = pp->exp;
    pp->save.atts[cur].health = pp->health;
    pp->save.stuff[type].gold = pp->gold;
    pp->save.stuff[type].potions = pp->numpotions;
    pp->save.stuff[type].keys = pp->keys;
    pp->save.stuff[type].shards |= pp->shards;
    pp->save.stuff[type].runes |= pp->runes;
    pp->save.last_alttype = pp->character;
    pp->save.last_color = pp->class_id;

    for (i = 0; i < 16; i++) {
        leveltot += ExpToLevelCopy2(pp->save.atts[i].exp);
    }
    pp->save.leveltot = leveltot;

    memcpy(pp->save.stuff[type].powerups, pp->powerup, 0xB0);
    pp->save.stuff[type].npowerups = pp->npowerups;
    pp->save.control_scheme = PlayerControl[idx].scheme;
    pp->save.control_rumble = PlayerControl[idx].rumble;
    pp->save.control_autoattack = PlayerControl[idx].autoattack;
    pp->save.control_autoaim = PlayerControl[idx].autoaim;

    if (pp->character == 2 && pp->hidden_code == player_sumner_desc) {
        player_get_from_save(pp, -1);
    }
}


void player_save_controls(s32 idx) {
    Player *p = ((Player *)players + (idx));
    p->save.control_scheme = PlayerControl[idx].scheme;
    p->save.control_rumble = PlayerControl[idx].rumble;
    p->save.control_autoattack = PlayerControl[idx].autoattack;
    p->save.control_autoaim = PlayerControl[idx].autoaim;
    p->save_backup.control_scheme = PlayerControl[idx].scheme;
    p->save_backup.control_rumble = PlayerControl[idx].rumble;
    p->save_backup.control_autoattack = PlayerControl[idx].autoattack;
    p->save_backup.control_autoaim = PlayerControl[idx].autoaim;
}

typedef struct StatRange {
    f32 min;
    f32 max;
} StatRange;


static inline f32 statFromRange(StatRange *r, f32 t) {
    f32 v = 0.001 * t * (r->max - r->min) + r->min;
    return v;
}

void check_player_atts(Player *pp) {
    s32 type;

    LoadPlyrData(pp->index, pp->character, 0);
    type = pp->character;
    if (type != 2 || pp->hidden_code != player_sumner_desc) {
        PlayerUpdateAtts(pp, type, 0);
    }
    pp->stat_damage = statFromRange(((StatRange *)&(*(StatRange *)&fight_range)), pp->att_fight);
    pp->stat_armor = statFromRange(((StatRange *)&(*(StatRange *)&armor_range)), pp->att_armor);
    pp->magic_power = statFromRange(((StatRange *)&(*(StatRange *)&magic_range)), pp->att_magic);
    pp->light_range = statFromRange(((StatRange *)&(*(StatRange *)&speed_range)), pp->att_speed);
    if (pp->char_type == 2 || pp->char_type == 6) {
        pp->stat_missile_dmg = statFromRange(((StatRange *)&(*(StatRange *)&missiledmg_range)), pp->att_magic);
        pp->stat_missile_spd = statFromRange(((StatRange *)&(*(StatRange *)&missilespd_range)), pp->att_magic);
    } else {
        pp->stat_missile_dmg = statFromRange(((StatRange *)&(*(StatRange *)&missiledmg_range)), pp->att_fight);
        pp->stat_missile_spd = statFromRange(((StatRange *)&(*(StatRange *)&missilespd_range)), pp->att_fight);
    }
}

void set_player_default_atts(s32 *pp) {
    s32 i;
    s32 p0;
    s32 alttype;
    f32 zero;
    f32 *e;

    zero = 0.0f;
    p0 = pp[0];
    alttype = pp[3];
    for (i = 0; i < 16; i++) {
        LoadPlyrData(p0, i, 0);
        e = (f32 *)((u8 *)pp + i * 0x18);
#ifdef PC_PTR8
        e = (f32 *)((u8 *)e + (offsetof(Player, save.atts) - 0xa98));
#endif
        e[0xa98 / 4] = zero;
        e[0xa9c / 4] = zero;
        e[0xaa0 / 4] = zero;
        e[0xaa4 / 4] = zero;
    }
    PlayerUpdateAtts((void *)pp, alttype, 0);
}

/* Xbox PLAYER.OBJ SetDebugNode (0x36, no GC symbol; PDB `void (struct player *pp)`). */
static inline void SetDebugNode(Player *pp) {
    if (pp->hand_node != 0) {
        MBPsysSetDebugNode((uptr)pp->hand_node, 0);
    } else if (pp->lhand != 0) {
        MBPsysSetDebugNode((uptr)pp->lhand, 0);
    } else if (pp->weapon_node != 0) {
        MBPsysSetDebugNode((uptr)pp->weapon_node, 0);
    }
}

void load_player(s32 num, Player *pp)
{
  s32 color;
  char *s;
  sptr *p;  s32 idx;
  s32 b;
  char colordesc[0x10];
  Player *player;
  u8 pad[0xC];
  if (pp->node != NULL)
  {
    FatalErrorC("PLAYER OBJ NODE EXISTS BEFORE LOAD_PLAYER", 0x800000);
  }
  if (codes_enabled > 0)
  {
    set_hidden_player(pp);
  }
  if (pp->hidden_code != NULL)
  {
    pp->geo_handle = load_player_model(num, (s32 *)pp, num, (sptr)pp->hidden_code);
  }
  else
    if ((((pp->character != PlayerModelData[num].cur_class) || (pp->class_id != PlayerModelData[num].cur_pad)) || (PlayerModelData[num].cur_override != 0)) || ((pp->level / 10) != PlayerModelData[num].cur_tier))
  {
    pp->geo_handle = load_player_model(num, (s32 *)pp, -1, 0);
  }
  else
  {
    pp->geo_handle = (s32)PlayerModelData[num].arena;
  }
  color = pp->class_id;
  LoadPlyrData(num, pp->character, 0);
  if (weapon_anim != 0)
  {
    InitPlayerMissiles(pp);
  }
  b = pp->character;
  if (pp->hidden_code != NULL)
  {
    strcpy(colordesc, pp->hidden_code);
    for (s = colordesc; (*s) != 0; s++)
    {
      *s = (s8) toupper(*s);
    }

  }
  else
  {
    strcpy(colordesc, player_color_uc[color]);
  }
  sprintf(tbuf, "%s_%s", player_desc_uc[b], colordesc);
  strncpy(pp->prefix, tbuf, 8);
  pp->node = MBNewNode(PlayerRootNode, unitmat, 1);
  pp->objgrp_flags = 0;
  player = pp;
  player->atree.root = AtreeListInit((u8 *)PlayerModelData[num].model_buf, player_desc_uc[player->char_type], &player->atree, tbuf, 0x800);
  if (pp->atree.root == NULL)
  {
    FatalErrorf("Player Atree %s not found", player_desc_uc[player->char_type]);
  }
  MBNodeSetParent(pp->atree.root->node, player->node);
  InitActions(&player->atree, (ACTIONANIM *)player->actionlist, PActionDesc);
  if ((((game_mode != 0x4012) && (game_mode != 0x400d)) && (game_mode != 0x400f)) && (game_mode != 0x4016))
  {
    LoadPlyrData(num, player->character, 1);
  }
  player->dmgdbgnode = 0;
  sprintf(tbuf, "%s%s", player->prefix, player_rhand[b]);
  idx = MBOX_FindObject_Sub(tbuf, pp->geo_handle, player->geo_handle, 1);
  p = (sptr *)AtreeFindMbidxNode(player->atree.root, idx);
  if (p != 0)
  {
    player->hand_node = (void *)*p;
  }
  else
  {
    pp->hand_node = NULL;
  }
  sprintf(tbuf, "%s%s", pp->prefix, player_lhand[b]);
  p = (sptr *)AtreeFindMbidxNode(pp->atree.root, MBOX_FindObject_Sub(tbuf, player->geo_handle, pp->geo_handle, 1));
  if (p != 0)
  {
    pp->lhand = (void *)*p;
  }
  else
  {
    player->lhand = NULL;
  }
  sprintf(tbuf, "%sCFGLOW", pp->prefix);
  idx = MBOX_FindObject_Sub(tbuf, pp->geo_handle, player->geo_handle, -1);
  p = (idx < 0) ? (0) : ((sptr *)AtreeFindMbidxNode(player->atree.root, idx));
  if (p)
  {
    player->glow = *p;
    MBTreeSetFlags((void *)*p, 0x800810, 0);
  }
  else
  {
    pp->glow = 0;
  }
  sprintf(tbuf, "%sHEAD", pp->prefix);
  p = (sptr *)AtreeFindMbidxNode(pp->atree.root, MBOX_FindObject_Sub(tbuf, player->geo_handle, player->geo_handle, 1));
  if (p != 0)
  {
    player->weapon_node = (void *)*p;
  }
  else
  {
    pp->weapon_node = NULL;
  }
  sprintf(tbuf, "%sDUMMY", player->prefix);
  p = (sptr *)AtreeFindMbidxNode(pp->atree.root, MBOX_FindObject_Sub(tbuf, pp->geo_handle, pp->geo_handle, 1));
  if (p != 0)
  {
    player->grab_node = (void *)*p;
  }
  else
  {
    player->grab_node = NULL;
  }
  if (weapon_anim != 0)
  {
    s32 v = pp->level;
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
    m = player->character;
    if (((player_multiple_models[m] != 0) || (m >= 8)) || (player->hidden_code != NULL))
    {
      sprintf(tbuf, "WEAP_HOLD");
    }
    else
    {
      sprintf(tbuf, "WEAP_%s_HD%d", player_color_uc[color], k + 1);
    }
    player->weaphold_node = MBNewObject(MBOX_FindObject_Sub(tbuf, pp->geo_handle, player->geo_handle, 1), 0, player->hand_node, 0x810);
    player->texmod_id = -1;
    if (pp->char_type == 7)
    {
      player->weaphold_node->flags |= 0x4000000;
      player->texmod_id = AddSpecialTexmod(player->geo_handle, "BOMB", (s32)PlayerModelData[num].sfx_arena, "BOMB00", 5, 1);
    }
  }
  player->shield_object = NULL;
  pp->pup_object = NULL;
  player->wand_object = NULL;
  player->familiar.root = NULL;
  pp->special_anim.root = NULL;
  player->weaphold_tree.root = NULL;
  pp->cloak = NULL;
  pp->death_effect = -1;
  pp->marker_object = NULL;
  pp->gem_object = NULL;
  player->health_vamp_flag = 0;
  player->mikey_dropped_flag = 0;
  pp->hand_of_death_flag = 0;
  pp->mikey_obj_atree.root = NULL;
  player->mikey_objgrp.node = NULL;
  pp->shadow = MBNewObject(MBOX_FindObject_Sub("SHADOWL1", player->geo_handle, pp->geo_handle, 1), unitmat, 0, 0x880);
  player->shadow->zmod = -0x24;
  player->ambientadd = 0.0f;
  SetDebugNode(pp);
  MBTreeSetFlags(pp->node, 2, 0);
  if (pp->shadow != 0)
  {
    if ((CurWorld == 0xc) && (CurLevel == 8))
    {
      MBTreeSetFlags(player->shadow, 2, 1);
    }
    else
    {
      MBTreeSetFlags(pp->shadow, 2, 0);
    }
  }
}

#pragma push


static inline BOOL UserYes(char *msg) {
    char *opts[2];
    opts[0] = (char *)opt_yes;
    opts[1] = (char *)opt_no;
    return saveMenuPrompt(msg, opts, 2) == 0 ? TRUE : FALSE;
}

/* needs #pragma opt_propagation off: without it set_hidden_player grows its frame from 176 to 184 bytes and schedules the li r7,-1 after the powerup_state store ; no pragma-free source found */
#pragma opt_propagation off
s32 set_hidden_player(Player *pp) {
    char *chc[1];
    u32 cheat_mask;
    s32 access_granted;
    s32 access_char;
    s32 i;
    s32 j;
    s16 m;

    cheat_mask = 0;
    access_granted = FALSE;
    access_char = -1;
    if (strncmp(pp->save.name, "DBRNKR", 6) == 0) {
        access_granted = TRUE;
        access_char = 16;
    }
    if ((strncmp(pp->save.name, "MNTHRX", 6) == 0 || strncmp(pp->save.name, "ARIENT", 6) == 0 ||
         strncmp(pp->save.name, "AAAAAA", 6) == 0) &&
        any_level(0x100000) && any_level(0x400000)) {
        chc[0] = opt_ok;
        if (UserYes("Access?")) {
            access_granted = TRUE;
        } else {
            access_granted = FALSE;
        }
        if (access_granted) {
            if (UserYes("Fly?")) {
                ((s32 *)&Options)[6] = 1;
            }
            if (UserYes("Unlimited?")) {
                ((s32 *)&Options)[1] = 3;
            }
            if (UserYes("NoDamage?")) {
                ((s32 *)&Options)[0] = 1;
            }
            if (UserYes("Shards?")) {
                pp->shards = 0xFFFF;
            }
            if (UserYes("Runes?")) {
                pp->runes = 0xFFFF;
            }
            if (UserYes("Cheats?")) {
                cheat_mask = -1;
            }
            if (UserYes("Select a character ?")) {
                while (!any(0x80000000)) {
                    if (any(0x40000000)) {
                        access_char++;
                        if (access_char >= 0 && access_char < 27U) {
                            saveMenuPrompt(Hidden[access_char].name, chc, 1);
                        }
                        if (access_char >= 27U) {
                            access_char = (u8)rand() % 27U;
                            saveMenuPrompt("Rand !!", chc, 1);
                            break;
                        }
                    }
                    ReadControls();
                    ControlsUpdate();
                }
            }
            if (UserYes("Worlds ?")) {
                for (i = 0; i < 16; i++) {
                    for (j = 0; j < 14; j++) {
                        pp->save.waves[pp->character][j] = 0xFF;
                    }
                    for (j = 0; j < 16; j++) {
                        pp->save.stuff[i].crystals[j] = -1;
                    }
                    m = -1;
                    pp->save.stuff[pp->character].legend_items = 0xFFFF;
                    for (j = 0; j < 3; j++) {
                        pp->save.stuff[pp->character].garg_items[j] = m & 0xFFFFFFFFFFFFFFFFu;
                    }
                }
            }
            saveMenuPrompt("Mike and Bob say,\nThank You for Playing!!", chc, 1);
        }
    }
    if (any_level(0x100000) && any_level(0x400000)) {
        if (strncmp(pp->save.name, "ADMBLY", 6) == 0) {
            access_granted = TRUE;
            access_char = (u8)rand() % 27U;
            cheat_mask = rand();
        }
        if (strncmp(pp->save.name, "ZANZI", 6) == 0) {
            access_granted = TRUE;
            access_char = 5;
            cheat_mask = rand();
        }
        if (strncmp(pp->save.name, "NICO", 6) == 0) {
            access_granted = TRUE;
            access_char = 1;
            cheat_mask = rand();
            if (UserYes("Fly?")) {
                ((s32 *)&Options)[6] = 1;
            }
            if (UserYes("Unlimited?")) {
                ((s32 *)&Options)[1] = 3;
            }
            if (UserYes("NoDamage?")) {
                ((s32 *)&Options)[0] = 1;
            }
            if (UserYes("Shards?")) {
                pp->shards = 0xFFFF;
            }
            if (UserYes("Runes?")) {
                pp->runes = 0xFFFF;
            }
            if (UserYes("Cheats?")) {
                cheat_mask = -1;
            }
            for (i = 0; i < 16; i++) {
                for (j = 0; j < 14; j++) {
                    pp->save.waves[pp->character][j] = 0xFF;
                }
                for (j = 0; j < 16; j++) {
                    pp->save.stuff[i].crystals[j] = -1;
                }
                for (j = 0; j < 3; j++) {
                    pp->save.stuff[pp->character].garg_items[j] = -1;
                }
                pp->save.stuff[pp->character].legend_items = 0xFFFF;
            }
        }
        if (strncmp(pp->save.name, "SAHARA", 6) == 0) {
            access_granted = TRUE;
            access_char = 23;
            cheat_mask = rand();
        }
    }
    if (pp->hidden_code != NULL) {
        if (pp->hidden_code == player_sumner_desc) {
            pp->char_type = 2;
            pp->character = 2;
            return 0;
        }
        return 1;
    }
    for (i = 0; i < 27U; i++) {
        if ((strncmp(pp->save.name, Hidden[i].name, 6) == 0 &&
             (Hidden[i].disable == 0 || codes_enabled > 1)) ||
            (access_granted && access_char == i)) {
            pp->class_id = Hidden[i].color;
            pp->character = Hidden[i].type;
            pp->hidden_code = Hidden[i].dir;
            return 1;
        }
    }
    for (i = 0; i < 27U; i++) {
        if (strncmp(pp->save.name, Cheats[i].name, 6) == 0 || (cheat_mask & (1 << i))) {
            switch (Cheats[i].type) {
            case 1:
                pp->gold = Cheats[i].add;
                break;
            case 2:
                pp->keys = Cheats[i].add;
                break;
            case 4:
                pp->numpotions = Cheats[i].add;
                break;
            case 3:
            default:
                PlayerAddPowerup(pp, Cheats[i].type, Cheats[i].flags, Cheats[i].add, (-1.0f));
                if (Cheats[i].type == 9) {
                    pp->flags |= Cheats[i].flags;
                }
                break;
            }
        }
    }
    return 0;
}
#pragma pop


static inline void initSlotTexMods(PlayerModelSlot *e) {
    InitTexMods((atreelist *)e->model_buf, (u32)e->arena);
    InitTexMods((atreelist *)e->anim_buf, (u32)e->arena);
    InitTexMods((atreelist *)e->sfx_buf, (u32)e->sfx_arena);
}
static inline s32 playerClassId(s32 i) {
    return players[i].class_id;
}
s32 load_player_model(s32 num, s32 *pp, s32 color, sptr hidden) {
    s32 model;
    s32 type;
    s32 idx;
    s32 v;
    s32 ret;
    type = playerClassId(num);
#ifdef PLATFORM_PC
    if (g_coop_test_class) players[num].character = players[num].char_type = (num + g_coop_test_class - 1) % 8;
#endif
    ret = load_player_model_sub(num, (Player *)pp, type, hidden, &PlayerModelData[num]);
    v = pp[3];
    idx = v;
    if (v >= 8) {
        idx -= 8;
    }
    if (type < 0 || type >= NUM_COLORS) {
        type = num;
    }
    sprintf(tbuf, "players/%s/sfx%s", player_desc[idx], player_color[type]);
    model = MBOX_LoadModelFixed(tbuf, PlayerModelData[num].sfx_max, 0, 0, (u32)PlayerModelData[num].sfx_arena);
#ifdef PLATFORM_PC
    recolor_model(model, type);
#endif
    PlayerModelData[num].sfx_arena = (void *)model;
    MLMReadFile(tbuf, "anim", PlayerModelData[num].sfx_buf_max, PlayerModelData[num].sfx_buf);
    PlayerModelData[num].sfx_remap = SetupAtreeList((atreelist *)PlayerModelData[num].sfx_buf, model, PlayerModelData[num].sfx_remap);
    initSlotTexMods(&PlayerModelData[num]);
    return ret;
}


static inline void loadAnimFile(char *buf, s32 n, char **res, s32 *anim, s32 h) {
    if (n > 0) {
        MLMReadFile(buf, "anim", n, *res);
    } else {
        *res = AllocFile(buf, "anim");
    }
    *anim = SetupAtreeList((atreelist *)*res, h, *anim);
}
s32 load_player_model_sub(s32 num, Player *pp, s32 color, uptr hidden, PlayerModelSlot *pinfo) {
    s32 h;
    s32 d;
    s32 basetype;
    s32 level;

    basetype = pp->character;
    level = pp->level / 10;
#ifdef PLATFORM_PC
    if (g_coop_test_level) level = g_coop_test_level / 10;
#endif
    color = players[num].class_id;
    d = basetype;
    if (basetype >= 8) {
        d -= 8;
    }
    if (hidden != 0) {
        sprintf(tbuf, "players/%s/%s", player_desc[basetype], hidden);
    } else if (player_multiple_models[basetype] != 0) {
        sprintf(tbuf, "players/%s/%s%d0", player_desc[basetype], player_color[color], level);
    } else {
        sprintf(tbuf, "players/%s/%s", player_desc[basetype], player_color[color]);
    }
    h = MBOX_LoadModelFixed(tbuf, pinfo->model_max, 0, 0, (u32)pinfo->arena);
#ifdef PLATFORM_PC
    if (hidden == 0) {
        recolor_model(h, color);
    }
#endif
    loadAnimFile(tbuf, pinfo->anim_max, &pinfo->anim_buf, &pinfo->anim_remap2, h);
    pinfo->arena = (void *)h;
    pinfo->cur_class = basetype;
    pinfo->cur_pad = color;
    pinfo->cur_tier = level;
    pinfo->cur_override = hidden;
    sprintf(tbuf, "players/%s/anim", player_desc[d]);
    loadAnimFile(tbuf, pinfo->model_buf_max, &pinfo->model_buf, &pinfo->anim_remap, h);
    return h;
}

#ifdef PLATFORM_PC
#include "../../../port/host/heroview.h"
/* how tall the hero of pc_hero_copy is, 0: not known */
f32 pc_hero_height(s32 num) {
    return PlayerData[num] != NULL ? PlayerData[num]->height : 0.0f;
}
/* port/host/heroview.c: the hero's armor (stat_armor, 0 to 5); before a level it is reckoned from the level and the class (PlayerUpdateAtts) */
f32 pc_hero_armor(s32 num) {
    Player *pp = &players[num];
    plyr_data *d = PlayerData[num];
    f32 v;
    if (pp->stat_armor > 0.0f || d == NULL) {
        return pp->stat_armor;
    }
    v = d->armor_min + (f32)((pp->level > 0 ? pp->level - 1 : 0) * 5);
    return statFromRange((StatRange *)&armor_range, v < d->armor_max ? v : d->armor_max);
}
/* port/host/heroview.c: the node of the hero's model with this name, without the hero's own part of it ("L_WRIST"); NULL: it has none */
struct mbnode *pc_hero_node(int num, struct atree *tree, const char *part) {
    PlayerModelSlot *slot = &PlayerModelData[num];
    s32 geo = (s32)slot->arena, i;
    sptr *found;
    char name[0x40];
    snprintf(name, 0x40, "%s_%s", player_desc_uc[slot->cur_class], slot->cur_override != 0 ? (char *)slot->cur_override : player_color_uc[slot->cur_pad]);
    for (i = 0; name[i] != 0; i++) {
        name[i] = (char)toupper(name[i]);
    }
    snprintf(name + (i < 8 ? i : 8), 0x20, "%s", part);   /* as Player.prefix, 8 letters */
    i = MBOX_FindObject_Sub(name, geo, geo, -1);
    found = i < 0 ? NULL : (sptr *)AtreeFindMbidxNode(tree->root, i);
    return found != NULL ? (struct mbnode *)*found : NULL;
}
/* port/host/heroview.c: this hero once more, by itself and not in the level: the hero that plays there, or, before one was picked (on
 * the title), the first one. Its model is the one in the player's slot, so a game that begins afterwards finds it loaded or loads its
 * own over it. The node everything hangs from, NULL when the model is not there; parts: the weapon in the hand and the
 * turbo's glow (hidden), NULL when the hero has none */
struct mbnode *pc_hero_copy(int num, struct atree *tree, HeroParts *parts) {
    Player *pp = &players[num];
    PlayerModelSlot *slot = &PlayerModelData[num];
    struct mbnode *top;
    sptr *hand;
    char color[0x10], name[0x20];
    s32 hero, geo, i, tier;
    parts->weapon = parts->glow = parts->hand = NULL;
    if (slot->arena == NULL || (pp->node == NULL && game_mode != MA_TITLESCREEN)) {
        return NULL;
    }
    if (slot->cur_class < 0) {
        load_player_model(num, (s32 *)pp, -1, 0);
    }
    hero = slot->cur_class;
    if (pp->node == NULL) {
        LoadPlyrData(num, hero, 0);   /* nothing when it is there already */
    }
    geo = (s32)slot->arena;
    snprintf(color, sizeof color, "%s", slot->cur_override != 0 ? (char *)slot->cur_override : player_color_uc[slot->cur_pad]);
    for (i = 0; color[i] != 0; i++) {
        color[i] = (char)toupper(color[i]);
    }
    snprintf(tbuf, 0x40, "%s_%s", player_desc_uc[hero], color);
    snprintf(name, 9, "%s", tbuf);   /* as Player.prefix */
    memset(tree, 0, sizeof *tree);
    tree->root = AtreeListInit((u8 *)slot->model_buf, player_desc_uc[hero % 8], tree, tbuf, 0x800);
    if (tree->root == NULL || tree->root->node == NULL) {
        return NULL;
    }
    top = MBNewNode(NULL, unitmat, 1);
    MBNodeSetParent(tree->root->node, top);
    snprintf(tbuf, 0x40, "%sCFGLOW", name);
    i = MBOX_FindObject_Sub(tbuf, geo, geo, -1);
    hand = i < 0 ? NULL : (sptr *)AtreeFindMbidxNode(tree->root, i);
    if (hand != NULL) {
        MBTreeSetFlags((void *)*hand, 0x800812, 0);   /* not lit */
        parts->glow = (struct mbnode *)*hand;
    }
    parts->hand = pc_hero_node(num, tree, player_lhand[hero]);
    snprintf(tbuf, 0x40, "%s%s", name, player_rhand[hero]);
    i = MBOX_FindObject_Sub(tbuf, geo, geo, -1);
    hand = i < 0 ? NULL : (sptr *)AtreeFindMbidxNode(tree->root, i);
    if (hand != NULL) {
        tier = slot->cur_tier >= 5 ? 2 : slot->cur_tier >= 1 ? 1 : 0;
        if (player_multiple_models[hero] != 0 || hero >= 8 || slot->cur_override != 0) {
            snprintf(tbuf, 0x40, "WEAP_HOLD");
        } else {
            snprintf(tbuf, 0x40, "WEAP_%s_HD%d", player_color_uc[slot->cur_pad], (int)tier + 1);
        }
        i = MBOX_FindObject_Sub(tbuf, geo, geo, -1);
        if (i >= 0) {
            parts->weapon = MBNewObject(i, 0, (void *)*hand, 0x810);
        }
    }
    return top;
}
#endif

void DoPlayerTexMods(s32 i) {
    if (PlayerModelData[i].cur_class >= 0) {
        DoTexMods((atreelist *)PlayerModelData[i].model_buf);
        DoTexMods((atreelist *)PlayerModelData[i].anim_buf);
        DoTexMods((atreelist *)PlayerModelData[i].sfx_buf);
    }
}

void SetupPlayerTexMods(s32 i) {
    if (PlayerModelData[i].cur_class >= 0) {
        InitTexMods((atreelist *)PlayerModelData[i].model_buf, (u32)PlayerModelData[i].arena);
        InitTexMods((atreelist *)PlayerModelData[i].anim_buf, (u32)PlayerModelData[i].arena);
        InitTexMods((atreelist *)PlayerModelData[i].sfx_buf, (u32)PlayerModelData[i].sfx_arena);
    }
}


static inline void ClearGotIt(void) {
    GotIt *p = ((GotIt *)got_it);
    s32 i;

    for (i = 0; i < GOT_ITS; i++, p++) {
        p->state = 0;
        if (p->blit2 != NULL) {
            MBRemoveBlit(p->blit2);
            p->blit2 = NULL;
        }
        if (p->blit1 != NULL) {
            MBRemoveBlit(p->blit1);
            p->blit1 = NULL;
        }
    }
}

static void reset_players_sub(s32 num);
/* Xbox PLAYER.OBJ order setup_player_models, init_players (0x32),
 * reset_players_sub (L, 0x47A), reset_players (0xB2) matches this file's
 * init_players (0x60), reset_players_sub (0x53C), reset_players (0x164) in
 * reverse address order like the rest of the file: the per-level HUD setup that calls the static helper per player
 * is reset_players; the boot-time memset loop is init_players. */
void reset_players(void) {
    s32 i;

    It = -1;
    it_blit = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        reset_players_sub(i);
    }
    for (i = 0; i < 4; i++) {
        SandglassBlit[i] = 0;
    }
    for (i = 0; i < 2; i++) {
        ThermoBlit[i] = 0;
    }
    PlayerRootNode = MBNewNode(MBObjectParentNode, unitmat, 1);
    ClearGotIt();
    RuneDispTimer = 0;
    PlayerWindowsHidden = 0;
    key_blit_idx = (s32)MBOX_FindTexture("KEY_ICON", 0);
    for (i = 0; i < 5; i++) {
        potion_blit_idx[i] = (void *)MBOX_FindTexture(potionicon_tab[i], 0);
    }
}

#pragma push
/* needs #pragma auto_inline on: lets ClosestChest inline sqrtfCopy under the file's auto_inline off while the out-of-line copy (and its .sdata2 literals) is still emitted; declaring it inline drops that copy ; no pragma-free source found */
#pragma auto_inline on
static f32 sqrtfCopy(f32 x) {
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

static inline u16 bxat(u16* a, s32 k) { return a[k]; }
/* Create every per-player HUD blit set (portrait frames, runes,       */
/* crystals, keys, power meter, rune13, HOD, quest, mini_inv).          */
static void reset_players_sub(s32 num) {
    s32 j;
    s32 frame_y;
    s32 lx;
    s32 box_cy;
    MiniInvState* tb;
#ifdef PLATFORM_PC
    PC_COLS(PC_COLS_PANEL);
#endif

    bkg_blit[num][0] = MBNewBlit(0, 0, bxat(box_lx, num), 0x130, 0x80, -1);
    bkg_blit[num][1] = MBNewBlit(0, 0, bxat(box_lx, num), 0x140, 0x80, -1);
    bkg_blit[num][2] = MBNewBlit(0, 0, bxat(box_lx, num), 0x140, 0x80, -1);
    bkg_blit[num][3] = MBNewBlit(0, 0, bxat(box_lx, num), 0x158, 0x94, -1);
    bkg_blit[num][4] = MBNewBlit(0, 0, box_lx[num] + 8, 0x148, 0x14, 0x14);
    bkg_blit[num][5] = MBNewBlit(0, 0, box_lx[num], 0x148, 0x14, 0x14);
    for (j = 0; j < 6; j++) {
        MBBlitSetHide(bkg_blit[num][j], 1);
        MBBlitSetZ(bkg_blit[num][j], 64000.0f);
    }
    for (j = 0; j < 12; j++) {
        sprintf(tbuf, "SM_RUNE_%s_%02d", rune_color[j / 3], j % 3 + 1);
        bkg_rune[num][j] = MBNewBlit(0, (u32)MBOX_FindTexture_Err(tbuf, NULL, 1), box_lx[num] + 0xF + j * 8 + j / 3, 0x132, -1, -1);
        MBBlitSetHide(bkg_rune[num][j], 1);
        MBBlitSetZ(bkg_rune[num][j], 64000.0f);
    }
    for (j = 0; j < 8; j++) {
        sprintf(tbuf, "SM_KEY_%s", key_color[j]);
        bkg_key[num][j] = MBNewBlit(0, (u32)MBOX_FindTexture_Err(tbuf, NULL, 1), box_lx[num] + 0xC + j * 12, 300, -1, -1);
        MBBlitSetHide(bkg_key[num][j], 1);
        MBBlitSetZ(bkg_key[num][j], 64000.0f);
    }
    /* Key icons hang 2 px below the frame top (y 0x140), 3 px apart. The
     * base held in a local is what makes MWCC reassociate the y argument
     * ((base + 2) + j*3 -> (base + j*3) + 2), scheduling its addi after the
     * constant arguments as in the target. */
    frame_y = 0x140;
    for (j = 0; j < 4; j++) {
        ability_blit[num][j] = MBNewBlit(0, 0, box_lx[num] + 0x1A, frame_y + 2 + j * 3, -1, -1);
        MBBlitSetHide(ability_blit[num][j], 1);
        MBBlitSetZ(ability_blit[num][j], 64000.0f);
    }
    for (j = 0; j < 7; j++) {
        turbo_blits[num][j] = MBOX_NewBlit(tb_info[j].name, num * 0x80 + tb_info[j].x,
                                    tb_info[j].y);
        tb_info[j].tex = MBBlitGetTex(turbo_blits[num][j]);
        MBBlitSetHide(turbo_blits[num][j], 1);
        MBBlitSetZ(turbo_blits[num][j], (f32)tb_info[j].z);
    }
    players[num].power_bar_mode = 0;
    /* inlined Xbox mini_inventory_setup(plyr, xpos, ypos) */
    lx = box_cx[num] - 0x40;
    tb = &mini_inv[num];
    tb->selection = -1;
    tb->transition_counter = -1;
    tb->state = 0;
    mini_inv[num].center_x[0] = lx + 12;
    mini_inv[num].center_y[0] = 0x14F;
    mini_inv[num].center_x[1] = lx;
    box_cy = mini_inv[num].center_y[1] = 0x143;
    mini_inv[num].depth_z[0] = 0xF9F1;
    mini_inv[num].depth_z[1] = 0xF9F2;
    mini_inv[num].label_string = NULL;
    level_blit[num] = MBNewBlit(0, 0, box_cx[num] - 0xE, -box_cy, -1, -1);
    MBBlitSetTex(level_blit[num], (u32)MBOX_FindTexture_Err("BTMBK_LEVL", NULL, 1), 0);
    MBBlitSetHide(level_blit[num], 1);
    MBBlitSetZ(level_blit[num], 64000.0f);
    if (low_res != 0) {
        MBBlitSetFlags(level_blit[num], -1, 0x100);
    }
    players[num].is_it = 0;
    rune13_blit[num] = MBNewBlit(0, 0, box_lx[num] + 8, 0x154, 0x10, 0x10);
    MBBlitSetTex(rune13_blit[num], (u32)MBOX_FindTexture_Err("RUNE13", NULL, 1), 0);
    MBBlitSetHide(rune13_blit[num], 1);
    MBBlitSetZ(rune13_blit[num], 64000.0f);
    quest_blit[num] = MBNewBlit(0, 0, box_lx[num] + 0x68, 0x152, 0x10, 0x10);
    MBBlitSetHide(quest_blit[num], 1);
    MBBlitSetZ(quest_blit[num], 64000.0f);
    players[num].node = NULL;
    players[num].index = num;
}
#pragma pop


void init_players(void) {
    s32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        memset(&players[i], 0, sizeof(Player));
        players[i].class_id = i;
        players[i].index = i;
    }
}


static inline void initEntry(s32 i) {
    s32 r = (s32)MBOX_AllocModelMem(PlayerModelData[i].model_max, PlayerModelData[i].arena_max, tbuf);
    PlayerModelSlot *e = getEntry(i);
    e->cur_class = -1;
    e->cur_override = 0;
    e->arena = (void *)r;
    e->model_buf = AllocMem(e->model_buf_max);
    e->anim_remap = -1;
    e->anim_buf = AllocMem(e->anim_max);
    e->anim_remap2 = -1;
    e->sfx_arena = (void *)MBOX_AllocModelMem(e->sfx_max, e->sfx_arena_max, tbuf);
    e->sfx_buf = AllocMem(e->sfx_buf_max);
    e->sfx_remap = -1;
}

void setup_player_models(void) {
    s32 i;

    GetMaxPlayerModelSize();
    for (i = 0; i < MAX_PLAYERS; i++) {
        LogfilePrintf("    Player %d... MEM=%d\n", i, BytesFree());
        sprintf(tbuf, "PLAYER %d", i);
        initEntry(i);
    }
}


void GetMaxPlayerModelSize(void) {
    PlayerModelSlot *s;
    s32 i;
    u8 unused[12];

    if (got_max_player_sizes != 0) {
        return;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        s = &PlayerModelData[i];
        s->model_max = 0xB800;
        s->model_buf_max = 0x4D800;
        s->arena_max = 0xB000;
        s->anim_max = 0x1000;
        s->sfx_max = 0x2BC00;
        s->sfx_buf_max = 0xC000;
        s->sfx_arena_max = 0x18000;
    }
    for (i = 1; i < MAX_PLAYERS; i++) {
        s = &PlayerModelData[i];
        PlayerModelData[0].model_max = PlayerModelData[0].model_max;
        if ((s32)s->model_max > (s32)PlayerModelData[0].model_max) {
            PlayerModelData[0].model_max = s->model_max;
        }
        if ((s32)s->model_buf_max > (s32)PlayerModelData[0].model_buf_max) {
            PlayerModelData[0].model_buf_max = s->model_buf_max;
        }
        if ((s32)s->arena_max > (s32)PlayerModelData[0].arena_max) {
            PlayerModelData[0].arena_max = s->arena_max;
        }
        if ((s32)s->anim_max > (s32)PlayerModelData[0].anim_max) {
            PlayerModelData[0].anim_max = s->anim_max;
        }
        if ((s32)s->sfx_max > (s32)PlayerModelData[0].sfx_max) {
            PlayerModelData[0].sfx_max = s->sfx_max;
        }
        if ((s32)s->sfx_buf_max > (s32)PlayerModelData[0].sfx_buf_max) {
            PlayerModelData[0].sfx_buf_max = s->sfx_buf_max;
        }
        if ((s32)s->sfx_arena_max > (s32)PlayerModelData[0].sfx_arena_max) {
            PlayerModelData[0].sfx_arena_max = s->sfx_arena_max;
        }
    }
    for (i = 1; i < MAX_PLAYERS; i++) {
        s = &PlayerModelData[i];
        s->model_max = PlayerModelData[0].model_max;
        s->model_buf_max = PlayerModelData[0].model_buf_max;
        s->arena_max = PlayerModelData[0].arena_max;
        s->anim_max = PlayerModelData[0].anim_max;
        s->sfx_max = PlayerModelData[0].sfx_max;
        s->sfx_buf_max = PlayerModelData[0].sfx_buf_max;
        s->sfx_arena_max = PlayerModelData[0].sfx_arena_max;
    }
    got_max_player_sizes = 1;
}
s32 PlayerModel(s32 num) {
    return (s32)PlayerModelData[num].arena;
}


static inline f32 StatLerp(StatRange *r, f32 t) {
    return 0.001 * t * (r->max - r->min) + r->min;
}

static inline f32 StatClamp(f32 v, StatRange *r) {
    return v < r->min ? r->min : (v > r->max ? r->max : v);
}

static inline void SeeThruDetachItem(s32 player) {
    if (seethru_chest[player] != NULL && seethru_chest[player]->objgrp.node != NULL) {
        MBNodeSetParent(seethru_chest[player]->objgrp.node, (mbnode *)seethru_parent[player]);
        MBTreeSetAlpha(seethru_chest[player]->objgrp.node, 0, 1);
        CopyMat3(seethru_node[player]->mat[0], seethru_chest[player]->objgrp.node->mat[0]);
        seethru_chest[player]->objgrp.node->mat[3][0] = seethru_node[player]->mat[3][0];
        seethru_chest[player]->objgrp.node->mat[3][1] = seethru_node[player]->mat[3][1];
        seethru_chest[player]->objgrp.node->mat[3][2] = seethru_node[player]->mat[3][2];
    }
}

/* Xbox PLAYER.OBJ end_see_thru (0xB9, no GC symbol; PDB `void (int pidx)`): drops the x-ray
 * view of the chest contents. */
static inline void end_see_thru(s32 pidx) {
    if (seethru_atree[pidx].root != NULL) {
        AtreeDelete(&seethru_atree[pidx]);
    }
    MBTreeSetFlags(seethru_frame[pidx], 1, 0);
    SeeThruDetachItem(pidx);
    seethru_chest[pidx] = NULL;
}

static inline void playFx(void **fx, char *id, void **parent, s32 flags) {
    char *name = (char *)MBOX_FindObject(id);
    if (*fx == NULL) {
        *fx = MBNewObject((s32)name, 0, *parent, flags);
    } else {
        MBSetObject((void *)*fx, (s32)name);
    }
}

static inline void stopFx(void **fx) {
    if (*fx != NULL) {
        MBRemoveNode(*fx, 0);
    }
    *fx = NULL;
}

static inline s32 AttachAtree(atree *model, atreeheader *def, void *parent, s32 flags) {
    if (model->root != NULL && (def == NULL || model->animinfo.animheader != def->animheader)) {
        AtreeDelete(model);
    }
    if (model->root == NULL && def != NULL) {
        model->root = (void *)AtreeInit(def, model, 0, flags);
        MBTreeSetFlags(model->root->node, 0x10, 0);
        MBNodeSetParent(model->root->node, parent);
        MBTreeSetAlpha(model->root->node, 0, 1);
        return 1;
    }
    return 0;
}

static inline void startDeathFx(Player *p, u32 value) {
    s32 mode = value;
    if (p->death_effect < 0) {
        p->death_effect = StartDeathFX(p->node, mode, 0x10);
    }
}

void PlayerProcessPowerups(Player *pp) {
    s32 player = pp->index;
    u32 oldspecial;
    f32 invistimeleft = 0.0f;
    f32 invultimeleft = invistimeleft;
    f32 damagetimeleft = -1.0f;
    f32 atreetimeleft = damagetimeleft;
    s32 i;

    pp->stat_damage = StatLerp(((StatRange *)&(*(StatRange *)&fight_range)), pp->att_fight);
    pp->stat_armor = StatLerp(((StatRange *)&(*(StatRange *)&armor_range)), pp->att_armor);
    pp->magic_power = StatLerp(((StatRange *)&(*(StatRange *)&magic_range)), pp->att_magic);
    pp->light_range = StatLerp(((StatRange *)&(*(StatRange *)&speed_range)), pp->att_speed);
    if (pp->char_type == 2 || pp->char_type == 6) {
        pp->stat_missile_dmg = StatLerp(((StatRange *)&(*(StatRange *)&missiledmg_range)), pp->att_magic);
        pp->stat_missile_spd = StatLerp(((StatRange *)&(*(StatRange *)&missilespd_range)), pp->att_magic);
    } else {
        pp->stat_missile_dmg = StatLerp(((StatRange *)&(*(StatRange *)&missiledmg_range)), pp->att_fight);
        pp->stat_missile_spd = StatLerp(((StatRange *)&(*(StatRange *)&missilespd_range)), pp->att_fight);
    }
    pp->atts_damagetype = 0;
    pp->shield_flags = 0;
    oldspecial = pp->flags;
    pp->flags = 0;

    for (i = 0; i < 11; i++) {
        if (0.0 != pp->powerup[i].timeleft && pp->powerup_state[i] == 2) {
            f32 timeleft;
            if (CurWorld != 0xD && trig_cam_active == 0 && start_of_stage == 0 && pp->powerup[i].timeleft > 0.0) {
                if (BossType >= 0) {
                    if (BossActive != 0 && BossIsDead == 0) {
                        pp->powerup[i].timeleft -= 3.0 * SPF;
                    }
                } else {
                    pp->powerup[i].timeleft -= SPF;
                }
                if (pp->powerup[i].timeleft < 0.0) {
                    pp->powerup[i].timeleft = 0.0f;
                }
            }
            timeleft = pp->powerup[i].timeleft;
            switch (pp->powerup[i].type) {
            case 5:
                if (pp->powerup[i].specialflags & 0xF) {
                    if (damagetimeleft < 0.0f || (timeleft > 0.0f && timeleft > damagetimeleft)) {
                        damagetimeleft = timeleft;
                        pp->atts_damagetype &= ~0xF;
                        pp->atts_damagetype |= pp->powerup[i].specialflags;
                    }
                    pp->atts_damagetype |= pp->powerup[i].specialflags & ~0xF;
                } else {
                    pp->atts_damagetype |= pp->powerup[i].specialflags;
                }
                break;
            case 6:
                pp->shield_flags |= pp->powerup[i].specialflags;
                if ((pp->powerup[i].specialflags & 0x10000) && (timeleft < 0.0f || timeleft > invultimeleft)) {
                    invultimeleft = timeleft;
                }
                if ((pp->powerup[i].specialflags & 0x200000) && timeleft > atreetimeleft) {
                    atreetimeleft = timeleft;
                }
                break;
            case 8:
                pp->magic_power += pp->powerup[i].attributeadd;
                break;
            case 7:
                pp->light_range += pp->powerup[i].attributeadd;
                pp->flags |= 0x10000;
                break;
            case 9:
                pp->flags |= pp->powerup[i].specialflags;
                if (pp->powerup[i].specialflags & 0x80000) {
                    pp->power_target += 100.0;
                    if (pp->power_target > 100.0) {
                        pp->power_target = 100.0f;
                    }
                    if (pp->powerup[i].timeleft >= 0.0) {
                        pp->powerup[i].timeleft = 0.0f;
                    }
                }
                if ((pp->powerup[i].specialflags & 4) && (timeleft < 0.0f || timeleft > invistimeleft)) {
                    invistimeleft = timeleft;
                }
                if (pp->powerup[i].specialflags & 0x7004F1) {
                    if (timeleft < 0.0) {
                        atreetimeleft = 99999.0f;
                    } else if (timeleft > atreetimeleft) {
                        atreetimeleft = timeleft;
                    }
                }
                break;
            }
            if (0.0 == pp->powerup[i].timeleft) {
                pp->powerup_state[i] = 3;
            }
        }
    }

    if (pp->node != NULL) {
        s32 had;

        if (pp->flags & 2) {
            do_see_thru((u8 *)pp);
        } else if (oldspecial & 2) {
            end_see_thru(player);
        }
        if (pp->action == 0x92) {
            f32 alpha = 95.0f;
            MBTreeSetAlpha(pp->node, alpha, 1);
        } else if (pp->flags & 4) {
            f32 alpha;
            if (invistimeleft < 0.0f || invistimeleft > 3.0 || ((s32)(8.0 * invistimeleft) & 1)) {
                alpha = (s32)(16.0 * __sin(6.283185308 * invistimeleft)) + 0xA0;
            } else {
                alpha = 0.0f;
            }
            MBTreeSetAlpha(pp->node, alpha, 1);
        } else if (pp->node != NULL) {
            MBTreeSetAlpha(pp->node, 0, 1);
        }
        if (pp->shield_flags & 0x100000) {
            if (invultimeleft < 0.0f || invultimeleft > 3.0 || ((s32)(8.0 * invultimeleft) & 1)) {
                SetSkinFX(&pp->skinfx, TextureGold, 1, 1, 1.0f);
            }
        } else if (pp->shield_flags & 0x10000) {
            if (invultimeleft < 0.0f || invultimeleft > 3.0 || ((s32)(8.0 * invultimeleft) & 1)) {
                SetSkinFX(&pp->skinfx, TextureSilver, 1, 1, 1.0f);
            }
        }

        if (pp->pup_object != NULL) {
            had = 1;
        } else {
            had = 0;
        }
        if (pp->flags & 0x8000) {
            playFx(&pp->pup_object, "BOSSGAUNTL", &pp->lhand, 0x9010);
        } else if (pp->shield_flags & 0x20000) {
            playFx(&pp->pup_object, "RF_SHLD", &pp->lhand, 0x810);
        } else if (pp->shield_flags & 0x200000) {
            playFx(&pp->pup_object, "FW_SHLD", &pp->lhand, 0x810);
        } else if (pp->shield_flags & 0x400000) {
            playFx(&pp->pup_object, "L_SHLD", &pp->lhand, 0x810);
        } else {
            stopFx(&pp->pup_object);
        }
        if (pp->pup_object != NULL && had == 0) {
            if (pp->char_type == 1 || pp->char_type == 5) {
                pp->lhand->parent->flags |= 1;
            } else if (pp->char_type == 7) {
                pp->lhand->flags |= 1;
            }
        } else if (pp->pup_object == NULL && had != 0) {
            if (pp->char_type == 1 || pp->char_type == 5) {
                pp->lhand->parent->flags &= ~1;
            } else if (pp->char_type == 7) {
                pp->lhand->flags &= ~1;
            }
        }
        if ((pp->flags & 0x100000) && pp->mikey_dropped_flag == 0) {
            pp->mikey_dropped_flag = 1;
        }
        if (pp->flags & 0x200000) {
            if (pp->hand_of_death_flag == 0) {
                playFx(&pp->gem_object, "HEAD_HANDOFDEATH", &pp->weapon_node, 0x810);
                pp->hand_of_death_flag = 1;
                StartGemFX(pp->effectpos, 1);
            }
        } else if (pp->flags & 0x400000) {
            if (pp->health_vamp_flag == 0) {
                playFx(&pp->gem_object, "HEAD_HEALTHVAMP", &pp->weapon_node, 0x810);
                pp->health_vamp_flag = 1;
                StartGemFX(pp->effectpos, 1);
            }
        } else {
            if (pp->gem_object != NULL) {
                MBRemoveNode(pp->gem_object, 0);
            }
            pp->health_vamp_flag = 0;
            pp->hand_of_death_flag = 0;
            pp->gem_object = NULL;
        }
        if (pp->flags & 0x1000) {
            playFx(&pp->wand_object, "BOSSHORNS", &pp->weapon_node, 0x9010);
        } else if (pp->flags & 0x2000) {
            playFx(&pp->wand_object, "BOSSMASK", &pp->weapon_node, 0x9010);
        } else if (pp->shield_flags & 0x80000) {
            playFx(&pp->wand_object, "HEAD_HALO", &pp->weapon_node, 0x810);
        } else if (pp->shield_flags & 0x2000) {
            playFx(&pp->wand_object, "HEAD_GAS", &pp->weapon_node, 0x810);
        } else if (pp->flags & 2) {
            playFx(&pp->wand_object, "HEAD_XRAY", &pp->weapon_node, 0x810);
        } else {
            stopFx(&pp->wand_object);
        }
        if (QuestItemState == 0 || pp->quest_state == 0) {
            if (pp->flags & 0x4000) {
                playFx(&pp->shield_object, "BOSSGAUNTR", &pp->hand_node, 0x9010);
            } else if (pp->atts_damagetype & 0x100000) {
                playFx(&pp->shield_object, "SUPERXBOW", &pp->hand_node, 0x810);
            } else if (pp->atts_damagetype & 0x10000000) {
                playFx(&pp->shield_object, "HAMMER_HD", &pp->hand_node, 0x10);
            } else {
                stopFx(&pp->shield_object);
            }
        }

        if (pp->shield_object != NULL) {
            if (pp->weaphold_node != NULL) {
                MBTreeSetFlags(pp->weaphold_node, 2, 0);
            }
            AtreeDelete(&pp->weaphold_tree);
        } else {
            s32 type = pp->atts_damagetype & 0xF;
            if (type != 0) {
                s32 flags = 0x81880;
                if (AttachAtree(&pp->weaphold_tree, ((atreeheader * (*)[5])WeapHoldFxTree)[player][type], pp->hand_node, flags) && pp->weaphold_tree.root != NULL) {
                    s32 n = pp->level / 10;
                    ((mbnode *)pp->weaphold_tree.root->node)->mat[3][0] = ((plyr_data * *)PlayerData)[pp->index]->weapon_fx_offset[n][0];
                    ((mbnode *)pp->weaphold_tree.root->node)->mat[3][1] = ((plyr_data * *)PlayerData)[pp->index]->weapon_fx_offset[n][1];
                    ((mbnode *)pp->weaphold_tree.root->node)->mat[3][2] = ((plyr_data * *)PlayerData)[pp->index]->weapon_fx_offset[n][2];
                    if (((plyr_data * *)PlayerData)[pp->index]->weapon_fx_scale[n][0]) {
                        ((mbnode *)pp->weaphold_tree.root->node)->flags |= 8;
                        ((mbnode *)pp->weaphold_tree.root->node)->scale[0] = ((plyr_data * *)PlayerData)[pp->index]->weapon_fx_scale[n][0];
                        ((mbnode *)pp->weaphold_tree.root->node)->scale[1] = ((plyr_data * *)PlayerData)[pp->index]->weapon_fx_scale[n][1];
                        ((mbnode *)pp->weaphold_tree.root->node)->scale[2] = ((plyr_data * *)PlayerData)[pp->index]->weapon_fx_scale[n][2];
                    }
                }
            } else if (pp->weaphold_tree.root != NULL) {
                AtreeDelete(&pp->weaphold_tree);
            }
            if (pp->weaphold_tree.root != NULL) {
                AnimateATree(&pp->weaphold_tree, 0, 0);
            }
            if (pp->weaphold_node != NULL) {
                MBTreeClearFlags(pp->weaphold_node, 2, 0);
            }
        }

        if (pp->flags & 0x400) {
            AttachAtree(&pp->special_anim, (*(atreeheader * *)&PojoTree), pp->node, 0x800);
        } else if ((pp->shield_flags & 0x200000) && pp->action == 0x16) {
            AttachAtree(&pp->special_anim, (*(atreeheader * *)&FireShieldTree), pp->node, 0x800);
        } else if (pp->flags & 0x80) {
            AttachAtree(&pp->special_anim, (*(atreeheader * *)&PhoenixTree), pp->node, 0x800);
        } else if (pp->flags & 0x10) {
            AttachAtree(&pp->special_anim, (*(atreeheader * *)&BreatheFireTree), pp->weapon_node, 0x800);
        } else if (pp->flags & 0x20) {
            AttachAtree(&pp->special_anim, (*(atreeheader * *)&BreatheAcidTree), pp->weapon_node, 0x800);
        } else if (pp->flags & 0x40) {
            AttachAtree(&pp->special_anim, (*(atreeheader * *)&BreatheElecTree), pp->weapon_node, 0x800);
        } else if (pp->flags & 1) {
            AttachAtree(&pp->special_anim, (*(atreeheader * *)&WingsTree), pp->node->child->child, 0x800);
        } else if (pp->special_anim.root != NULL) {
            AtreeDelete(&pp->special_anim);
        }

        if (pp->special_anim.root != NULL) {
            s32 a = 0;
            s32 b = 0;
            if (pp->flags & 0x400) {
                switch (pp->action) {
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
                if (pp->act_bits & 0x20000000) {
                    a = 2;
                    b = 2;
                }
                pp->act_bits &= ~0x20000000;
            } else if ((pp->act_bits & 0x10000000) && pp->special_anim.animinfo.numseqs > 1) {
                a = 1;
                b = 2;
            }
            if (pp->special_anim.animinfo.animseq == 0) {
                b = 2;
            }
            AnimateATree(&pp->special_anim, a, b);
            if (atreetimeleft >= 0.0 && atreetimeleft < 1.0) {
                MBTreeSetAlpha(pp->special_anim.root->node, 255.0 * (1.0 - atreetimeleft), 1);
            }
        }

        PlayerProcessFamiliar(pp);
        PlayerProcessMikeyPUP(pp);
        if (pp->powerused & 1) {
            {
                s32 mode;
                if (pp->powerused & 2) {
                    mode = 2;
                } else {
                    mode = 1;
                }
                startDeathFx(pp, mode);
            }
            do_death_sound(pp->pos, player);
        } else {
            if (pp->death_effect >= 0) {
                pp->death_effect = DeleteEffect(pp->death_effect, 0);
            }
            if (pp->oldpowerused & 1) {
                kill_death_sound();
            }
        }
        if (pp->is_it != 0 && !(pp->hud_flags & 2)) {
            if (pp->marker_object == NULL) {
                pp->marker_object = MBOX_NewObject("IT_SIGN", 0, pp->node, 0x10);
            }
        } else {
            stopFx(&pp->marker_object);
        }
        if (pp->flags & 0x400) {
            MBTreeSetFlags(pp->atree.root->node, 2, 0);
        } else {
            MBTreeClearFlags(pp->atree.root->node, 2, 0);
            if (oldspecial & 0x400) {
                AudioUnpojo(player);
            }
        }
        PlayerProcessScale(pp, 1, oldspecial);
        if (!(pp->flags & 1) && (oldspecial & 1)) {
            AudioLevitatedown(player);
        }
        if (pp->level >= 99) {
            MBTreeSetFlags(pp->weapon_node, 8, 0);
            pp->weapon_node->scale[0] = 1.5f;
            pp->weapon_node->scale[1] = 1.5f;
            pp->weapon_node->scale[2] = 1.5f;
        }
    }

    pp->oldpowerused = pp->powerused;
    pp->powerused = 0;
    if (!(pp->shield_flags & 0x80000)) {
        pp->speak_done = 0;
    }
    if (!(pp->flags & 8)) {
        pp->hourglass_flag = 0;
    } else {
        pp->hourglass_flag = 1;
    }
    pp->stat_damage = StatClamp(pp->stat_damage, ((StatRange *)&(*(StatRange *)&fight_range)));
    pp->stat_armor = StatClamp(pp->stat_armor, ((StatRange *)&(*(StatRange *)&armor_range)));
    pp->magic_power = StatClamp(pp->magic_power, ((StatRange *)&(*(StatRange *)&magic_range)));
    pp->light_range = StatClamp(pp->light_range, ((StatRange *)&(*(StatRange *)&speed_range)));
    pp->stat_missile_dmg = StatClamp(pp->stat_missile_dmg, ((StatRange *)&(*(StatRange *)&missiledmg_range)));
    pp->stat_missile_spd = StatClamp(pp->stat_missile_spd, ((StatRange *)&(*(StatRange *)&missilespd_range)));
}


static inline s32 AttachFamiliar(Player *obj, atreeheader *def, void *parent) {
    if (obj->familiar.root != NULL && (def == NULL || obj->familiar.animinfo.animheader != def->animheader)) {
        AtreeDelete(&obj->familiar);
    }
    if (obj->familiar.root == NULL && def != NULL) {
        obj->familiar.root = (anode *)AtreeInit(def, &obj->familiar, 0, 0x800);
        MBTreeSetFlags(obj->familiar.root->node, 0x10, 0);
        MBNodeSetParent(obj->familiar.root->node, parent);
        MBTreeSetAlpha(obj->familiar.root->node, 0, 1);
        return 1;
    }
    return 0;
}

void PlayerProcessFamiliar(Player *pp) {
    s32 created = 0;
    s32 a;
    s32 b;

    if (pp->level >= 80) {
        created = AttachFamiliar(pp, FamiliarTree[pp->index][1], pp->node);
    } else if (pp->level >= 30) {
        created = AttachFamiliar(pp, FamiliarTree[pp->index][0], pp->node);
    } else if (pp->familiar.root != NULL) {
        AtreeDelete(&pp->familiar);
    }
    if (created != 0 && pp->familiar.root != NULL) {
        if (pp->level >= 99) {
            pp->familiar.root->initpos[0] = 1.2 * ((plyr_data * *)PlayerData)[pp->index]->familiar_offset[0];
            pp->familiar.root->initpos[1] = 1.2 * ((plyr_data * *)PlayerData)[pp->index]->familiar_offset[1];
            pp->familiar.root->initpos[2] = 1.2 * ((plyr_data * *)PlayerData)[pp->index]->familiar_offset[2];
            ((mbnode *)pp->familiar.root->node)->mat[3][0] = 1.2 * ((plyr_data * *)PlayerData)[pp->index]->familiar_offset[0];
            ((mbnode *)pp->familiar.root->node)->mat[3][1] = 1.2 * ((plyr_data * *)PlayerData)[pp->index]->familiar_offset[1];
            ((mbnode *)pp->familiar.root->node)->mat[3][2] = 1.2 * ((plyr_data * *)PlayerData)[pp->index]->familiar_offset[2];
        } else {
            pp->familiar.root->initpos[0] = ((plyr_data * *)PlayerData)[pp->index]->familiar_offset[0];
            pp->familiar.root->initpos[1] = ((plyr_data * *)PlayerData)[pp->index]->familiar_offset[1];
            pp->familiar.root->initpos[2] = ((plyr_data * *)PlayerData)[pp->index]->familiar_offset[2];
            ((mbnode *)pp->familiar.root->node)->mat[3][0] = ((plyr_data * *)PlayerData)[pp->index]->familiar_offset[0];
            ((mbnode *)pp->familiar.root->node)->mat[3][1] = ((plyr_data * *)PlayerData)[pp->index]->familiar_offset[1];
            ((mbnode *)pp->familiar.root->node)->mat[3][2] = ((plyr_data * *)PlayerData)[pp->index]->familiar_offset[2];
        }
    }
    if (pp->familiar.root != NULL) {
        a = 0;
        b = 0;
        if (game_mode == 0x4010 && (pp->flags & 0x80)) {
            MBTreeSetFlags(pp->familiar.root->node, 2, 0);
        } else {
            MBTreeClearFlags(pp->familiar.root->node, 2, 0);
            if (pp->act_bits & 0x10000000) {
                a = 1;
                b = 2;
            }
            AnimateATree(&pp->familiar, a, b);
        }
    }
}

/* Xbox PLAYER.OBJ player_find_powerup_from_typemask (0x2C bytes, no GC
 * symbol, PDB parameters pp, type, mask): the powerup slot holding type with
 * special flags mask, or -1. */
static inline s32 player_find_powerup_from_typemask(Player *pp, s32 type, s32 mask) {
    s32 i;

    for (i = 0; i < 11; i++) {
        if (pp->powerup[i].type == type && pp->powerup[i].specialflags == mask) {
            return i;
        }
    }
    return -1;
}


void PlayerProcessMikeyPUP(Player *pp) {
    void *atree;
    s32 slot;
    s32 one;

    switch (pp->mikey_dropped_flag) {
    case 1:
        slot = player_find_powerup_from_typemask(pp, 9, 0x100000);
        if (slot < 0) {
            return;
        }
        if (pp->powerup_state[slot] != 2) {
            return;
        }
        atree = (void *)AtreeMatch(powerup_anim, "MIKEYPUP_ON", 1);
        pp->mikey_obj_atree.root = AtreeInit(atree, &pp->mikey_obj_atree, 0, 0);
        one = 1;
        pp->mikey_obj_atree.animinfo.repeat = one;
        pp->mikey_objgrp.node = MBNewNode(SfxParentNode, unitmat, 1);
        pp->mikey_objgrp.flags = 0;
        MBNodeSetParent(pp->mikey_obj_atree.root->node, pp->mikey_objgrp.node);
        {
            f32 pos[3];

            pos[0] = pp->effectpos[0];
            pos[1] = pp->effectpos[1];
            pos[2] = pp->effectpos[2];
            pp->mikey_objgrp.node->mat[3][0] = pos[0];
            pp->mikey_objgrp.node->mat[3][1] = pos[1];
            pp->mikey_objgrp.node->mat[3][2] = pos[2];
        }
        CopyMat4((f32 *)pp->mikey_objgrp.node, pp->mikey_objgrp.worldmat[0]);
        pp->mikey_objgrp.attn_pos[0] = pp->mikey_objgrp.node->mat[3][0];
        pp->mikey_objgrp.attn_pos[1] = pp->mikey_objgrp.node->mat[3][1];
        pp->mikey_objgrp.attn_pos[2] = pp->mikey_objgrp.node->mat[3][2];
        pp->mikey_objgrp.coll_pos[0] = pp->mikey_objgrp.attn_pos[0];
        pp->mikey_objgrp.coll_pos[1] = pp->mikey_objgrp.attn_pos[1];
        pp->mikey_objgrp.coll_pos[2] = pp->mikey_objgrp.attn_pos[2];
        pp->mikey_dropped_flag = 2;
        pp->powerup_state[slot] = one;
        break;
    case 300:
        slot = player_find_powerup_from_typemask(pp, 9, 0x100000);
        AtreeDelete(&pp->mikey_obj_atree);
        MBRemoveNode(pp->mikey_objgrp.node, 1);
        pp->mikey_objgrp.node = NULL;
        pp->mikey_dropped_flag = 0;
        pp->powerup_state[slot] = 1;
        break;
    case 2:
    default:
        MBTreeClearFlags(pp->mikey_obj_atree.root->node, 2, 0);
        AnimateATree(&pp->mikey_obj_atree, 0, 0);
        {
            s32 timer = pp->mikey_dropped_flag;
            if (timer < 0x3C && timer % 10 == 0) {
                StartGemFX(pp->mikey_objgrp.coll_pos, rand() % 4 + 1);
            }
        }
        pp->mikey_dropped_flag++;
        slot = player_find_powerup_from_typemask(pp, 9, 0x100000);
        if (slot >= 0 && pp->powerup_state[slot] == 2) {
            pp->mikey_dropped_flag = 300;
        }
        break;
    case 0:
        break;
    }
}

static inline void spawnBigapePowerup(BigapePowerupSpawn *e) {
    f32 pos[3];
    BigapePowerupInfo *t = &gOverlayPUPParams[e->type];
    pos[0] = e->x;
    pos[1] = e->y;
    pos[2] = e->z;
    AppendItemToLevel(t->name, t->flags, pos[0], pos[1], pos[2]);
}

void AppendBigapePowerupsToScene(void) {
    BigapePowerupSpawn *e;
    s32 i;

    for (i = 0; i < giOverlayPUPCount; i++) {
        e = &fNewPUPDescs[i];
        if (InLevel(e->level) != 0) {
            spawnBigapePowerup(e);
        }
    }
}


void AppendItemToLevel(const char *desc, s32 props, f32 px, f32 py, f32 pz) {
    char *buf;
    Item *obj;
    f32 unused[6];

    appended_item_template.type = 1;
    appended_item_template.info.subtype = 9;
    appended_item_template.info.coltype = 1;
    buf = appended_item_template.info.desc;
    appended_item_template.info.colflags = 0;
    appended_item_template.info.radius = 0.5f;
    appended_item_template.info.height = 2.0f;
    appended_item_template.info.coloffset[0] = appended_item_template.info.coloffset[1] = appended_item_template.info.coloffset[2] = appended_item_template.info.zdim = appended_item_template.info.xdim = 0.0f;
    sprintf(buf, desc);
    appended_item_template.info.mbflags = 0;
    appended_item_template.info.properties = props;
    appended_item_template.info.value = 0;
    appended_item_template.info.armor = -1;
    appended_item_template.info.hitpoints = 0;
    appended_item_template.info.activetype = 0x10;
    appended_item_template.info.activeoff = 0;
    appended_item_template.info.activeon = 0x1E;
    appended_item_template.info.atreeheader = AtreeMatch(powerup_anim, buf, 0);
    obj = AddItemSub(&appended_item_template, 0);
    obj->minoff = 0;
    MBTreeClearFlags(obj->objgrp.node, 2, 0);
    if (obj->info->type == 1) {
        obj->data.powerup.nograb = 0x3C;
    }
    obj->objgrp.worldmat[3][0] = px;
    obj->objgrp.worldmat[3][1] = py;
    obj->objgrp.worldmat[3][2] = pz;
    PlaceItem(obj);
}


typedef struct {
    s32 type;
#ifdef PC_PTR8
    s32 pad;        /* as in iteminfo */
#endif
    s32 arg;
    s16 list[34];
    char *name;
} SeeThruItemDef;


static inline void SeeThruSetDef(s32 n, s32 *anim, SeeThruItemDef **def) {
    *anim = n;
    *def = &((SeeThruItemDef *)WorldInfo.iteminfo)[n];
}

static inline void SeeThruDetachItemCopy(s32 player) {
    if (seethru_chest[player] != NULL && seethru_chest[player]->objgrp.node != NULL) {
        MBNodeSetParent(seethru_chest[player]->objgrp.node, (mbnode *)seethru_parent[player]);
        MBTreeSetAlpha(seethru_chest[player]->objgrp.node, 0, 1);
        CopyMat3(seethru_node[player]->mat[0], seethru_chest[player]->objgrp.node->mat[0]);
        seethru_chest[player]->objgrp.node->mat[3][0] = seethru_node[player]->mat[3][0];
        seethru_chest[player]->objgrp.node->mat[3][1] = seethru_node[player]->mat[3][1];
        seethru_chest[player]->objgrp.node->mat[3][2] = seethru_node[player]->mat[3][2];
    }
}

void do_see_thru(u8 *pp) {
    Item *ent = NULL;
    s32 player = *(s32 *)pp;
    s32 idx;
    char *name;
    s32 anim;
    SeeThruItemDef *def;
    s32 changed;
    s32 i;
    s32 unused[4]; /* frame space: without it the frame is 48 bytes, not 64 */

    if (Items == NULL)
        return;

    idx = ClosestChest(pp);
    if (idx >= 0) {
        ent = &Items[idx];
        if (PointVisible(2.0f * ent->info->info.radius, ent->objgrp.attn_pos) == 0)
            ent = NULL;
    }

    if (ent != NULL) {
        SeeThruSetDef(ent->data.container.index, &anim, &def);
        while (def->type == -1) {
            SeeThruSetDef(def->list[RandItemIdx(idx, def->arg, 0)], &anim, &def);
        }
        if (def->type == 4)
            name = (*(char * *)&death_icon_atree);
        else if (def->type == 1 && def->arg == 2 && ent->data.container.value > 1)
            name = (*(char * *)&keys_icon_atree);
        else
            name = def->name;

        for (i = 0; i < MAX_PLAYERS; i++) {
            if (i != player && seethru_chest[i] == ent)
                name = NULL;
        }

        if (name != NULL) {
            changed = 0;
            if (seethru_chest[player] != ent) {
                SeeThruDetachItemCopy(player);
                MBTreeSetAlpha(ent->objgrp.node, 0xC0, 1);
                seethru_parent[player] = (sptr)ent->objgrp.node->parent;
                MBNodeSetParent((mbnode *)seethru_node[player], (mbnode *)seethru_parent[player]);
                CopyMat3(ent->objgrp.node->mat[0], seethru_node[player]->mat[0]);
                seethru_node[player]->mat[3][0] = ent->objgrp.node->mat[3][0];
                seethru_node[player]->mat[3][1] = ent->objgrp.node->mat[3][1];
                seethru_node[player]->mat[3][2] = ent->objgrp.node->mat[3][2];
                CopyMat4(unitmat, ent->objgrp.node->mat[0]);
                seethru_chest[player] = ent;
                changed = 1;
            }
            if ((changed && seethru_atree[player].root == NULL) || anim != seethru_contents[player]) {
                seethru_contents[player] = anim;
                if (seethru_atree[player].root != NULL)
                    AtreeDelete(&seethru_atree[player]);
                seethru_atree[player].root = (anode *)AtreeInit((atreeheader *)name, &seethru_atree[player], 0, 0x80);
                MBTreeSetFlags(seethru_atree[player].root->node, 8, 0);
                ((mbnode *)seethru_atree[player].root->node)->scale[0] = 0.65f;
                ((mbnode *)seethru_atree[player].root->node)->scale[1] = 0.65f;
                ((mbnode *)seethru_atree[player].root->node)->scale[2] = 0.65f;
                changed = 1;
            }
            if (changed) {
                MBNodeSetParent(seethru_frame[player], NULL);
                MBNodeSetParent(seethru_chest[player]->objgrp.node, NULL);
                MBNodeSetParent(seethru_atree[player].root->node, seethru_node[player]);
                MBNodeSetParent(seethru_frame[player], seethru_node[player]);
                MBNodeSetParent(seethru_chest[player]->objgrp.node, seethru_node[player]);
                AudioPlayerXray(player);
            }
            MBTreeClearFlags(seethru_frame[player], 1, 0);
        } else {
            seethru_contents[player] = -1;
        }
    } else {
        seethru_contents[player] = -1;
    }

    if (seethru_contents[player] == -1) {
        end_see_thru(player);
    }
}


static inline void Vec3Sub(f32 *out, f32 *a, f32 *b) {
    out[0] = a[0] - b[0];
    out[1] = a[1] - b[1];
    out[2] = a[2] - b[2];
}

static inline f32 Vec3Len(f32 *v) {
    return sqrtfCopy(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

s32 ClosestChest(u8 *pp) {
    f32 min_dist = 10.0f;
    s32 result = -1;
    s32 i;
    Item *p;
    s32 *s;
    s32 *t;
    f32 d;
    f32 v[3];
    f32 pos[3];

    StartItemGrid((f32 *)(pp + offsetof(Player, pos)), min_dist);
    while ((i = NextGridItem()) >= 0) {
        p = &Items[i];
        s = &p->info->type;
        if (p->active != -1 && *s == 2 && p->minoff == 0 && p->action == 0) {
            t = (s32 *)((u8 *)WorldInfo.iteminfo + p->data.container.index * sizeof(iteminfo));
            if (*t == -1 || *t == 4 || *t == 1) {
                Vec3Sub(v, p->objgrp.worldmat[3], (f32 *)(pp + offsetof(Player, pos)));
                d = Vec3Len(v);
                if (d < min_dist) {
                    min_dist = d;
                    result = i;
                }
            }
        }
    }
    return result;
}

/* Xbox PLAYER.OBJ PlayerUsePowerup (0x1BC), next after PlayerAddPowerup and
 * before ClosestChest as here; consumes amount from a matching slot. */
s32 PlayerUsePowerup(Player *pp, s32 type, s32 flags, f32 dvalue) {
    s32 i;
    s32 ret = 0;

    for (i = 0; i < 11; i++) {
        if (0.0 != pp->powerup[i].timeleft && pp->powerup[i].type == type &&
            (pp->powerup[i].specialflags & flags)) {
            break;
        }
    }
    if (i < 11) {
        ret = (s32)pp->powerup[i].attributeadd;
        if ((s32)pp->powerup[i].attributeadd < 0) {
            ret = 1;
        } else if (CurWorld != 0xD) {
            if (dvalue < 0.0f) {
                pp->powerup[i].attributeadd = 0.0f;
            } else {
                pp->powerup[i].attributeadd -= dvalue;
            }
            if (pp->powerup[i].attributeadd <= 0.0f) {
                pp->powerup[i].timeleft = 0.0f;
            }
        }
    }
    return ret;
}
void PlayerAddPowerup(Player *pp, s32 type, s32 properties, f32 value, f32 duration) {
    f32 mintimeleft = -2.0f;
    s32 bestIdx = 0;
    f32 timeleft = duration * ((plyr_data * *)PlayerData)[pp->index]->powerup_time;
    s32 i;
    f32 t;

    for (i = 0; i < 11; i++) {
        if (pp->powerup[i].type == type && (s32)pp->powerup[i].specialflags == properties) {
            if (value > 0.0) {
                pp->powerup[i].attributeadd += value;
            }
            if (pp->powerup[i].timeleft >= 0.0f && timeleft > 0.0) {
                pp->powerup[i].timeleft = 0.5 * timeleft + pp->powerup[i].timeleft;
            } else if (timeleft < 0.0) {
                pp->powerup[i].timeleft = timeleft;
            }
            if (properties & 8) {
                MaxStopTime = pp->powerup[i].timeleft;
            }
            return;
        }
    }
    for (i = 0; i < 11; i++) {
        t = pp->powerup[i].timeleft;
        if (t < 0.0f) {
            if (pp->powerup[i].type == type) {
                t = -1.0f;
            } else {
                t = -2.0f;
            }
        }
        if (-2.0 == mintimeleft || 0.0 == t || (t >= 0.0 && t < mintimeleft)) {
            mintimeleft = t;
            bestIdx = i;
        }
        if (0.0 == mintimeleft) {
            break;
        }
    }
    pp->powerup[bestIdx].timeleft = timeleft;
    pp->powerup[bestIdx].type = type;
    pp->powerup[bestIdx].attributeadd = value;
    pp->powerup[bestIdx].specialflags = properties;
    if (properties & 8) {
        MaxStopTime = timeleft;
    }
    pp->powerup_state[bestIdx] = 1;
}


void PlayerIncSpeed(Player *pp, s32 amt) {
    pp->save.atts[pp->character].speed_add += amt;
    PlayerUpdateAtts(pp, pp->character, 0);
}

void PlayerIncMagic(Player *pp, s32 amt) {
    pp->save.atts[pp->character].magic_add += amt;
    PlayerUpdateAtts(pp, pp->character, 0);
}

void PlayerIncArmor(Player *pp, s32 amt) {
    pp->save.atts[pp->character].armor_add += amt;
    PlayerUpdateAtts(pp, pp->character, 0);
}

void PlayerIncFight(Player *pp, s32 amt) {
    pp->save.atts[pp->character].fight_add += amt;
    PlayerUpdateAtts(pp, pp->character, 0);
}


#define MIN(a, b) ((a) < (b) ? (a) : (b))

void PlayerUpdateAtts(Player *pp, s32 alttype, PlayerSaveAttributes *atts) {
    s32 type = pp->index;
    f32 v;

    if (pp->character == 2 && pp->hidden_code == player_sumner_desc) {
        pp->att_speed = pp->att_magic = pp->att_armor = pp->att_fight = 999.0f;
        return;
    }
    if (atts == NULL) {
        atts = &pp->save.atts[alttype];
    }
    LoadPlyrData(type, alttype, 0);
    v = ((plyr_data * *)PlayerData)[type]->fight_min + (f32)((pp->level - 1) * 5);
    v = MIN(v, ((plyr_data * *)PlayerData)[type]->fight_max);
    pp->att_fight = MIN(v + atts->fight_add, 999.0);
    v = ((plyr_data * *)PlayerData)[type]->armor_min + (f32)((pp->level - 1) * 5);
    v = MIN(v, ((plyr_data * *)PlayerData)[type]->armor_max);
    pp->att_armor = MIN(v + atts->armor_add, 999.0);
    v = ((plyr_data * *)PlayerData)[type]->magic_min + (f32)((pp->level - 1) * 5);
    v = MIN(v, ((plyr_data * *)PlayerData)[type]->magic_max);
    pp->att_magic = MIN(v + atts->magic_add, 999.0);
    v = ((plyr_data * *)PlayerData)[type]->speed_min + (f32)((pp->level - 1) * 5);
    v = MIN(v, ((plyr_data * *)PlayerData)[type]->speed_max);
    pp->att_speed = MIN(v + atts->speed_add, 999.0);
}


void SetPlayerWindows(s32 forcehide) {
    s32 i;
    s32 alpha;
    s32 j;

    alpha = forcehide ? 0xFF : 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        for (j = 0; j < 6; j++) {
            if (bkg_blit[i][j] != NULL) {
                MBBlitSetAlpha(bkg_blit[i][j], alpha);
            }
        }
        for (j = 0; j < 12; j++) {
            if (bkg_rune[i][j] != NULL) {
                MBBlitSetAlpha(bkg_rune[i][j], alpha);
            }
        }
        for (j = 0; j < 8; j++) {
            if (bkg_key[i][j] != NULL) {
                MBBlitSetAlpha(bkg_key[i][j], alpha);
            }
        }
        for (j = 0; j < 4; j++) {
            if (ability_blit[i][j] != NULL) {
                MBBlitSetAlpha(ability_blit[i][j], alpha);
            }
        }
        if (level_blit[i] != NULL) {
            MBBlitSetAlpha(level_blit[i], alpha);
        }
        if (rune13_blit[i] != NULL) {
            MBBlitSetAlpha(rune13_blit[i], alpha);
        }
        if (quest_blit[i] != NULL) {
            MBBlitSetAlpha(quest_blit[i], alpha);
        }
        for (j = 0; j < 7; j++) {
            MBBlitSetAlpha(turbo_blits[i][j], alpha);
        }
    }
    PlayerWindowsHidden = forcehide;
}


static inline void **gotItBlit1Ptr(GotIt *e) {
    return &e->blit1;
}

static inline void **gotItBlit2Ptr(GotIt *e) {
    return &e->blit2;
}

void do_got_it(void) {
    GotIt *e;
    s32 i;
    s32 x;
    void **p;
    s32 y;
    char nam[36];
    s32 unused[1];
    s32 type;
    s32 t;
#ifdef PLATFORM_PC
    PC_COLS(PC_COLS_PANEL);
    if (pc_cutscene()) {   /* behind the cut's bar, as the panels are: they go on afterwards */
        if (skip_wave != 0 || quit_level != 0) {
            init_got_it();
        }
        return;
    }
#endif

    for (i = 0; i < GOT_ITS; i++) {
        e = ((GotIt *)got_it + (i));
        type = e->player;
        switch (e->state) {
        case -1:
            e->state = 0;
            p = gotItBlit1Ptr(e);
            if (*p) {
                MBRemoveBlit((void *)*p);
                *p = NULL;
                p = gotItBlit2Ptr(e);
                MBRemoveBlit((void *)*p);
                *p = NULL;
            }
            break;
        case 0:
            break;
        case 4:
            p = gotItBlit1Ptr(e);
            if (*p) {
                MBBlitGetPos(*p, NULL, &y, NULL);
                y += vb_elapsed;
                t = y;
                if (t >= 400) {
                    e->state = -1;
                }
                MBBlitSetY(*p, t);
                MBBlitSetY(e->blit2, y + 16);
            }
            break;
        case 3:
            if ((e->timer -= vb_elapsed) <= 0) {
                e->state++;
            }
            break;
        case 2:
            p = gotItBlit1Ptr(e);
            if (*p) {
                MBBlitGetPos(*p, NULL, &y, NULL);
                y -= vb_elapsed;
                if (y <= 0x130) {
                    y = 0x130;
                    e->state++;
                    e->timer = 90;
                }
                MBBlitSetY(*p, y);
                MBBlitSetY(e->blit2, y + 16);
            }
            break;
        case 1:
            x = box_lx[type];
            sprintf(nam, "S3");
            switch (e->type) {
            case 2:
                e->blit1 = MBOX_NewBlit(nam, x, 0);
                if (e->count > 1) {
                    e->blit2 = MBOX_NewBlit("KEY_RING", x, 0);
                } else {
                    e->blit2 = MBOX_NewBlit("KEY", x, 0);
                }
                break;
            case 3:
                e->blit1 = MBOX_NewBlit(nam, x, 0);
                if (e->count >= 100) {
                    e->blit2 = MBOX_NewBlit("MEAT", x, 0);
                } else if (e->count <= -100) {
                    e->blit2 = MBOX_NewBlit("BADMEAT", x, 0);
                } else if (e->count >= 0) {
                    e->blit2 = MBOX_NewBlit("FRUIT", x, 0);
                } else {
                    e->blit2 = MBOX_NewBlit("BADFRUIT", x, 0);
                }
                break;
            case 4:
                e->blit1 = MBOX_NewBlit(nam, x, 0);
                e->blit2 = MBOX_NewBlit("MAGIC", x, 0);
                break;
            case 1:
                e->blit1 = MBOX_NewBlit(nam, x, 0);
                if (CurWorld == 12) {
                    e->blit2 = MBOX_NewBlit("COINHUD", x, 0);
                } else if (e->count > 10) {
                    e->blit2 = MBOX_NewBlit("GOLD", x, 0);
                } else {
                    e->blit2 = MBOX_NewBlit("JUNK", x, 0);
                }
                break;
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
                e->blit1 = MBOX_NewBlit(nam, x, 0);
                e->blit2 = MBOX_NewBlit("SPECIALS", x, 0);
                break;
            case 10:
                e->blit1 = MBOX_NewBlit(nam, x, 0);
                e->blit2 = MBOX_NewBlit("RUNESTONE", x, 0);
                break;
            case 15:
                e->blit1 = MBOX_NewBlit(nam, x, 0);
                e->blit2 = MBOX_NewBlit("CRYSTAL", x, 0);
                break;
            case 16:
                e->blit1 = MBOX_NewBlit(nam, x, 0);
                e->blit2 = MBOX_NewBlit("GOLDNICON", x, 0);
                break;
            case 13:
                e->blit1 = MBOX_NewBlit(nam, x, 0);
                e->blit2 = MBOX_NewBlit("LEGEND", x, 0);
                break;
            default:
                e->state = 0;
                return;
            }
            p = gotItBlit1Ptr(e);
            if (*p) {
                MBBlitSetSize((void *)*p, 0x80, 0);
                MBBlitSetPos((void *)*p, x, 0x180, 63980.0f);
            }
            p = gotItBlit2Ptr(e);
            if (*p) {
                MBBlitSetSize((void *)*p, 0x80, 0);
                MBBlitSetPos((void *)*p, x, 0x190, 63979.0f);
            }
            e->state++;
            break;
        }
    }
}


static inline void freeHandle(void **p) {
    if (*p != NULL) {
        MBRemoveBlit((void *)*p);
        *p = NULL;
    }
}

void kill_got_it(s32 player) {
    s32 i;

    for (i = 0; i < GOT_ITS; i++) {
        if (player == got_it[i].player) {
            got_it[i].state = 0;
            freeHandle(&got_it[i].blit1);
            freeHandle(&got_it[i].blit2);
        }
    }
}


void add_got_it(s32 who, s32 what, s32 value) {
    GotIt *p;
    s32 i;

    p = ((GotIt *)got_it);
#ifdef PLATFORM_PC
    if (what == 10 || what == 13 || what == 15 || what == 16) {   /* tower.c shows these above every hero who gets them, the finder too: once is enough */
        for (i = 0; i < GOT_ITS; i++) {
            if (p[i].player == who && p[i].type == what && p[i].state >= 1 && p[i].state <= 3) {
                if (p[i].state == 3) {
                    p[i].timer = 90;
                }
                return;
            }
        }
    }
#endif
    for (i = 0; i < GOT_ITS; i++, p++) {
        if (p->state == 0) {
            break;
        }
    }
    if (i >= GOT_ITS) {
        return;
    }
    switch (what) {
    case 1: case 2: case 3: case 4: case 5:
    case 6: case 7: case 8: case 9: case 10:
    case 13:
    case 15: case 16:
        p->state = 1;
        p->player = who;
        p->type = what;
        p->count = value;
        p->timer = 0;
        break;
    }
}


void init_got_it(void) {
    GotIt *p;
    s32 i;

    p = ((GotIt *)got_it);
    for (i = 0; i < GOT_ITS; i++, p++) {
        p->state = 0;
        if (p->blit2 != NULL) {
            MBRemoveBlit(p->blit2);
            p->blit2 = NULL;
        }
        if (p->blit1 != NULL) {
            MBRemoveBlit(p->blit1);
            p->blit1 = NULL;
        }
    }
}

void UpdatePlayerWorldMat(Player *pp, s32 offsets) {
    u8 *obj = (u8 *)pp;
    if (!(((Player *)obj)->hud_flags & 0x20)) {
        UpdateObjWorldMat((OBJGRP*)(obj + offsetof(Player, mat)));
        if (offsets != 0) {
            UpdateObjOffsets((OBJGRP*)(obj + offsetof(Player, mat)), ((Player *)obj)->anchor_fwd, ((Player *)obj)->anchor_pos);
        }
    }
}


// Xbox mini_inventory_set_selection_info. label_string = name of the first
// mini_inv_items entry whose type and flags match the selected powerup;
// the last entry's name when the scan runs past mini_inv_item_count.
static inline void mini_inventory_set_selection_info(s32 player, s32 n) {
    Player *p = &players[player];
    MiniInvState *sel = &mini_inv[player];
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
        mini_inv[player].label_string = name;
    }
}

#ifdef PLATFORM_PC
/* a hero of another PC (net_game.c): their item bar is shown as it stands there. One byte: 0 closed, else the name's line
   in mini_inv_items + 1, and 0x80 while the item is in use */
int pc_item_bar(int num) {
    const MiniInvState *sel = &mini_inv[num];
    s32 j;
    if (sel->state != 1 || sel->selection < 0 || sel->label_string == NULL) {
        return 0;
    }
    for (j = 0; j < mini_inv_item_count; j++) {
        if (mini_inv_items[j].name == sel->label_string) {
            return (j + 1) | (players[num].powerup_state[sel->selection] == 2 ? 0x80 : 0);
        }
    }
    return 0;
}
/* the item's name above the hero's panel, never into the next one */
static void pc_item_label(s32 num, s32 y, s32 glow) {
    char *name = mini_inv[num].label_string;
    s32 compact = pc_cols_compact();
    s32 x = compact ? box_lx[num] + 6 : mini_inv[num].center_x[0] + 0xC;
    f32 room = compact ? PC_PANEL_W - 10.0f : 100.0f;
    f32 scale = 0.45f, wide = FontStringWidth(name, 6, 0.45f);
    PC_COLS(compact ? PC_COLS_COMPACT : pc_cols_now());
    if (wide > room) {
        scale *= room / wide;
    }
    if (glow) {
        DrawGlowText(scale, x, y, name);
    } else {
        DrawTextScaled(x, y, 6, 0xFFFFFF, scale, name);
    }
}
/* itembar.c: the item chosen in the PC's own bar or grid; the other PCs show its name while it is `on` (pc_item_bar) */
void pc_item_shown(int num, int slot, int on) {
    MiniInvState *sel = &mini_inv[num];
    if (slot >= 0 && sel->selection != slot) {
        sel->selection = slot;
    }
    sel->state = on && slot >= 0;
    if (sel->state) {
        mini_inventory_set_selection_info(num, mini_inv_item_count);
    }
}
static void pc_item_bar_remote(s32 num) {
    MiniInvState *sel = &mini_inv[num];
    s32 bar = net_item_bar(num);
    s32 j = (bar & 0x7F) - 1;
    if (j < 0 || j >= mini_inv_item_count) {
        sel->state = 0;
        return;
    }
    sel->state = 1;
    sel->label_string = mini_inv_items[j].name;
    pc_item_label(num, sel->center_y[0] - 0x19, bar & 0x80);
}
int pc_items_grid_open(int num);   /* port/host/itembar.c */
int pc_items_open(int num) { return pc_items_style(num) != 0 ? pc_items_grid_open(num) : mini_inv[num].state != 0; }
const char *pc_items_label(int num) { return mini_inv[num].label_string != NULL ? mini_inv[num].label_string : "-"; }
#endif

#ifdef PLATFORM_PC
int pc_pad_wheel_port(void);      /* port/sdk/pad.c */
int controls_pad_hero(int pad);   /* controls.c */
/* the mouse wheel, on Previous or Next Item, with the bar closed or still rising: it opens the bar at the item chosen last,
   and moves on from there at once. Keys and controllers need Open or Use Item first, as in the original */
static void pc_item_wheel(s32 plyr) {
    Player *pp = &players[plyr];
    MiniInvState *sel = &mini_inv[plyr];
    s32 r = sel->selection, port = pc_pad_wheel_port();
    u32 turn = PlayerControl[plyr].edges & 0x30000000;
    if (turn == 0 || (sel->state != 0 && sel->state != 2) || port < 0 || controls_pad_hero(port) != plyr) {
        return;
    }
    if (sel->state == 2 || r < 0 || 0.0 == pp->powerup[r].timeleft) {
        r = turn & 0x10000000 ? mini_inventory_find_previous_selectable_item(plyr) : mini_inventory_find_next_selectable_item(plyr);
    }
    if (r < 0) {   /* nothing carried */
        return;
    }
    if (sel->state == 0) {
        AudioCursorV();
        sel->state = 2;
        sel->transition_counter = 0;
    } else {
        AudioCursorH();
    }
    sel->selection = r;
    mini_inventory_set_selection_info(plyr, mini_inv_item_count);
}
#endif

void mini_inventory_update(s32 plyr) {
    Player *pp = &players[plyr];
    MiniInvState *sel;
    u8 changed;
    s32 r;

    if (game_mode != 0x4010 || paused != 0) {
        return;
    }
#ifdef PLATFORM_PC
    if (net_remote(plyr)) {
        pc_item_bar_remote(plyr);
        return;
    }
    pc_items_frame(plyr, pc_items_style(plyr));   /* the PC's own bar and grid (itembar.c) */
    if (pc_items_style(plyr) != 0) {
        return;
    }
    pc_item_wheel(plyr);
#endif
    sel = &mini_inv[plyr];
    changed = 0;
    if (sel->state == 1) {
        if (0.0 == pp->powerup[sel->selection].timeleft || (PlayerControl[plyr].edges & 0x10000000)) {
            AudioCursorH();
            changed = 1;
            r = mini_inventory_find_previous_selectable_item(plyr);
            if (r == -1) {
                sel->state = 3;
                sel->transition_counter = 0;
            } else {
                sel->selection = r;
            }
        }
        if (PlayerControl[plyr].edges & 0x20000000) {
            AudioCursorH();
            changed = 1;
            r = mini_inventory_find_next_selectable_item(plyr);
            if (r == -1) {
                sel->selection = -1;
                sel->state = 3;
                sel->transition_counter = 0;
            } else {
                sel->selection = r;
            }
        }
        if (PlayerControl[plyr].edges & 0x40000000) {
            AudioCursorSelect();
            if (pp->powerup_state[sel->selection] != 2) {
                pp->powerup_state[sel->selection] = 2;
            } else {
                pp->powerup_state[sel->selection] = 3;
            }
        }
        if ((PlayerControl[plyr].edges & 0x80000000) && sel->state == 1) {
            AudioCursorV();
            sel->state = 3;
            changed = 1;
            sel->transition_counter = 0;
        }
    } else if (PlayerControl[plyr].edges & 0x40000000) {
        AudioCursorV();
        if (sel->state == 0) {
            if (sel->selection == -1) {
                r = mini_inventory_find_previous_selectable_item(plyr);
                if (r >= 0) {
                    sel->selection = r;
                    mini_inventory_set_selection_info(plyr, mini_inv_item_count);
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
            sel->transition_counter += vb_elapsed * 4;
            if (sel->transition_counter > 0x80) {
                sel->transition_counter = 0x80;
            }
        } else {
            sel->state = 1;
        }
        break;
    case 1:
        mini_inventory_draw_label(plyr);
        if (changed) {
            mini_inventory_set_selection_info(plyr, mini_inv_item_count);
        }
        break;
    case 3:
        if (sel->transition_counter < 0x80) {
            sel->transition_counter += vb_elapsed * 4;
            if (sel->transition_counter > 0x80) {
                sel->transition_counter = 0x80;
            }
        } else {
            sel->state = 0;
        }
        break;
    }
}

void mini_inventory_draw_label(s32 plyr) {
    MiniInvState *e = &mini_inv[plyr];
    if (mini_inv[plyr].label_string != NULL) {
        s32 x = mini_inv[plyr].center_x[0] + 0xC;
        s32 y = mini_inv[plyr].center_y[0] - 0x19;
        y += 0x80 - e->transition_counter;
#ifdef PLATFORM_PC
        pc_item_label(plyr, y, players[plyr].powerup_state[e->selection] == 2);
        return;
#endif
        switch (players[plyr].powerup_state[e->selection]) {
        case 1:
        case 3:
            DrawTextScaled(x, y, 6, 0xFFFFFF, 0.45f, mini_inv[plyr].label_string);
            break;
        case 2:
            DrawGlowText(0.45f, x, y, mini_inv[plyr].label_string);
            break;
        }
    }
}


s32 mini_inventory_find_previous_selectable_item(s32 plyr) {
    s32 cur = mini_inv[plyr].selection;
    Player *p = ((Player *)players + (plyr));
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
s32 mini_inventory_find_next_selectable_item(s32 plyr) {
    s32 cur = mini_inv[plyr].selection;
    Player *p = ((Player *)players + (plyr));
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

/* Xbox mini_inventory_reset (void, 0x29 bytes, first of the Xbox
 * mini_inventory_* group; GC emits the group reversed). The 3-parameter Xbox
 * mini_inventory_setup is inlined in the HUD blit setup above. */
void mini_inventory_reset(void) {
    inventory_model = 0;
    inventory_model = MBOX_LoadModelFixed("INVENTORY", 0, 0, 0, -1);
    ShopLoadData();
}

