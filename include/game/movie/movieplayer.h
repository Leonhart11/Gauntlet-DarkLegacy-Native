#ifndef GAME_MOVIE_MOVIEPLAYER_H
#define GAME_MOVIE_MOVIEPLAYER_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The VQ movie player (movieplayer.cpp).  MoviePlayer and VQCodec are classes in game/movie/movie.h;
 * the struct tags keep this header usable from C. */
struct BmpHeader;
struct RingBuf;
struct RingBufHeap;
struct RingBufDataOwner;
struct MovieAudioState;
struct MoviePlayer;
struct VQCodec;

extern u8 gMovieFrameTimeReset;
extern s32 gMovieAllocCount;          /* blocks the movie code took with AllocHiMem; at 0, ResetAllocTot */
extern struct MoviePlayer *gMovieStreamState;
extern u8 gMovieTexObj[0x20];
extern char gMovieAudioCallback[0x18];

void PlayVQMovie(char *name);
u8 MovieParseAviHeader(struct MoviePlayer *this_, u8 *data);
void MovieServeAudio(struct MovieAudioState *p);
s32 MovieValidateFrameFormat(void *unused, void *arg1, s32 unused2);

/* VQ decoder */
s32 VQGetOutputFormat(void *arg0, struct BmpHeader *arg1, struct BmpHeader *arg2);
s32 VQDecodeFrame(struct VQCodec *arg0, s32 arg1, s32 arg2, u8 *arg3, struct BmpHeader *arg4, u8 *arg5);
s32 VQDecodeFull16(struct VQCodec *arg0, s32 arg1, u8 *arg2, s32 mode, struct BmpHeader *arg3, u8 *dst);
s32 VQDecodeDelta16(struct VQCodec *arg0, s32 arg1, u8 *arg2, s32 mode, struct BmpHeader *arg3, u8 *dst);
s32 VQDecodeFull24(struct VQCodec *arg0, s32 arg1, u8 *arg2, struct BmpHeader *arg3, u8 *dst);
s32 VQDecodeDelta24(struct VQCodec *arg0, s32 arg1, u8 *arg2, struct BmpHeader *arg3, u8 *dst);
s32 VQUnpack(void *arg0, u8 *arg1, s32 arg2, u8 *arg3);
void VQLzDecompress(u8 *src, s32 size, u8 *dst, s32 *outSize);
void VQCodebookToYUY2(void *arg0, u8 *src, s32 n);
void VQCodebookToUYVY(void *arg0, u8 *src, s32 n);

/* ring buffers */
void RingBufInit(struct RingBuf *arg0);
void RingBufAlloc(struct RingBufHeap *this_, s32 arg1);
struct RingBufDataOwner *RingBufDestroy(struct RingBufDataOwner *this_, s16 flags);
s32 RingBufUsed(struct RingBuf *arg0);
s32 RingBufRead(struct RingBuf *rb, u8 *dst, s32 len, u8 consume);
s32 RingBufWrite(struct RingBuf *rb, u8 *src, s32 len);

#ifdef __cplusplus
}
#endif

#endif
