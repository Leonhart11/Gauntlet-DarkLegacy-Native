#ifndef GAME_MOVIE_MOVIESTREAM_H
#define GAME_MOVIE_MOVIESTREAM_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The movie file stream and the VQCodec tables (moviestream.cpp).  MovieStream is a class in
 * game/movie/movie.h; the struct tag keeps this header usable from C. */
struct MovieStream;

extern u8 gVQQuant5Table[256];
extern u32 gVQCodecCount;

void MovieStreamStart(struct MovieStream *obj, s32 fd, s32 offset);
void MovieStreamFill(struct MovieStream *s, s32 file, s32 size);
void *MovieStreamGetChunk(struct MovieStream *stream);
void MovieStreamPopChunk(struct MovieStream *stream);
u8 MovieStreamReadAudio(struct MovieStream *stream, u8 *dst, s32 unused, s32 size);
u8 MovieDecoderInitBuffers(struct MovieStream *this_, u32 size, u8 flag);
void MovieStreamFreeBuffers(struct MovieStream *dec, s32 fd);
u8 VQMaskBitCount(void *unused, s32 x);
u8 VQMaskShift(void *unused, s32 x);

#ifdef __cplusplus
}
#endif

#endif
