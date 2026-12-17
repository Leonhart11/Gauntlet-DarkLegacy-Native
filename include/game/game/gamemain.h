#ifndef GAME_GAME_GAMEMAIN_H
#define GAME_GAME_GAMEMAIN_H

#include "types.h"
#include "game/gamemode.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Game-mode dispatch, level start/exit, wave timer, compass and HUD blits (GAMEMAIN.OBJ).
 * game_mode holds one of the M_* / MA_* / MG_* ids from game/gamemode.h. */
extern void* SandglassBlit[4];
extern s32 soft_reset[4];
extern f32 restore_pos[4][3];
extern s32 NumLivePlayers;
extern s32 NumVirtualPlayers;
extern s32 NumInGamePlayers;
extern s32 NumActivePlayers;
extern s32 help;
extern s32 timer2;
extern s32 timer1;
extern s32 game_mode;
extern s32 show_path_old;
extern s32 ResetCount;
extern s32 old_game_mode;
extern s32 hot_voice2;
extern s32 hot_voice1;
extern s32 start_game;
extern u8 prefs_initted;
extern void* Compass;
extern void* white_tex;
extern s32 node_mem_size;
extern void* ThermoBlit[];          /* [2]; unsized: a sized 8-byte extern moves player.c accesses to r13 */
extern void* TransitionBlit;
extern s32 end_of_stage;
extern s32 start_of_stage;
extern s32 cam_wait;
extern s32 low_res; /* PS2 gamemain.c global, by use */
extern s32 can_join_timer; /* PS2 gamemain.c global, by use */
extern s32 can_join_flag; /* PS2 gamemain.c global, by use */
extern s32 stage_playtime;
extern s32 ExitState;
extern f32 OldEnemyShrink;
extern f32 EnemyShrink;
extern s32 StopTime;
extern s32 ActivePlayerMask;
extern s32 did_action;
extern s32 show_path_count;
extern s32 show_path_flag;
extern s32 lost_timer2; /* PS2 gamemain.c global, by use */
extern s32 lost_timer1;
extern s32 AutoUnlockReset; /* PS2 gamemain.c global, by use */
extern s32 AutoUnlockTimer; /* PS2 gamemain.c global, by use */
extern s32 frame_main;
extern s32 someone_wants_to_exit;
extern s32 auto_exit_flag;
extern s32 auto_exit_timer;
extern s32 WaveComplete;
extern f32 WaveTimerMax;
extern f32 WaveTimer;
extern s32 skip_wave;
extern s32 game_wave;
extern u32 active_players;
extern s32 codes_enabled;
extern s32 gore_level;
extern s32 max_health; /* PS2 gamemain.c global, by use */
extern s32 game_preload_model;
extern s32 game_preload_wave;
extern f32 therm_const;
extern s32 oldfps;
extern s32 tower_model;
extern s16 CompassPos[2];
extern f32 CompassScale;
extern f32 CompassZ;
extern s32 CompassAlpha;

void StartCompass(void);
void UpdateCompass(void);
void do_over(void);
s32 do_stats_display(void);
void game_init_data(void);
void game_init_once(void);
void init_next_level(void);
void init_moving_objects(s32 p_flag);
void TransitionBlitHide(void);
void TransitionBlitShow(s32 fullscreen);
void EndTower(void);
s32 ShowLoading(void);
void LoadTowerAndSelect(void);
void AllocMBMem(void);
s32 ResetModels(s32 wave, s32 loadplayers, s32 preload_model);
void LockModels(s32 slot);
s32 reset_game_data(s32 wave, s32 loadplayers, s32 preload_model);
void SetPlayerVars(void);
void game_main(void);
s32 CheckSoftReset(void);
s32 next_world(void);
s32 SetMaxFPS(s32 fps);
void do_wave_timer(void);
void modify_sandglass(f32 total, f32 cur);
void init_wave_timer(void);
void modify_thermometer(f32* spos, f32* ppos);
void init_thermometer(void);
void do_show_path(void);

#ifdef __cplusplus
}
#endif

#endif
