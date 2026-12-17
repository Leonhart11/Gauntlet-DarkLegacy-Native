#ifndef GAME_GAME_CONTROLS_H
#define GAME_GAME_CONTROLS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Per-player control state (Xbox struct PLAYERCONTROL, 0x3C, field for field).
 * The four records are PlayerControl. */
typedef struct PLAYERCONTROL {
    /* 0x00 */ u32 inactive;     /* frames left with input cleared */
    /* 0x04 */ s32 levels;       /* held buttons */
    /* 0x08 */ s32 edges;        /* new presses (new_* family reads) */
    /* 0x0C */ s32 repedges;     /* auto-repeat edges */
    /* 0x10 */ s32 specialdelay; /* special-move cooldown */
    /* 0x14 */ s32 special;      /* CheckSpecials result this frame */
    /* 0x18 */ s32 lastspecial;  /* last special id */
    /* 0x1C */ f32 joyang;       /* move direction and magnitude */
    /* 0x20 */ f32 joymag;
    /* 0x24 */ f32 fireang;      /* fire direction and magnitude (set in scheme 2 only) */
    /* 0x28 */ f32 firemag;
    /* 0x2C */ s32 scheme;       /* enum CTRL_SCHEME; selects the special_btn_masks set */
    /* 0x30 */ s32 rumble;       /* rumble on (options menu, saved per player) */
    /* 0x34 */ s32 autoaim;
    /* 0x38 */ s32 autoattack;
} PLAYERCONTROL;

/* One input as joyReadPad decodes the PS2 pad report: flags 1 = digital button,
 * 3 = analog (value 0..255); 0 = not present. */
typedef struct PadButton {
    u8 flags;
    u8 value;
} PadButton;

extern PLAYERCONTROL PlayerControl[4];
extern u64 gControllerButtons;     /* flag word; nothing writes it (see controls.c) */
extern u64 sPreviousFlags;
extern u32 pad_levels[4];
extern u32 pad_edges[4];
extern u32 pad_repedges[4];
extern u32 all_levels;
extern u32 all_edges;
extern u32 all_repedges;
extern s32 pad_lost_mask;
extern s32 aux_sel_active;
extern volatile u32 pad_lock;
extern s32 pad_trace_point;
extern u8 abHasActuator[4];
extern s32 mtap_enabled;
extern s32 mtap_state[2];
extern s32 mtap_aux_state[2];
extern s32 ctrls_initialized;
extern s32 ctrls_updating;
extern s32 updated;
extern s32 disable_player_controls;
extern s32 allow_assignments;
extern s32 pad_read_count;

void InitControls(void);
void init_controls(void);
void ReadControls(void);
void ControlsUpdate(void);
void PlayerControls(void);
void InitPlayerControls(void);
void ResetPlayerControls(void);
void ClearAllPlayerControls(s32 inactive);
void ClearPlayerControl(s32 player, s32 inactive);
void EnablePlayerControls(void);
void DisablePlayerControls(void);
void InitJoyAng(void);
s32 CheckSpecials(s32 player, u32 buttons);

/* pads and the multitap */
u8 joyGetStatus(s32 chan, PadButton *out);
s32 joyReadPad(s32 chan, PadButton *out);
s32 get_button(PadButton *btn, s32 low);
void serve_mtap(void);
void MtapOpenPort(s32 i);
void vibrators_off(void);
void do_vibe(s32 player, s32 level, s32 time);

/* controller assignment */
BOOL assigned_controller(s32 pad);
s32 assign_controller(s32 pad);
s32 start_no_assignment(void);
s32 controls_first_active_player(void);
void controls_remove_active_player(s32 plyr);

/* button queries */
BOOL any(u32 mask);
BOOL any_level(u32 mask);
BOOL active_player_edge(u32 mask);
s32 and_edges(u32 mask);
s32 new_ctrl(u32 mask, s32 player);
s32 new_start(s32 player);
s32 new_up(s32 player);
s32 new_down(s32 player);
s32 new_left(s32 player);
s32 new_right(s32 player);
s32 new_menu_accept(s32 player, s32 withStart);
s32 new_menu_back(s32 player);

f32 sqrtf(f32 x);

#ifdef __cplusplus
}
#endif

#endif
