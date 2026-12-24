#ifndef CODE_GAME_CONTROLS_H
#define CODE_GAME_CONTROLS_H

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

extern PLAYERCONTROL PlayerControl[MAX_PLAYERS];
extern u64 AuxLevels;     /* flag word; nothing writes it (see controls.c) */
extern u64 AuxEdges;
extern u32 JoyLevels[MAX_PLAYERS];
extern u32 JoyEdges[MAX_PLAYERS];
extern u32 JoyRepEdges[MAX_PLAYERS];
extern u32 JoyAnyLevel;
extern u32 JoyAnyEdge;
extern u32 JoyAnyRepEdge;
extern s32 controller_lost;
extern s32 aux_sel_active;
extern volatile u32 joy_port_busy;
extern s32 joy_port_state;
extern u8 abHasActuator[MAX_PLAYERS];
extern s32 mtap_lib;
extern s32 mtap_status[2];
extern s32 mtap_card_status[2];
extern s32 ctrls_initialized;
extern s32 ctrls_mutex;
extern s32 updated;
extern s32 disable_player_controls;
extern s32 allow_assignments;
extern s32 reads_last_frame;

void InitControls(void);
void init_controls(void);
void ControlsUpdate(void);
void ReadControls(void);
void PlayerControls(void);
void InitPlayerControls(void);
void ResetPlayerControls(void);
void ClearAllPlayerControls(s32 inactive_frames);
void ClearPlayerControl(s32 idx, s32 inactive_frames);
void EnablePlayerControls(void);
void DisablePlayerControls(void);
void InitJoyAng(void);
s32 CheckSpecials(s32 plyridx, u32 levels);

/* pads and the multitap */
u8 joyGetStatus(s32 idx, PadButton *pbuttonlist);
s32 joyReadPad(s32 port, PadButton *pbuttonlist);
s32 get_button(PadButton *btn, s32 low);
void serve_mtap(void);
void MtapOpenPort(s32 i);
void vibrators_off(void);
void do_vibe(s32 p, s32 amt, s32 ticks);

/* controller assignment */
BOOL assigned_controller(s32 ctrl);
s32 assign_controller(s32 ctrl);
s32 start_no_assignment(void);
s32 controls_first_active_player(void);
void controls_remove_active_player(s32 plyr);

/* button queries */
BOOL any(u32 mask);
BOOL any_level(u32 mask);
BOOL active_player_edge(u32 mask);
s32 and_edges(u32 mask);
s32 new_ctrl(u32 mask, s32 hc);
s32 new_start(s32 hc);
s32 new_right(s32 hc);
s32 new_left(s32 hc);
s32 new_down(s32 hc);
s32 new_up(s32 hc);
s32 new_menu_accept(s32 hc, s32 startok);
s32 new_menu_back(s32 hc);

f32 sqrtf(f32 x);

#ifdef __cplusplus
}
#endif

#endif
