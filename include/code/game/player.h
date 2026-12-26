#ifndef CODE_GAME_PLAYER_H
#define CODE_GAME_PLAYER_H

#include "types.h"
#include "game/atree.h"
#include "game/objgrp.h"
#include "game/skinfx.h"
#include "game/worldobj.h"

struct item;

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Player record: players[4] (.bss 0x80275AE0, 0xCD70 bytes, stride 0x335C =
 * sizeof(Player)).
 *
 * Xbox counterpart: `struct player` (0x6140, misc.h) with `struct P_SAVE`
 * (0x2A74). GC keeps the Xbox field order. The size differs in two places:
 * powerups[]/powerup_states[] hold 11 slots instead of 32 (0x164 bytes less),
 * and P_SAVE_STUFF is 0xF0 bytes instead of 0x254, which makes PlayerSave
 * 0x1434 instead of 0x2A74 (save and save_backup). 0x164 + 2 * 0x1640 =
 * 0x2DE4 = 0x6140 - 0x335C.
 *
 * Offsets checked in the built objects:
 *   0x004 class_id, 0x00C character, 0x124 flags & 0x400: sounds.c
 *         AudioWithName (lwz 4/12/292)
 *   0x044 pos[3]: auxscreen.c calc_wizard_pos (lfs 68/72/76)
 *   0xDD0 save.stuff[]: player_store_in_save (character * 240)
 */

/* The 16 characters: Xbox enum e_p_type (misc.h), the declared type of
 * player.type (GC char_type). Player.character (Xbox alttype) holds 0..15 and
 * selects save.stuff[]/atts[]/stats[]; char_type is character with 8
 * subtracted when >= 8 (player.c setPlayerCharacter). No GC code names the
 * enumerators. */
enum PlayerCharType {
    PLYR_WARRIOR   = 0,
    PLYR_VALKYRIE  = 1,
    PLYR_WIZARD    = 2,
    PLYR_ARCHER    = 3,
    PLYR_DWARF     = 4,
    PLYR_KNIGHT    = 5,
    PLYR_SORCERESS = 6,
    PLYR_JESTER    = 7,
    PLYR_MINOTAUR  = 8,
    PLYR_FALCONESS = 9,
    PLYR_JACKAL    = 10,
    PLYR_TIGRESS   = 11,
    PLYR_OGRE      = 12,
    PLYR_UNICORN   = 13,
    PLYR_MEDUSA    = 14,
    PLYR_HYENA     = 15
};

/* Active powerup slot, Xbox struct P_POWERUP (field names from the PDB); 11 per
 * player at +0x130 (the loops in PlayerUsePowerup and PlayerAddPowerup
 * run to 11). timeleft: 0 = free slot, < 0 = no time limit; it counts down by
 * SPF in PlayerProcessPowerups. attributeadd: added to magic_power
 * (type 8) or light_range (type 7) each frame; PlayerUsePowerup
 * subtracts uses from it and frees the slot when it reaches 0. Type 9 with
 * specialflags 0x100000 is the Mikey powerup (PlayerProcessMikeyPUP); a mask
 * with 0x8 set copies timeleft to MaxStopTime (PlayerAddPowerup). */
typedef struct PlayerPowerup {
    /* 0x00 */ f32 timeleft;         /* time remaining; 0 = free slot, < 0 = permanent */
    /* 0x04 */ s32 type;             /* powerup class (9 = flagged specials) */
    /* 0x08 */ f32 attributeadd;     /* stat-boost amount; also charge count for weapons */
    /* 0x0C */ u32 specialflags;     /* subtype/flags mask */
} PlayerPowerup;                     /* size 0x10 */

/*
 * Per-character progression slot. Player.save.stuff is an array of 16 of these,
 * indexed by Player.character. Size 0xF0: hide_rune_stones (auxscreen.c) and
 * player_store_in_save index it with `mulli 240`; the 16 records run from
 * Player+0xDD0 to 0x1CD0, where save.waves starts.
 *
 * Xbox counterpart: P_SAVE_STUFF (0x254). Its fields up to gold sit at the same
 * offsets (potions, keys, shards, runes, legend_items, npowerups,
 * rune/legend_attempt1/2, boss_attempt1/2, garg_items[3], crystals[8],
 * gold @0x30) and the names up to boss_attempt2 are the Xbox ones; GC then
 * holds 11 powerups (0xB0) where Xbox holds 32.
 *
 * garg_items has 3 entries, matching max_garg_items[3] (tower.c); crystals
 * has 9 (Xbox 8 plus its alignment halfword), matching MAX_CRYSTALS[9]: the
 * PS2 draw_inventory_panel reads crystals[1..8] at 0x1E + 2 * i, as GC's does.
 * Both are signed (tower.c tests v < 0). Names: Xbox P_SAVE_STUFF, and the
 * PS2 PlayerNumGargItems/PlayerNumCrystals read +0x18 and +0x1E of the
 * stuff record.
 */
typedef struct PlayerCharSave {
    /* 0x00 */ s16 potions;          /* saved item_body_hi [player_store_in_save] */
    /* 0x02 */ s16 keys;             /* saved item_body_lo [player_store_in_save] */
    /* 0x04 */ u16 shards;           /* bit per world, set for a boss kill (PS2 BossDeath -> PlayerGiveShard) */
    /* 0x06 */ u16 runes;            /* bit per rune stone (13), set on pickup (PS2 GrabPowerup -> PlayerGiveRune) */
    /* 0x08 */ u16 legend_items;     /* bit per world [tower.c PlayerGiveLegendItem] */
    /* 0x0A */ s16 npowerups;        /* absolute Player+0xDDA, saved active count */
    /* 0x0C */ u16 rune_attempt1;    /* rune's level finished once [PlayersSetWaveFinished; next_rune_hint] */
    /* 0x0E */ u16 rune_attempt2;    /* rune's level finished again */
    /* 0x10 */ u16 legend_attempt1;  /* legend item's level finished once [PlayersSetWaveFinished; next_legend_hint] */
    /* 0x12 */ u16 legend_attempt2;  /* legend item's level finished again */
    /* 0x14 */ u16 boss_attempt1;    /* pass-1 tier [options.c next_boss_hint] */
    /* 0x16 */ u16 boss_attempt2;    /* pass-2 tier [options.c next_boss_hint] */
    /* 0x18 */ s16 garg_items[3];   /* absolute Player+0xDE8; signed lha/lhax */
    /* 0x1E */ s16 crystals[9];   /* absolute Player+0xDEE; signed lha/lhax */
    /* 0x30 */ s32 gold;            /* absolute Player+0xE00 [player_store_in_save] */
    /* 0x34 */ PlayerPowerup powerups[11]; /* saved image of Player.powerup[11]:
                                      * player_store_in_save copies 0xB0 bytes
                                      * from Player+0x130 to stuff[c]+0x34 and
                                      * player_get_from_save copies the same
                                      * 0xB0 back, and 0xB0 = 11 * sizeof
                                      * PlayerPowerup exactly */
    /* 0xE4 */ u8 powerup_states[11]; /* not accessed on GC (the save copies only
                                      * powerups); Xbox P_SAVE_STUFF follows powerups
                                      * with powerup_states, and Player.powerup_state
                                      * is 11 bytes at the same place after powerup[11] */
    /* 0xEF */ u8 pad_EF;            /* alignment */
} PlayerCharSave;                    /* size 0xF0 */

/*
 * Per-character stat tally: Xbox struct P_SAVE_STATS (0x1C, Id=3351), same size
 * and field names. Player.save.stats[16] is indexed by Player.character and
 * sits at save+0x190 (Player+0xC10..0xDD0), right before save.stuff, as in the
 * Xbox P_SAVE.
 *
 * GC readers: gamemain.c do_stats_display and shop.c show enemies_killed,
 * generators_destroyed, gold_found and total_playtime (an f32 that do_players
 * advances by vb_elapsed and the stats screen divides by 60.0f); items.c adds
 * to gold_found. No GC code reads +0x04/+0x08/+0x0C; their names are the Xbox
 * ones.
 */
typedef struct PlayerCharStats {
    /* 0x00 */ s32 enemies_killed;
    /* 0x04 */ s32 generals_killed;      /* no GC reader */
    /* 0x08 */ s32 golems_killed;        /* no GC reader */
    /* 0x0C */ s32 bosses_killed;        /* no GC reader */
    /* 0x10 */ s32 generators_destroyed;
    /* 0x14 */ s32 gold_found;
    /* 0x18 */ f32 total_playtime;       /* frame ticks */
} PlayerCharStats;                       /* size 0x1C */

/* Xbox enum player_action_type (misc.h), the declared type of the Xbox
 * player.action/daction fields. GC evidence: PlayerAttackType (action.c)
 * groups 4..7 and 8 (P_DEFENDL..P_DEFENDF, P_SHOVE) and splits the attack band
 * at 32/39/44/60/62/71/79/86, edges of the enum's groups; DoPlayerAction's
 * jump table covers 0..149 (`cmplwi 149`), P_NACTIONS included. */
typedef enum player_action_type {
    P_READY = 0,
    P_IDLE1 = 1,
    P_IDLE2 = 2,
    P_IDLE2_LOOP = 3,
    P_DEFENDL = 4,
    P_DEFENDR = 5,
    P_DEFENDB = 6,
    P_DEFENDF = 7,
    P_SHOVE = 8,
    P_STRAFE_WLKF = 9,
    P_STRAFE_WLKF2 = 10,
    P_STRAFE_WLKB = 11,
    P_STRAFE_WLKB2 = 12,
    P_STRAFE_WLKL = 13,
    P_STRAFE_WLKL2 = 14,
    P_STRAFE_WLKR = 15,
    P_STRAFE_WLKR2 = 16,
    P_WALK = 17,
    P_WALK2 = 18,
    P_RUN = 19,
    P_RUN2 = 20,
    P_SHIELD_READY = 21,
    P_SHIELD_RUN = 22,
    P_PIVOTL = 23,
    P_PIVOTR = 24,
    P_PUSH = 25,
    P_PUSHED = 26,
    P_HIT_REACT = 27,
    P_PICKUP = 28,
    P_DEATHGRAB = 29,
    P_DEATHGRAB2 = 30,
    P_DEATHGRAB_R = 31,
    P_ATTACK_SLOW = 32,
    P_ATTACK_SLOW1 = 33,
    P_ATTACK_SLOW1_R = 34,
    P_ATTACK_PWRA_CLOSE = 35,
    P_ATTACK_PWRA_CLOSE_R = 36,
    P_ATTACK_PWRA_MED = 37,
    P_ATTACK_PWRA_MED_R = 38,
    P_ATTACK_QUICK = 39,
    P_ATTACK_QUICK2 = 40,
    P_ATTACK_QUICK3 = 41,
    P_ATTACK_QUICK2_R = 42,
    P_ATTACK_QUICK3_R = 43,
    P_ATTACK_RIGHT = 44,
    P_ATTACK_RIGHT2 = 45,
    P_ATTACK_RIGHT_R = 46,
    P_ATTACK_RIGHT2_R = 47,
    P_ATTACK_LEFT = 48,
    P_ATTACK_LEFT2 = 49,
    P_ATTACK_LEFT_R = 50,
    P_ATTACK_LEFT2_R = 51,
    P_ATTACK_180 = 52,
    P_ATTACK_1802 = 53,
    P_ATTACK_180_R = 54,
    P_ATTACK_1802_R = 55,
    P_ATTACK_180L = 56,
    P_ATTACK_180L2 = 57,
    P_ATTACK_180L_R = 58,
    P_ATTACK_180L2_R = 59,
    P_ATTACK_360 = 60,
    P_ATTACK_360_R = 61,
    P_ATTACK_STEP = 62,
    P_ATTACK_STEP2 = 63,
    P_ATTACK_STEP3 = 64,
    P_ATTACK_STEP2_R = 65,
    P_ATTACK_STEP3_R = 66,
    P_ATTACK_Q3TOSTEP1 = 67,
    P_ATTACK_Q3TOSTEP1_R = 68,
    P_ATTACK_WALK2 = 69,
    P_ATTACK_WALK2_R = 70,
    P_STRAFE_ATKF = 71,
    P_STRAFE_ATKF2 = 72,
    P_STRAFE_ATKB = 73,
    P_STRAFE_ATKB2 = 74,
    P_STRAFE_ATKL = 75,
    P_STRAFE_ATKL2 = 76,
    P_STRAFE_ATKR = 77,
    P_STRAFE_ATKR2 = 78,
    P_ATTACK_LOW = 79,
    P_ATTACK_LOW2 = 80,
    P_ATTACK_LOW_R = 81,
    P_ATTACK_KICK = 82,
    P_ATTACK_KICK_R = 83,
    P_ATTACK_PWRA_LOW = 84,
    P_ATTACK_PWRA_LOW_R = 85,
    P_ATTACK_PWRB = 86,
    P_ATTACK_PWRC = 87,
    P_COMBO_ACTIVE1 = 88,
    P_COMBO_ACTIVE2 = 89,
    P_COMBO_ACTIVE3 = 90,
    P_THROW = 91,
    P_THROWQ = 92,
    P_THROW2 = 93,
    P_THROW2Q = 94,
    P_THROW_RELEASE = 95,
    P_THROW2_RELEASE = 96,
    P_THROW_RECOVER = 97,
    P_THROW2_RECOVER = 98,
    P_ATTACK_PWRA_THROW = 99,
    P_ATTACK_PWRA_THROW_R = 100,
    P_THROW_STEP = 101,
    P_THROW_STEP2 = 102,
    P_FIREL = 103,
    P_FIRER = 104,
    P_FIREL_R = 105,
    P_FIRER_R = 106,
    P_SSHOT = 107,
    P_SSHOT2 = 108,
    P_SSHOT_R = 109,
    P_BREATHE = 110,
    P_BREATHE_R = 111,
    P_HAMMER = 112,
    P_HAMMER_R = 113,
    P_LAST_ATTACK = 114,
    P_USE_MAGIC = 115,
    P_MAGIC_RELEASE = 116,
    P_THROW_MAGIC = 117,
    P_THROW_MAGIC_RELEASE = 118,
    P_DEFEND1 = 119,
    P_DEFEND2 = 120,
    P_DEFEND3 = 121,
    P_DEATH_REACT = 122,
    P_VICTORY = 123,
    P_ACTION_START = 124,
    P_ACTION_INIT = 125,
    P_ACTION_DEATH = 126,
    P_STUN_REACT = 127,
    P_STUCK = 128,
    P_SPIKE_HIT = 129,
    P_KNOCKBACK = 130,
    P_FALL_DOWN = 131,
    P_GET_UP = 132,
    P_FALL_DOWN_FWD = 133,
    P_GET_UP_FWD = 134,
    P_WHIRLWIND = 135,
    P_COMBO_WAR1 = 136,
    P_COMBO_WAR2 = 137,
    P_COMBO_WAR3 = 138,
    P_COMBO_VAL = 139,
    P_COMBO_WIZ = 140,
    P_COMBO_ARC = 141,
    P_COMBO_DWF1 = 142,
    P_COMBO_DWF2 = 143,
    P_COMBO_DWF3 = 144,
    P_COMBO_KNI = 145,
    P_COMBO_SOR = 146,
    P_COMBO_JES = 147,
    P_GRABBED = 148,
    P_NACTIONS = 149,
} player_action_type;

/* Persistent player image: Xbox struct P_SAVE, same field order and names.
 * GC's 0xF0-byte stuff[] records (Xbox P_SAVE_STUFF is 0x254) make it 0x1434
 * bytes instead of 0x2A74. player_store_in_save copies the whole image
 * (save = save_backup). The live health/exp/gold fields follow it in Player.
 *
 * atts[]: Xbox P_SAVE_ATTS (0x18). player_store_in_save writes exp and health;
 * PlayerUpdateAtts adds each *_add to the matching att_* (capped at 999), and
 * PlayerIncFight/Armor/Magic/Speed raise them. */
typedef struct PlayerSaveAttributes {
    s32 exp;
    f32 health;
    f32 fight_add;
    f32 armor_add;
    f32 magic_add;
    f32 speed_add;
} PlayerSaveAttributes;

typedef struct PlayerSave {
    /* 0x0000 */ char name[8];
    /* 0x0008 */ s16 last_alttype;
    /* 0x000A */ s8 last_color;
    /* 0x000B */ s8 saved;
    /* 0x000C */ u16 class_unlock;
    /* 0x000E */ u16 leveltot;
    /* 0x0010 */ PlayerSaveAttributes atts[16];
    /* 0x0190 */ PlayerCharStats stats[16];
    /* 0x0350 */ PlayerCharSave stuff[16];
    /* 0x1250 */ u8 waves[16][14];
    /* 0x1330 */ u8 control_scheme;
    /* 0x1331 */ u8 control_rumble;
    /* 0x1332 */ u8 control_autoattack;
    /* 0x1333 */ u8 control_autoaim;
    /* 0x1334 */ u8 help_disp[256];
} PlayerSave;

/*
 * Xbox PDB cross-reference (research/xbox_symbols/misc.h, struct player,
 * Id=3258).  GC keeps the Xbox layout exactly up to powerups[] (GC has 11
 * slots, Xbox 32); from `npowerups` (GC 0x1EC) to the end of `shop_dspeed`
 * (GC 0xA7C) every field sits at Xbox offset - 0x164, and the tail after
 * save_backup is anchored from the end of the record (Xbox offset - 0x2DE4).
 * Fields not named after the PDB, with the PDB name of each (offsets checked
 * by the deltas above):
 *   class_id=plyr_color  char_type=type  character=alttype  respawn_char=seltype
 *   mat/pos/col_pos/effectpos/node/objgrp_flags = OBJGRP objgrp
 *     (worldmat[4][4], attn_pos[4], coll_pos[4], node, flags)
 *   angles=pyr  beacon_pos=rootpos
 *   saved_pos=savepos  prev_state=pstate  hidden_code=hidden
 *   att_fight..oldpowerused = P_ATTRIBUTES atts (base_fight, base_armor,
 *     base_magic, base_speed, fight, armor, magic, speed, missiledmg,
 *     missilespd, damagetype, armortype, special, powerused, oldpowerused)
 *   timer_pain..timer_idle2 = PLAYERTIMERS timer (pain, exit, stats,
 *     heartbeat, name, move, reflect, block, idle1, idle2)
 *   grab_partner=partner  grab_pending=dpartner  hand_node=rhand
 *   weapon_node=head  grab_node=dummy  weaphold_node=weapnode
 *   weaphold_tree=weapfxtree  pup_object=shield  shield_object=weapspecial
 *   wand_object=helmet  death_effect=specialfx  marker_object=ittag
 *   geo_handle=model
 *   texmod_id=weap_texmod  power_target=power  power_level=powcur
 *   exit_dest=next_level  quest_state=quest_item  anchor_pos=attn_offset
 *   anchor_fwd=coll_offset  col_radius=rad  col_height=hht  light_vec=pushed
 *   light_vel=push_next  vel=knockback  prev_pos=prevpos  dpos=ddpos
 *   move_yaw=faceang
 *   collision_item=colitem  special_collision_item=colexit  speech_req=grabbed
 *   floor_base=floory  floor_cur=watery  hit_damage=damage
 *   hit_force=damagedir  floor_fx_time=wobjhittime
 *   combo_fade=attack_start_time  act_bits=attack_flag  melee_yaw=attack_dang
 *   coll_flags=attack_target  hit_streak=kill_enemies_only
 *   pain_accum=total_damage  got_type=show_crystal_idx
 *   got_timer=show_crystal_time  got_count=numcoins
 *   fall_frames=close_kill_count  fall_time=close_kill_time
 *   transport_pos=trans_pos  idle_timer=touching_exit
 *   throw_str=magic_hold_frames  skinfx_on=didskinfx  speak_kind=specialaction
 *   speak_done=halo_flag  grab_flags=step_flag  hud_flags=anim_flag
 *   hud_flags2=disp_flag  gem_object=hand_of_death
 *   weakening_elapsed=heartbeat  weakening_period=heartbeat_max
 *   combo_cd=prev_frame  camera_limit=limscr_res  display_mode=disp_mode
 *   runes=shards  shards=runes (PDB order is shards then runes)  level=lv
 *   intower=has_played  world_text_active=getname_state
 *   world_name_len=getname_index  world_name_tail=getname_char
 *   motion_state=mstate  motion_state_save=pmstate
 *   meter_timer=power_bar_timer  sel_step=confirm  sel_card_chan=port
 *   sel_card_slot=slot  sel_save_file=cur_file  sel_file_cursor=save_file
 */
typedef struct Player {
    /* 0x0000 */ s32 index;          /* player index (Xbox: player.index@0) */
    /* 0x0004 */ s32 class_id;       /* costume (Xbox plyr_color): select.c stores the costume pick */
    /* 0x0008 */ s32 char_type;      /* base class 0..7: character, minus 8 if >= 8 */
    /* 0x000C */ s32 character;      /* PlayerCharType 0..15; indexes save.stuff/atts/stats */
    /* 0x0010 */ s32 respawn_char;   /* character shown while dead/selecting [player.c] */
#ifdef PC_PTR8
    s32 pad_0014;                 /* mat to objgrp_flags are an OBJGRP, so they start at a multiple of 8 */
#endif
    /* 0x0014 */ f32 mat[12];        /* world orient+pos matrix (GetObjWorldMat arg) [player.c] */
    /* 0x0044 */ f32 pos[4];         /* world position x,y,z (VERIFIED lfs @68/72/76);
                                      * [3] is Xbox OBJGRP.worldmat[3][3], not accessed */
    /* 0x0054 */ f32 col_pos[4];     /* collision/screen query position [player.c];
                                      * Xbox OBJGRP.attn_pos[4], [3] not accessed */
    /* 0x0064 */ f32 effectpos[4];   /* effect/attach position [sfx.c grid pass];
                                      * Xbox OBJGRP.coll_pos[4], [3] not accessed */
    /* 0x0074 */ struct mbnode* node;           /* scene node (parent/grab reparent target) [player.c] */
    /* 0x0078 */ s32 objgrp_flags;      /* cleared beside p->node in load_player /
                                      * remove_player_geo (VERIFIED: not padding --
                                      * teardown zero-block) [player.c] */
    /* 0x007C */ struct atree atree;  /* player model tree, ends at 0xC4 */
    /* 0x00C4 */ f32 angles[3];      /* orientation angles fed to CreateYPRMatrix(&mat,
                                      * &angles); angles[1] is the heading/yaw written
                                      * beside p->move_yaw (VERIFIED: pmotion.c passes
                                      * (f32*)(p+0xC4) as the second CreateYPRMatrix
                                      * argument, and stores `heading` at +0xC8).
                                      * pmotion.c's own sites stay raw on purpose: the
                                      * target shares one p+0xC4 base between the store
                                      * and the call argument, and any member form
                                      * splits that web (+45 insns in PlayerMotion --
                                      * identical delta for array-index, scalar-index
                                      * and three-scalar forms) [pmotion.c/player.c] */
    /* 0x00D0 */ f32 beacon_pos[3];  /* platform-relative display pos [player.c] */
    /* 0x00DC */ f32 saved_pos[3];   /* pos saved across parent/grab [player.c] */
    /* 0x00E8 */ s32 state;          /* player state: 0=none 1=active 2=... (VERIFIED @232) */
    /* 0x00EC */ s32 prev_state;     /* last frame's state [player.c do_players] */
    /* 0x00F0 */ char* hidden_code;  /* active hidden-char code ptr, cmp player_sumner_desc [player.c] */
    /* 0x00F4 */ f32 att_fight;      /* attribute norms 0..999 (PlayerUpdateAtts) [player.c] */
    /* 0x00F8 */ f32 att_armor;
    /* 0x00FC */ f32 att_magic;
    /* 0x0100 */ f32 att_speed;
    /* 0x0104 */ f32 stat_damage;    /* derived stats (check_player_atts) [player.c] */
    /* 0x0108 */ f32 stat_armor;     /* absorbs in damage_player via ModifyDamage */
    /* 0x010C */ f32 magic_power;    /* potion magic power/radius (= derived magic stat) */
    /* 0x0110 */ f32 light_range;    /* derived speed stat (front slice used as light range) */
    /* 0x0114 */ f32 stat_missile_dmg;  /* missile stats; magic-based for classes 2/6 */
    /* 0x0118 */ f32 stat_missile_spd;
    /* 0x011C */ s32 atts_damagetype;      /* cleared on load_player_geo [player.c] */
    /* 0x0120 */ u32 shield_flags;   /* 0x110000 masks the low-health siren [player.c] */
    /* 0x0124 */ u32 flags;          /* status flags; bit 0x400 tested (VERIFIED @292) */
    /* 0x0128 */ s32 powerused;      /* cleared with the powerup table [player.c] */
    /* 0x012C */ s32 oldpowerused;
    /* 0x0130 */ PlayerPowerup powerup[11];  /* active powerup slots [player.c] */
    /* 0x01E0 */ u8  powerup_state[11];      /* 1 fresh, 2 use-requested, 3 used [player.c] */
    /* 0x01EB */ u8  pad_01EB;
    /* 0x01EC */ s32 npowerups;      /* live powerup count; saved as PlayerCharSave.npowerups [player.c] */
    /* 0x01F0 */ s16 timer_pain;      /* generic countdowns, dec by frame delta [player.c] */
    /* 0x01F2 */ s16 timer_exit;      /* cleared when the motion driver forces state 4 and
                                      * at both DoExit resets [pmotion.c] */
    /* 0x01F4 */ s16 respawn_timer;  /* state-0 display rebuild delay [player.c] */
    /* 0x01F6 */ s16 heartbeat_timer; /* low-health heartbeat countdown [player.c] */
    /* 0x01F8 */ s16 name_timer;     /* overhead-name show timer [player.c] */
    /* 0x01FA */ s16 timer_move;
    /* 0x01FC */ s16 timer_reflect;
    /* 0x01FE */ s16 timer_block;
    /* 0x0200 */ s16 timer_idle1;     /* vibration accumulators [player.c] */
    /* 0x0202 */ s16 timer_idle2;
    /* 0x0204 */ s32 pmotion;
    /* 0x0208 */ s32 action;       /* 0x7E handshake with action anim [player.c] */
    /* 0x020C */ s32 daction;
    /* 0x0210 */ u8  actionlist[0x4A8]; /* PDB: struct ACTIONANIM actionlist[149] (8 bytes each) */
    /* 0x06B8 */ struct Player* grab_partner; /* grabbed/carried partner [pmotion.c] */
    /* 0x06BC */ struct Player* grab_pending; /* pending grab request [pmotion.c] */
    /* 0x06C0 */ char prefix[8];      /* PDB player.prefix (model name prefix) */
    /* 0x06C8 */ struct mbnode* shadow;       /* secondary MBTree node (weapon/shadow) [pmotion.c] */
    /* 0x06CC */ struct mbnode* lhand;      /* effect anchor node [pmotion.c] */
    /* 0x06D0 */ struct mbnode* hand_node;    /* off-hand FX parent: shield objects, weapon-hold tree [player.c] */
    /* 0x06D4 */ struct mbnode* weapon_node;  /* weapon FX parent: wand/gem objects, breath familiars [player.c] */
    /* 0x06D8 */ sptr glow;      /* cleared with grab_node in the teardown block [player.c] */
    /* 0x06DC */ struct mbnode* grab_node;    /* node handed to PlayerSetParent as the carry parent;
                                      * stored from the model's node in load_player and
                                      * zeroed beside it (VERIFIED: not padding -- teardown
                                      * store/clear pair) [pmotion.c/player.c] */
    /* 0x06E0 */ struct mbnode* weaphold_node;   /* node hidden/shown with the weapon-hold FX tree [player.c] */
    /* 0x06E4 */ struct atree weaphold_tree; /* runtime weapon FX, ends at 0x72C */
    /* 0x072C */ struct mbnode* pup_object;      /* held powerup weapon model [player.c] */
    /* 0x0730 */ struct mbnode* shield_object;   /* reflect/x-ray shield model (parent hand_node) [player.c] */
    /* 0x0734 */ struct mbnode* wand_object;     /* levitate/anti-death wand model (parent weapon_node) [player.c] */
    /* 0x0738 */ s32 death_effect;      /* StartDeathFX effect id, < 0 when off [player.c] */
    /* 0x073C */ struct mbnode* cloak;    /* node handle, MBRemoveNode-cleaned (VERIFIED: not padding -- remove_player_geo teardown) [player.c] */
    /* 0x0740 */ struct mbnode* marker_object;   /* overhead marker model [player.c] */
    /* 0x0744 */ sptr dmgdbgnode;      /* cleared with the attachment nodes in load_player [player.c] */
    /* 0x0748 */ struct atree familiar;   /* attached familiar [player.c PlayerProcessFamiliar] */
    /* 0x0790 */ struct atree special_anim; /* runtime powerup overlay, ends at 0x7D8 */
    /* 0x07D8 */ s32 wtreeidx;        /* PDB player.wtreeidx (no GC consumer) */
    /* 0x07DC */ struct skinfx skinfx; /* SetSkinFX/ProcessSkinFX state [player.c] */
    /* 0x07F4 */ s32 geo_handle;     /* loaded model/geo handle (load_player_model) [player.c] */
    /* 0x07F8 */ s32 texmod_id;      /* AddSpecialTexmod result, -1 when none [player.c] */
    /* 0x07FC */ f32 ambientadd;      /* rune-near display pulse [player.c] */
    /* 0x0800 */ s32 weap_trail_max;  /* PDB player.weap_trail_max; cleared in load_player_geo [player.c] */
    /* 0x0804 */ s32 weap_trail_flag; /* PDB player.weap_trail_flag; set by the attack actions [action.c] */
    /* 0x0808 */ struct mbnode* weap_trail_node[8]; /* live weapon-trail nodes; cleared by an
                                      * 8-iteration loop in load_player_geo [player.c] */
    /* 0x0828 */ f32 power_target;   /* power-meter target [player.c] */
    /* 0x082C */ f32 power_level;    /* power-meter shown level [player.c] */
    /* 0x0830 */ s32 exit_dest;      /* next-level id picked by do_exit [player.c] */
    /* 0x0834 */ s32 quest_state;    /* quest icon: 0 off, 1 pending, 2 on [player.c] */
    /* 0x0838 */ f32 anchor_pos[3];  /* attach anchor (SetParent offset base) [player.c] */
    /* 0x0844 */ f32 anchor_fwd[3];  /* attach forward vector [player.c] */
    /* 0x0850 */ f32 col_radius;     /* collision radius (FloorCollide rad) [pmotion.c] */
    /* 0x0854 */ f32 col_height;     /* collision height (FloorCollide height) [pmotion.c] */
    /* 0x0858 */ f32 light_vec[3];   /* beacon light vector (decayed) [player.c] */
    /* 0x0864 */ f32 light_vel[3];   /* beacon light velocity [player.c] */
    /* 0x0870 */ f32 vel[3];         /* world velocity: scaled by SPF into the
                                      * frame delta, decayed each frame, and impulse-loaded
                                      * from hit_force by PlayerKnockback (VERIFIED: not
                                      * padding -- integration triad + teardown zero-block)
                                      * [pmotion.c/player.c] */
    /* 0x087C */ f32 prev_pos[3];    /* position saved at the motion phase exit immediately
                                      * before the live position is advanced by dpos
                                      * [pmotion.c] */
    /* 0x0888 */ f32 dpos[3];        /* this frame's clamped position delta, stored back
                                      * after the move-limit clamps [pmotion.c/player.c] */
    /* 0x0894 */ f32 move_yaw;       /* commanded movement yaw [pmotion.c] */
    /* 0x0898 */ f32 stuntime;      /* reaction deadline on the Time time base:
                                      * set to base+1.0 (flag 0x800) or base+4.0 (flag
                                      * 0x1000) by damage_player, tested `base < field` to
                                      * force reaction 100 [pmotion.c/player.c] */
    /* 0x089C */ f32 movetime;      /* motion-state elapsed time accumulator [pmotion.c] */
    /* 0x08A0 */ f32 scrnHX;         /* col_pos on screen, clamped to +-2000 (Xbox names) [player.c, camera.c] */
    /* 0x08A4 */ f32 scrnHY;
    /* 0x08A8 */ struct item* collision_item; /* nearest item hit by the motion sweep */
    /* 0x08AC */ struct item* special_collision_item; /* nearest special pickup */
    /* 0x08B0 */ s32* speech_req;    /* queued speech request [player.c do_players] */
    /* 0x08B4 */ f32 floor_base;     /* terrain floor height under player [pmotion.c] */
    /* 0x08B8 */ f32 exit_y;      /* floor_base snapshot; compared against the player's
                                      * own height to gate the exit check [player.c] */
    /* 0x08BC */ f32 floorslope;      /* floor slope term: dpos[1]/planar-distance, or the
                                      * forward-vector cross used by PlayerNewFloor, read
                                      * back by GetAttackDir [pmotion.c] */
    /* 0x08C0 */ u32 floor_surf;    /* floor collision flag word (bit 8 = on slope) [pmotion.c] */
    /* 0x08C4 */ struct worldobj* floor_wobj; /* floor world-object cache [pmotion.c]; desc[16] at +0 doubles as the debug string */
    /* 0x08C8 */ struct worldobj* wall_wobj;  /* wall/floor hit object [pmotion.c] */
    /* 0x08CC */ f32 floor_cur;      /* active floor-fx height [pmotion.c] */
    /* 0x08D0 */ f32 hit_damage;     /* queued damage accumulator: `+= dmg` in damage_player,
                                      * gated (> eps) and re-dispatched then cleared by
                                      * PlayerKnockback (VERIFIED: not padding -- accumulate/
                                      * consume/clear triad) [pmotion.c/player.c] */
    /* 0x08D4 */ u32 damagetype;      /* world-obj flags; 0x4000 = parented [player.c] */
    /* 0x08D8 */ u32 pdamagetype;      /* action state flags [pmotion.c/player.c] */
    /* 0x08DC */ f32 hit_force[3];   /* queued knockback impulse: accumulated from the `dir`
                                      * argument of damage_player, consumed as the velocity
                                      * impulse and cleared by PlayerKnockback (VERIFIED: not
                                      * padding -- accumulate/consume/clear triad)
                                      * [pmotion.c/player.c] */
    /* 0x08E8 */ f32 fxhittime;      /* last critter-effect hit time [critter.c] */
    /* 0x08EC */ f32 floor_fx_time; /* floor hazard damage cooldown [pmotion.c] */
    /* 0x08F0 */ s32 attack_type;         /* current action id (PlayerAttacking) [player.c] */
    /* 0x08F4 */ s32 attack_btn_held;      /* cleared with attack_btn_hit in the teardown block [player.c] */
    /* 0x08F8 */ s32 attack_btn_hit;      /* zero-gate on the melee/attack branch of the motion
                                      * state machine [pmotion.c/player.c] */
    /* 0x08FC */ f32 combo_fade;     /* combo fade timestamp [pmotion.c] */
    /* 0x0900 */ u32 act_bits;       /* action request bits (SV view writes) [pmotion.c] */
    /* 0x0904 */ f32 melee_yaw;      /* melee target yaw offset [pmotion.c] */
    /* 0x0908 */ s32 attack_count;      /* non-zero selects the moving-hit anim (32) when the
                                      * player is moving and coll_flags & 5 [pmotion.c] */
    /* 0x090C */ u32 coll_flags;     /* collision state bits [pmotion.c] */
    /* 0x0910 */ f32 powsub;     /* collision score/severity [pmotion.c] */
    /* 0x0914 */ f32 bossdamage;     /* accumulated boss damage [critter.c] */
    /* 0x0918 */ s32 hit_streak;     /* consecutive-hit counter vs. a non-birthing
                                      * enemy; reset on pickup/respawn, drives the
                                      * NewHelp(22,...) taunt at streak>=10 while a
                                      * boss is active [combat.c PlayerDamagedEnemy/
                                      * PlayerDamagedItem; also reset in player.c] */
    /* 0x091C */ s32 come_to_see;      /* per-frame countdown [player.c do_players] */
    /* 0x0920 */ s32 just_killed;      /* exit-anim countdown [player.c do_players] */
    /* 0x0924 */ f32 pain_accum;     /* pain-grunt accumulator: damage_player adds
                                      * every positive `dmg` to it, plays the grunt
                                      * and subtracts 45.0 once it reaches 45.0, and
                                      * zeroes it on any grunt/poison/big-hit path;
                                      * load_player_geo zeroes it. Every GC access is a
                                      * 4-byte float [player.c] */
    /* 0x0928 */ s32 got_type;       /* last pickup: crystal/boss-item/coin id [player.c] */
    /* 0x092C */ f32 got_timer;      /* pickup ticker time left [player.c] */
    /* 0x0930 */ s32 got_count;      /* pickup running count [player.c] */
    /* 0x0934 */ s32 fall_frames;    /* fall grunt selector [player.c do_players] */
    /* 0x0938 */ f32 fall_time;      /* fall start timestamp [player.c do_players] */
    /* 0x093C */ s32 trans_away;      /* cleared in the do_players per-frame block [player.c] */
    /* 0x0940 */ s32 trans_count;
    /* 0x0944 */ f32 transport_pos[3]; /* transporter destination: copied from the transporter
                                      * object's position, then floor-collided and used as the
                                      * warp target by DoTransporter [pmotion.c] */
    /* 0x0950 */ s16 idle_timer;     /* idle speech timer [player.c do_players] */
    /* 0x0952 */ s16 need_food;      /* cleared in load_player_geo [player.c] */
    /* 0x0954 */ u16 is_it;           /* PDB player.is_it (Xbox 2744 = GC 0x954 + 356, same delta as the 0x96C mikey atree) */
    /* 0x0956 */ s16 start_magic;      /* magic/throw request bitmask: reset to 0x10, ORed with
                                      * 2 on a queued cast, tested for 2, and set to 128 once
                                      * start_magic has run [pmotion.c/player.c] */
    /* 0x0958 */ s16 throw_str;      /* potion-throw strength [player.c start_magic] */
    /* 0x095A */ s16 skinfx_on;      /* 1 while skinfx_timer > 0 [player.c] */
    /* 0x095C */ s16 speak_kind;     /* queued speech category [pmotion.c] */
    /* 0x095E */ s16 speak_done;     /* speech-already-played guard [pmotion.c/player.c] */
    /* 0x0960 */ s16 hourglass_flag;      /* mirrors flags & 8 each frame [player.c] */
    /* 0x0962 */ s16 grab_flags;     /* grab variant flags [pmotion.c/player.c] */
    /* 0x0964 */ s16 hud_flags;      /* 0x20 = attached (lha in target) [player.c] */
    /* 0x0966 */ s16 hud_flags2;     /* 1 = info written, 2 = runes written [player.c] */
    /* 0x0968 */ struct mbnode* gem_object;   /* thunder/lightning gem model [player.c] */
    /*
     * Mikey powerup block: Xbox player's `struct atree mikey_obj_atree` (0x48),
     * `struct OBJGRP mikey_objgrp` (0x68) and `short mikey_dropped_flag`.
     * mikey_objgrp.coll_pos is the alternative position that enemies range
     * against while mikey_dropped_flag > 2.
     */
    /* 0x096C */ struct atree mikey_obj_atree; /* ends at 0x9B4 */
    /* 0x09B4 */ struct OBJGRP mikey_objgrp;
    /* 0x0A1C */ s16 mikey_dropped_flag;      /* mikey powerup state machine (Xbox mikey_dropped_flag):
                                      * 0 = off, 1 = hatch pending (set when flags &
                                      * SPECIAL_MIKEY=0x100000), 2 = hatched, ++ per live tick,
                                      * 300 = despawn; enemy.c/gamemain.c read > 2 as "mikey live,
                                      * range against mikey_objgrp.coll_pos/worldmat[3] instead of
                                      * the player" [player.c PlayerProcessMikeyPUP] */
    /* 0x0A1E */ s16 hand_of_death_flag;      /* gem-object latch, flags 0x200000 (Xbox analogue slot:
                                      * hand_of_death_flag) [player.c] */
    /* 0x0A20 */ s16 health_vamp_flag;      /* gem-object latch, flags 0x400000 (Xbox analogue slot:
                                      * health_vamp_flag) [player.c] */
    /* 0x0A22 */ u8  pad_0A22[2];
    /* 0x0A24 */ s32 num_approaching; /* enemies currently inside sight range
                                      * (Xbox player.num_approaching @0xB88;
                                      * GC offset fixed by adjacent Mikey fields) */
    /* 0x0A28 */ f32 dist_offset;    /* crowding penalty added while choosing
                                      * an enemy target (Xbox @0xB8C) */
    /* 0x0A2C */ s32 weakening_elapsed; /* elapsed ticks in weakening cycle [player.c] */
    /* 0x0A30 */ s32 weakening_period; /* weakening cycle duration [player.c] */
    /* 0x0A34 */ s32 milestone[5];   /* recently visited milestone nodes [items.c] */
    /* 0x0A48 */ f32 speed_mul;      /* four motion tuning scales, all reset to 10000.0f as
                                      * four separate stores; speed_mul scales the forward
                                      * move amount and joy_mul scales the control movement
                                      * (VERIFIED: not padding -- four-store reset block)
                                      * [pmotion.c/player.c] */
    /* 0x0A4C */ f32 turn_mul;
    /* 0x0A50 */ f32 joy_mul;
    /* 0x0A54 */ f32 kb_mul;
    /* 0x0A58 */ f32 combo_cd;       /* combo effect cooldown timestamp [pmotion.c] */
    /* 0x0A5C */ s32 camera_limit;   /* camera dpos-limit result [pmotion.c] */
    /* 0x0A60 */ s32 display_mode;   /* HUD display mode (get_display_mode) [player.c] */
    /* 0x0A64 */ s32 shop_x;      /* shop-screen state machine mode (do_shop switch) [shop.c] */
    /* 0x0A68 */ s32 shop_y;      /* shop item-list cursor index (see shop.c DSPlayerView) [shop.c] */
    /* 0x0A6C */ s32 shop_sub;      /* shop staged-reveal UI timer (level-up/final-stats panels) [shop.c] */
    /* 0x0A70 */ f32 shop_dfight;      /* shop displayed-att-fight snapshot (pre-reveal animation) [shop.c] */
    /* 0x0A74 */ f32 shop_darmor;      /* shop displayed-att-armor snapshot [shop.c] */
    /* 0x0A78 */ f32 shop_dmagic;      /* shop displayed-att-magic snapshot [shop.c] */
    /* 0x0A7C */ f32 shop_dspeed;      /* shop displayed-att-speed snapshot [shop.c] */
    /* 0x0A80 */ PlayerSave save;    /* persistent character progress */
    /* 0x1EB4 */ f32 health;         /* hit points, 9999 display cap [player.c] */
    /* 0x1EB8 */ s32 keys;           /* keys carried; saved to save.stuff[].keys */
    /* 0x1EBC */ s32 numpotions;     /* potions carried; potion_type[numpotions - 1] is the top one */
    /* 0x1EC0 */ s32 exp;            /* experience points [player.c ModifyExp] */
    /* 0x1EC4 */ s32 gold;           /* gold, 99999 cap [player.c PlayerGiveGold] */
    /* 0x1EC8 */ u16 shards;         /* this run's shards, OR-ed into save.stuff[].shards */
    /* 0x1ECA */ u16 runes;          /* this run's runes, OR-ed into save.stuff[].runes */
    /* 0x1ECC */ PlayerSave save_backup; /* checkpoint copy of save */
    /* 0x3300 */ s32 potion_type[9];   /* icon index per carried potion, 1-based by item_body_hi [player.c] */
    /* 0x3324 */ s32 level;          /* character level 1..99 [player.c] */
    /* 0x3328 */ s32 intower;        /* set while active in tower [player.c] */
    /* 0x332C */ s32 world_text_active; /* overhead text state [gauntworld] */
    /* 0x3330 */ s32 world_name_len;    /* capped display-name length [gauntworld] */
    /* 0x3334 */ s32 world_name_tail;   /* displaced sixth char or '@' [gauntworld] */
    /* 0x3338 */ s32 motion_state;   /* motion/tower-exit state [player.c] */
    /* 0x333C */ s32 motion_state_save; /* motion_state stashed across a select
                                        * sub-menu; restored at every exit
                                        * [select.c], cleared beside
                                        * motion_state [player.c] */
    /* 0x3340 */ s32 power_bar_mode; /* PDB player.power_bar_mode (tail-anchored: 28 B from end on both) [player.c] */
    /* 0x3344 */ s32 meter_timer;    /* power-meter flash timer [player.c] */
    /*
     * Select-screen memory-card sub-menu state (0x3348..0x335B): the Xbox
     * s32s confirm, port, slot, cur_file, save_file at the same distance from
     * the record's end. Names here follow their use in select.c.
     */
    /* 0x3348 */ s32 sel_step;       /* sub-menu step selector AND tick timer:
                                      * switched on, stepped += 1, accumulated
                                      * += vb_elapsed vs 0x78/0x460, driven
                                      * negative vs -0x78, -1 = failed,
                                      * 1000 = card full [select.c] */
    /* 0x334C */ s32 sel_card_chan;  /* memory-card channel: 1st arg of
                                      * saveMount/saveGetFreeBytes/
                                      * MemCardCreateGaunt/add_vmu_file
                                      * [select.c] */
    /* 0x3350 */ s32 sel_card_slot;  /* memory-card slot: 2nd arg of the same
                                      * four calls, always paired with
                                      * sel_card_chan [select.c] */
    /* 0x3354 */ s32 sel_save_file;  /* save-file index: 3rd arg of
                                      * add_vmu_file, sole file arg of
                                      * PlayerLoadSaveFile/PlayerWriteSaveFile
                                      * [select.c] */
    /* 0x3358 */ s32 sel_file_cursor;/* file-list menu cursor, copied into
                                      * OPTMENU.choice by setup_sel_menu; -1 when
                                      * no entry is selected [select.c] */
} Player;                            /* size 0x335C */

/* Per-player model slot: PlayerModelData[4] (.bss 0x802753B4, 0x4C each).
 * No Xbox struct or name found for it (the Xbox name player_multiple_models
 * belongs to a separate .data table in player.c). */
typedef struct PlayerModelSlot {
    /* 0x00 */ s32 cur_class;      /* loaded class id, -1 = empty */
    /* 0x04 */ s32 cur_pad;        /* controller/costume index at load */
    /* 0x08 */ s32 cur_tier;       /* level/10 weapon tier at load */
    /* 0x0C */ uptr cur_override;   /* hidden-char name ptr at load (0 = none) */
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

/* data defined in player.c */

extern Player players[MAX_PLAYERS];
extern PlayerModelSlot PlayerModelData[MAX_PLAYERS];
extern f32 PlayerStartPos[3];
extern f32 PlayerStartYaw;
extern char player_desc[17][4];
extern char player_desc_uc[17][4];
extern char *player_color_uc[MAX_PLAYERS];
extern char *player_sumner_desc;
/* Unsized on purpose: declared here with their size (8 bytes or less), MWCC
 * puts their definitions in player.c into .sdata instead of .data. */
extern u8 heart_rate[];
extern u16 box_lx[];
extern u16 box_cx[];
extern u32 WelcomeFlag;
extern s32 key_blit_idx;
extern s32 PlayerWindowsHidden;
extern void *it_blit;
extern s32 It;
extern s32 got_max_player_sizes;
extern s32 firstgetidx;
extern s32 welcome_timer;
extern s32 RuneDispTimer;
extern s32 randpottype;
extern f32 MaxStopTime;
extern s32 inventory_model;
extern void *PlayerRootNode;

/* setup and per-frame update */
void reset_players(void);
void init_players(void);
s32 do_players(void);
void load_player_geo(s32 num);
void new_player(s32 num);
void change_player(s32 num, s32 alttype);
void clear_player(s32 num, s32 clearsave);
s32 activate_player(s32 ii);
void kill_player(s32 num);
void inactivate_player(s32 num);
void abort_player(s32 num);
void UpdatePlayerWorldMat(Player *pp, s32 offsets);
void PlayerProcessSkinFX(struct Player *pp);
BOOL PlayerSelecting(s32 idx);
void do_exit(struct Player *pp, s32 wave);
s32 do_weakening(struct Player *pp, s32 flag);
s32 all_players_go_to_same_level(void);
s32 PlayerOnMovingObject(void);
BOOL OtherPlayerOnOtherMovingObject(s32 idx, worldobj *wobj0);
void GetPlayerPos(s32 idx, f32 *pos);
void GetPlayerColPos(s32 idx, f32 *pos);
void PlayerSetGrabbed(Player *pp, void *node, f32 *offset);
void PlayerUnsetGrabbed(struct Player *pp);
void PlayerSetParent(Player *pp, void *node, f32 *offset);
void PlayerUnsetParent(struct Player *pp, s32 restorepos);
void start_magic(f32 rangemod, s32 num, f32 *pos, u32 dmgtype, s32 type);

/* health and damage */
s32 damage_player(s32 player, f32 damage, s32 sound_flag, s32 type, f32 *damagedir);
s32 player_can_be_damaged(struct Player *pp);
s32 heal_player(Player *pp, f32 amt);
void do_heal_players(f32 amount, Player *p, f32 (*mtx)[4]);
f32 player_max_health(struct Player *pp);
void PlayersRestoreHealth(void);

/* experience, gold and attributes */
s32 AddExp(s32 player, s32 xp, s32 close);
s32 ModifyExp(u8 *pp, s32 xp);
s32 ExpToLevel(s32 xp);
s32 LevelToExp(s32 lv);
void PlayerGiveGold(s32 player, s32 gold);
void check_player_atts(Player *pp);
void set_player_default_atts(s32 *pp);
void PlayerIncSpeed(Player *pp, s32 amt);
void PlayerIncMagic(Player *pp, s32 amt);
void PlayerIncArmor(Player *pp, s32 amt);
void PlayerIncFight(Player *pp, s32 amt);
void PlayerUpdateAtts(Player *pp, s32 alttype, PlayerSaveAttributes *atts);

/* powerups */
void PlayerProcessPowerups(Player *pp);
void PlayerProcessFamiliar(Player *pp);
void PlayerProcessMikeyPUP(Player *pp);
s32 PlayerUsePowerup(Player *pp, s32 type, s32 flags, f32 dvalue);
void PlayerAddPowerup(Player *pp, s32 type, s32 properties, f32 value, f32 duration);
void AppendBigapePowerupsToScene(void);
void AppendItemToLevel(const char *desc, s32 props, f32 px, f32 py, f32 pz);
void do_see_thru(u8 *pp);
s32 ClosestChest(u8 *pp);

/* save files */
s32 PlayerLoadSaveFile(s32 pidx, s32 file);
s32 PlayerWriteSaveFile(s32 pidx, s32 file);
void PlayerRestoreState(s32 pidx);
void PlayerSaveState(s32 pidx, s32 savebackup);
void player_get_from_save(Player *pp, s32 alttype);
void player_store_in_save(Player *pp);
void player_save_controls(s32 idx);

/* models */
void setup_player_models(void);
void GetMaxPlayerModelSize(void);
s32 PlayerModel(s32 num);
s32 load_player_model(s32 num, s32 *pp, s32 color, sptr hidden);
s32 load_player_model_sub(s32 num, Player *pp, s32 color, uptr hidden, PlayerModelSlot *pinfo);
void load_player(s32 num, Player *pp);
void remove_player_geo(s32 num);
s32 set_hidden_player(Player *pp);
void DoPlayerTexMods(s32 i);
void SetupPlayerTexMods(s32 i);

/* HUD */
void SetPlayerWindows(s32 forcehide);
void setup_player_display(s32 num);
s32 get_display_mode(s32 player);
void del_player_blits(s32 num);
void WritePlayerInfo(s32 num);
void write_health_and_items(s32 num);
void write_gold(s32 i, s32 show);
void draw_power_meter(s32 i);
void show_crystals(struct Player *pp);
void ShowRuneStones(void);
void debug_player_pos(s32 num);
void init_got_it(void);
void add_got_it(s32 who, s32 what, s32 value);
void kill_got_it(s32 player);
void do_got_it(void);
void mini_inventory_reset(void);
void mini_inventory_update(s32 plyr);
void mini_inventory_draw_label(s32 plyr);
s32 mini_inventory_find_next_selectable_item(s32 plyr);
s32 mini_inventory_find_previous_selectable_item(s32 plyr);
s32 PlayerAttacking(s32 pidx, s32 level);

#ifdef __cplusplus
}
#endif

#endif /* CODE_GAME_PLAYER_H */
