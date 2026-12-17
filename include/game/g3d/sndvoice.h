#ifndef GAME_G3D_SNDVOICE_H
#define GAME_G3D_SNDVOICE_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * SndVoice: per-AX-voice mixer state, sndVoice[64] (.bss 0x80341730, 0x58
 * each, indexed by AXVPB.index). The Xbox lists have no sndvoice module or
 * record, so the names are this project's. Levels are in 0.1 dB steps (the
 * sndDbTable index); 0x7F-step curve indexes select volL/volR/panL/panR.
 *
 * Offsets in the built object: sndVoiceInit's loop does two voices per pass
 * (`addi r7,r7,176`, 32 passes) and stores +4..+0x2C and mix[0,2,..,18] at
 * +0x30..+0x54; sndVoiceSetVolume indexes with `mulli r5,r0,88` and stores
 * volIdx at +0x14 and volL at +0x20; sndVoiceSetParams stores the AXVPB
 * pointer at +0.
 */
typedef struct SndVoice {
    /* 0x00 */ struct _AXVPB* voice; /* set by sndVoiceSetParams; NULL = skipped */
    /* 0x04 */ u32 flags;            /* 1/2: aux A/B send without master; 4: stopped;
                                    * 0x10000000/0x20000000: volume update,
                                    * 0x40000000/0x80000000: mix update (compute,
                                    * then apply next sndVoiceUpdateAll) */
    /* 0x08 */ s32 vol;              /* voice volume (0.1 dB)                      */
    /* 0x0C */ s32 auxA;             /* aux A send (0.1 dB; init -960)             */
    /* 0x10 */ s32 auxB;             /* aux B send (0.1 dB; init -960)             */
    /* 0x14 */ s32 volIdx;           /* volume curve index (0..0x7F)               */
    /* 0x18 */ s32 panIdx;           /* pan curve index (0..0x7F)                  */
    /* 0x1C */ s32 master;           /* master level (0.1 dB)                      */
    /* 0x20 */ s32 volL;             /* sndVolCurve[volIdx]                        */
    /* 0x24 */ s32 volR;             /* sndPanCurve[volIdx]                        */
    /* 0x28 */ s32 panL;             /* sndPanCurve[panIdx]                        */
    /* 0x2C */ s32 panR;             /* sndVolCurve[panIdx]                        */
    /* 0x30 */ u16 mix[20];          /* 10 (current, target) pairs; current goes  */
                                     /*   to AXPB: [0/1] ve.currentVolume [2/3] vL */
                                     /*   [4/5] mix.vR   [6/7] mix.vS              */
                                     /*   [8/9] mix.vAuxAL  [10/11] mix.vAuxAR     */
                                     /*   [12/13] mix.vAuxAS [14/15] mix.vAuxBL    */
                                     /*   [16/17] mix.vAuxBR [18/19] mix.vAuxBS    */
} SndVoice; /* sizeof == 0x58 */

typedef struct _AXVPB AXVPB;

extern u16 sndDbTable[966];
extern SndVoice sndVoice[64];

void sndVoiceInit(void);
void sndVoiceSetParams(AXVPB* voice, u32 flags, s32 vol, s32 auxA, s32 auxB,
                       s32 volIdx, s32 panIdx, s32 master);
void sndVoiceSetVolume(AXVPB* voice, s32 volume);
void sndVoiceSetPan(AXVPB* voice, s32 pan);
void sndVoiceStop(AXVPB* voice);
void sndVoiceStart(AXVPB* voice);
void sndVoiceSetMaster(AXVPB* voice, s32 master);
void sndVoiceUpdateAll(void);

#ifdef __cplusplus
}
#endif

#endif
