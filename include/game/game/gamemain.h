#ifndef GAME_GAME_GAMEMAIN_H
#define GAME_GAME_GAMEMAIN_H

#include "types.h"
#include "game/gamemode.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Game-mode dispatch, level start/exit, wave timer, compass and HUD blits (GAMEMAIN.OBJ).
 * gGameMode holds one of the M_* / MA_* / MG_* ids from game/gamemode.h. */
extern void* SandglassBlit[4];
extern s32 soft_reset[4];
extern f32 restore_pos[4][3];
extern s32 num_playing_players;
extern s32 gNumPlayers;
extern s32 num_live_players;
extern s32 num_joined_players;
extern s32 gGameplayPauseTimer;
extern s32 game_over_timer;
extern s32 game_mode_timer;
extern s32 gGameMode;
extern s32 show_path_old;
extern s32 ResetCount;
extern s32 old_game_mode;
extern s32 hot_voice2;
extern s32 hot_voice1;
extern s32 exit_attract_pending;
extern u8 prefs_initted;
extern void* Compass;
extern void* white_texture;
extern s32 world_mem_used;
extern void* ThermBlit[];          /* [2]; unsized: a sized 8-byte extern moves player.c accesses to r13 */
extern void* transition_blit;
extern s32 wave_end_state;
extern s32 level_intro_state;
extern s32 gScriptedCameraState;
extern s32 lbl_803447C0;          /* unnamed */
extern s32 lbl_803447C4;          /* unnamed */
extern s32 lbl_803447C8;          /* unnamed */
extern s32 level_play_ticks;
extern s32 exit_progress;
extern f32 old_shrink_scale;
extern f32 shrink_scale;
extern s32 time_stop_active;
extern s32 playing_player_mask;
extern s32 show_path_cancel;
extern s32 show_path_count;
extern s32 show_path;
extern s32 lbl_803447F0;          /* unnamed */
extern s32 show_path_timer;
extern s32 lbl_803447F8;          /* unnamed */
extern s32 lbl_803447FC;          /* unnamed */
extern s32 game_frame_count;
extern s32 players_must_stop;
extern s32 good_wiz_exit_now;
extern s32 good_wiz_exit_timer;
extern s32 wave_timer_muted;
extern f32 wave_time_total;
extern f32 wave_time_left;
extern s32 level_exit_code;
extern s32 sLastWorldLevel;
extern u32 active_player_mask;
extern s32 hidden_chars_allowed;
extern s32 sfx_alt_sounds;
extern s32 lbl_80344830;          /* unnamed */
extern s32 game_preload_model;
extern s32 game_preload_wave;
extern f32 therm_dist_scale;
extern s32 oldfps;
extern s32 tower_preload_id;
extern s16 CompassPos[2];
extern f32 CompassScale;
extern f32 CompassZ;
extern s32 CompassAlpha;

void StartCompass(void);
void UpdateCompass(void);
void do_over(void);
s32 do_stats_display(void);
void ResetModels(void);
void game_init_data(void);
void init_next_level(void);
void init_moving_objects(s32 unused);
void TransitionBlitHide(void);
void TransitionBlitShow(s32 fullScreen);
void EndTower(void);
s32 ShowLoading(void);
void LoadTowerAndSelect(void);
void AllocMBMem(void);
s32 GameDataInit(s32 wave, s32 mode, s32 loadResult);
void LockModels(s32 slot);
s32 reset_game_data(s32 wave, s32 unused, s32 loadResult);
void SetPlayerVars(void);
void game_main(void);
s32 CheckSoftReset(void);
s32 next_world(void);
s32 SetMaxFPS(s32 fps);
void do_wave_timer(void);
void modify_sandglass(f32 total, f32 current);
void init_wave_timer(void);
void modify_thermometer(f32* a, f32* b);
void init_thermometer(void);
void do_show_path(void);

#ifdef __cplusplus
}
#endif

#endif
