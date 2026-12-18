/* game/movie/movie.h: types shared by the VQ movie player (MoviePlayer.cpp) and its stream/codec half
 * (moviestream.cpp).  Type definitions only: MoviePlayer.cpp is built with -sym on, where any function body
 * that comes from an #included file is emitted into its own .text section, so no out-of-line code may live here.
 *
 * The movie files are .avi containers (RIFF 'AVI ', a 'vids' stream with a 'MVDV' VQ codec and an optional 'auds'
 * stream); the Windows structures they carry are read little-endian into the records below.
 *
 * Include inside the extern "C" block of the including file. */
#ifndef GAME_MOVIE_MOVIE_H
#define GAME_MOVIE_MOVIE_H

#include "game/sys/ml_mem.h"
#include "game/movie/movieplayer.h"

/* Windows BITMAPINFOHEADER (an .avi 'strf' video format), followed by the three BI_BITFIELDS channel masks. */
typedef struct BmpHeader {
    /* 0x00 */ u32 size;
    /* 0x04 */ s32 width;
    /* 0x08 */ s32 height;          /* negative: top-down rows */
    /* 0x0C */ u16 planes;
    /* 0x0E */ u16 bitCount;
    /* 0x10 */ u32 compression;     /* 0 BI_RGB, 3 BI_BITFIELDS, 'UYVY', 'YUY2', 'MVDV' (the VQ codec) */
    /* 0x14 */ u32 sizeImage;
    /* 0x18 */ s32 xPelsPerMeter;
    /* 0x1C */ s32 yPelsPerMeter;
    /* 0x20 */ u32 clrUsed;
    /* 0x24 */ u32 clrImportant;
    /* 0x28 */ u32 masks[3];        /* red, green, blue (BI_BITFIELDS) */
} BmpHeader;

/* The .avi 'strh' stream header as the game reads it: the field order of the Video for Windows AVISTREAMINFO
 * (dwCaps at 0x0C, wPriority/wLanguage at 0x10), which puts scale/rate/start/length at the same offsets as the
 * file's AVISTREAMHEADER. */
typedef struct AviStreamInfo {
    /* 0x00 */ u32 fccType;         /* 'vids' / 'auds' */
    /* 0x04 */ u32 fccHandler;
    /* 0x08 */ u32 flags;
    /* 0x0C */ u32 caps;
    /* 0x10 */ s16 priority;
    /* 0x12 */ s16 language;
    /* 0x14 */ u32 scale;
    /* 0x18 */ u32 rate;            /* rate / scale = frames (or samples) per second */
    /* 0x1C */ u32 start;
    /* 0x20 */ u32 length;          /* video: frame count; audio: byte count */
    /* 0x24 */ u32 initialFrames;
    /* 0x28 */ u32 suggestedBufferSize;
    /* 0x2C */ u32 quality;
    /* 0x30 */ u32 sampleSize;
} AviStreamInfo;

/* Argument block of the codec's SetFormatArgs/Decode virtuals (MoviePlayer +0x11C).  Two views of one record. */
typedef struct VQSetFormatArgs {
    /* 0x00 */ s32 flags;
    /* 0x04 */ s32 srcFormat;       /* BmpHeader* of the 'MVDV' stream */
    /* 0x08 */ u8* srcData;
    /* 0x0C */ s32 dstFormat;       /* BmpHeader* of the decoded frame */
} VQSetFormatArgs;

/* Same layout as the Video for Windows ICDECOMPRESS {dwFlags, lpbiInput, lpInput, lpbiOutput, lpOutput}. */
typedef struct VQDecodeArgs {
    /* 0x00 */ s32 flags;
    /* 0x04 */ s32 srcFormat;       /* BmpHeader* of the 'MVDV' stream (sizeImage = this frame's size) */
    /* 0x08 */ u8* srcData;         /* compressed frame ('00dc' chunk payload) */
    /* 0x0C */ BmpHeader* dstFormat;
    /* 0x10 */ u8* dstData;         /* decoded frame buffer (the GX texture) */
} VQDecodeArgs;

/* Circular byte buffer: head = write position, tail = read position. */
typedef struct RingBuf {
    /* 0x00 */ u8* data;
    /* 0x04 */ s32 size;
    /* 0x08 */ s32 head;
    /* 0x0C */ s32 tail;
} RingBuf;

/* The movie's streamed-audio pump (MoviePlayer +0x190): reads the demuxed '01wb' audio from the stream's ring
 * buffer in 0xC000-byte blocks and feeds it to the sound driver (aud_stream_put_buffer). */
typedef struct MovieAudioState {
    /* 0x00 */ s32 streamBuffer;        /* aud_stream_set_buffer(0xC000) result */
    /* 0x04 */ u8* buffer;          /* 0xC000 bytes */
    /* 0x08 */ u32 pending;         /* bytes of the last block not yet taken by the sound driver */
    /* 0x0C */ u32 readPos;         /* audio bytes read from the stream so far */
    /* 0x10 */ u32 blockSize;       /* size of the last block read */
    /* 0x14 */ u8 active;           /* the first block could be read */
} MovieAudioState;

/* One demuxed RIFF chunk of the .avi 'movi' list (pool of 256 nodes, 0x28 bytes each). */
typedef struct MovieChunk {
    /* 0x00 */ struct MovieChunk* next;
    /* 0x04 */ u32 size;            /* chunk size + 8, word aligned */
    /* 0x08 */ u32 offset;          /* offset of the chunk in MovieStream.buf */
    /* 0x0C */ u32 frame;           /* video frame number ('00db'/'00dc') */
    /* 0x10 */ u32 videoSize;
    /* 0x14 */ u32 audioSize;       /* '01wb' */
    /* 0x18 */ u32 junkSize;        /* 'JUNK' */
    /* 0x1C */ u32 audioPos;        /* audio byte offset of this chunk's '01wb' data */
    /* 0x20 */ u8* video;
    /* 0x24 */ u8* audio;
} MovieChunk;

/* The .avi read-ahead stream (MoviePlayer +0x20): the file is read in 0x800-aligned blocks into a wrap-around
 * buffer, split into RIFF chunks (MovieChunk list), and the '01wb' audio is copied into an audio ring buffer. */
class MovieStream {
public:
    /* 0x00 */ u8* buf;               /* 32-byte aligned view of rawBuf */
    /* 0x04 */ u8* rawBuf;
    /* 0x08 */ u8* readBuf;           /* 32-byte aligned view of rawReadBuf: landing area of the async-style read */
    /* 0x0C */ u8* rawReadBuf;
    /* 0x10 */ u32 head;              /* write position in buf */
    /* 0x14 */ u32 tail;              /* start of the oldest chunk still in use */
    /* 0x18 */ u32 capacity;
    /* 0x1C */ u32 pending;           /* bytes read into readBuf, not yet added to buf */
    /* 0x20 */ u32 unk20;
    /* 0x24 */ u32 unk24;
    /* 0x28 */ u32 filePos;
    /* 0x2C */ u32 fileSize;
    /* 0x30 */ u32 maxFrames;
    /* 0x34 */ u32 numFrames;         /* video frames demuxed */
    /* 0x38 */ u32 audioTotal;        /* audio bytes demuxed */
    /* 0x3C */ RingBuf audio;
    /* 0x4C */ u8 consumeAudio;       /* RingBufRead consume flag */
    /* 0x50 */ MovieChunk* chunks;
    /* 0x54 */ MovieChunk* chunkPool; /* 256 nodes */
    /* 0x58 */ MovieChunk* freeList;

    MovieStream();
    ~MovieStream();
};

/* Codec base class (RTTI "Codec"): data first, vptr at +0x20. MWCC layout: Codec::Codec stores the vtable
 * at +0x20 (codec.cpp); clang would put the vptr at +0 and shift these offsets by 4. */
class Codec {
public:
    /* 0x00 */ s32 width;
    /* 0x04 */ s32 height;
    /* 0x08 */ s32 bitCount;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s32 unk10;
    /* 0x14 */ s32 unk14;
    /* 0x18 */ u8* data;            /* unpacked frame (VQUnpack output) */
    /* 0x1C */ s32 frameCount;      /* frames decoded since SetFormat */
    /* 0x20 vptr */

    Codec();
    virtual ~Codec();
    virtual s32 SetFormat(s32 unused, BmpHeader* hdr) = 0;
    virtual void SetFormatArgs(VQSetFormatArgs* args, s32 unused) = 0;
    virtual void Decode(VQDecodeArgs* args) = 0;
    virtual void DecodeAlt(VQDecodeArgs* args, s32 unused) = 0;
    virtual s32 Release() = 0;
};

class VQCodec : public Codec {
public:
    /* 0x24 */ s32 unk24;
    /* 0x28 */ s32 maskStride;      /* bytes per row of the 4x4-block update mask */
    /* 0x2C */ s32 maskSize;
    /* 0x30 */ void* unk30;
    /* 0x34 */ u8 redShift;         /* RGB16 output: channel shifts and widths (from the BI_BITFIELDS masks) */
    /* 0x35 */ u8 greenShift;
    /* 0x36 */ u8 blueShift;
    /* 0x37 */ u8 redBits;
    /* 0x38 */ u8 blueBits;
    /* 0x39 */ u8 greenBits;
    /* 0x3A */ u8 pad3A[6];

    VQCodec();
    virtual ~VQCodec();
    virtual s32 SetFormat(s32 unused, BmpHeader* hdr);
    virtual void SetFormatArgs(VQSetFormatArgs* args, s32 unused);
    virtual void Decode(VQDecodeArgs* args);
    virtual void DecodeAlt(VQDecodeArgs* args, s32 unused);
    virtual s32 Release();
};
typedef VQCodec VQDecoder;


class MoviePlayerBase {
public:
    MoviePlayerBase() {}
    virtual ~MoviePlayerBase();
    virtual s32 Open(char* name) = 0;
    virtual bool Update(void* buf, f32 dt) = 0;
    virtual void Close() = 0;
};

class MoviePlayer : public MoviePlayerBase {
public:
    MoviePlayer();
    virtual ~MoviePlayer();
    void operator delete(void* p) throw() {
        if (p != NULL) {
            gMovieAllocCount--;
            if (gMovieAllocCount == 0) {
                ResetAllocTot();
            }
        }
    }
    virtual s32 Open(char* name);
    virtual bool Update(void* buf, f32 dt);
    virtual void Close();

    /* 0x004 */ f32 playTime;          /* seconds since the first frame */
    /* 0x008 */ f32 frameInterval;     /* 1 / frameRate */
    /* 0x00C */ f32 frameRate;         /* videoInfo.rate / videoInfo.scale */
    /* 0x010 */ u32 frameIndex;        /* frames shown */
    /* 0x014 */ u32 moviOffset;        /* file offset of the 'movi' list data */
    /* 0x018 */ u8 hasAudio;           /* the file has an 'auds' stream */
    /* 0x019 */ u8 firstUpdate;        /* set by Open: the next Update starts the audio */
    /* 0x01A */ u8 stopped;
    /* 0x01C */ s32 fd;
    /* 0x020 */ MovieStream stream;
    /* 0x07C */ BmpHeader outFormat;     /* decoded frame: RGB565, top-down */
    /* 0x0B0 */ u8 unk_0xB0[0x4];
    /* 0x0B4 */ AviStreamInfo videoInfo;
    /* 0x0E8 */ AviStreamInfo audioInfo;
    /* 0x11C */ VQDecodeArgs decodeArgs;  /* fileFormat -> outFormat */
    /* 0x130 */ u8 unk_0x130[0x20];
    /* 0x150 */ VQCodec codec;
    /* 0x190 */ MovieAudioState* audio;
    /* 0x194 */ BmpHeader fileFormat;    /* the 'strf' video format ('MVDV') */
    /* 0x1C8 */ u8 unk_0x1C8[0x8];
};

#endif
