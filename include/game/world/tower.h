#ifndef GAME_WORLD_TOWER_H
#define GAME_WORLD_TOWER_H

#include "types.h"
#include "game/game/player.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 MAX_CRYSTALS[9];
extern char CrystalDesc[9][8];
extern s32 MAX_GARG_ITEMS[3];
extern char GargItemDesc[3][14];
extern s32 WorldOrder[14];
extern s32 WorldCrystal[14];
extern s32 gem_color[4];
extern s32 max_garg_items[3];
extern s32 secret_char[9];
extern s32 TowerStartPos;
extern s32 sumner_pidx;
extern s32 sumner_plyr_fxidx;
extern s32 sumner_plyr_fxidx2;
extern s32 sumner_plyr_sidx;
extern s32 sumner_anim_idx;
extern s32 sumner_wiz_anim;
extern u8 * sumner_event_showitem;
extern s32 sumner_event_shownode;
extern s32 sumner_event_timer;
extern s32 sumner_event_flag;
extern s32 sumner_delay;
extern s32 sumner_cam_active;
extern s32 sumner_speech_frame;
extern s32 sumner_speech_idx;
extern f32 sumner_speech_time;
extern u32 SumnerGhostNode;
extern s32 TowerNewPlayer;
extern f32 CrystalActiveTime;
extern f32 SumnerHintTime;
extern s32 SumnerAnimNow;
extern u32 SumnerNode;
extern s32 TowerCounter;
extern f32 tower_haveall_mtime;

s32 SumnerLevelSpeechStart(void);
void SumnerDoSpeech(void);
void SumnerSpeechEnd(void);
void TowerInit(void);
void TowerSetStartPos(void);
void DoWaveEndAudio(void);
s32 WorldOpen(s32 wld);
s32 PlayersGiveSecretCoin(void);
s32 PlayerWaves(Player *pp, s32 wld);
void PlayersSetWaveFinished(s32 wld, s32 lvl);
void PlayersSetWaveDied(s32 pidx, s32 wld, s32 lvl);
s32 AnyPlayerHasAllGargItems(s32 idx);
s32 PlayerNumGargItems(s32 pidx, s32 idx);
void PlayerGiveGargItem(s32 pidx, s32 idx);
s32 AnyPlayerHasAllCrystals(s32 idx);
s32 PlayerHasAllCrystals(s32 pidx, s32 idx);
s32 PlayerNumCrystals(s32 pidx, s32 idx);
void PlayerGiveCrystal(s32 pidx, s32 idx);
void PlayerUseLegendItem(s32 pidx, s32 wldidx);
void PlayerGiveLegendItem(s32 pidx, s32 wldidx);
s32 PlayerHasLegendItem(s32 pidx, s32 wldidx);
void PlayerGiveRune(s32 pidx, s32 runeidx);
s32 PlayerHasRune(s32 pidx, s32 runeidx);
void PlayerGiveShard(s32 pidx, s32 wldidx);
s32 PlayerHasShard(s32 pidx, s32 wldidx);
void TowerNeedGargItemsMsg(s32 pmask, s32 garg);
void TowerNeedCrystalsMsg(s32 pmask, s32 idx);
void TowerCheckMessages(s32 start);
void EnterTower(void);
void sumnerUpdatePresence(void);
s32 GetWorldOrder(s32 wld);
s32 SumnerActive(void);
void SumnerHintsDeActivate(s32 pidx);
s32 SumnerHintsActivate(s32 pidx);
void SumnerEnd(void);
void SumnerInit(void);

#ifdef __cplusplus
}
#endif

#endif
