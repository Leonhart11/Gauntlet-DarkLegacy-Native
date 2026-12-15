/* game/game/controls.c: player controls / PS2 scePad+sceMtap shim layer (CONTROLS.OBJ).
 * .text 0x8003104C-0x80034CFC.  Merged from 34 single-function units. */
#include "types.h"
#include "game/controls.h"
#include "game/player.h"

/* ------------------------------------------------------------------ */
/* external code                                                       */
/* ------------------------------------------------------------------ */
extern void* memset(void* p, int c, size_t n);
extern void bulletproof_printf(const char* fmt, ...);
extern void ErrorPrintf(const char* fmt, ...);
extern void FatalErrorf(const char* fmt, ...);
extern void serve_memcard(void);
extern void init_all_dir_info(void);
extern f32 atan2(f32 y, f32 x);
extern f64 __frsqrte(f64 x);

extern void PADControlMotor(s32 chan, u32 cmd);
extern void PADControlAllMotors(const u32* cmds);

/* PS2 scePad/sceMtap shim layer (game/ps2/fakelib) */
extern s32 scePadGetState(s32 port, s32 slot);
extern s32 scePadInfoMode(s32 port, s32 slot, s32 mode, s32 index);
extern s32 scePadRead(s32 port, s32 slot, u8* data);
extern void scePadSetActDirect(s32 port, s32 slot, u8* data);
extern s32 scePadPortOpen(s32 port, s32 slot, void* data);
extern void scePadPortClose(s32 port);
extern s32 sceMtapPortOpen(s32 port);
extern s32 sceMtapGetConnection(s32 port);
extern s32 scePadEnterPressMode(s32 port, s32 slot);
extern s32 scePadInfoPressMode(s32 port, s32 slot);
extern s32 scePadSetMainMode(s32 port, s32 slot, s32 mode, s32 lock);
extern s32 scePadGetReqState(s32 port, s32 slot);
extern s32 scePadSetActAlign(s32 port, s32 slot, u8* align);
extern s32 scePadInfoAct(s32 port, s32 slot, s32 act, s32 index);
extern s32 sceMtapInit(void);
extern void sysResetService(void);

/* special-move combo program (0x8011A2A8, 0xC8 per record) */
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

typedef struct PadButton {
    u8 flags;
    u8 value;
} PadButton;

/* special-move level table + combo codes + names (0x8011AE10) */
typedef struct SMTAB {
    f32 lv[5];
    s32 dir[16];
    const char* names[10];
} SMTAB;

typedef struct PadCmds {
    u32 cmd[4];
} PadCmds;

typedef struct VibeState {
    s32 active;
    s32 timer;
} VibeState;

/* ------------------------------------------------------------------ */
/* data owned by other TUs                                             */
/* ------------------------------------------------------------------ */
extern Player gPlayers[];
extern s32 active_player_mask;
extern s32 gClockStepTicks;

/* ------------------------------------------------------------------ */
/* TU-owned data, in address order                                     */
/* ------------------------------------------------------------------ */

/* --- .data --- */
/* rep_speed: auto-repeat delay ladder (frames) */
static s32 rep_speed[14] = { 30, 20, 10, 6, 3, 3, 3, 3, 2, 2, 2, 2, 1, -1 };
/* player -> pad assignment */
static s32 player_to_pad[4] = { -1, -1, -1, -1 };
/* pad -> player assignment */
static s32 pad_to_player[8] = { -1, -1, -1, -1, 0, 0, 0, 0 };
/* scePadPortOpen done flags [port][slot] */
static s32 pad_port_opened[2][4] = {
    { 0, 0, 0, 0 },
    { 0, 0, 0, 0 },
};
/* SpecialMoves[13]: combo recognizer programs */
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

/* SpecialData[10]: per-scheme turbo masks {lo,hi} x4 */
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

/* JoyMag step table, direction-nibble -> 7x7 grid index, special-move names */
static SMTAB joy_tables = {
    { 0.0f, 0.33f, 0.66f, 1.0f, 1.0f },
    { 3, 2, 1, 0, 4, 0, 0, 0, 5, 0, 0, 0, 6, 0, 0, 0 },
    { "S_MAGIC", "S_ATK_QUICK", "S_ATK_SLOW", "S_TURBO", "S_DEFEND",
      "S_CHARGE", "S_STRAFE", "S_MAGIC_SHIELD", "S_THROW_MAGIC", "S_COMBO_MOVE" },
};
/* vibe_inten */
static f32 vibe_inten[5] = { 0.2f, 0.4f, 0.6f, 0.8f, 1.0f };

/* .rodata */
static const PadCmds vibe_off_cmds = { { 2, 2, 2, 2 } };
/* debug format of the pad dump; only its pool entry survives in the retail build */
static const char sPadDbgFmt[] = "llo %2d lhi %2d rlo %2d rhi %2d tri %2d circle %2d x %2d  square %2d  \n";


/* --- .sdata --- */
static s32 mtap_conn_checked[2] = { 0, 0 };

/* --- .bss --- */
/* pad state: levels, old levels, levels2, edges, repeat edges, sw_cnt, sw_idx */
static u32 plr_levels[4];
static u32 old_plr_levels[4];
static u32 plr_levels2[4];
static u32 plr_edges[4];
static u32 plr_repedges[4];
static u32 plr_sw_cnt[4];
static s32 plr_sw_idx[4];
static s32 sw_cnt[4][12];
static s32 sw_idx[4][12];
/* aallPadDmaBuffer, aiPadPhase/Type/LastState/TermID */
static u8 aallPadDmaBuffer[0x100];
static s32 aiPadPhase[4];
static s32 aiPadType[4];
static s32 aiPadLastState[4];
static s32 aiPadTermID[4];
/* per-player special-move recognizer state (13 {step,timer} pairs) */
static u8 SpecialMoves[4][0x68];
/* JoyAng / JoyMag lookup tables */
static f32 JoyAng[7][7];
static f32 JoyMag[7][7];
/* per-pad rumble state */
static VibeState vibe_state[4];
/* per-player assembled control state */
PLAYERCONTROL PlayerControl[4];
u32 pad_repedges[4];
u32 pad_edges[4];
u32 pad_levels[4];

/* --- .sbss --- */
/* Externally linked small-state run: MWCC emits it in reverse declaration
 * order, so it is declared from the highest address down. */
u32 all_levels;
u32 all_edges;
u32 all_repedges;
s32 mtap_state[2];
s32 mtap_aux_state[2];
s32 pad_read_count;
s32 allow_assignments;
s32 disable_player_controls;
s32 updated;
s32 ctrls_updating;
s32 ctrls_initialized;
s32 mtap_enabled;
u8 abHasActuator[4];
s32 pad_trace_point;
volatile u32 pad_lock;
s32 aux_sel_active;
s32 pad_lost_mask;
/* pad button words (high = held, low = edges) read by the game modules; not
 * referenced in this file -- placement here (rather than combat.c) is a GUESS
 * based on the Xbox CONTROLS.OBJ owning the controller state */
u64 sPreviousFlags;
u64 gControllerButtons;


/* ===== 8003104C ===== */
#pragma push
#pragma optimize_for_size on
BOOL active_player_edge(u32 arg0) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state != 0 && (arg0 & PlayerControl[i].edges)) {
            return TRUE;
        }
    }
    return FALSE;
}
#pragma pop

/* ===== 800310A8 ===== */
#pragma push
/* staged pad arrays (static, but defined after PlayerControl is first used) */
static f32 right_jstick_ang[4];
static f32 right_jstick_mag[4];
static f32 left_jstick_ang[4];
static f32 left_jstick_mag[4];
static u32 pad_new_levels2[4];
static u32 pad_new_levels[4];
static u32 pad_spare_state[4];
static u32 pad_old_levels[4];
s32 and_edges(u32 arg0);

static inline s32 fn_80031594_inline(u32 arg0, s32 arg1) {
    if (arg1 == -1) {
        return and_edges(arg0);
    }
    if (arg0 & PlayerControl[arg1].edges) {
        return arg1 + 1;
    }
    return 0;
}

s32 new_menu_back(s32 arg0) {
    s32 ret = fn_80031594_inline(0x08000000, arg0);

    if (ret != 0) {
        return ret;
    }
    return 0;
}
#pragma pop

/* ===== 80031110 ===== */
#pragma push
#pragma optimize_for_size on
void controls_remove_active_player(s32 plyr) {
    int i;

    if (plyr == -1) {
        for (i = 0; i < 4; i++) {
            player_to_pad[i] = -1;
        }
        for (i = 0; i < 4; i++) {
            plr_edges[i] = 0;
            plr_repedges[i] = 0;
            pad_to_player[i] = -1;
        }
        pad_lost_mask = 0;
    } else {
        s32 pad = player_to_pad[plyr];
        if (pad >= 0) {
            plr_edges[pad] = 0;
            plr_repedges[pad] = 0;
            pad_to_player[pad] = -1;
        }
        player_to_pad[plyr] = -1;
    }

    active_player_mask = 0;
    for (i = 0; i < 4; i++) {
        if (player_to_pad[i] != -1) {
            active_player_mask |= 1 << i;
        }
    }
}
s32 controls_first_active_player(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (player_to_pad[i] != -1) {
            return i;
        }
    }
    return -1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 80031244 ===== */
#pragma push
s32 new_menu_accept(s32 arg0, s32 arg1) {
    s32 ret;
    u32 mask;

    allow_assignments = 1;
    if (arg1 != 0) {
        mask = 0x02040000;
    } else {
        mask = 0x02000000;
    }
    ret = fn_80031594_inline(mask, arg0);
    allow_assignments = 0;
    if (ret != 0) {
        return ret;
    }
    return 0;
}
#pragma pop

/* ===== 800312D0 ===== */
#pragma push
#pragma optimize_for_size on
s32 start_no_assignment(void) {
    s32 i;
    for (i = 0; i < 4; i++) {
        if (plr_levels[i] & 0x40000) {
            return 1;
        }
    }
    return 0;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 8003130C ===== */
#pragma push

s32 and_edges(u32 arg0);

s32 new_start(s32 arg0) {
    s32 ret;

    allow_assignments = 1;
    if (arg0 == -1) {
        ret = and_edges(0x40000);
    } else if (PlayerControl[arg0].edges & 0x40000) {
        ret = arg0 + 1;
    } else {
        ret = 0;
    }
    allow_assignments = 0;
    return ret;
}
#pragma pop

/* ===== 80031374 ===== */
#pragma push
s32 and_edges(u32 arg0);

s32 new_up(s32 arg0) {
    if (arg0 == -1) {
        return and_edges(0x2000000C);
    }
    if (PlayerControl[arg0].edges & 0x2000000C) {
        return arg0 + 1;
    }
    return 0;
}
#pragma pop

/* ===== 800313D8 ===== */
#pragma push

s32 and_edges(u32 arg0);

s32 new_down(s32 arg0) {
    if (arg0 == -1) {
        return and_edges(0x10000003);
    }
    if (PlayerControl[arg0].edges & 0x10000003) {
        return arg0 + 1;
    }
    return 0;
}
#pragma pop

/* ===== 8003143C ===== */
#pragma push

s32 and_edges(u32 arg0);

s32 new_left(s32 arg0) {
    if (arg0 == -1) {
        return and_edges(0x800000C0);
    }
    if (PlayerControl[arg0].edges & 0x800000C0) {
        return arg0 + 1;
    }
    return 0;
}
#pragma pop

/* ===== 800314A0 ===== */
#pragma push

s32 and_edges(u32 arg0);

s32 new_right(s32 arg0) {
    if (arg0 == -1) {
        return and_edges(0x40000030);
    }
    if (PlayerControl[arg0].edges & 0x40000030) {
        return arg0 + 1;
    }
    return 0;
}
#pragma pop

/* ===== 80031504 ===== */
#pragma push
#pragma optimize_for_size on
BOOL any_level(u32 arg0) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (arg0 & plr_levels[i]) {
            return TRUE;
        }
    }
    return FALSE;
}
BOOL any(u32 arg0) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if ((arg0 & plr_levels[i]) && !(arg0 & old_plr_levels[i])) {
            return TRUE;
        }
    }
    return FALSE;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 80031594 ===== */
#pragma push

s32 and_edges(u32 arg0);
s32 new_ctrl(u32 arg0, s32 arg1) {
    if (arg1 == -1) {
        return and_edges(arg0);
    }
    if (arg0 & PlayerControl[arg1].edges) {
        return arg1 + 1;
    }
    return 0;
}
#pragma pop

/* ===== 800315E8 ===== */
#pragma push
s32 assign_controller(s32);

static inline BOOL isPresent(s32 i) {
    if (pad_to_player[i] >= 0) {
        return TRUE;
    }
    return FALSE;
}

#pragma optimize_for_size on
s32 and_edges(u32 mask) {
    s32 i;
    s32 hit;
    s32 present;
    s32 r;

    for (i = 0; i < 4; i++) {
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
#pragma optimize_for_size reset
#pragma pop

/* ===== 800316E0 ===== */
#pragma push
BOOL assigned_controller(s32 arg0) {
    if (pad_to_player[arg0] >= 0) {
        return TRUE;
    }
    return FALSE;
}

s32 assign_controller(s32 arg0) {
    s32* map;
    s32 slot;
    s32 i;
    s32* p;

    if (pad_lost_mask != 0) {
        return -1;
    }
    map = rep_speed + arg0;
    if (*(map += 18) >= 0) {
        return *map;
    }
    if (mtap_state[0] != 2 && mtap_state[1] != 2 && arg0 % 4 == 0) {
        slot = arg0 / 4;
        if (player_to_pad[slot] < 0) {
            player_to_pad[slot] = arg0;
            *map = slot;
            active_player_mask |= 1 << slot;
            return slot;
        }
    }
    slot = arg0 % 4;
    p = &player_to_pad[slot];
    if (*p == -1) {
        *p = arg0;
        *map = slot;
        active_player_mask |= 1 << slot;
        return slot;
    }
    for (i = 0; i < 4; i++) {
        p = (s32 *)((u8 *)player_to_pad + i * sizeof(s32));
        if (*p == -1) {
            *p = arg0;
            *map = i;
            active_player_mask |= 1 << i;
            return i;
        }
    }
    return -1;
}
#pragma pop

/* ===== 80031854 ===== */
#pragma push
static inline void SendPadData(s32 chan) {
    u8 buf[6];

    if (pad_lock == 0) {
        memset(buf, 0, 6);
        scePadSetActDirect(chan / 4, chan & 3, buf);
    }
}

#pragma push
#pragma optimize_for_size on
void vibrators_off(void) {
    PadCmds cmds = vibe_off_cmds;
    s32 i;

    for (i = 0; i < 4; i++) {
        if (vibe_state[i].active != 0) {
            vibe_state[i].timer = 0;
            vibe_state[i].active = 0;
            SendPadData(player_to_pad[i]);
            PADControlMotor(player_to_pad[i], 0);
        }
    }
    PADControlAllMotors(cmds.cmd);
}
#pragma pop
#pragma pop

/* ===== 80031938 ===== */
#pragma push
#pragma optimize_for_size on
static inline void SendPadStrength(s32 chan, f32 strength) {
    u8 buf[6];

    if (pad_lock == 0) {
        memset(buf, 0, 6);
        buf[0] = 0;
        buf[1] = 255.0f * strength;
        scePadSetActDirect(chan / 4, chan & 3, buf);
    }
}
void do_vibe(s32 arg0, s32 arg1, s32 arg2) {
    char *base = (char *)plr_levels;
    if (*(s32 *)(base + arg0 * 0x3C + 0x6A8) != 0 && arg1 >= 0) {
        f32 f;
        if (arg1 < 0) {
            arg1 = 0;
        } else if (arg1 > 4) {
            arg1 = 4;
        }
        f = vibe_inten[arg1];
        SendPadStrength(player_to_pad[arg0], f);
        PADControlMotor(player_to_pad[arg0], 1);
        *(s32 *)(base + arg0 * 8 + 0x658) = 1;
        *(s32 *)(base + arg0 * 8 + 0x65C) = arg2;
    }
}
#pragma pop

/* ===== 80031A40 ===== */
#pragma push
s32 joyReadPad(s32 arg0, PadButton *out);

#pragma optimize_for_size on
u8 joyGetStatus(s32 arg0, PadButton *arg1) {
    s32 next;
    s32 slot;
    s32 port;
    s32 type;
    s32 result;
    u8 buf[6];

    port = arg0 / 4;
    slot = arg0 & 3;
    if (mtap_state[port] == 3 && slot > 0) {
        return 0;
    }
    if (pad_port_opened[port][slot] == 0) {
        return 0;
    }
    pad_trace_point = 0x2BC;
    if (pad_lock != 0) {
        return 0;
    }
    pad_lock = 1;
    type = scePadGetState(port, slot);
    next = aiPadPhase[arg0];
    switch (aiPadPhase[arg0]) {
    case 0:
        aiPadType[arg0] = 0;
        abHasActuator[arg0] = 0;
        if (type == 6 || type == 2) {
            result = scePadInfoMode(port, slot, 1, 0);
            if (result != 0) {
                s32 other = scePadInfoMode(port, slot, 2, 0);

                if (other > 0) {
                    result = other;
                }
                switch (result) {
                case 2:
                    aiPadType[arg0] = 4;
                    next = 0x63;
                    break;
                case 4:
                    aiPadType[arg0] = 1;
                    next = 0x28;
                    break;
                case 5:
                    aiPadType[arg0] = 3;
                    next = 0x63;
                    break;
                case 7:
                    aiPadType[arg0] = 2;
                    next = 0x46;
                    break;
                case 3:
                default:
                    aiPadType[arg0] = 1;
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
        buf[0] = 0;
        buf[1] = 1;
        {
            u8 *p = &buf[2];

            for (result = 0; result < 4; result++) {
                *p++ = 0xFF;
            }
        }
        if (scePadSetActAlign(port, slot, buf) != 0) {
            next++;
        }
        break;
    case 0x47:
        if (scePadGetState(port, slot) != 5) {
            abHasActuator[arg0] = 1;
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
            aiPadType[arg0] = 5;
            next = 0x63;
        }
        break;
    default:
        if (type == 7) {
            sysResetService();
        } else if (type != 6 && type != 2) {
            sysResetService();
        } else {
            result = joyReadPad(arg0, arg1);
            if (result < 0) {
                next = 0;
            }
            if (result > 0) {
                aiPadLastState[arg0] = type;
                aiPadPhase[arg0] = next;
                pad_trace_point = 0x31E;
                pad_lock = 0;
                return 1;
            }
        }
        break;
    }
    aiPadLastState[arg0] = type;
    aiPadPhase[arg0] = next;
    pad_trace_point = 0x31F;
    pad_lock = 0;
    return 0;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 80031E74 ===== */
#pragma push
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

s32 joyReadPad(s32 arg0, PadButton *out)
{
  u8 buf[0x20];
  s32 *type;
  u32 slot = arg0 & 3;
  s32 port = arg0 / 4;
  if ((slot == 0) && (arg0 == 0))
  {
    sysResetService();
  }
  type = &aiPadType[arg0];
  if ((*type) == 0)
  {
    return -1;
  }
  if (pad_port_opened[port][slot] == 0)
  {
    return 0;
  }
  if (scePadRead(port, slot, buf) == 0)
  {
    return 0;
  }
  if (buf[0] != 0)
  {
    return 0;
  }
  if (aiPadTermID[arg0] != 0)
  {
    if (buf[1] != aiPadTermID[arg0])
    {
      aiPadTermID[arg0] = 0;
      return -1;
    }
  }
  else
  {
    aiPadTermID[arg0] = buf[1];
  }
  if (out == ((void *) 0))
  {
    return 1;
  }
  if ((*type) == 5)
  {
    SetAnalog(&out[1], buf[8]);
    SetAnalog(&out[0], buf[9]);
    SetAnalog(&out[2], buf[10]);
    SetAnalog(&out[3], buf[11]);
    SetAnalog(&out[12], buf[12]);
    SetAnalog(&out[11], buf[13]);
    SetAnalog(&out[13], buf[14]);
    SetAnalog(&out[10], buf[15]);
    SetButton(&out[18], !(buf[3] & 0x08));
    SetButton(&out[19], !(buf[3] & 0x02));
    SetButton(&out[8], !(buf[3] & 0x04));
    SetButton(&out[9], !(buf[3] & 0x01));
    SetButton(&out[20], !(buf[2] & 0x08));
    SetButton(&out[23], !(buf[2] & 0x04));
    SetButton(&out[22], !(buf[2] & 0x02));
    SetButton(&out[21], !(buf[2] & 0x01));
  }
  else
  {
    SetButton(&out[0], !(buf[2] & 0x80));
    SetButton(&out[3], !(buf[2] & 0x40));
    SetButton(&out[1], !(buf[2] & 0x20));
    SetButton(&out[2], !(buf[2] & 0x10));
    SetButton(&out[20], !(buf[2] & 0x08));
    SetButton(&out[23], !(buf[2] & 0x04));
    SetButton(&out[22], !(buf[2] & 0x02));
    SetButton(&out[21], !(buf[2] & 0x01));
    SetButton(&out[10], !(buf[3] & 0x80));
    SetButton(&out[13], !(buf[3] & 0x40));
    SetButton(&out[11], !(buf[3] & 0x20));
    SetButton(&out[12], !(buf[3] & 0x10));
    SetButton(&out[18], !(buf[3] & 0x08));
    SetButton(&out[8], !(buf[3] & 0x04));
    SetButton(&out[19], !(buf[3] & 0x02));
    SetButton(&out[9], !(buf[3] & 0x01));
  }
  if ((*type) == 4)
  {
    out[4].flags = 0;
    out[4].value = 0;
    out[5].flags = 0;
    out[5].value = 0;
    out[6].flags = 0;
    out[6].value = 0;
    out[7].flags = 0;
    out[7].value = 0;
    out[14].flags = 0;
    out[14].value = 0;
    out[15].flags = 0;
    out[15].value = 0;
    out[16].flags = 0;
    out[16].value = 0;
    out[17].flags = 0;
    out[17].value = 0;
  }
  else
  {
    SetAnalog(&out[4], (0x80 - buf[6]) * 2);
    SetAnalog(&out[5], (buf[6] - 0x80) * 2);
    SetAnalog(&out[6], (0x80 - buf[7]) * 2);
    SetAnalog(&out[7], (buf[7] - 0x80) * 2);
    SetAnalog(&out[14], (0x80 - buf[4]) * 2);
    SetAnalog(&out[15], (buf[4] - 0x80) * 2);
    SetAnalog(&out[16], (0x80 - buf[5]) * 2);
    SetAnalog(&out[17], (buf[5] - 0x80) * 2);
  }
  return 1;
}
#pragma pop

/* ===== 80032778 ===== */
#pragma push
void ClearPlayerControl(s32, s32);
void ClearAllPlayerControls(s32);

static inline void clearSlots(s32 val) {
    s32 i;
    s32 j;

    for (i = 0; i < 4; i++) {
        ClearPlayerControl(i, 0);
        for (j = 0; j < 12; j++) {
            sw_cnt[i][j] = val;
            sw_idx[i][j] = val;
        }
        pad_old_levels[i] = val;
    }
}

#pragma optimize_for_size on
void EnablePlayerControls(void) {
    clearSlots(disable_player_controls = 0);
    ClearAllPlayerControls(4);
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 80032814 ===== */
#pragma push
#pragma push
#pragma optimize_for_size on
void DisablePlayerControls(void) {
    clearSlots(disable_player_controls = 0);
    ClearAllPlayerControls(4);
    disable_player_controls = 1;
}
#pragma pop
#pragma pop

/* ===== 800328B8 ===== */
#pragma push
static inline void resetSlot(s32 i, s32 val) {
    PlayerControl[i].inactive = val;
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

#pragma optimize_for_size on
void ClearControls(void) {
    s32 i;
    s32 j;

    disable_player_controls = 0;
    for (i = 0; i < 4; i++) {
        resetSlot(i, 0);
        for (j = 0; j < 12; j++) {
            sw_cnt[i][j] = 0;
            sw_idx[i][j] = 0;
        }
        pad_old_levels[i] = 0;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 80032964 ===== */
#pragma push
void InitJoyAng(void);

static void clear_button_records_32964(u8 *p) {
    int j;

    for (j = 0; j < 13; j++) {
        *(u32 *)(p + j * 8 + 4) = *(u32 *)(p + j * 8) = 0;
    }
}

#pragma optimize_for_size on
void InitPlayerControls(void) {
    int i, j;

    disable_player_controls = 0;
    for (i = 0; i < 4; i++) {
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
        pad_old_levels[i] = 0;
        PlayerControl[i].scheme = 0;
        PlayerControl[i].rumble = 1;
        PlayerControl[i].autoaim = 1;
        PlayerControl[i].autoattack = 1;
    }
    InitJoyAng();
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 80032A80 ===== */
#pragma push
void ClearPlayerControl(s32 arg0, s32 arg1);

#pragma push
#pragma optimize_for_size on
static inline void clearFlags(s32 value) {
    s32 i;

    for (i = 0; i < 4; i++) {
        old_plr_levels[i] = plr_levels2[i] = plr_levels[i] = plr_edges[i] = plr_repedges[i] = value;
    }
}

void ClearAllPlayerControls(s32 arg0) {
    s32 i;

    if (arg0 < 0) {
        clearFlags(0);
        arg0 = -arg0;
    }
    for (i = 0; i < 4; i++) {
        PlayerControl[i].inactive = arg0;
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
        pad_spare_state[i] = pad_repedges[i] = pad_edges[i] = pad_levels[i] = 0;
    }
    all_levels = 0;
    all_edges = 0;
    all_repedges = 0;
}
#pragma pop

void ClearPlayerControl(s32 arg0, s32 arg1) {
    PlayerControl[arg0].inactive = arg1;
    PlayerControl[arg0].levels = 0;
    PlayerControl[arg0].edges = 0;
    PlayerControl[arg0].repedges = 0;
    PlayerControl[arg0].special = 0;
    PlayerControl[arg0].lastspecial = 0;
    PlayerControl[arg0].specialdelay = 0;
    PlayerControl[arg0].joyang = 0.0f;
    PlayerControl[arg0].joymag = 0.0f;
    PlayerControl[arg0].fireang = 0.0f;
    PlayerControl[arg0].firemag = 0.0f;
}
#pragma pop

/* ===== 80032B84 ===== */
#pragma push
void ReadControls(void);
void ControlsUpdate(void);
s32 CheckSpecials(s32, u32);

static inline void fn_80032B84_stop(s32 chan) {
    u8 buf[0x10];

    if (pad_lock == 0) {
        memset(buf, 0, 6);
        scePadSetActDirect(chan / 4, chan & 3, buf);
    }
}

static inline void fn_80032B84_reset(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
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

static inline void fn_80032B84_updateStops(void) {
    s32 i;
    s32 *timer;
    s32 *p;

    for (i = 0; i < 4; i++) {
        p = &vibe_state[i].active;
        if (*p != 0) {
            timer = &vibe_state[i].timer;
            if (--*timer < 0) {
                *timer = 0;
                *p = 0;
                fn_80032B84_stop(player_to_pad[i]);
                PADControlMotor(*(s32 *)((u8 *)player_to_pad + i * sizeof(s32)), 0);
            }
        }
    }
}

static inline void fn_80032B84_print(void) {
    s32 j;
    s32 k;
    PLAYERCONTROL *e;

    for (k = 0; k < 4; k++) {
        e = &PlayerControl[k];
        if (e->edges != 0) {
            for (j = 8; j <= 17; j++) {
                if ((1 << j) & e->edges) {
                    bulletproof_printf("Control %d has %s pressed.\n", k, joy_tables.names[j - 8]);
                }
            }
        }
    }
}

#pragma optimize_for_size on
void PlayerControls(void) {
    s32 n;
    PLAYERCONTROL *e;
    int idx;
    s32 *timer;
    register s32 *state;
    u32 v;
    s32 hi;
    s32 lo;
    f32 mag;

    ReadControls();
    pad_read_count = 0;
    if (disable_player_controls) {
        fn_80032B84_reset();
    } else {
        pad_trace_point = 0x190;
        ControlsUpdate();
        fn_80032B84_updateStops();
        for (n = 0; n < 4; n++) {
            idx = player_to_pad[n];
            if (idx != -1 && (e = &PlayerControl[n])->inactive == 0) {
                e->levels = v = plr_levels[idx];
                e->edges = plr_edges[idx];
                e->repedges = plr_repedges[idx];
                hi = joy_tables.dir[(v & 0xF0) >> 4];
                lo = joy_tables.dir[v & 0xF];
                mag = left_jstick_mag[idx];
                if (mag > 0.33) {
                    e->joyang = left_jstick_ang[idx];
                    e->joymag = mag;
                } else {
                    e->joyang = JoyAng[hi][lo];
                    e->joymag = JoyMag[hi][lo];
                }
                if (e->scheme == 2) {
                    mag = right_jstick_mag[idx];
                    if (mag > 0.5) {
                        e->fireang = right_jstick_ang[idx];
                        e->firemag = mag;
                    } else {
                        v = *(u32 *)((u8 *)plr_levels2 + idx * sizeof(u32));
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
                e->special = CheckSpecials(n, pad_levels[n]);
            }
            state = &PlayerControl[n].special;
            if (*state != 0) {
                *timer = 10;
                e->lastspecial = *state;
            }
        }
        fn_80032B84_print();
        serve_memcard();
        pad_trace_point = 0x1F3;
    }
}
#pragma pop

/* ===== 80032F30 ===== */
#pragma push
static const f64 kHalfPi = 1.570796327;
static const f64 kNegHalfPi = -1.570796327;
static const f64 kZero = 0.0;
static const f64 kPi = 3.141592654;
#pragma optimize_for_size on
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
#pragma optimize_for_size reset
#pragma pop

/* ===== 800330D4 ===== */
#pragma push
static inline void PadCopy(void* dst, void* src, s32 n)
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

static inline s32 PFs6(s32 now, s32 old) { if (now && !old) return now << 6; return 0; }
static inline s32 PFs4(s32 now, s32 old) { if (now && !old) return now << 4; return 0; }
static inline s32 PFs2(s32 now, s32 old) { if (now && !old) return now << 2; return 0; }
static inline s32 PFs0(s32 now, s32 old) { if (now && !old) return now << 0; return 0; }
void serve_mtap();
#pragma optimize_for_size on
void ControlsUpdate(void) {
    u32 n6, n4, n2;
    u32 m1;
    s32 type;
    s32 k;
    u32 c;
    u32 m0;
    u8 prev8;
    u32 old[4];
    u32 b27, b24, b25, b26, b29, b28, b31, b30;
    s32 i;
    u8 cur8;
    u32 b18, b19, b9, b10, b8, b15, b16, b11, b12, b14, b13, b17, b21, b20, b23, b22;
    u32 v6, v4, v0, v2;
    u32 cur;
    s32 j;
    s32 o6, o4, o0, o2;
    u32 prev;
    u32 new_var;
    int new_var2;
    int new_var6;
    int new_var4;
    s32 delta;
    s32 n0;

    PadCopy(old, plr_levels, 16);
    PadCopy(old_plr_levels, plr_levels, 16);

    if (ctrls_initialized != 0) {
        if (updated == 0) {
            return;
        }
        updated = 0;
        for (i = 0; i < 4; i++) {
            plr_levels[i] = pad_new_levels[i];
            plr_levels2[i] = pad_new_levels2[i];
        }
    } else {
        for (i = 0; i < 4; i++) {
            plr_levels[i] = plr_levels2[i] = 0;
        }
    }

    pad_trace_point = 300;
    ctrls_updating = 1;
    if (mtap_enabled != 0) {
        if (aux_sel_active != 0) {
            serve_mtap(1);
        } else {
            serve_mtap(0);
        }
    }

    all_repedges = 0;
    delta = gClockStepTicks;
    all_levels = 0;
    all_edges = 0;

    for (i = 0; i < 4; i++) {
        j = player_to_pad[i];
        if (j == -1) {
            j = i;
        }
        prev = old[j];
        cur = plr_levels[j];
        prev8 = prev;
        cur8 = cur;
        type = PlayerControl[i].scheme;
        if (cur != 0) {
            for (k = 0; k < 10; k++) {
                m0 = special_btn_masks[k][type][0];
                m1 = special_btn_masks[k][type][1];
                if ((m0 & cur) || (m1 & cur)) {
                    cur |= 1 << (k + 8);
                }
            }
            plr_levels[j] = cur;

            n6 = (new_var6 = (cur8 >> 6) & 3);
            o6 = prev8 & 0xC0;
            v6 = PFs6(n6, o6);
            n4 = (new_var4 = (cur8 >> 4) & 3);
            o4 = prev8 & 0x30;
            v4 = PFs4(n4, o4);
            o0 = prev8 & 3;
            v0 = PFs0(n0 = cur8 & 3, o0);
            n2 = (new_var2 = (cur8 >> 2) & 3);
            o2 = prev8 & 0xC;
            v2 = PFs2(n2, o2);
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
        pad_levels[i] = plr_levels[k];
        pad_edges[i] = pad_levels[i] & (pad_old_levels[i] ^ pad_levels[i]);
        pad_repedges[i] = pad_edges[i];
        if (pad_levels[i] != 0 && pad_levels[i] == pad_old_levels[i]) {
            sw_cnt[i][0] += delta;
            if (sw_cnt[i][0] >= rep_speed[sw_idx[i][0]]) {
                sw_cnt[i][0] -= rep_speed[sw_idx[i][0]];
                sw_idx[i][0]++;
                if (rep_speed[sw_idx[i][0]] <= 0) {
                    sw_idx[i][0]--;
                }
                pad_repedges[i] |= pad_levels[i];
            }
        } else {
            sw_cnt[i][0] = 0;
            sw_idx[i][0] = 0;
        }
        all_edges |= pad_edges[i];
        all_levels |= pad_levels[i];
        all_repedges |= pad_repedges[i];
        pad_old_levels[i] = pad_levels[i];
    }

    for (i = 0; i < 4; i++) {
        pad_new_levels2[i] = 0;
        pad_new_levels[i] = 0;
    }
    ctrls_updating = 0;
    pad_trace_point = 399;
}
#pragma pop

/* ===== 80033A60 ===== */
#pragma push
static inline void ResetCombo(ComboState *s) {
    s->step = 0;
    s->timer = 0;
}

static inline void ResetCombos(ComboState *states) {
    u32 i;

    for (i = 0; i < 13; i++) {
        ResetCombo(&states[i]);
    }
}



#pragma push
#pragma optimize_for_size on
s32 CheckSpecials(s32 player, u32 buttons) {
    u32 input;
    Combo *combo;
    ComboState *s;
    ComboState *states;
    u32 i;
    s32 step;
    s32 result;
    s32 unused[2];

    states = (ComboState *)SpecialMoves[player];
    result = 0;
    for (i = 0; i < 13; i++) {
        combo = &SpecialData[i];
        input = combo->byteInput ? buttons & 0xFF : buttons;
        s = &states[i];

        while (1) {
            u32 mask;
            s32 any;
            s32 none;
            u32 m;
            ComboStep *cs;

            step = s->step;
            cs = &combo->steps[step];
            mask = cs->mask;
            any = (mask & 0x8000) ? 1 : 0;
            none = (mask & 0x4000) ? 1 : 0;
            m = mask & ~0x8000;

            if (step >= 16) {
                FatalErrorf("Error! Special Move %d stage = %d > %d", i, step, 16);
            }
            if (m == 0xFFF) {
                result = combo->result;
            } else if (input == m || (any && (input & m)) || (none && !(input & m))) {
                s32 *hold = &combo->steps[step].hold;
                if (*hold == -1) {
                    result = combo->result;
                } else {
                    s32 *timer = &s->timer;
                    *timer = *timer + 1;
                    if (*timer > (*hold ? *hold : 6)) {
                        s->step = 0;
                        *timer = 0;
                    }
                }
            } else if (s->timer >= combo->steps[step].time) {
                s->step++;
                s->timer = 0;
                continue;
            } else {
                ResetCombo(s);
            }
            break;
        }
        if (result) {
            break;
        }
    }
    if (result) {
        ResetCombos(states);
    }
    return result;
}
#pragma pop
#pragma pop

/* ===== 80033C5C ===== */
#pragma push
f32 sqrtf(f32);
s32 get_button(PadButton *, s32);

static inline BOOL PadPressed_80033C5C(PadButton *b) {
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

static inline BOOL PadPressedD_80033C5C(PadButton *b) {
    if (b->flags & 1) {
        if (b->flags & 2) {
            return b->value > 5 ? 1 : 0;
        } else {
            return b->value ? 1 : 0;
        }
    }
    return FALSE;
}

static inline s32 PadValue_80033C5C(PadButton *b) {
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

static inline BOOL PadIsAnalog_80033C5C(s32 type) {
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

static inline f32 PadSqrt_80033C5C(f32 x) {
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

static inline void PadStickC_80033C5C(PadButton *b, f32 *angle, f32 *length) {
    s32 xp = PadValue_80033C5C(&b[0]);
    s32 xn = PadValue_80033C5C(&b[1]);
    s32 yn = PadValue_80033C5C(&b[2]);
    s32 yp = PadValue_80033C5C(&b[3]);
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
    *length = PadSqrt_80033C5C(sum) < (max = 1.0f) ? sqrtf(sum) : max;
}

void ReadControls(void) {
    PadButton btn[24];
    s32 s1, s2, s3;
    s32 mode;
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

    if (ctrls_initialized == 0 || ctrls_updating != 0 || pad_lock != 0) {
        return;
    }
    pad_read_count++;
    updated = 1;
    pad_trace_point = 0xC8;
    for (i = 0; i < 4; i++) {
        if (joyGetStatus(i, btn)) {
            s32 index = pad_to_player[i];
            t = PadPressedD_80033C5C(&btn[20]);
            b18 = TRUE;
            if (!t) {
                b18 = FALSE;
            }
            b19 = PadPressed_80033C5C(&btn[21]);
            mode = index >= 0 ? PlayerControl[index].scheme : 0;
            analog = PadIsAnalog_80033C5C(aiPadType[i]);
            second = PadIsAnalog_80033C5C(aiPadType[i]);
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
            if (mode == 3 && (c0 || c1 || c2 || c3)) {
                a0 = c0;
                a1 = c1;
                a2 = c2;
                a3 = c3;
            }
            b21 = PadPressed_80033C5C(&btn[9]);
            b20 = PadPressed_80033C5C(&btn[8]);
            b23 = PadPressed_80033C5C(&btn[19]);
            b22 = PadPressed_80033C5C(&btn[18]);
            b27 = PadPressed_80033C5C(&btn[12]);
            b24 = PadPressed_80033C5C(&btn[11]);
            t = PadPressedD_80033C5C(&btn[13]);
            b25 = TRUE;
            if (!t) {
                b25 = FALSE;
            }
            b26 = PadPressed_80033C5C(&btn[10]);
            pad_new_levels2[i] |= (c1 << 2) | c0 | (c3 << 6) | (c2 << 4);
            b28 = s0 ? 1 : 0;
            b29 = s1 ? 1 : 0;
            b30 = s2 ? 1 : 0;
            b31 = s3 ? 1 : 0;
            pad_new_levels[i] |= (a1 << 2) | a0 | (a3 << 6) | (a2 << 4) | (b18 << 18) | (b19 << 19) | (b21 << 21) | (b20 << 20) | (b23 << 23) | (b22 << 22) | (b27 << 27) | (b24 << 24) | (b25 << 25) | (b26 << 26) | (b29 << 29) | (b28 << 28) | (b31 << 31) | (b30 << 30);
            if (analog) {
                PadStickC_80033C5C(&btn[4], &left_jstick_ang[i], &mag[0]);
                left_jstick_mag[i] = mag[0];
                PadStickC_80033C5C(&btn[14], &right_jstick_ang[i], &mag[1]);
                right_jstick_mag[i] = mag[1];
                if (mode == 3 && right_jstick_mag[i]) {
                    left_jstick_mag[i] = right_jstick_mag[i];
                    left_jstick_ang[i] = right_jstick_ang[i];
                }
            } else {
                left_jstick_ang[i] = 0.0f;
                left_jstick_mag[i] = 0.0f;
                right_jstick_ang[i] = 0.0f;
                right_jstick_mag[i] = 0.0f;
            }
        }
    }
    pad_trace_point = 0x12B;
}
#pragma pop

/* ===== 800347A0 ===== */
#pragma push
extern void init_controls(void);

static inline void ClearArrays(s32 val) {
    int i;

    for (i = 0; i < 4; i++) {
        old_plr_levels[i] = plr_levels2[i] = plr_levels[i] = plr_edges[i] = plr_repedges[i] = val;
    }
}

#pragma optimize_for_size on
void InitControls(void) {
    init_controls();
    ClearArrays(0);
    init_all_dir_info();
    ctrls_initialized = 1;
}
#pragma pop

/* ===== 8003480C ===== */
#pragma push
#pragma optimize_for_size on
static inline s32 fn_8003480C_test(s32 i) {
    s32 r = sceMtapPortOpen(i);
    return r;
}

static inline s32 fn_8003480C_check(s32 i) {
    s32 r = sceMtapGetConnection(i);
    return r;
}

void serve_mtap(void) {
    s32 i;

    pad_trace_point = 100;
    for (i = 0; i < 2; i++) {
        while (pad_lock != 0) {
        }
        pad_lock = 1;
        if (fn_8003480C_test(i) != 0 && mtap_state[i] != 2) {
            mtap_state[i] = 2;
            pad_lost_mask &= ~0xF00;
            bulletproof_printf("MTAP %d CONNECTED\n", i);
            if (fn_8003480C_check(i + 2) != 0 && fn_8003480C_test(i + 2) != 0) {
                mtap_aux_state[i] = 2;
            }
        }
        pad_lock = 0;
    }
    pad_trace_point = 199;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 800348EC ===== */
#pragma push
s32 get_button(PadButton *arg0, s32 arg1) {
    if (arg0->flags & 1) {
        if (arg0->flags & 2) {
            if (arg1 != 0) {
                if (arg0->value > 0x20) {
                    return 3;
                }
            } else {
                if (arg0->value > 0x80) {
                    return 3;
                }
                if (arg0->value > 0x70) {
                    return 2;
                }
                if (arg0->value > 0x60) {
                    return 1;
                }
            }
        } else {
            if (arg0->value != 0) {
                return 3;
            }
            return 0;
        }
    }
    return 0;
}
#pragma pop

/* ===== 80034974 ===== */
#pragma push
void MtapOpenPort();
#pragma optimize_for_size on
void init_controls(void) {
    s32 i;
    s32 chan;
    s32 port;
    s32 ok;
    s32 *p;
    u8 *dst;

    pad_lost_mask = 0;
    aux_sel_active = 0;
    for (i = 0; i < 2; i++) {
        mtap_state[i] = 3;
        mtap_aux_state[i] = 3;
    }
    scePadPortClose(0);
    if (mtap_enabled < 0) {
        mtap_enabled = 0;
        ErrorPrintf("Disabling MTAP (load IRX failed)\n");
    } else {
        mtap_enabled = sceMtapInit();
    }
    if (mtap_enabled == 0) {
        mtap_state[0] = 1;
        mtap_state[1] = 1;
        mtap_aux_state[0] = 1;
        mtap_aux_state[1] = 1;
    } else {
        for (i = 0; i < 2; i++) {
            MtapOpenPort(i, 1);
        }
    }
    for (i = 0; i < 4; i++) {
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
            bulletproof_printf("Unable to open pad port %d %d\n", chan, port);
        }
    }
    memset(aiPadPhase, 0, 0x10);
    memset(aiPadType, 0, 0x10);
    memset(aiPadLastState, 0, 0x10);
    memset(aiPadTermID, 0, 0x10);
    memset(abHasActuator, 0, 4);
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 80034B3C ===== */
#pragma push
#pragma optimize_for_size on
static inline s32 fn_80034B3C_test(s32 i) {
    s32 r = sceMtapPortOpen(i);
    return r;
}

static inline s32 fn_80034B3C_check(s32 i) {
    s32 r = sceMtapGetConnection(i);
    return r;
}

static inline s32 fn_80034B3C_init(s32 i) {
    if (mtap_conn_checked[i] == 0) {
        s32 r = fn_80034B3C_check(i);
        mtap_conn_checked[i] = 1;
        return r;
    }
    return 1;
}

void MtapOpenPort(s32 i) {
    if (mtap_enabled != 0 && mtap_state[i] != 1) {
        while (pad_lock != 0) {
        }
        joyGetStatus(i * 4, 0);
        if (mtap_state[i] != 2 && aiPadLastState[i * 4] == 0) {
            s32 r;

            pad_lock = 1;
            pad_trace_point = 1001;
            r = fn_80034B3C_init(i);
            pad_trace_point = 1002;
            if (r != 0) {
                r = fn_80034B3C_test(i);
                pad_trace_point = 1003;
                if (r != 0) {
                    mtap_state[i] = 2;
                    pad_lost_mask &= ~0xF00;
                    bulletproof_printf("MTAP %d OPEN\n", i);
                    pad_trace_point = 1013;
                    sceMtapGetConnection(i + 2);
                    if (sceMtapPortOpen(i + 2) != 0) {
                        mtap_aux_state[i] = 2;
                    }
                }
            }
            pad_trace_point = 1099;
            pad_lock = 0;
        }
    }
}
#pragma pop

/* ===== 80034C88 ===== */
#pragma push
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
#pragma pop
