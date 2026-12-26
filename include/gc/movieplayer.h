#ifndef GC_MOVIEPLAYER_H
#define GC_MOVIEPLAYER_H

#include "types.h"
#include "dolphin/gx/GXStruct.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The VQ movie player (MoviePlayer.cpp).  MoviePlayer and VQCodec are classes in gc/movie.h;
 * the struct tags keep this header usable from C. */
struct BmpHeader;
struct RingBuf;
struct RingBufHeap;
struct RingBufDataOwner;
struct MovieAudioState;
struct MoviePlayer;
struct VQCodec;

extern u8 gMovieFrameTimeReset;
extern s32 gMovieAllocCount;          /* blocks the movie code took with AllocHiMem; at 0, FreeHiMem */
extern struct MoviePlayer *gMovieStreamState;
extern GXTexObj gMovieTexObj;
#ifndef PC_PTR8
extern char gMovieAudioCallback[0x18];
#endif

void PlayVQMovie(char *name);
u8 MovieParseAviHeader(struct MoviePlayer *this_, u8 *data);
void MovieServeAudio(struct MovieAudioState *p);
s32 MovieValidateFrameFormat(void *unused, void *args, s32 unused2);

/* VQ decoder */
s32 VQGetOutputFormat(void *unused, struct BmpHeader *src, struct BmpHeader *dst);
s32 VQDecodeFrame(struct VQCodec *dec, s32 flags, sptr srcFormat, u8 *src, struct BmpHeader *fmt, u8 *dst);
s32 VQDecodeFull16(struct VQCodec *dec, sptr unused1, u8 *unused2, s32 mode, struct BmpHeader *fmt, u8 *dst);
s32 VQDecodeDelta16(struct VQCodec *dec, sptr unused1, u8 *unused2, s32 mode, struct BmpHeader *fmt, u8 *dst);
s32 VQDecodeFull24(struct VQCodec *dec, sptr unused1, u8 *unused2, struct BmpHeader *fmt, u8 *dst);
s32 VQDecodeDelta24(struct VQCodec *dec, sptr unused1, u8 *unused2, struct BmpHeader *fmt, u8 *dst);
s32 VQUnpack(void *unused, u8 *src, s32 size, u8 *dst);
void VQLzDecompress(u8 *src, s32 size, u8 *dst, s32 *outSize);
void VQCodebookToYUY2(void *unused, u8 *src, s32 n);
void VQCodebookToUYVY(void *unused, u8 *src, s32 n);

/* ring buffers */
void RingBufInit(struct RingBuf *rb);
void RingBufAlloc(struct RingBufHeap *this_, s32 size);
struct RingBufDataOwner *RingBufDestroy(struct RingBufDataOwner *this_, s16 flags);
s32 RingBufUsed(struct RingBuf *rb);
s32 RingBufRead(struct RingBuf *rb, u8 *dst, s32 len, u8 consume);
s32 RingBufWrite(struct RingBuf *rb, u8 *src, s32 len);

#ifdef __cplusplus
}
#endif

#endif
