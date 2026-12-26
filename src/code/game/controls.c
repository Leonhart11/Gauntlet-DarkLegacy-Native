/* code/game/controls.c: player controls on the PS2 scePad/sceMtap API (Xbox CONTROLS.OBJ),
 * .text 0x8003104C..0x80034CFC. */
#include "types.h"
#include "code/game/controls.h"
#include "code/game/player.h"
#include "code/mb/ml_error.h"
#include "code/fakeps2/fakelib.h"
#include "gc/sysservice.h"
#include "code/game/memcard.h"
#include "code/game/clock.h"
#include "code/game/gamemain.h"
#include "game/libc.h"

/* special-move combo program (SpecialData, 0x8011A2A8; 0xC8 per record) */
typedef struct ComboStep {
    u32 mask;
    s32 time;
    s32 hold;
} ComboStep;

typedef struct Combo {
    s32 result;
    s32 byteInput; /* nonzero: match low byte only */
    ComboStep steps[16];
} Combo;

typedef struct ComboState {
    s32 step;
    s32 timer;
} ComboState;


/* joy_tables (0x8011AE10): Xbox magval[5] and angidx[16], then the special-move names */
typedef struct SMTAB {
    f32 lv[5];
    s32 dir[16];
    const char* names[10];
} SMTAB;

typedef struct PadCmds {
    u32 cmd[MAX_PLAYERS];
} PadCmds;

typedef struct VibeState {
    s32 active;
    s32 timer;
} VibeState;

/* Data, in address order (.sbss: see below). */

/* --- .data --- */
/* rep_speed: auto-repeat delay ladder (frames) */
/* (assign_controller reaches pad_to_player as rep_speed + 18; the PC version uses the arrays by name) */
static s32 rep_speed[14] = { 30, 20, 10, 6, 3, 3, 3, 3, 2, 2, 2, 2, 1, -1 };
/* player -> pad assignment */
#ifdef PLATFORM_PC
static s32 player_to_pad[MAX_PLAYERS] = { -1, -1, -1, -1, -1, -1, -1, -1 };
#else
static s32 player_to_pad[4] = { -1, -1, -1, -1 };
#endif
/* pad -> player assignment */
#ifdef PLATFORM_PC
static s32 pad_to_player[MAX_PLAYERS] = { -1, -1, -1, -1, -1, -1, -1, -1 };
#else
static s32 pad_to_player[8] = { -1, -1, -1, -1, 0, 0, 0, 0 };
#endif
/* scePadPortOpen done flags [port][slot] */
static s32 pad_port_opened[2][4] = {
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
};
/* SpecialData (Xbox name): the 13 combo recognizer programs CheckSpecials runs */
static Combo SpecialData[13] = {
    { 1, 1, {
        { 0x0000, 1, 0 },
        { 0x8030, 1, 0 },
        { 0x0000, 1, 0 },
        { 0x0030, 1, -1 },
    } },
    { 2, 1, {
        { 0x0000, 1, 0 },
        { 0x80C0, 1, 0 },
        { 0x0000, 1, 0 },
        { 0x00C0, 1, -1 },
    } },
    { 3, 1, {
        { 0x0000, 1, 0 },
        { 0x8003, 1, 0 },
        { 0x0000, 1, 0 },
        { 0x0003, 1, -1 },
    } },
    { 4, 1, {
        { 0x0000, 1, 0 },
        { 0x800C, 1, 0 },
        { 0x0000, 1, 0 },
        { 0x000C, 1, -1 },
    } },
    { 5, 1, {
        { 0x0000, 1, 0 },
        { 0x8033, 1, 0 },
        { 0x0000, 1, 0 },
        { 0x0033, 1, -1 },
    } },
    { 6, 1, {
        { 0x0000, 1, 0 },
        { 0x803C, 1, 0 },
        { 0x0000, 1, 0 },
        { 0x003C, 1, -1 },
    } },
    { 7, 1, {
        { 0x0000, 1, 0 },
        { 0x80C3, 1, 0 },
        { 0x0000, 1, 0 },
        { 0x00C3, 1, -1 },
    } },
    { 8, 1, {
        { 0x0000, 1, 0 },
        { 0x80CC, 1, 0 },
        { 0x0000, 1, 0 },
        { 0x00CC, 1, -1 },
    } },
    { 9, 1, {
        { 0x400F, 1, 0 },
        { 0x8003, 1, 0 },
        { 0x400F, 0, 0 },
        { 0x800C, 1, 0 },
        { 0x400F, 0, 0 },
        { 0x8003, 1, -1 },
    } },
    { 9, 1, {
        { 0x400F, 1, 0 },
        { 0x800C, 1, 0 },
        { 0x400F, 0, 0 },
        { 0x8003, 1, 0 },
        { 0x400F, 0, 0 },
        { 0x800C, 1, -1 },
    } },
    { 10, 1, {
        { 0x40F0, 1, 0 },
        { 0x8030, 1, 0 },
        { 0x40F0, 0, 0 },
        { 0x80C0, 1, 0 },
        { 0x40F0, 0, 0 },
        { 0x8030, 1, -1 },
    } },
    { 10, 1, {
        { 0x40F0, 1, 0 },
        { 0x80C0, 1, 0 },
        { 0x40F0, 0, 0 },
        { 0x8030, 1, 0 },
        { 0x40F0, 0, 0 },
        { 0x80C0, 1, -1 },
    } },
    { 11, 0, {
        { 0x0300, 1, -1 },
    } },
};

/* The rest of the SpecialData symbol (0xB68 bytes): for each of the 10 special-move bits k
 * (level bit k + 8) and each control scheme, two pad-button masks that set it */
static u32 special_btn_masks[10][4][2] = {
    { { 0x01000000, 0 }, { 0x01000000, 0 }, { 0x08000000, 0 }, { 0x08000000, 0 } },
    { { 0x02000000, 0 }, { 0x02000000, 0 }, { 0x02000000, 0 }, { 0x02000000, 0 } },
    { { 0x04000000, 0 }, { 0x08000000, 0 }, { 0x00100000, 0 }, { 0x00100000, 0 } },
    { { 0x08000000, 0 }, { 0x04000000, 0 }, { 0x00400000, 0 }, { 0x00400000, 0 } },
    { { 0x08000000, 0 }, { 0x04000000, 0 }, { 0x00400000, 0 }, { 0x00400000, 0 } },
    { { 0x00100000, 0 }, { 0x00100000, 0 }, { 0x04000000, 0x01000000 }, { 0, 0 } },
    { { 0x00400000, 0 }, { 0x00400000, 0 }, { 0, 0 }, { 0, 0 } },
    { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } },
    { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } },
    { { 0x00800000, 0 }, { 0x00800000, 0 }, { 0x00800000, 0 }, { 0x00800000, 0 } },
};

/* lv: stick magnitude steps; dir: direction nibble -> JoyAng/JoyMag index; names of the 10
 * special-move bits */
static SMTAB joy_tables = {
    { 0.0f, 0.33f, 0.66f, 1.0f, 1.0f },
    { 3, 2, 1, 0, 4, 0, 0, 0, 5, 0, 0, 0, 6, 0, 0, 0 },
    { "S_MAGIC", "S_ATK_QUICK", "S_ATK_SLOW", "S_TURBO", "S_DEFEND",
      "S_CHARGE", "S_STRAFE", "S_MAGIC_SHIELD", "S_THROW_MAGIC", "S_COMBO_MOVE" },
};
/* rumble strength per do_vibe level 0..4 */
static f32 vibe_inten[5] = { 0.2f, 0.4f, 0.6f, 0.8f, 1.0f };

/* .rodata */
#ifdef PLATFORM_PC
static const PadCmds vibe_off_cmds = { { 2, 2, 2, 2, 2, 2, 2, 2 } };
#else
static const PadCmds vibe_off_cmds = { { 2, 2, 2, 2 } };
#endif
/* unreferenced pad-dump format; the original .rodata holds it after vibe_off_cmds (that symbol's
 * 0x58 bytes cover both); removing it shifts .rodata */
static const char sPadDbgFmt[] = "llo %2d lhi %2d rlo %2d rhi %2d tri %2d circle %2d x %2d  square %2d  \n";


/* --- .sdata --- */
static s32 mtap_conn_checked[2] = { 0, 0 };

/* --- .bss --- */
/* pad state: levels, old levels, right-stick direction bits (right_jstick: Xbox CONTROLS.OBJ name,
 * [4] between old_plr_levels and plr_repedges there too), edges, repeat edges, sw_cnt, sw_idx */
static u32 plr_levels[MAX_PLAYERS];
static u32 old_plr_levels[MAX_PLAYERS];
static u32 right_jstick[MAX_PLAYERS];
static u32 plr_edges[MAX_PLAYERS];
static u32 plr_repedges[MAX_PLAYERS];
static u32 plr_sw_cnt[MAX_PLAYERS];
static s32 plr_sw_idx[MAX_PLAYERS];
static s32 sw_cnt[MAX_PLAYERS][12];
static s32 sw_idx[MAX_PLAYERS][12];
/* aallPadDmaBuffer, aiPadPhase/Type/LastState/TermID */
static u8 aallPadDmaBuffer[0x40 * MAX_PLAYERS];
static s32 aiPadPhase[MAX_PLAYERS];
static s32 aiPadType[MAX_PLAYERS];
static s32 aiPadLastState[MAX_PLAYERS];
static s32 aiPadTermID[MAX_PLAYERS];
/* per-player special-move recognizer state (13 {step,timer} pairs) */
static u8 SpecialMoves[MAX_PLAYERS][0x68];
/* JoyAng / JoyMag lookup tables */
static f32 JoyAng[7][7];
static f32 JoyMag[7][7];
/* per-player rumble state (do_vibe, serve_vibes) */
static VibeState vibes[MAX_PLAYERS];
/* per-player assembled control state */
PLAYERCONTROL PlayerControl[MAX_PLAYERS];
u32 JoyRepEdges[MAX_PLAYERS];
u32 JoyEdges[MAX_PLAYERS];
u32 JoyLevels[MAX_PLAYERS];

/* --- .sbss --- */
/* MWCC lays .sbss out in reverse definition order, so these are defined from the
 * highest address (JoyAnyLevel) down. */
u32 JoyAnyLevel;
u32 JoyAnyEdge;
u32 JoyAnyRepEdge;
s32 mtap_status[2];
s32 mtap_card_status[2];
s32 reads_last_frame;
s32 allow_assignments;
s32 disable_player_controls;
s32 updated;
s32 ctrls_mutex;
s32 ctrls_initialized;
s32 mtap_lib;
u8 abHasActuator[MAX_PLAYERS];
s32 joy_port_state;
/* pad-port lock that serve_mtap spins on; volatile is needed: without it
 * the spin loop does not reload it and main.dol changes. */
volatile u32 joy_port_busy;
s32 aux_sel_active;
s32 controller_lost;
/* Xbox PDB u64 globals AuxLevels, AuxLevelsRead, AuxEdges at 0x1E7E0/E8/F0,
 * right before CONTROLS.OBJ's static aux_sel_active (0x1E7F8), inside that
 * module's static data; GC has no AuxLevelsRead. The retail Xbox attract code
 * that makes the LOGO_B blit tests bit 4 of the first and ORs 4 into the
 * third, as attract.c does with these two. Other modules test AuxLevels bits
 * 0x1..0x80 and 1 << 32 and AuxEdges bit 8 << 32; nothing on GC writes
 * AuxLevels, so it stays 0. Not used in this file. */
u64 AuxEdges;
u64 AuxLevels;


BOOL active_player_edge(u32 mask) {
    s32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].state != 0 && (mask & PlayerControl[i].edges)) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Defined here, after PlayerControl's first use, they land between PlayerControl
 * and JoyRepEdges; defined with the other .bss statics, .bss changes. */
static f32 analog_right_ang[MAX_PLAYERS];
static f32 analog_right_mag[MAX_PLAYERS];
static f32 analog_left_ang[MAX_PLAYERS];
static f32 analog_left_mag[MAX_PLAYERS];
static u32 accum_right_jstick[MAX_PLAYERS];
static u32 accum_plr_levels[MAX_PLAYERS];
static u32 StartEdges[MAX_PLAYERS];
static u32 JoyPrevLevels[MAX_PLAYERS];
s32 and_edges(u32 mask);

static inline s32 new_ctrlCopy(u32 mask, s32 player) {
    if (player == -1) {
        return and_edges(mask);
    }
    if (mask & PlayerControl[player].edges) {
        return player + 1;
    }
    return 0;
}

s32 new_menu_back(s32 hc) {
    s32 ret = new_ctrlCopy(0x08000000, hc);

    if (ret != 0) {
        return ret;
    }
    return 0;
}

void controls_remove_active_player(s32 plyr) {
    int i;

    if (plyr == -1) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            player_to_pad[i] = -1;
        }
        for (i = 0; i < MAX_PLAYERS; i++) {
            plr_edges[i] = 0;
            plr_repedges[i] = 0;
            pad_to_player[i] = -1;
        }
        controller_lost = 0;
    } else {
        s32 pad = player_to_pad[plyr];
        if (pad >= 0) {
            plr_edges[pad] = 0;
            plr_repedges[pad] = 0;
            pad_to_player[pad] = -1;
        }
        player_to_pad[plyr] = -1;
    }

    active_players = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (player_to_pad[i] != -1) {
            active_players |= 1 << i;
        }
    }
}
s32 controls_first_active_player(void) {
    s32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (player_to_pad[i] != -1) {
            return i;
        }
    }
    return -1;
}

s32 new_menu_accept(s32 hc, s32 startok) {
    s32 ret;
    u32 mask;

    allow_assignments = 1;
    if (startok != 0) {
        mask = 0x02040000;
    } else {
        mask = 0x02000000;
    }
    ret = new_ctrlCopy(mask, hc);
    allow_assignments = 0;
    if (ret != 0) {
        return ret;
    }
    return 0;
}

s32 start_no_assignment(void) {
    s32 i;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (plr_levels[i] & 0x40000) {
            return 1;
        }
    }
    return 0;
}


s32 and_edges(u32 mask);

s32 new_start(s32 hc) {
    s32 ret;

    allow_assignments = 1;
    if (hc == -1) {
        ret = and_edges(0x40000);
    } else if (PlayerControl[hc].edges & 0x40000) {
        ret = hc + 1;
    } else {
        ret = 0;
    }
    allow_assignments = 0;
    return ret;
}

s32 and_edges(u32 mask);

s32 new_right(s32 hc) {
    if (hc == -1) {
        return and_edges(0x2000000C);
    }
    if (PlayerControl[hc].edges & 0x2000000C) {
        return hc + 1;
    }
    return 0;
}


s32 and_edges(u32 mask);

s32 new_left(s32 hc) {
    if (hc == -1) {
        return and_edges(0x10000003);
    }
    if (PlayerControl[hc].edges & 0x10000003) {
        return hc + 1;
    }
    return 0;
}


s32 and_edges(u32 mask);

s32 new_down(s32 hc) {
    if (hc == -1) {
        return and_edges(0x800000C0);
    }
    if (PlayerControl[hc].edges & 0x800000C0) {
        return hc + 1;
    }
    return 0;
}


s32 and_edges(u32 mask);

s32 new_up(s32 hc) {
    if (hc == -1) {
        return and_edges(0x40000030);
    }
    if (PlayerControl[hc].edges & 0x40000030) {
        return hc + 1;
    }
    return 0;
}

BOOL any_level(u32 mask) {
    s32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (mask & plr_levels[i]) {
            return TRUE;
        }
    }
    return FALSE;
}
BOOL any(u32 mask) {
    s32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if ((mask & plr_levels[i]) && !(mask & old_plr_levels[i])) {
            return TRUE;
        }
    }
    return FALSE;
}


s32 and_edges(u32 mask);
s32 new_ctrl(u32 mask, s32 hc) {
    if (hc == -1) {
        return and_edges(mask);
    }
    if (mask & PlayerControl[hc].edges) {
        return hc + 1;
    }
    return 0;
}

s32 assign_controller(s32);

static inline BOOL isPresent(s32 i) {
    if (pad_to_player[i] >= 0) {
        return TRUE;
    }
    return FALSE;
}

s32 and_edges(u32 mask) {
    s32 i;
    s32 hit;
    s32 present;
    s32 r;

    for (i = 0; i < MAX_PLAYERS; i++) {
        hit = 0;
        present = isPresent(i);
        if (!present) {
            mask = 0x40000;
        }
        if (allow_assignments != 0 && !present && (mask & plr_levels[i]) && !(mask & old_plr_levels[i])) {
            hit = 1;
        }
        if (mask & plr_edges[i]) {
            hit = 1;
        }
        if (hit) {
            if (allow_assignments != 0) {
                r = assign_controller(i);
                if (r != -1) {
                    return r + 1;
                }
            } else {
                return 10;
            }
        }
    }
    return 0;
}

BOOL assigned_controller(s32 ctrl) {
    if (pad_to_player[ctrl] >= 0) {
        return TRUE;
    }
    return FALSE;
}

#ifdef PLATFORM_PC
/* a controller plays the hero of its own number where that place is free, else the first free one */
s32 assign_controller(s32 ctrl) {
    s32 slot = ctrl;
    s32 i;

    if (controller_lost != 0 || ctrl < 0 || ctrl >= MAX_PLAYERS) {
        return -1;
    }
    if (pad_to_player[ctrl] >= 0) {
        return pad_to_player[ctrl];
    }
    for (i = 0; player_to_pad[slot] != -1; i++) {
        if (i == MAX_PLAYERS) {
            return -1;
        }
        slot = i;
    }
    player_to_pad[slot] = ctrl;
    pad_to_player[ctrl] = slot;
    active_players |= 1 << slot;
    return slot;
}
#else
s32 assign_controller(s32 ctrl) {
    s32* map;
    s32 slot;
    s32 i;
    s32* p;

    if (controller_lost != 0) {
        return -1;
    }
    map = rep_speed + ctrl;
    if (*(map += 18) >= 0) {
        return *map;
    }
    if (mtap_status[0] != 2 && mtap_status[1] != 2 && ctrl % 4 == 0) {
        slot = ctrl / 4;
        if (player_to_pad[slot] < 0) {
            player_to_pad[slot] = ctrl;
            *map = slot;
            active_players |= 1 << slot;
            return slot;
        }
    }
    slot = ctrl % 4;
    p = &player_to_pad[slot];
    if (*p == -1) {
        *p = ctrl;
        *map = slot;
        active_players |= 1 << slot;
        return slot;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        p = (s32 *)((u8 *)player_to_pad + i * sizeof(s32));
        if (*p == -1) {
            *p = ctrl;
            *map = i;
            active_players |= 1 << i;
            return i;
        }
    }
    return -1;
}
#endif

/* PS2/Xbox joyEndShake (vibe_off calls it); GC drops the abHasActuator[portnum] test. */
static inline void joyEndShake(s32 portnum) {
    u8 actdirect[6];

    if (joy_port_busy == 0) {
        memset(actdirect, 0, 6);
        scePadSetActDirect(portnum / 4, portnum & 3, actdirect);
    }
}

void vibrators_off(void) {
    PadCmds cmds = vibe_off_cmds;
    s32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (vibes[i].active != 0) {
            vibes[i].timer = 0;
            vibes[i].active = 0;
            joyEndShake(player_to_pad[i]);
            PADControlMotor(player_to_pad[i], 0);
        }
    }
    PADControlAllMotors(cmds.cmd);
}

/* PS2/Xbox joyBeginShake (do_vibe calls it); GC drops the abHasActuator[portnum] test. */
static inline void joyBeginShake(s32 portnum, f32 intensity) {
    u8 actdirect[6];

    if (joy_port_busy == 0) {
        memset(actdirect, 0, 6);
        actdirect[0] = 0;
        actdirect[1] = 255.0f * intensity;
        scePadSetActDirect(portnum / 4, portnum & 3, actdirect);
    }
}
#ifdef PLATFORM_PC
void do_vibe(s32 p, s32 amt, s32 ticks) {
    if (p >= 0 && p < MAX_PLAYERS && PlayerControl[p].rumble != 0 && amt >= 0) {
        joyBeginShake(player_to_pad[p], vibe_inten[amt > 4 ? 4 : amt]);
        PADControlMotor(player_to_pad[p], 1);
        vibes[p].active = 1;
        vibes[p].timer = ticks;
    }
}
#else
void do_vibe(s32 p, s32 amt, s32 ticks) {
    char *base = (char *)plr_levels;
    /* PlayerControl[player].rumble (+0x6A8) and vibes[player] (+0x658, +0x65C), addressed
     * from plr_levels; the typed form permutes r29-r31 */
    if (*(s32 *)(base + p * 0x3C + 0x6A8) != 0 && amt >= 0) {
        f32 f;
        if (amt < 0) {
            amt = 0;
        } else if (amt > 4) {
            amt = 4;
        }
        f = vibe_inten[amt];
        joyBeginShake(player_to_pad[p], f);
        PADControlMotor(player_to_pad[p], 1);
        *(s32 *)(base + p * 8 + 0x658) = 1;
        *(s32 *)(base + p * 8 + 0x65C) = ticks;
    }
}
#endif

s32 joyReadPad(s32 port, PadButton *pbuttonlist);

u8 joyGetStatus(s32 idx, PadButton *pbuttonlist) {
    s32 next;
    s32 slot;
    s32 port;
    s32 state;
    s32 id;
    u8 actalign[6];

    port = idx / 4;
    slot = idx & 3;
#ifndef PLATFORM_PC /* a multitap's extra slots; every place is a real one here */
    if (mtap_status[port] == 3 && slot > 0) {
        return 0;
    }
#endif
    if (pad_port_opened[port][slot] == 0) {
        return 0;
    }
    joy_port_state = 0x2BC;
    if (joy_port_busy != 0) {
        return 0;
    }
    joy_port_busy = 1;
    state = scePadGetState(port, (s32*)slot);
    next = aiPadPhase[idx];
    switch (aiPadPhase[idx]) {
    case 0:
        aiPadType[idx] = 0;
        abHasActuator[idx] = 0;
        if (state == 6 || state == 2) {
            id = scePadInfoMode(port, slot, 1, 0);
            if (id != 0) {
                s32 other = scePadInfoMode(port, slot, 2, 0);

                if (other > 0) {
                    id = other;
                }
                switch (id) {
                case 2:
                    aiPadType[idx] = 4;
                    next = 0x63;
                    break;
                case 4:
                    aiPadType[idx] = 1;
                    next = 0x28;
                    break;
                case 5:
                    aiPadType[idx] = 3;
                    next = 0x63;
                    break;
                case 7:
                    aiPadType[idx] = 2;
                    next = 0x46;
                    break;
                case 3:
                default:
                    aiPadType[idx] = 1;
                    next = 0x63;
                    break;
                }
            }
        }
        break;
    case 0x28:
        if (scePadInfoMode(port, slot, 4, -1) == 0) {
            next = 0x63;
            break;
        }
        next++;
    case 0x29:
        if (scePadSetMainMode(port, slot, 1, 3) == 1) {
            next++;
        }
        break;
    case 0x2A:
        if (scePadGetReqState(port, slot) == 1) {
            next--;
        }
        if (scePadGetReqState(port, slot) == 0) {
            next = 0;
        }
        break;
    case 0x46:
        if (scePadInfoAct(port, slot, -1, 0) == 0) {
            next = 0x4B;
        }
        actalign[0] = 0;
        actalign[1] = 1;
        {
            u8 *p = &actalign[2];

            for (id = 0; id < 4; id++) {
                *p++ = 0xFF;
            }
        }
        if (scePadSetActAlign(port, slot, actalign) != 0) {
            next++;
        }
        break;
    case 0x47:
        if (scePadGetState(port, (s32*)slot) != 5) {
            abHasActuator[idx] = 1;
            next = 0x4B;
        }
        break;
    case 0x4B:
        if (scePadInfoPressMode(port, slot) == 1) {
            next = 0x4C;
        } else {
            next = 0x63;
        }
        break;
    case 0x4C:
        if (scePadEnterPressMode(port, slot) == 1) {
            next++;
        }
        break;
    case 0x4D:
        if (scePadGetReqState(port, slot) == 1) {
            next--;
        }
        if (scePadGetReqState(port, slot) == 0) {
            aiPadType[idx] = 5;
            next = 0x63;
        }
        break;
    default:
        if (state == 7) {
            sysResetService();
        } else if (state != 6 && state != 2) {
            sysResetService();
        } else {
            id = joyReadPad(idx, pbuttonlist);
            if (id < 0) {
                next = 0;
            }
            if (id > 0) {
                aiPadLastState[idx] = state;
                aiPadPhase[idx] = next;
                joy_port_state = 0x31E;
                joy_port_busy = 0;
                return 1;
            }
        }
        break;
    }
    aiPadLastState[idx] = state;
    aiPadPhase[idx] = next;
    joy_port_state = 0x31F;
    joy_port_busy = 0;
    return 0;
}

#define CLAMP_ANALOG(v) (((v) <= 0) ? 0 : ((v) >= 0xFF) ? 0xFF : (u8)(v))

#define SetAnalog(dst, val) \
    { \
        s32 _v = (val); \
        (dst)->flags = 3; \
        (dst)->value = CLAMP_ANALOG(_v); \
    }

static inline void SetButton(PadButton *dst, s32 pressed) {
    dst->flags = 1;
    dst->value = pressed ? 0xFF : 0;
}

s32 joyReadPad(s32 port, PadButton *pbuttonlist)
{
  u8 rdata[0x20];
  s32 *type;
  u32 slot = port & 3;
  s32 padport = port / 4;
  if ((slot == 0) && (port == 0))
  {
    sysResetService();
  }
  type = &aiPadType[port];
  if ((*type) == 0)
  {
    return -1;
  }
  if (pad_port_opened[padport][slot] == 0)
  {
    return 0;
  }
  if (scePadRead(padport, (s32*)slot, rdata) == 0)
  {
    return 0;
  }
  if (rdata[0] != 0)
  {
    return 0;
  }
  if (aiPadTermID[port] != 0)
  {
    if (rdata[1] != aiPadTermID[port])
    {
      aiPadTermID[port] = 0;
      return -1;
    }
  }
  else
  {
    aiPadTermID[port] = rdata[1];
  }
  if (pbuttonlist == ((void *) 0))
  {
    return 1;
  }
  if ((*type) == 5)
  {
    SetAnalog(&pbuttonlist[1], rdata[8]);
    SetAnalog(&pbuttonlist[0], rdata[9]);
    SetAnalog(&pbuttonlist[2], rdata[10]);
    SetAnalog(&pbuttonlist[3], rdata[11]);
    SetAnalog(&pbuttonlist[12], rdata[12]);
    SetAnalog(&pbuttonlist[11], rdata[13]);
    SetAnalog(&pbuttonlist[13], rdata[14]);
    SetAnalog(&pbuttonlist[10], rdata[15]);
    SetButton(&pbuttonlist[18], !(rdata[3] & 0x08));
    SetButton(&pbuttonlist[19], !(rdata[3] & 0x02));
    SetButton(&pbuttonlist[8], !(rdata[3] & 0x04));
    SetButton(&pbuttonlist[9], !(rdata[3] & 0x01));
    SetButton(&pbuttonlist[20], !(rdata[2] & 0x08));
    SetButton(&pbuttonlist[23], !(rdata[2] & 0x04));
    SetButton(&pbuttonlist[22], !(rdata[2] & 0x02));
    SetButton(&pbuttonlist[21], !(rdata[2] & 0x01));
  }
  else
  {
    SetButton(&pbuttonlist[0], !(rdata[2] & 0x80));
    SetButton(&pbuttonlist[3], !(rdata[2] & 0x40));
    SetButton(&pbuttonlist[1], !(rdata[2] & 0x20));
    SetButton(&pbuttonlist[2], !(rdata[2] & 0x10));
    SetButton(&pbuttonlist[20], !(rdata[2] & 0x08));
    SetButton(&pbuttonlist[23], !(rdata[2] & 0x04));
    SetButton(&pbuttonlist[22], !(rdata[2] & 0x02));
    SetButton(&pbuttonlist[21], !(rdata[2] & 0x01));
    SetButton(&pbuttonlist[10], !(rdata[3] & 0x80));
    SetButton(&pbuttonlist[13], !(rdata[3] & 0x40));
    SetButton(&pbuttonlist[11], !(rdata[3] & 0x20));
    SetButton(&pbuttonlist[12], !(rdata[3] & 0x10));
    SetButton(&pbuttonlist[18], !(rdata[3] & 0x08));
    SetButton(&pbuttonlist[8], !(rdata[3] & 0x04));
    SetButton(&pbuttonlist[19], !(rdata[3] & 0x02));
    SetButton(&pbuttonlist[9], !(rdata[3] & 0x01));
  }
  if ((*type) == 4)
  {
    pbuttonlist[4].flags = 0;
    pbuttonlist[4].value = 0;
    pbuttonlist[5].flags = 0;
    pbuttonlist[5].value = 0;
    pbuttonlist[6].flags = 0;
    pbuttonlist[6].value = 0;
    pbuttonlist[7].flags = 0;
    pbuttonlist[7].value = 0;
    pbuttonlist[14].flags = 0;
    pbuttonlist[14].value = 0;
    pbuttonlist[15].flags = 0;
    pbuttonlist[15].value = 0;
    pbuttonlist[16].flags = 0;
    pbuttonlist[16].value = 0;
    pbuttonlist[17].flags = 0;
    pbuttonlist[17].value = 0;
  }
  else
  {
    SetAnalog(&pbuttonlist[4], (0x80 - rdata[6]) * 2);
    SetAnalog(&pbuttonlist[5], (rdata[6] - 0x80) * 2);
    SetAnalog(&pbuttonlist[6], (0x80 - rdata[7]) * 2);
    SetAnalog(&pbuttonlist[7], (rdata[7] - 0x80) * 2);
    SetAnalog(&pbuttonlist[14], (0x80 - rdata[4]) * 2);
    SetAnalog(&pbuttonlist[15], (rdata[4] - 0x80) * 2);
    SetAnalog(&pbuttonlist[16], (0x80 - rdata[5]) * 2);
    SetAnalog(&pbuttonlist[17], (rdata[5] - 0x80) * 2);
  }
  return 1;
}

void ClearPlayerControl(s32, s32);
void ClearAllPlayerControls(s32);

/* ResetPlayerControls (PS2 Enable/DisablePlayerControls call it), with the disable_player_controls = 0
 * store in the argument. */
static inline void ResetPlayerControlsCopy(s32 val) {
    s32 i;
    s32 j;

    for (i = 0; i < MAX_PLAYERS; i++) {
        ClearPlayerControl(i, 0);
        for (j = 0; j < 12; j++) {
            sw_cnt[i][j] = val;
            sw_idx[i][j] = val;
        }
        JoyPrevLevels[i] = val;
    }
}

void EnablePlayerControls(void) {
    ResetPlayerControlsCopy(disable_player_controls = 0);
    ClearAllPlayerControls(4);
}

void DisablePlayerControls(void) {
    ResetPlayerControlsCopy(disable_player_controls = 0);
    ClearAllPlayerControls(4);
    disable_player_controls = 1;
}

static inline void ClearPlayerControlCopy(s32 idx, s32 inactive_frames) {
    PlayerControl[idx].inactive = inactive_frames;
    PlayerControl[idx].levels = 0;
    PlayerControl[idx].edges = 0;
    PlayerControl[idx].repedges = 0;
    PlayerControl[idx].special = 0;
    PlayerControl[idx].lastspecial = 0;
    PlayerControl[idx].specialdelay = 0;
    PlayerControl[idx].joyang = 0.0f;
    PlayerControl[idx].joymag = 0.0f;
    PlayerControl[idx].fireang = 0.0f;
    PlayerControl[idx].firemag = 0.0f;
}

/* Xbox CONTROLS.OBJ ResetPlayerControls (0x6E): same slot, between
 * InitPlayerControls and DisablePlayerControls; Xbox ClearControls is a static
 * (0x77) elsewhere in the list, so GAMEMAIN.OBJ's call is this function. */
void ResetPlayerControls(void) {
    s32 i;
    s32 j;

    disable_player_controls = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        ClearPlayerControlCopy(i, 0);
        for (j = 0; j < 12; j++) {
            sw_cnt[i][j] = 0;
            sw_idx[i][j] = 0;
        }
        JoyPrevLevels[i] = 0;
    }
}

void InitJoyAng(void);

static void clear_button_records_32964(u8 *p) {
    int j;

    for (j = 0; j < 13; j++) {
        ((u32 *)p)[j * 2 + 1] = ((u32 *)p)[j * 2] = 0;
    }
}

void InitPlayerControls(void) {
    int i, j;

    disable_player_controls = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        clear_button_records_32964(SpecialMoves[i]);
        PlayerControl[i].inactive = 0;
        PlayerControl[i].levels = 0;
        PlayerControl[i].edges = 0;
        PlayerControl[i].repedges = 0;
        PlayerControl[i].special = 0;
        PlayerControl[i].lastspecial = 0;
        PlayerControl[i].specialdelay = 0;
        PlayerControl[i].joyang = 0.0f;
        PlayerControl[i].joymag = 0.0f;
        PlayerControl[i].fireang = 0.0f;
        PlayerControl[i].firemag = 0.0f;
        for (j = 0; j < 12; j++) {
            sw_cnt[i][j] = 0;
            sw_idx[i][j] = 0;
        }
        JoyPrevLevels[i] = 0;
        PlayerControl[i].scheme = 0;
        PlayerControl[i].rumble = 1;
        PlayerControl[i].autoaim = 1;
        PlayerControl[i].autoattack = 1;
    }
    InitJoyAng();
}

void ClearPlayerControl(s32 idx, s32 inactive_frames);

static inline void ClearControlsCopy(s32 value) {
    s32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        old_plr_levels[i] = right_jstick[i] = plr_levels[i] = plr_edges[i] = plr_repedges[i] = value;
    }
}

void ClearAllPlayerControls(s32 inactive_frames) {
    s32 i;

    if (inactive_frames < 0) {
        ClearControlsCopy(0);
        inactive_frames = -inactive_frames;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        PlayerControl[i].inactive = inactive_frames;
        PlayerControl[i].levels = 0;
        PlayerControl[i].edges = 0;
        PlayerControl[i].repedges = 0;
        PlayerControl[i].special = 0;
        PlayerControl[i].lastspecial = 0;
        PlayerControl[i].specialdelay = 0;
        PlayerControl[i].joyang = 0.0f;
        PlayerControl[i].joymag = 0.0f;
        PlayerControl[i].fireang = 0.0f;
        PlayerControl[i].firemag = 0.0f;
        StartEdges[i] = JoyRepEdges[i] = JoyEdges[i] = JoyLevels[i] = 0;
    }
    JoyAnyLevel = 0;
    JoyAnyEdge = 0;
    JoyAnyRepEdge = 0;
}

void ClearPlayerControl(s32 idx, s32 inactive_frames) {
    PlayerControl[idx].inactive = inactive_frames;
    PlayerControl[idx].levels = 0;
    PlayerControl[idx].edges = 0;
    PlayerControl[idx].repedges = 0;
    PlayerControl[idx].special = 0;
    PlayerControl[idx].lastspecial = 0;
    PlayerControl[idx].specialdelay = 0;
    PlayerControl[idx].joyang = 0.0f;
    PlayerControl[idx].joymag = 0.0f;
    PlayerControl[idx].fireang = 0.0f;
    PlayerControl[idx].firemag = 0.0f;
}

void ControlsUpdate(void);
void ReadControls(void);
s32 CheckSpecials(s32, u32);

static inline void joyEndShakeCopy(s32 portnum) {
    u8 actdirect[0x10];

    if (joy_port_busy == 0) {
        memset(actdirect, 0, 6);
        scePadSetActDirect(portnum / 4, portnum & 3, actdirect);
    }
}

static inline void ClearAllPlayerControlStates(void) {
    s32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        PlayerControl[i].inactive = 0;
        PlayerControl[i].levels = 0;
        PlayerControl[i].edges = 0;
        PlayerControl[i].repedges = 0;
        PlayerControl[i].special = 0;
        PlayerControl[i].lastspecial = 0;
        PlayerControl[i].specialdelay = 0;
        PlayerControl[i].joyang = 0.0f;
        PlayerControl[i].joymag = 0.0f;
        PlayerControl[i].fireang = 0.0f;
        PlayerControl[i].firemag = 0.0f;
    }
}

static inline void serve_vibes(void) {
    s32 i;
    s32 *timer;
    s32 *p;

    for (i = 0; i < MAX_PLAYERS; i++) {
        p = &vibes[i].active;
        if (*p != 0) {
            timer = &vibes[i].timer;
            if (--*timer < 0) {
                *timer = 0;
                *p = 0;
                joyEndShakeCopy(player_to_pad[i]);
                PADControlMotor(((s32 *)player_to_pad)[i], 0);
            }
        }
    }
}

static inline void print_edges(void) {
    s32 j;
    s32 k;
    PLAYERCONTROL *e;

    for (k = 0; k < MAX_PLAYERS; k++) {
        e = &PlayerControl[k];
        if (e->edges != 0) {
            for (j = 8; j <= 17; j++) {
                if ((1 << j) & e->edges) {
                    LogfilePrintf("Control %d has %s pressed.\n", k, joy_tables.names[j - 8]);
                }
            }
        }
    }
}

#ifdef PLATFORM_PC
void pc_prefs_frame(void);
#include "../../../port/host/menu_pc.h"
#include "../../../port/host/party.h"
#include "../../../port/host/net_game.h"
#include "code/mb/mb_camera.h"
#include "code/game/enemy.h"
#include "code/mb/mb_window.h"
#include <math.h>
int pc_pad_mouse_aim(int chan);
void pc_items_input(int num);   /* port/host/itembar.c */
void pc_screen_virtual(f32* w, f32* h);
void host_log(const char* fmt, ...);
int pc_menulog(void);
int host_frame_number(void);
/* Mouse aiming on PC: while a keyboard-and-mouse player attacks, the attack faces the mouse pointer. The pointer's
   offset from the player on screen is turned back into a ground direction (the screen images of one step along
   world x and z at the player give the 2x2 map) and handed to the game as the right stick's fire angle, which
   pmotion.c already uses to face, aim and strafe (camera-relative, as the stick is). */
s32 pc_mouse_aimed[MAX_PLAYERS]; /* this frame's fire angle came from the mouse: pmotion.c then fires only on a button */
f32 pc_mouse_world_yaw[MAX_PLAYERS]; /* that aim as a world heading (pmotion.c faces it exactly, whatever camera yaw it uses) */
#define PC_AIM_HEIGHT 3.5f /* shots leave this far above the feet (measured) */
float gfx_wide_factor(void);
int pc_pad_keyboard_player(void);
/* The colour of the mouse pointer (gfx_cursor_colour): the hero colour of the player on keyboard and mouse, class_id + 1,
   followed live while they pick it (of the first hero on this PC when nobody plays with them); 0 while they are not in the game or have no hero yet. */
int pc_hero_pad(int num) { return num >= 0 && num < MAX_PLAYERS ? player_to_pad[num] : -1; }
int pc_mouse_hero_colour(void) {
    s32 n, pad = pc_pad_keyboard_player();
    for (n = 0; n < MAX_PLAYERS; n++) {
        const Player* p = &players[n];
        /* online the slots of the other PCs' heroes have the numbers of pads here too; with everybody here on
           controllers it is this PC's first hero */
        if ((pad >= 0 ? player_to_pad[n] != pad : player_to_pad[n] < 0) || p->state == 0 || net_remote(n)) {
            continue;
        }
        /* choosing a hero for the first time: the first menu and the name come before the colour (motion_state 4) */
        if (p->state == 2 && p->motion_state != 4 && p->motion_state != 1 && p->motion_state_save != 1 && p->intower == 0) {
            return 0;
        }
        return (p->class_id & 7) + 1;
    }
    return 0;
}
static void pc_mouse_aim(s32 n, s32 chan, PLAYERCONTROL* e) {
    const PcMouse* m;
    Player* p = &players[n];
    f32 s0[4], sx[4], sz[4], w[4], vw, vh, ax, ay, bx, by, dx, dy, det, u, v, yaw, camyaw, a;
    s0[0] = s0[1] = 0.0f;
    if (pc_mouse_aimed[n]) {
        pc_mouse_aimed[n] = 0;
        if (e->scheme != 2) {
            e->firemag = 0.0f; /* only the twin-stick style sets the fire angle each frame */
        }
    }
    if (!pc_pad_mouse_aim(chan) || p->state != 1 || MboxWinPtr == NULL) {
        return;
    }
    {   /* walking: the hero faces the way they walk; only an attack turns them to the pointer */
        static f32 attack_left[MAX_PLAYERS];   /* seconds of game time: covers the press until its attack action starts */
        static u8 by_button[MAX_PLAYERS];      /* the attack going on was asked for with a button: Auto Attack's own swings stay on their enemy */
        s32 attacking = p->action >= P_ATTACK_SLOW && p->action <= P_THROW_MAGIC_RELEASE;
        /* quick, slow and magic (held or pressed), the magic shield and throw, the team combo; not every edge: the
           stick's own directions are edges too (the low bits), and setting off would turn the hero to the pointer */
        if ((e->edges & 0x38700) || (e->levels & 0x700)) {
            attack_left[n] = 0.15f;
            by_button[n] = 1;
        } else if (attack_left[n] > 0.0f) {
            attack_left[n] -= SPF;
        } else if (!attacking) {
            by_button[n] = 0;
        }
        /* the attack's own action counts to its end, so a weapon let go late in a throw still goes to the pointer */
        if (e->joymag > 0.0f && attack_left[n] <= 0.0f &&
            !(by_button[n] && attacking && p->action != P_THROW_RECOVER &&
              p->action != P_THROW2_RECOVER)) {
            return;
        }
    }
    m = pc_mouse();
    {   /* anywhere on the picture: in widescreen it reaches past the 512 wide 4:3 part on both sides */
        f32 half = 256.0f * gfx_wide_factor();
        if (m->x < 256.0f - half || m->x > 256.0f + half || m->y < 0 || m->y >= 384) {
            return;
        }
    }
    pc_screen_virtual(&vw, &vh);
    if (vw <= 0.0f || vh <= 0.0f) {
        return;
    }
    if (!party_mouse_aim(n, m->x, m->y, &u, &v)) /* a hero in a window of their own aims from its middle; else: */
    /* the point under the pointer on the level the shots fly at (a little above the feet): found by stepping
       towards it (Newton) with the game's own world-to-screen, so the perspective is exact anywhere on screen */
    {
        f32 px = p->pos[0], pz = p->pos[2], tx = m->x * vw / 512.0f, ty = m->y * vh / 384.0f;
        s32 it, ok = 0;
        w[1] = p->pos[1] + PC_AIM_HEIGHT;
        w[3] = 1.0f;
        for (it = 0; it < 6; it++) {
            w[0] = px; w[2] = pz;
            MBWorldToScreen(s0, w);
            w[0] = px + 1.0f;
            MBWorldToScreen(sx, w);
            w[0] = px; w[2] = pz + 1.0f;
            MBWorldToScreen(sz, w);
            ax = sx[0] - s0[0]; ay = sx[1] - s0[1];
            bx = sz[0] - s0[0]; by = sz[1] - s0[1];
            dx = tx - s0[0];
            dy = ty - s0[1];
            det = ax * by - bx * ay;
            if (det > -1e-6f && det < 1e-6f) {
                break;
            }
            u = (dx * by - bx * dy) / det;
            v = (ax * dy - dx * ay) / det;
            if (u * u + v * v > 400.0f * 400.0f) {   /* far off (pointer near the horizon): keep the direction */
                f32 k = 400.0f / sqrtf(u * u + v * v);
                u *= k;
                v *= k;
            }
            px += u;
            pz += v;
            ok = 1;
            if (u * u + v * v < 0.0001f) {
                break;
            }
        }
        if (!ok) {
            return;
        }
        u = px - p->pos[0];
        v = pz - p->pos[2];
    }
    if (u * u + v * v < 1e-4f) {
        return;
    }
    yaw = atan2(u, v);
    if (e->levels & 0x600) {   /* an enemy within arm's reach, roughly where the pointer is: the swing goes to it */
        s32 i, best = -1;
        f32 near_ = 1.0f + p->col_radius, len = sqrtf(u * u + v * v);
        for (i = 0; i < NumEnemies; i++) {
            const Enemy* en = &enemies[i];
            f32 ex, ez, d;
            if (en->state != 1 || en->objgrp.node == NULL || fabsf(en->objgrp.coll_pos[1] - p->pos[1]) > 8.0f) {
                continue;
            }
            ex = en->objgrp.coll_pos[0] - p->pos[0];
            ez = en->objgrp.coll_pos[2] - p->pos[2];
            d = sqrtf(ex * ex + ez * ez);
            if (d - en->rad < near_ && ex * u + ez * v > 0.26f * d * len) {   /* 75 degrees to each side */
                near_ = d - en->rad;
                best = i;
            }
        }
        if (best >= 0) {
            yaw = atan2(enemies[best].objgrp.coll_pos[0] - p->pos[0], enemies[best].objgrp.coll_pos[2] - p->pos[2]);
        }
    }
    pc_mouse_world_yaw[n] = yaw;
    {
        const f32* cammat = party_camera(n, MboxWinPtr->worldcammat.mat);
        camyaw = atan2(cammat[8], cammat[10]) + 3.141592654f;
    }
    a = yaw - camyaw;
    while (a > 3.141592654f) a -= 6.283185308f;
    while (a <= -3.141592654f) a += 6.283185308f;
    e->fireang = a;
    e->firemag = 1.0f;
    pc_mouse_aimed[n] = 1;
    if (pc_menulog() && (host_frame_number() % 30) == 0) {
        host_log("aim: player %d pointer %d,%d on-screen player %.0f,%.0f yaw %.2f\n", n, m->x, m->y, s0[0], s0[1], yaw);
    }
}
#endif

#ifdef PLATFORM_PC
/* online (net_game.c): the hero of another PC takes this player's place, with no pad of this PC, or leaves it */
void controls_net_slot(int num, int on) {
    if (on) {
        player_to_pad[num] = num;
        pad_to_player[num] = num;
        active_players |= 1 << num;
    } else {
        controls_remove_active_player(num);
    }
}
#endif

#ifdef PLATFORM_PC
int controls_pad_hero(int pad) { return pad >= 0 && pad < MAX_PLAYERS ? pad_to_player[pad] : -1; }
#endif

#ifdef PLATFORM_PC
static void pc_join_poll(void);
#endif
void PlayerControls(void) {
    s32 n;
    PLAYERCONTROL *e;
    int idx;
    s32 *timer;
    s32 *state;
    u32 v;
    s32 hi;
    s32 lo;
    f32 mag;

    ControlsUpdate();
    reads_last_frame = 0;
    if (disable_player_controls) {
        ClearAllPlayerControlStates();
    } else {
        joy_port_state = 0x190;
        ReadControls();
#ifdef PLATFORM_PC
        pc_join_poll();
#endif
        serve_vibes();
        for (n = 0; n < MAX_PLAYERS; n++) {
            idx = player_to_pad[n];
            if (idx != -1 && (e = &PlayerControl[n])->inactive == 0) {
                e->levels = v = plr_levels[idx];
                e->edges = plr_edges[idx];
                e->repedges = plr_repedges[idx];
                hi = joy_tables.dir[(v & 0xF0) >> 4];
                lo = joy_tables.dir[v & 0xF];
                mag = analog_left_mag[idx];
                if (mag > 0.33) {
                    e->joyang = analog_left_ang[idx];
                    e->joymag = mag;
                } else {
                    e->joyang = JoyAng[hi][lo];
                    e->joymag = JoyMag[hi][lo];
                }
                if (e->scheme == 2) {
                    mag = analog_right_mag[idx];
                    if (mag > 0.5) {
                        e->fireang = analog_right_ang[idx];
                        e->firemag = mag;
                    } else {
                        v = *(u32 *)((u8 *)right_jstick + idx * sizeof(u32)); /* right_jstick[idx]; that form changes the code */
                        if (v) {
                            hi = joy_tables.dir[(v & 0xF0) >> 4];
                            lo = joy_tables.dir[v & 0xF];
                            e->fireang = JoyAng[hi][lo];
                            e->firemag = JoyMag[hi][lo];
                        } else {
                            e->firemag = 0.0f;
                        }
                    }
                }
#ifdef PLATFORM_PC
                pc_mouse_aim(n, idx, e);
                pc_items_input(n);
#endif
            } else {
                e = &PlayerControl[n];
                if (e->inactive != 0) {
                    e->inactive -= 1;
                }
                e->levels = 0;
                e->edges = 0;
                e->repedges = 0;
                e->joyang = 0.0f;
                e->joymag = 0.0f;
                e->fireang = 0.0f;
                e->firemag = 0.0f;
            }
            e = &PlayerControl[n];
            timer = &e->specialdelay;
            if (*timer > 0) {
                e->special = 0;
                (*timer)--;
            } else {
                e->special = CheckSpecials(n, JoyLevels[n]);
            }
            state = &PlayerControl[n].special;
            if (*state != 0) {
                *timer = 10;
                e->lastspecial = *state;
            }
        }
        print_edges();
        serve_memcard();
        joy_port_state = 0x1F3;
    }
}

static const f64 kHalfPi = 1.570796327;
static const f64 kNegHalfPi = -1.570796327;
static const f64 kZero = 0.0;
static const f64 kPi = 3.141592654;
void InitJoyAng(void) {
    f32 zero;
    f32 yy;
    f32 y;
    f32 x;
    s32 i;
    s32 j;
    f32 d;
    f64 guess;
    volatile f32 r;

    y = -3.0f;
    zero = 0.0f;
    for (i = 0; i < 7; i++) {
        yy = y * y;
        for (j = 0, x = 3.0f; j < 7; j++) {
            if (zero == y && zero == x) {
                JoyAng[i][j] = zero;
            } else if (zero == y) {
                JoyAng[i][j] = x > zero ? kHalfPi : kNegHalfPi;
            } else if (zero == x) {
                JoyAng[i][j] = y > zero ? kZero : kPi;
            } else {
                JoyAng[i][j] = atan2(x, y);
            }
            if ((d = x * x + yy) > zero) {
                guess = __frsqrte((f64)d);
                guess = 0.5 * guess * (3.0 - guess * guess * d);
                guess = 0.5 * guess * (3.0 - guess * guess * d);
                guess = 0.5 * guess * (3.0 - guess * guess * d);
                guess = 0.5 * guess * (3.0 - guess * guess * d);
                r = (f32)(d * guess);
                d = r;
            }
            x -= 1.0;
            JoyMag[i][j] = joy_tables.lv[(s32)d];
        }
        y += 1.0;
    }
}

/* Xbox CONTROLS.OBJ lf_memcpy (0x1C bytes); inlined here. */
static inline void lf_memcpy(void* dst, void* src, s32 n)
{
    u8* p = src;
    u8* d = dst;
    s32 i;

    for (i = 0; i < n; i++) {
        *d++ = *p++;
    }
}

static inline s32 PadNewBit2(u32 now, u32 old)
{
    BOOL f = 0;

    if (now && !old) {
        f = 1;
    }
    if (f) {
        return now;
    }
    return 0;
}

static inline s32 PadNewBit2B(u32 now, u32 old)
{
    BOOL f = now && !old;

    if (f) {
        return now;
    }
    return 0;
}

/* Xbox/PS2 CONTROLS.OBJ dir_edge (no GC symbol; the PS2 ReadControls, whose body this is, calls it
 * four times here); inlined. */
static inline s32 dir_edge(s32 _new, s32 _old, s32 mask, s32 shift) {
    _new = (_new & mask) >> shift;
    _old &= mask;
    if (_new && !_old) {
        return _new << shift;
    }
    return 0;
}

void serve_mtap();
void ReadControls(void) {
    u32 m1;
    s32 scheme;
    s32 k;
    u32 c;
    u32 m0;
    u8 prev8;
    u32 old[MAX_PLAYERS];
    u32 b27, b24, b25, b26, b29, b28, b31, b30;
    s32 i;
    u8 cur8;
    u32 b18, b19, b9, b10, b8, b15, b16, b11, b12, b14, b13, b17, b21, b20, b23, b22;
    u32 v6, v4, v0, v2;
    u32 cur;
    s32 j;
    u32 prev;
    u32 unusedWord;
    s32 delta;

    lf_memcpy(old, plr_levels, sizeof(old));
    lf_memcpy(old_plr_levels, plr_levels, sizeof(old_plr_levels));

    if (ctrls_initialized != 0) {
        if (updated == 0) {
            return;
        }
        updated = 0;
        for (i = 0; i < MAX_PLAYERS; i++) {
            plr_levels[i] = accum_plr_levels[i];
            right_jstick[i] = accum_right_jstick[i];
        }
    } else {
        for (i = 0; i < MAX_PLAYERS; i++) {
            plr_levels[i] = right_jstick[i] = 0;
        }
    }

    joy_port_state = 300;
    ctrls_mutex = 1;
    if (mtap_lib != 0) {
        if (aux_sel_active != 0) {
#ifdef PLATFORM_PC /* the PS2 code passed an argument serve_mtap never read */
            serve_mtap();
        } else {
            serve_mtap();
#else
            serve_mtap(1);
        } else {
            serve_mtap(0);
#endif
        }
    }

#ifdef PLATFORM_PC
    pc_prefs_frame();   /* options.c: each player's Rumble, Auto Aim and Auto Attack */
#endif
    JoyAnyRepEdge = 0;
    delta = vb_elapsed_ctl;
    JoyAnyLevel = 0;
    JoyAnyEdge = 0;

    for (i = 0; i < MAX_PLAYERS; i++) {
        j = player_to_pad[i];
        if (j == -1) {
            j = i;
        }
        prev = old[j];
        cur = plr_levels[j];
        prev8 = prev;
        cur8 = cur;
        scheme = PlayerControl[i].scheme;
        if (cur != 0) {
            for (k = 0; k < 10; k++) {
                m0 = special_btn_masks[k][scheme][0];
                m1 = special_btn_masks[k][scheme][1];
                if ((m0 & cur) || (m1 & cur)) {
                    cur |= 1 << (k + 8);
                }
            }
            plr_levels[j] = cur;

            v6 = dir_edge(cur8, prev8, 0xC0, 6);
            v4 = dir_edge(cur8, prev8, 0x30, 4);
            v0 = dir_edge(cur8, prev8, 3, 0);
            v2 = dir_edge(cur8, prev8, 0xC, 2);
            b18 = PadNewBit2(cur & 0x40000, prev & 0x40000);
            b19 = PadNewBit2(cur & 0x80000, prev & 0x80000);
            b9 = PadNewBit2(cur & 0x200, prev & 0x200);
            b10 = PadNewBit2(cur & 0x400, prev & 0x400);
            b8 = PadNewBit2(cur & 0x100, prev & 0x100);
            b15 = PadNewBit2(cur & 0x8000, prev & 0x8000);
            b16 = PadNewBit2(cur & 0x10000, prev & 0x10000);
            b11 = PadNewBit2(cur & 0x800, prev & 0x800);
            b12 = PadNewBit2(cur & 0x1000, prev & 0x1000);
            b14 = PadNewBit2(cur & 0x4000, prev & 0x4000);
            b13 = PadNewBit2(cur & 0x2000, prev & 0x2000);
            b17 = PadNewBit2(cur & 0x20000, prev & 0x20000);
            b21 = PadNewBit2B(cur & 0x200000, prev & 0x200000);
            b20 = PadNewBit2(cur & 0x100000, prev & 0x100000);
            b23 = PadNewBit2(cur & 0x800000, prev & 0x800000);
            b22 = PadNewBit2(cur & 0x400000, prev & 0x400000);
            b27 = PadNewBit2(cur & 0x8000000, prev & 0x8000000);
            b24 = PadNewBit2(cur & 0x1000000, prev & 0x1000000);
            b25 = PadNewBit2(cur & 0x2000000, prev & 0x2000000);
            b26 = PadNewBit2(cur & 0x4000000, prev & 0x4000000);
            b29 = PadNewBit2(cur & 0x20000000, prev & 0x20000000);
            b28 = PadNewBit2(cur & 0x10000000, prev & 0x10000000);
            b31 = PadNewBit2(cur & 0x80000000, prev & 0x80000000);
            b30 = PadNewBit2(cur & 0x40000000, prev & 0x40000000);

            plr_edges[j] = b30 | (b31 | (b28 | (b29 | (b26 | (b25 | (b24 | (b27 | (b22 | (b23 | (b20 | (b21 | (b17 | (b13 | (b14 | (b12 | (b11 | (b16 | (b15 | (b8 | (b10 | (b9 | (b19 | (b18 | (v6 | (v4 | (v0 | v2))))))))))))))))))))))))));
            plr_repedges[j] = plr_edges[j];
            c = plr_levels[j];
            if (c != 0 && prev == c) {
                plr_sw_cnt[j] += delta;
                if (plr_sw_cnt[j] >= rep_speed[plr_sw_idx[j]]) {
                    plr_sw_cnt[j] -= rep_speed[plr_sw_idx[j]];
                    plr_sw_idx[j]++;
                    if (rep_speed[plr_sw_idx[j]] <= 0) {
                        plr_sw_idx[j]--;
                    }
                    plr_repedges[j] |= c;
                }
            } else {
                plr_sw_cnt[j] = 0;
                plr_sw_idx[j] = 0;
            }
        } else {
            plr_edges[j] = 0;
            plr_repedges[j] = 0;
        }
    }

    for (i = 0; i < 2; i++) {
        k = i * 4;
#ifdef PLATFORM_PC /* on the GameCube plr_levels[4] is old_plr_levels[0], pad 1 a frame ago; here it is a fifth player */
        JoyLevels[i] = i == 0 ? plr_levels[0] : old_plr_levels[0];
#else
        JoyLevels[i] = plr_levels[k];
#endif
        JoyEdges[i] = JoyLevels[i] & (JoyPrevLevels[i] ^ JoyLevels[i]);
        JoyRepEdges[i] = JoyEdges[i];
        if (JoyLevels[i] != 0 && JoyLevels[i] == JoyPrevLevels[i]) {
            sw_cnt[i][0] += delta;
            if (sw_cnt[i][0] >= rep_speed[sw_idx[i][0]]) {
                sw_cnt[i][0] -= rep_speed[sw_idx[i][0]];
                sw_idx[i][0]++;
                if (rep_speed[sw_idx[i][0]] <= 0) {
                    sw_idx[i][0]--;
                }
                JoyRepEdges[i] |= JoyLevels[i];
            }
        } else {
            sw_cnt[i][0] = 0;
            sw_idx[i][0] = 0;
        }
        JoyAnyEdge |= JoyEdges[i];
        JoyAnyLevel |= JoyLevels[i];
        JoyAnyRepEdge |= JoyRepEdges[i];
        JoyPrevLevels[i] = JoyLevels[i];
    }

    for (i = 0; i < MAX_PLAYERS; i++) {
        accum_right_jstick[i] = 0;
        accum_plr_levels[i] = 0;
    }
    ctrls_mutex = 0;
    joy_port_state = 399;
}

static inline void ResetCombo(ComboState *s) {
    s->step = 0;
    s->timer = 0;
}

/* PS2/Xbox InitSpecialMoves: clears the 13 special-move states (PS2 CheckSpecials and InitPlayerControls call it). */
static inline void InitSpecialMoves(ComboState *states) {
    u32 i;

    for (i = 0; i < 13; i++) {
        ResetCombo(&states[i]);
    }
}



#ifdef PLATFORM_PC
/* screen frames per GameCube (30 Hz) frame at the current frame rate, at least 1 */
static s32 pc_frames_per_30(void) {
    s32 k = SPF > 0.0f ? (s32)(1.0f / (30.0f * SPF) + 0.5f) : 1;
    return k < 1 ? 1 : k;
}
#endif

s32 CheckSpecials(s32 plyridx, u32 levels) {
    u32 input;
    Combo *combo;
    ComboState *s;
    ComboState *states;
    u32 i;
    s32 lvl;
    s32 res;

    states = (ComboState *)SpecialMoves[plyridx];
    res = 0;
    for (i = 0; i < 13; i++) {
        combo = &SpecialData[i];
        input = combo->byteInput ? levels & 0xFF : levels;
        s = &states[i];

        while (1) {
            u32 mask;
            s32 flags[2]; /* [0]: mask bit 0x8000 (any), [1]: bit 0x4000 (none) */
            u32 m;
            ComboStep *cs;

            lvl = s->step;
            cs = &combo->steps[lvl];
            mask = cs->mask;
            flags[0] = (mask & 0x8000) ? 1 : 0;
            flags[1] = (mask & 0x4000) ? 1 : 0;
            m = mask & ~0x8000;

            if (lvl >= 16) {
                FatalErrorf("Error! Special Move %d stage = %d > %d", i, lvl, 16);
            }
            if (m == 0xFFF) {
                res = combo->result;
            } else if (input == m || (flags[0] && (input & m)) || (flags[1] && !(input & m))) {
                s32 *hold = &combo->steps[lvl].hold;
                if (*hold == -1) {
                    res = combo->result;
                } else {
                    s32 *timer = &s->timer;
                    *timer = *timer + 1;
#ifdef PLATFORM_PC
                    /* the windows count the game's 30 Hz frames: longer in frames at higher frame rates */
                    if (*timer > (*hold ? *hold : 6) * pc_frames_per_30()) {
#else
                    if (*timer > (*hold ? *hold : 6)) {
#endif
                        s->step = 0;
                        *timer = 0;
                    }
                }
            } else if (s->timer >= combo->steps[lvl].time
#ifdef PLATFORM_PC
                                       * pc_frames_per_30()
#endif
                       ) {
                s->step++;
                s->timer = 0;
                continue;
            } else {
                ResetCombo(s);
            }
            break;
        }
        if (res) {
            break;
        }
    }
    if (res) {
        InitSpecialMoves(states);
    }
    return res;
}

f32 sqrtf(f32);
s32 get_button(PadButton *, s32);

static inline BOOL buttonDown(PadButton *b) {
    BOOL r;
    if (b->flags & 1) {
        if (b->flags & 2) {
            r = b->value > 5 ? 1 : 0;
        } else {
            r = b->value ? 1 : 0;
        }
    } else r = 0;
    return r;
}

static inline BOOL buttonDownRet(PadButton *b) {
    if (b->flags & 1) {
        if (b->flags & 2) {
            return b->value > 5 ? 1 : 0;
        } else {
            return b->value ? 1 : 0;
        }
    }
    return FALSE;
}

static inline s32 buttonValue(PadButton *b) {
    if (b->flags & 1) {
        if (b->flags & 2) {
            return b->value;
        } else {
            if (b->value != 0) {
                return 0xFF;
            } else {
                return 0;
            }
        }
    }
    return 0;
}

static inline BOOL padIsAnalog(s32 type) {
    switch (type) {
    case 4:
    default:
        return FALSE;
    case 2:
    case 3:
    case 5:
        return TRUE;
    }
}

static inline f32 stickSqrtf(f32 x) {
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

static inline void padStickAngleLen(PadButton *b, f32 *angle, f32 *length) {
    s32 xp = buttonValue(&b[0]);
    s32 xn = buttonValue(&b[1]);
    s32 yn = buttonValue(&b[2]);
    s32 yp = buttonValue(&b[3]);
    f32 sum;
    f32 x, y;
    f32 max;
    f32 cx, cy;

    cy = (f32)(yp > yn ? yp : -yn);
    cx = (f32)(xp > xn ? xp : -xn);
    y = cy * (1.0 / 255.0);
    x = cx * (1.0 / 255.0);
    *angle = atan2(x, y);
    sum = y * y + x * x;
    *length = stickSqrtf(sum) < (max = 1.0f) ? sqrtf(sum) : max;
}

void ControlsUpdate(void) {
    PadButton btn[24];
    s32 s1, s2, s3;
    s32 scheme;
    BOOL analog;
    BOOL second;
    s32 s0;
    s32 a0, a1, a2, a3;
    s32 c0, c1, c2, c3;
    s32 b18, b19, b21, b20, b23, b22, b27, b24, b25, b26;
    BOOL t;
    s32 b28, b29, b30, b31;
    s32 i;
    f32 mag[2];

    if (ctrls_initialized == 0 || ctrls_mutex != 0 || joy_port_busy != 0) {
        return;
    }
    reads_last_frame++;
    updated = 1;
    joy_port_state = 0xC8;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (joyGetStatus(i, btn)) {
            s32 index = pad_to_player[i];
            t = buttonDownRet(&btn[20]);
            b18 = TRUE;
            if (!t) {
                b18 = FALSE;
            }
            b19 = buttonDown(&btn[21]);
            scheme = index >= 0 ? PlayerControl[index].scheme : 0;
            analog = padIsAnalog(aiPadType[i]);
            second = padIsAnalog(aiPadType[i]);
            s0 = get_button(&btn[0], 1);
            s1 = get_button(&btn[1], 1);
            s2 = get_button(&btn[2], 1);
            s3 = get_button(&btn[3], 1);
            if (second) {
                a0 = get_button(&btn[4], 0);
                a1 = get_button(&btn[5], 0);
                a2 = get_button(&btn[6], 0);
                a3 = get_button(&btn[7], 0);
                c0 = get_button(&btn[14], 0);
                c1 = get_button(&btn[15], 0);
                c2 = get_button(&btn[16], 0);
                c3 = get_button(&btn[17], 0);
            } else {
                a0 = 0;
                a1 = 0;
                a2 = 0;
                a3 = 0;
                c0 = 0;
                c1 = 0;
                c2 = 0;
                c3 = 0;
            }
            if (scheme == 3 && (c0 || c1 || c2 || c3)) {
                a0 = c0;
                a1 = c1;
                a2 = c2;
                a3 = c3;
            }
            b21 = buttonDown(&btn[9]);
            b20 = buttonDown(&btn[8]);
            b23 = buttonDown(&btn[19]);
            b22 = buttonDown(&btn[18]);
            b27 = buttonDown(&btn[12]);
            b24 = buttonDown(&btn[11]);
            t = buttonDownRet(&btn[13]);
            b25 = TRUE;
            if (!t) {
                b25 = FALSE;
            }
            b26 = buttonDown(&btn[10]);
            accum_right_jstick[i] |= (c1 << 2) | c0 | (c3 << 6) | (c2 << 4);
            b28 = s0 ? 1 : 0;
            b29 = s1 ? 1 : 0;
            b30 = s2 ? 1 : 0;
            b31 = s3 ? 1 : 0;
            accum_plr_levels[i] |= (a1 << 2) | a0 | (a3 << 6) | (a2 << 4) | (b18 << 18) | (b19 << 19) | (b21 << 21) | (b20 << 20) | (b23 << 23) | (b22 << 22) | (b27 << 27) | (b24 << 24) | (b25 << 25) | (b26 << 26) | (b29 << 29) | (b28 << 28) | (b31 << 31) | (b30 << 30);
            if (analog) {
                padStickAngleLen(&btn[4], &analog_left_ang[i], &mag[0]);
                analog_left_mag[i] = mag[0];
                padStickAngleLen(&btn[14], &analog_right_ang[i], &mag[1]);
                analog_right_mag[i] = mag[1];
                if (scheme == 3 && analog_right_mag[i]) {
                    analog_left_mag[i] = analog_right_mag[i];
                    analog_left_ang[i] = analog_right_ang[i];
                }
            } else {
                analog_left_ang[i] = 0.0f;
                analog_left_mag[i] = 0.0f;
                analog_right_ang[i] = 0.0f;
                analog_right_mag[i] = 0.0f;
            }
        }
    }
    joy_port_state = 0x12B;
}

/* PS2/Xbox ClearControls (InitControls and ClearAllPlayerControls call it there; PS2 clears 8 entries of each array). */
static inline void ClearControls(s32 val) {
    int i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        old_plr_levels[i] = right_jstick[i] = plr_levels[i] = plr_edges[i] = plr_repedges[i] = val;
    }
}

#ifdef PLATFORM_PC
/* headless test probe: the input path's state for port 0 (port/host/host.c logs it) */
void pc_controls_probe(u32 out[8]) {
    out[0] = plr_levels[0]; out[1] = accum_plr_levels[0]; out[2] = aiPadPhase[0]; out[3] = aiPadType[0];
    out[4] = joy_port_busy; out[5] = ctrls_initialized; out[6] = updated; out[7] = pad_port_opened[0][0];
}
#endif

void InitControls(void) {
    init_controls();
    ClearControls(0);
    InitMemCard();
    ctrls_initialized = 1;
}

static inline s32 mtap_open(s32 i) {
    s32 r = sceMtapPortOpen(i);
    return r;
}

static inline s32 MtapConnection(s32 i) {
    s32 r = sceMtapGetConnection(i);
    return r;
}

void serve_mtap(void) {
    s32 i;

    joy_port_state = 100;
    for (i = 0; i < 2; i++) {
        while (joy_port_busy != 0) {
        }
        joy_port_busy = 1;
        if (mtap_open(i) != 0 && mtap_status[i] != 2) {
            mtap_status[i] = 2;
            controller_lost &= ~0xF00;
            LogfilePrintf("MTAP %d CONNECTED\n", i);
            if (MtapConnection(i + 2) != 0 && mtap_open(i + 2) != 0) {
                mtap_card_status[i] = 2;
            }
        }
        joy_port_busy = 0;
    }
    joy_port_state = 199;
}

s32 get_button(PadButton *btn, s32 low) {
    if (btn->flags & 1) {
        if (btn->flags & 2) {
            if (low != 0) {
                if (btn->value > 0x20) {
                    return 3;
                }
            } else {
                if (btn->value > 0x80) {
                    return 3;
                }
                if (btn->value > 0x70) {
                    return 2;
                }
                if (btn->value > 0x60) {
                    return 1;
                }
            }
        } else {
            if (btn->value != 0) {
                return 3;
            }
            return 0;
        }
    }
    return 0;
}

void MtapOpenPort();
void init_controls(void) {
    s32 i;
    s32 chan;
    s32 port;
    s32 ok;
    s32 *p;
    u8 *dst;

    controller_lost = 0;
    aux_sel_active = 0;
    for (i = 0; i < 2; i++) {
        mtap_status[i] = 3;
        mtap_card_status[i] = 3;
    }
    scePadPortClose(0);
    if (mtap_lib < 0) {
        mtap_lib = 0;
        Errorf("Disabling MTAP (load IRX failed)\n");
    } else {
        mtap_lib = sceMtapInit();
    }
    if (mtap_lib == 0) {
        mtap_status[0] = 1;
        mtap_status[1] = 1;
        mtap_card_status[0] = 1;
        mtap_card_status[1] = 1;
    } else {
        for (i = 0; i < 2; i++) {
#ifdef PLATFORM_PC /* the second argument is ignored, as above */
            MtapOpenPort(i);
#else
            MtapOpenPort(i, 1);
#endif
        }
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        chan = i / 4;
        port = i & 3;
        p = &pad_port_opened[chan][port];
        dst = aallPadDmaBuffer + (port + chan * 4) * 0x40;
        if (*p == 0) {
            if ((ok = scePadPortOpen(chan, port, dst)) != 0) {
                *p = 1;
            }
        } else {
            ok = 1;
        }
        if (ok == 0) {
            LogfilePrintf("Unable to open pad port %d %d\n", chan, port);
        }
    }
    memset(aiPadPhase, 0, sizeof(aiPadPhase));
    memset(aiPadType, 0, sizeof(aiPadType));
    memset(aiPadLastState, 0, sizeof(aiPadLastState));
    memset(aiPadTermID, 0, sizeof(aiPadTermID));
    memset(abHasActuator, 0, sizeof(abHasActuator));
}

static inline s32 MtapTryOpen(s32 i) {
    s32 r = sceMtapPortOpen(i);
    return r;
}

static inline s32 MtapQueryConnection(s32 i) {
    s32 r = sceMtapGetConnection(i);
    return r;
}

static inline s32 MtapFirstConnectionCheck(s32 i) {
    if (mtap_conn_checked[i] == 0) {
        s32 r = MtapQueryConnection(i);
        mtap_conn_checked[i] = 1;
        return r;
    }
    return 1;
}

void MtapOpenPort(s32 i) {
    if (mtap_lib != 0 && mtap_status[i] != 1) {
        while (joy_port_busy != 0) {
        }
        joyGetStatus(i * 4, 0);
        if (mtap_status[i] != 2 && aiPadLastState[i * 4] == 0) {
            s32 r;

            joy_port_busy = 1;
            joy_port_state = 1001;
            r = MtapFirstConnectionCheck(i);
            joy_port_state = 1002;
            if (r != 0) {
                r = MtapTryOpen(i);
                joy_port_state = 1003;
                if (r != 0) {
                    mtap_status[i] = 2;
                    controller_lost &= ~0xF00;
                    LogfilePrintf("MTAP %d OPEN\n", i);
                    joy_port_state = 1013;
                    sceMtapGetConnection(i + 2);
                    if (sceMtapPortOpen(i + 2) != 0) {
                        mtap_card_status[i] = 2;
                    }
                }
            }
            joy_port_state = 1099;
            joy_port_busy = 0;
        }
    }
}

f32 sqrtf(f32 x) {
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

#ifdef PLATFORM_PC
/* port/sdk/pad.c: the control style of the player on this pad, so mouse actions follow it */
int pc_pad_scheme(int chan) {
    s32 p = chan >= 0 && chan < MAX_PLAYERS ? pad_to_player[chan] : -1;
    if (p < 0 || p >= MAX_PLAYERS) p = chan;
    return p >= 0 && p < MAX_PLAYERS ? PlayerControl[p].scheme : 0;
}
#endif

#ifdef PLATFORM_PC
/* port/sdk/pad.c (which device plays which player): the game has a player on this pad port */
int pc_port_active(int port) {
    return port >= 0 && port < MAX_PLAYERS && (active_players & (1 << port)) != 0;
}
/* ... and that player is playing now (in the tower or a level, no menu up): a lost controller pauses the game */
extern s32 game_mode;
extern s32 optmenu_active;
int pc_port_in_play(int port) {
    return pc_port_active(port) && game_mode == 0x4010 && optmenu_active == 0;
}
int pc_title_menu_open(void) { return game_mode == 0x8009 && optmenu_active != 0; }
/* the hero pick: and_edges stops at the first press it finds, so Start pressed by a second player in the same frame as
   anybody else's button was lost */
void pc_assign_starts(void) {
    int i;
    for (i = 0; i < MAX_PLAYERS; i++)
        if (pad_to_player[i] < 0 && (plr_edges[i] & 0x40000)) assign_controller(i);
}

/* Start on a free device while the party is in the tower or a shop, where no hero can be picked at that moment (a menu, a
   scroll or the shop is up): that player waits, keeps the device, and picks a hero as soon as it can be done
   (gamemain.c, check_active_players in select.c) */
extern s32 CurWorld;
static u32 pc_join_pads;
extern s32 DemoMode;
/* ... and in the middle of a level, where the hero is picked in the player's own panel (port/host/latejoin.c) */
static int pc_join_place(void) {
    if (DemoMode != 0 || active_players == 0) return 0;
    return game_mode == 0x4012 || game_mode == 0x4010 || game_mode == 0x400C || game_mode == 0x400D || game_mode == 0x400F || game_mode == 0x4013;
}
/* between two levels somebody who waits goes on waiting */
static int pc_join_keep(void) {
    return DemoMode == 0 && active_players != 0 && game_mode >= 0x400C && game_mode <= 0x4017 && game_mode != 0x4014 && game_mode != 0x4015;
}
static void pc_join_poll(void) {
    int i;
    if (game_mode != 0x400B && !pc_join_place() && !pc_join_keep()) {
        pc_join_pads = 0;
        return;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (pad_to_player[i] >= 0) {
            pc_join_pads &= ~(1 << i);
        } else if (pc_join_place() && game_mode != 0x400B && (plr_edges[i] & 0x40000) && !(pc_join_pads & (1 << i))) {
            pc_join_pads |= 1 << i;
            host_log("join: player %d waits to pick a hero\n", i + 1);
        }
    }
}
int pc_join_waiting(int port) { return port >= 0 && port < MAX_PLAYERS && (pc_join_pads & (1 << port)) != 0; }
int pc_join_any(void) { return pc_join_pads != 0; }
void pc_join_cancel(int port) { pc_join_pads &= ~(1 << port); }
/* what somebody who waits presses: they are no player of the game's yet */
u32 pc_join_edges(int port, int repeat) { return repeat ? plr_repedges[port] : plr_edges[port]; }
/* the hero pick is open, or opens now: those who wait are in */
void pc_join_enter(void) {
    int i;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (pc_join_waiting(i) && assign_controller(i) >= 0) {
            pc_join_cancel(i);
            host_log("join: player %d picks a hero\n", i + 1);
        }
    }
}
#endif
