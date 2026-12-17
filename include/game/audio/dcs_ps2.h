#ifndef GAME_AUDIO_DCS_PS2_H
#define GAME_AUDIO_DCS_PS2_H

#include "types.h"
#include "game/g3d/sndvoice.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct DcsResp { /* Xbox misc.h DcsResp (0x18) */
    /* 0x00 */ s32 handle;
    /* 0x04 */ volatile s32 status; /* without volatile, audio.c AudioLoadComplete schedules its load differently */
    /* 0x08 */ u32 response;
    /* 0x0C */ void (*complete)();
    /* 0x10 */ void *user;
    /* 0x14 */ s32 user2;
} DcsResp;

extern AXVPB* sVoice[14];
extern s32 sReset;
extern s32 sPending;
extern s32 sConfig;
extern s32 sFramePend;
extern s32 block_reent;
extern s32 _mbuf_z;
extern s32 _mresp_z;
extern DcsResp* _resp;
extern DcsResp* _dcsresp;
extern s32 disable_iop;
extern s32 sBankLock;
extern u8 sSndActive;

s32 mput_flush(void);
void mput_reset(void);
void aux_update(void);
void sndTestAXCallback(void);
s32 stream_playing(void);
void set_stream_looping(s32 yes);
void set_stream_playing(s32 yes);
s32 aud_stream_put_buffer(u8* buf, s32 size);
s32 aud_stream_set_buffer(s32 size);
s32 aud_stream_volume(s32 volume);
s32 aud_set_output_mode(s32 stereo);
s32 aud_stream_rewind(void);
s32 aud_stream_play(s32 volume, s32 loop, s32 stereo, DcsResp* streamresp);
s32 aud_stream_set_file(char* filename, s32 offset, s32 length);
s32 aud_stream_stop(void);
s32 aud_stop_all_sounds(void);
s32 aud_mput_cb(s32* buf, s32 bufsize, DcsResp* dcsresp);
s32 aud_mput(u32* buf, s32 bufsize);
s32 aud_load_bank(char* filename, s32 offset, s32 length, DcsResp* dcsresp, s32 play_while_loading);
s32 aud_bank_info(s32 bankidx, u16* first, u16* num);
s32 aud_flush_banks(void);
s32 aud_remove_bank(s32 bankidx);
s32 aud_reset(void);
s32 aud_poll(f32 dtime);
void sndTestStartAll(void);
void sndTestStopAll(void);
s32 aud_init(s32 arg);

#ifdef __cplusplus
}
#endif

#endif
